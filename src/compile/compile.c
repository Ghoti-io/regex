/*
 * SPDX-License-Identifier: LGPL-3.0-only
 *
 * Copyright (C) 2026 Corey Pennycuff
 *
 * This file is part of Ghoti.io Regex.
 *
 * Ghoti.io Regex is free software: you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * Ghoti.io Regex is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public
 * License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/**
 * @file
 *
 * The compiler: a parsed pattern to a program, plus the public entry points
 * that own a compiled regex.
 *
 * grx_compile_program() is the four steps of documentation/design.md
 * section 3 in order: lower the syntax tree to the IR, analyse the IR for
 * the facts, generate instructions, and copy the capture names forward. The
 * IR is freed on the way out - a compiled regex is the program and the facts,
 * and keeping the tree that produced it would be keeping a second answer to
 * every question the facts already answer.
 */

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/compile.h>
#include <ghoti.io/regex/core.h>
#include <ghoti.io/regex/pattern.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../core/work_internal.h"
#include "../core/core_internal.h"
#include "../ir/lower_internal.h"
#include "../exec/units_internal.h"
#include "../exec/vimnfa_internal.h"
#include "compile_internal.h"

/**
 * Copy the capture names out of the IR into the array the public API reads.
 *
 * One `char *` per group, NULL where the group is unnamed, so that
 * grx_regex_capture_name() is an index rather than a search.
 */
static GRX_Result copy_capture_names(GRX_Regex * regex, const GRX_IR * ir) {
  if (!regex->capture_count) {
    return GRX_OK;
  }

  regex->capture_names = gcu_allocator_calloc(
      regex->allocator, regex->capture_count, sizeof(char *));
  if (!regex->capture_names) {
    return GRX_ERR_OOM;
  }

  for (size_t i = 0; i < ir->nodes.count; i++) {
    if (grx_work(ir->work, 1) != GRX_OK) {
      return GRX_ERR_LIMIT;
    }
    const GRX_IRNode * node = grx_ir_node(ir, (uint32_t)i);
    if (!node || node->kind != GRX_IR_CAPTURE || node->b == GRX_INDEX_NONE) {
      continue;
    }
    if (!node->a || node->a > regex->capture_count) {
      continue;
    }
    const char * name = grx_ir_name(ir, node->b);
    if (!name || regex->capture_names[node->a - 1]) {
      continue;
    }

    size_t length = strlen(name);
    char * copy = gcu_allocator_malloc(regex->allocator, length + 1);
    if (!copy) {
      return GRX_ERR_OOM;
    }
    regex->capture_names[node->a - 1] = copy;
    GRX_Result result
        = grx_work_copy(ir->work, copy, name, length + 1, 1, GRX_WORK_COPY);
    if (result != GRX_OK) {
      return result;
    }
  }

  return GRX_OK;
}

/**
 * Copy the mark names out of the IR, so a match can be asked which it passed.
 *
 * One `char *` per distinct `(*MARK:NAME)`, in the order lowering numbered
 * them, because what an instruction carries is that number.
 */
static GRX_Result copy_mark_names(GRX_Regex * regex, const GRX_IR * ir) {
  regex->mark_count = grx_ir_mark_count(ir);
  if (!regex->mark_count) {
    return GRX_OK;
  }

  regex->mark_names = gcu_allocator_calloc(
      regex->allocator, regex->mark_count, sizeof(char *));
  if (!regex->mark_names) {
    regex->mark_count = 0;
    return GRX_ERR_OOM;
  }

  for (size_t i = 0; i < regex->mark_count; i++) {
    const char * name = grx_ir_mark_name(ir, (uint32_t)i);
    if (!name) {
      continue;
    }
    size_t length = strlen(name);
    char * copy = gcu_allocator_malloc(regex->allocator, length + 1);
    if (!copy) {
      return GRX_ERR_OOM;
    }
    memcpy(copy, name, length + 1);
    regex->mark_names[i] = copy;
  }

  return GRX_OK;
}

GRX_Result grx_compile_program(const GRX_Pattern * pattern,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    GRX_Error * out_error, GRX_Regex ** out_regex) {
  if (!pattern || !limits || !allocator || !out_regex) {
    return GRX_ERR_INVALID;
  }
  *out_regex = NULL;

  GRX_IR * ir = NULL;
  GRX_Result result
      = grx_lower_pattern(pattern, limits, allocator, out_error, &ir);
  if (result != GRX_OK) {
    return result;
  }

  GRX_Regex * regex = gcu_allocator_calloc(allocator, 1, sizeof(GRX_Regex));
  if (!regex) {
    grx_ir_free(ir);
    return grx_error_set(
        out_error, GRX_ERR_OOM, GRX_DIAG_OUT_OF_MEMORY, GRX_NPOS, 0);
  }

  regex->allocator = allocator;
  regex->syntax = pattern->syntax;
  regex->options = pattern->options;
  regex->capture_count = pattern->capture_count;
  regex->pattern_length = pattern->text_length;
  regex->capture_names = NULL;
  regex->mark_count = 0;
  regex->mark_names = NULL;
  // The pattern's own request travels with the compiled program, because
  // the limits it narrows are chosen at *search* time and the pattern is
  // gone by then. grx_regex_compile_pattern() is public, so a caller may
  // also compile one pattern more than once - the request belongs to the
  // pattern and each regex gets its own copy of it.
  regex->limits = pattern->limits;
  grx_program_init(&regex->program, allocator, limits);
  grx_facts_init(&regex->facts);
  grx_program_charge(&regex->program, pattern->work);

  result = grx_analyze_ir(ir, &regex->facts);
  if (result == GRX_OK && limits->max_lookbehind_length
      && regex->facts.max_lookbehind > limits->max_lookbehind_length) {
    // Checked here rather than in the parser because it is a property of the
    // lowered tree: `(?<=a{3,7})` is seven bytes and `(?<=a|bcd)` is three,
    // and neither is visible from the syntax alone.
    //
    // An unbounded body is GRX_NPOS and so exceeds every finite cap, which
    // is the whole point of setting one: a caller who bounds a lookbehind is
    // defending against the body that may read the entire subject, and
    // `(?<=a+)` is exactly that body. A dialect whose lookbehind is
    // unbounded (ECMAScript, documentation/dialects.md section 5.4) accepts
    // the pattern as *syntax*; this limit is the caller's own policy on top
    // of that, which is why the default does not apply it.
    result = grx_error_set(out_error, GRX_ERR_LIMIT,
        GRX_DIAG_LIMIT_LOOKBEHIND_LENGTH, GRX_NPOS, 0);
  }
  if (result == GRX_OK && ir->max_variable_lookbehind != GRX_NPOS
      && regex->facts.max_variable_lookbehind > ir->max_variable_lookbehind) {
    // The dialect's own bound, not the caller's: a pattern that exceeds it
    // is not valid PCRE2, so this is a syntax error and not a limit.
    result = grx_error_set(out_error, GRX_ERR_SYNTAX,
        GRX_DIAG_VARIABLE_LOOKBEHIND, GRX_NPOS, 0);
  }
  if (result == GRX_OK) {
    result = grx_codegen_program(ir, limits, out_error, &regex->program);
  }
  if (result == GRX_OK && regex->syntax == GRX_SYNTAX_VIM_NFA) {
    // Vim's second engine is a different algorithm and not a different
    // reading of the same program, so a pattern it can run is also built as
    // the automaton it runs on. One it cannot model gets no automaton and
    // keeps the program.
    result = grx_vimnfa_build(ir, allocator, &regex->vimnfa);
    if (result != GRX_OK) {
      result = grx_error_set(
          out_error, result, GRX_DIAG_OUT_OF_MEMORY, GRX_NPOS, 0);
    }
  }
  if (result == GRX_OK) {
    result = copy_capture_names(regex, ir);
    if (result == GRX_OK) {
      result = copy_mark_names(regex, ir);
    }
    if (result != GRX_OK) {
      result = grx_error_set(
          out_error, result, GRX_DIAG_OUT_OF_MEMORY, GRX_NPOS, 0);
    }
  }
  if (result == GRX_OK) {
    // Filled in after codegen, because they are properties of the program
    // rather than of the tree it came from.
    regex->facts.program_size = regex->program.insts.count;
    regex->facts.capture_count = regex->capture_count;
  }
  if (result == GRX_OK && (regex->program.flags & GRX_PROGRAM_UTF16)) {
    // One engine runs it, and that one has a prefilter of its own: every one
    // below is about bytes of UTF-8.
    result = grx_units_build(
        regex, (regex->options & GRX_OPT_ANCHORED) != 0, pattern->work,
        &regex->units);
    if (result != GRX_OK) {
      result = grx_error_set(out_error, result,
          result == GRX_ERR_LIMIT             ? GRX_DIAG_LIMIT_PROGRAM_SIZE
              : result == GRX_ERR_UNSUPPORTED ? GRX_DIAG_CONSTRUCT_NOT_IMPLEMENTED
                                              : GRX_DIAG_OUT_OF_MEMORY,
          GRX_NPOS, 0);
    }
  }
  else if (result == GRX_OK) {
    // The prefilter is one of those, and the only fact an engine reads back:
    // it is kept on the program because that is what a search is handed.
    regex->program.first_bytes_known
        = grx_program_first_bytes(&regex->program, regex->program.first_bytes);
    regex->facts.first_bytes_known = regex->program.first_bytes_known;
    if (regex->program.first_bytes_known) {
      memcpy(regex->facts.first_bytes, regex->program.first_bytes,
          GRX_FIRST_BYTES_SIZE);
      // Whether the set is one or two contiguous ranges is a property of the
      // set, so it is answered once here and not at every candidate position
      // the scan is asked about. Failing to decompose is not a failure: the
      // bitmap loop answers every set and this only ever chooses a faster
      // spelling of the same question.
      grx_byte_ranges_from_set(
          regex->program.first_bytes, &regex->program.first_byte_ranges);
    }

    // The two literals are the same arrangement: computed once here, held on
    // the program because the engines read them, and published through the
    // facts as pointers into it. They are valid for as long as the regex is,
    // which is what the public header promises about every pointer in there.
    regex->program.literal_prefix_length = grx_program_literal_prefix(
        &regex->program, regex->program.literal_prefix, GRX_LITERAL_MAX);
    regex->program.required_literal_length = grx_program_required_literal(
        &regex->program, regex->program.required_literal, GRX_LITERAL_MAX,
        &regex->program.required_offset_min,
        &regex->program.required_offset_max);
    regex->program.prefix_set = grx_program_prefix_set(&regex->program);
    if (regex->program.literal_prefix_length) {
      regex->facts.literal_prefix = regex->program.literal_prefix;
      regex->facts.literal_prefix_length
          = regex->program.literal_prefix_length;
    }
    if (regex->program.required_literal_length) {
      regex->facts.required_literal = regex->program.required_literal;
      regex->facts.required_literal_length
          = regex->program.required_literal_length;
    }
  }

  grx_ir_free(ir);
  if (result != GRX_OK) {
    grx_regex_free(regex);
    return result;
  }
  // The regex outlives the compile that counted.
  grx_program_charge(&regex->program, NULL);

  *out_regex = regex;
  return GRX_OK;
}

void grx_facts_init(GRX_Facts * facts) {
  if (!facts) {
    return;
  }

  // Every field is the value that claims nothing. A caller must be able to
  // read facts from a regex that analysis has not touched and be misled by
  // none of them, so "regular" is false, the length bounds are as wide as
  // they go, and no prefilter is offered.
  *facts = (GRX_Facts) {
    .is_regular = 0,
    .anchored_start = 0,
    .anchored_end = 0,
    .can_match_empty = 1,
    .has_backreference = 0,
    .has_lookaround = 0,
    .has_recursion = 0,
    .has_script_run = 0,
    .has_duplicate_names = 0,
    .min_length = 0,
    .max_length = GRX_NPOS,
    .max_lookbehind = 0,
    .capture_count = 0,
    .program_size = 0,
    .literal_prefix = NULL,
    .literal_prefix_length = 0,
    .required_literal = NULL,
    .required_literal_length = 0,
    .first_bytes_known = 0,
    .first_bytes = {0},
  };
}

GRX_Result grx_regex_facts(const GRX_Regex * regex, GRX_Facts * out_facts) {
  if (!regex || !out_facts) {
    return GRX_ERR_INVALID;
  }

  *out_facts = regex->facts;
  return GRX_OK;
}

GRX_Result grx_regex_compile(const char * pattern, GRX_Syntax syntax,
    uint32_t options, GRX_Regex ** out_regex) {
  if (!pattern) {
    return GRX_ERR_INVALID;
  }

  return grx_regex_compile_with_allocator(pattern, strlen(pattern), syntax,
      options, NULL, NULL, NULL, out_regex);
}

GRX_Result grx_regex_compile_with_allocator(const char * pattern,
    size_t length, GRX_Syntax syntax, uint32_t options,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    GRX_Error * out_error, GRX_Regex ** out_regex) {
  const GRX_TextView text = {pattern, length, GRX_TEXT_UTF8};
  return grx_regex_compile_text(&text, syntax, options, NULL, limits,
      allocator, out_error, out_regex);
}

GRX_Result grx_regex_compile_text(const GRX_TextView * pattern,
    GRX_Syntax syntax, uint32_t options, const GRX_DialectOptions * dialect,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    GRX_Error * out_error, GRX_Regex ** out_regex) {
  return grx_regex_compile_polled(pattern, syntax, options, dialect, limits,
      allocator, NULL, NULL, out_error, out_regex);
}

GRX_Result grx_regex_compile_polled(const GRX_TextView * pattern,
    GRX_Syntax syntax, uint32_t options, const GRX_DialectOptions * dialect,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    const GRX_CompilePoll * poll, uint64_t * out_work, GRX_Error * out_error,
    GRX_Regex ** out_regex) {
  if (out_work) {
    *out_work = 0;
  }
  if (!out_regex) {
    return GRX_ERR_INVALID;
  }
  *out_regex = NULL;
  grx_error_clear(out_error);
  if (!pattern) {
    return GRX_ERR_INVALID;
  }

  GRX_Limits defaults;
  if (!limits) {
    grx_limits_default(&defaults);
    limits = &defaults;
  }
  if (!allocator) {
    allocator = grx_allocator_default();
  }

  GRX_Work count;
  GRX_Work * work = grx_work_begin(&count, poll, out_work);
  GRX_Pattern * parsed = NULL;
  GRX_Result result = grx_parse_source(pattern, syntax, options, dialect,
      limits, allocator, work, out_error, &parsed);
  if (result == GRX_OK) {
    result
        = grx_compile_program(parsed, limits, allocator, out_error, out_regex);
  }
  grx_pattern_free(parsed);
  if (out_work) {
    *out_work = count.total;
  }
  if (grx_work_stopped(work)) {
    // Whatever the phase it was in made of it, a result included.
    grx_regex_free(*out_regex);
    *out_regex = NULL;
    return grx_error_set(
        out_error, GRX_ERR_LIMIT, GRX_DIAG_COMPILE_STOPPED, GRX_NPOS, 0);
  }
  if (result == GRX_ERR_OOM && (!out_error || out_error->diag == GRX_DIAG_NONE))
    grx_error_set(out_error, result, GRX_DIAG_OUT_OF_MEMORY, GRX_NPOS, 0);
  return result;
}

GRX_Result grx_regex_compile_pattern(const GRX_Pattern * pattern,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    GRX_Error * out_error, GRX_Regex ** out_regex) {
  if (!pattern || !out_regex) {
    return GRX_ERR_INVALID;
  }
  *out_regex = NULL;
  grx_error_clear(out_error);

  GRX_Limits defaults;
  if (!limits) {
    grx_limits_default(&defaults);
    limits = &defaults;
  }
  if (!allocator) {
    allocator = grx_allocator_default();
  }

  return grx_compile_program(pattern, limits, allocator, out_error, out_regex);
}

size_t grx_regex_capture_count(const GRX_Regex * regex) {
  return regex ? regex->capture_count : 0;
}

const char * grx_regex_capture_name(const GRX_Regex * regex, size_t index) {
  if (!regex || !regex->capture_names || index == 0
      || index > regex->capture_count) {
    return NULL;
  }

  return regex->capture_names[index - 1];
}

GRX_Result grx_regex_capture_index(
    const GRX_Regex * regex, const char * name, size_t * out_index) {
  if (!regex || !name || !out_index) {
    return GRX_ERR_INVALID;
  }
  if (!regex->capture_names) {
    return GRX_ERR_INVALID;
  }

  for (size_t i = 0; i < regex->capture_count; i++) {
    const char * candidate = regex->capture_names[i];
    if (candidate && strcmp(candidate, name) == 0) {
      *out_index = i + 1;
      return GRX_OK;
    }
  }

  return GRX_ERR_INVALID;
}

GRX_Syntax grx_regex_syntax(const GRX_Regex * regex) {
  return regex ? regex->syntax : GRX_SYNTAX_COUNT;
}

size_t grx_regex_program_size(const GRX_Regex * regex) {
  return regex ? regex->program.insts.count : 0;
}

GRX_Result grx_regex_dump(const GRX_Regex * regex, FILE * out) {
  if (!regex || !out) {
    return GRX_ERR_INVALID;
  }

  fprintf(out, "regex: syntax=%s options=0x%08x captures=%zu regular=%s\n",
      grx_syntax_name(regex->syntax), regex->options, regex->capture_count,
      regex->facts.is_regular ? "yes" : "no");

  return grx_program_dump(&regex->program, out);
}

void grx_regex_free(GRX_Regex * regex) {
  if (!regex) {
    return;
  }

  const GRX_Allocator * allocator = regex->allocator;
  if (!allocator) {
    allocator = grx_allocator_default();
  }
  if (regex->capture_names) {
    for (size_t i = 0; i < regex->capture_count; i++) {
      gcu_allocator_free(allocator, regex->capture_names[i]);
    }
    gcu_allocator_free(allocator, regex->capture_names);
  }
  if (regex->mark_names) {
    for (size_t i = 0; i < regex->mark_count; i++) {
      gcu_allocator_free(allocator, regex->mark_names[i]);
    }
    gcu_allocator_free(allocator, regex->mark_names);
  }
  grx_vimnfa_free(regex->vimnfa);
  grx_units_free(regex->units);
  grx_program_clear(&regex->program);
  gcu_allocator_free(allocator, regex);
}
