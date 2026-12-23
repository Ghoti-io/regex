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
 * A compiled program, checked and prepared for the code-unit engine.
 *
 * One pass over the instructions, one entry per instruction, so that every
 * jump target stays the number it was. See src/exec/units_internal.h.
 */

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/core.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../core/work_internal.h"
#include "../core/semantics_internal.h"
#include "../exec/units_internal.h"
#include "compile_internal.h"

/**
 * The most instructions a frame of the engine's stack can name: two bits of
 * the word that holds the index say what kind of frame it is.
 */
#define MAX_INSTRUCTIONS ((uint32_t)1 << 30)

/** Fill in one class's bitmap from its ranges. */
static void build_class(GRX_Work * work,
    const GRX_ClassTable * table, uint32_t index, int negated,
    GRX_UnitClass * out) {
  size_t count = 0;
  const GRX_CharRange * ranges = grx_class_table_get(table, index, &count);
  out->ranges = ranges;
  out->count = ranges ? (uint32_t)count : 0;
  out->negated = negated ? 1u : 0u;
  for (uint32_t i = 0; i < out->count && ranges[i].low < 0x100u; i++) {
    grx_work(work, 1);
    uint32_t last = ranges[i].high < 0xFFu ? ranges[i].high : 0xFFu;
    for (uint32_t c = ranges[i].low; c <= last; c++) {
      GRX_UNIT_SET_ADD(out->low, c);
    }
  }
  if (negated) {
    for (size_t i = 0; i < GRX_UNIT_SET_WORDS; i++) {
      out->low[i] = ~out->low[i];
    }
  }
}

/** The class entry an instruction names, building it on first use. */
static uint32_t use_class(GRX_Work * work, GRX_UnitProgram * units,
    unsigned char * built, const GRX_ClassTable * table, uint32_t index,
    int negated) {
  uint32_t entry = index * 2 + (negated ? 1u : 0u);
  if (!built[entry]) {
    built[entry] = 1;
    build_class(work, table, index, negated, &units->classes[entry]);
  }
  return entry;
}

/**
 * One instruction, translated. Returns 0 for one the engine does not have.
 *
 * Every mode and flag is read and an unknown one is refused, because an
 * instruction that ran without the flag that changes its meaning would be a
 * wrong answer rather than a missing feature.
 */
static int translate(GRX_Work * work, GRX_UnitProgram * units,
    unsigned char * built, const GRX_Program * program, const GRX_Inst * inst,
    GRX_UnitInst * out) {
  int back = (inst->flags & GRX_INST_REVERSE) != 0;
  unsigned other = inst->flags & ~(unsigned)GRX_INST_REVERSE;
  size_t classes = grx_class_table_count(&program->classes);
  *out = (GRX_UnitInst) {GRX_UOP_MATCH, inst->x, inst->y, GRX_INDEX_NONE};

  switch ((GRX_Opcode)inst->op) {
    case GRX_OP_MATCH:
      return !other;

    case GRX_OP_CHAR:
      out->op = back ? GRX_UOP_CHAR_BACK : GRX_UOP_CHAR;
      return !other;

    case GRX_OP_CLASS:
    case GRX_OP_ANY:
      if (other || inst->x >= classes) {
        return 0;
      }
      out->op = back ? GRX_UOP_CLASS_BACK : GRX_UOP_CLASS;
      out->x = use_class(work, units, built, &program->classes, inst->x,
          inst->op == GRX_OP_ANY);
      return 1;

    case GRX_OP_ANY_NL:
      out->op = back ? GRX_UOP_ANY_BACK : GRX_UOP_ANY;
      return !other;

    case GRX_OP_SPLIT:
      out->op = GRX_UOP_SPLIT;
      return !(other & ~(unsigned)GRX_INST_ALTERNATION);

    case GRX_OP_JMP:
      out->op = GRX_UOP_JMP;
      return !other;

    case GRX_OP_SAVE:
      out->op = GRX_UOP_SET;
      return !other;

    case GRX_OP_PROGRESS_SET:
      out->op = GRX_UOP_SET;
      out->x = units->captures + inst->x;
      return !other;

    case GRX_OP_RESET:
      out->op = GRX_UOP_CLEAR;
      return !other;

    case GRX_OP_TALLY_INIT:
      out->op = GRX_UOP_TALLY_INIT;
      out->x = units->captures + inst->x;
      return !other;

    case GRX_OP_TALLY_STEP:
    case GRX_OP_TALLY_ENTER:
    case GRX_OP_TALLY_CHECK: {
      if (other || inst->x >= program->look_spans.count
          || program->look_spans.count - inst->x < 3) {
        return 0;
      }
      const size_t * words =
          GRX_ARENA_AT(const size_t, &program->look_spans, inst->x);
      out->op = inst->op == GRX_OP_TALLY_ENTER ? GRX_UOP_TALLY_ENTER
          : inst->op == GRX_OP_TALLY_CHECK ? GRX_UOP_TALLY_CHECK
          : inst->mode == GRX_REPEAT_LAZY ? GRX_UOP_TALLY_STEP_LAZY
                                          : GRX_UOP_TALLY_STEP;
      // Each instruction has its own copy, found by its index.
      out->x = (uint32_t)(inst - grx_program_at(program, 0));
      units->tallies[out->x] = (GRX_UnitTally) {(uint32_t)words[0],
          (uint32_t)words[1], units->captures + (uint32_t)words[2]};
      return 1;
    }

    case GRX_OP_PROGRESS_CHECK:
      out->op = GRX_UOP_PROGRESS;
      out->x = units->captures + inst->x;
      return !other && inst->mode == GRX_EMPTY_LOOP_FAIL;

    case GRX_OP_ASSERT: {
      if (other & ~(unsigned)GRX_INST_LINE_ANCHOR) {
        return 0;
      }
      switch ((GRX_AssertKind)inst->mode) {
        case GRX_ASSERT_START_SUBJECT:
          out->op = GRX_UOP_START;
          return 1;
        case GRX_ASSERT_END_SUBJECT:
          out->op = GRX_UOP_END;
          return 1;
        case GRX_ASSERT_START_LINE:
          out->op = GRX_UOP_LINE_START;
          break;
        case GRX_ASSERT_END_LINE:
          out->op = GRX_UOP_LINE_END;
          break;
        case GRX_ASSERT_WORD_BOUNDARY:
          out->op = GRX_UOP_BOUNDARY;
          break;
        case GRX_ASSERT_NOT_WORD_BOUNDARY:
          out->op = GRX_UOP_NOT_BOUNDARY;
          break;
        default:
          return 0;
      }
      if (inst->x >= classes) {
        return 0;
      }
      out->x = use_class(work, units, built, &program->classes, inst->x, 0);
      return 1;
    }

    case GRX_OP_BACKREF: {
      int several = (other & GRX_INST_AMBIGUOUS_REF) != 0;
      out->op = several ? (back ? GRX_UOP_BACKREF_ANY_BACK : GRX_UOP_BACKREF_ANY)
                        : (back ? GRX_UOP_BACKREF_BACK : GRX_UOP_BACKREF);
      return !(other & ~(unsigned)GRX_INST_AMBIGUOUS_REF)
          && inst->mode == GRX_BACKREF_UNSET_EMPTY
          && inst->y != GRX_FOLD_FULL && inst->y != GRX_FOLD_FULL_ASCII_APART
          && (several || (uint64_t)inst->x * 2 + 1 < units->captures);
    }

    case GRX_OP_LOOK:
      // `x` names the length span of a body that runs forwards from a
      // candidate start; a body that runs in reverse has none.
      out->op = inst->mode == GRX_LOOK_AHEAD_NEGATIVE
              || inst->mode == GRX_LOOK_BEHIND_NEGATIVE
          ? GRX_UOP_LOOK_NOT
          : GRX_UOP_LOOK;
      return !other && inst->x == GRX_INDEX_NONE
          && inst->mode <= GRX_LOOK_BEHIND_NEGATIVE;

    default:
      return 0;
  }
}

/** Whether an instruction consumes one character, left to right. */
static int consumes(const GRX_UnitInst * inst) {
  return inst->op == GRX_UOP_CHAR || inst->op == GRX_UOP_CLASS
      || inst->op == GRX_UOP_ANY;
}

/** Whether a character is one unit wherever it is, and never half a pair. */
static int single_unit(uint32_t character) {
  return character < 0xD800u || (character > 0xDFFFu && character < 0x10000u);
}

/** The one character that must stand where `pc` is reached, if there is one. */
static uint32_t required_character(
    GRX_Work * work, const GRX_UnitProgram * units, uint32_t pc) {
  // A jump can only be followed forwards here, so the walk ends.
  while (pc < units->count && grx_work(work, 1) == GRX_OK) {
    const GRX_UnitInst * inst = &units->insts[pc];
    switch (inst->op) {
      case GRX_UOP_CHAR:
        // One unit only, and never half of a pair: the engine compares the
        // unit at a position and not the character there.
        return single_unit(inst->x) ? inst->x : GRX_INDEX_NONE;
      case GRX_UOP_SET:
      case GRX_UOP_CLEAR:
        pc++;
        break;
      case GRX_UOP_JMP:
        if (inst->x <= pc) {
          return GRX_INDEX_NONE;
        }
        pc = inst->x;
        break;
      default:
        return GRX_INDEX_NONE;
    }
  }
  return GRX_INDEX_NONE;
}

/** Make one instruction of each greedy loop over a single character. */
static void find_loops(GRX_Work * work, GRX_UnitProgram * units) {
  for (uint32_t pc = 0;
      pc + 2 < units->count && grx_work(work, 1) == GRX_OK; pc++) {
    GRX_UnitInst * split = &units->insts[pc];
    const GRX_UnitInst * back = &units->insts[pc + 2];
    if (split->op == GRX_UOP_SPLIT && split->x == pc + 1
        && consumes(&units->insts[pc + 1]) && back->op == GRX_UOP_JMP
        && back->x == pc) {
      split->op = GRX_UOP_LOOP;
      split->next = required_character(work, units, split->y);
    }
  }
}

/** Add a range of characters to the set a match can begin with. */
static void start_with(GRX_UnitProgram * units, uint32_t low, uint32_t high) {
  for (uint32_t c = low; c <= high && c < 0x100u; c++) {
    GRX_UNIT_SET_ADD(units->start_low, c);
  }
  if (high >= 0x100u) {
    uint32_t from = low < 0x100u ? 0x100u : low;
    uint32_t to = high < 0xFFFFu ? high : 0xFFFFu;
    for (uint32_t page = from >> 8; page <= to >> 8 && from <= to; page++) {
      GRX_UNIT_SET_ADD(units->start_high, page);
    }
  }
  if (high >= 0x10000u) {
    // An astral character begins with its high surrogate.
    uint32_t from = low < 0x10000u ? 0x10000u : low;
    uint32_t first = 0xD800u + ((from - 0x10000u) >> 10);
    uint32_t last = 0xD800u + ((high - 0x10000u) >> 10);
    for (uint32_t page = first >> 8; page <= last >> 8; page++) {
      GRX_UNIT_SET_ADD(units->start_high, page);
    }
  }
}

/**
 * Work out what a match can begin with.
 *
 * A walk over everything reachable before a character is consumed. An
 * assertion is stepped over as though it held, which only adds to the set. A
 * path that reaches the end, or a backreference, can begin with anything.
 */
static void find_start(GRX_Work * work, GRX_UnitProgram * units,
    unsigned char * seen, uint32_t * pending) {
  uint32_t waiting = 0;
  pending[waiting++] = 0;
  seen[0] = 1;
  while (waiting && grx_work(work, 1) == GRX_OK) {
    uint32_t pc = pending[--waiting];
    const GRX_UnitInst * inst = &units->insts[pc];
    uint32_t next[2] = {pc + 1, GRX_INDEX_NONE};
    switch (inst->op) {
      case GRX_UOP_CHAR:
        start_with(units, inst->x, inst->x);
        continue;
      case GRX_UOP_CLASS: {
        const GRX_UnitClass * cls = &units->classes[inst->x];
        uint32_t from = 0;
        for (uint32_t i = 0; i < cls->count; i++) {
          grx_work(work, 2);
          const GRX_CharRange * range = &cls->ranges[i];
          if (!cls->negated) {
            start_with(units, range->low, range->high);
          }
          else if (range->low > from) {
            start_with(units, from, range->low - 1);
          }
          from = range->high + 1;
        }
        if (cls->negated && from <= GRX_CODEPOINT_MAX) {
          start_with(units, from, GRX_CODEPOINT_MAX);
        }
        continue;
      }
      case GRX_UOP_SPLIT:
      case GRX_UOP_LOOP:
        next[0] = inst->x;
        next[1] = inst->y;
        break;
      case GRX_UOP_JMP:
        next[0] = inst->x;
        break;
      case GRX_UOP_LOOK:
      case GRX_UOP_LOOK_NOT:
        next[0] = inst->y;
        break;
      case GRX_UOP_TALLY_STEP:
      case GRX_UOP_TALLY_STEP_LAZY:
        next[1] = inst->y;
        break;
      case GRX_UOP_TALLY_INIT:
      case GRX_UOP_TALLY_ENTER:
      case GRX_UOP_TALLY_CHECK:
      case GRX_UOP_SET:
      case GRX_UOP_CLEAR:
      case GRX_UOP_PROGRESS:
      case GRX_UOP_START:
      case GRX_UOP_END:
      case GRX_UOP_LINE_START:
      case GRX_UOP_LINE_END:
      case GRX_UOP_BOUNDARY:
      case GRX_UOP_NOT_BOUNDARY:
        break;
      default:
        return;
    }
    for (size_t i = 0; i < 2; i++) {
      if (next[i] < units->count && !seen[next[i]]) {
        seen[next[i]] = 1;
        pending[waiting++] = next[i];
      }
    }
  }

  units->start_known = 1;
  uint32_t members = 0;
  for (uint32_t c = 0; c < 0x100u; c++) {
    if (GRX_UNIT_SET_HAS(units->start_low, c)) {
      units->start_single = c;
      members++;
    }
    members += GRX_UNIT_SET_HAS(units->start_high, c) ? 2u : 0u;
  }
  if (members != 1) {
    units->start_single = GRX_INDEX_NONE;
  }
}

/**
 * Find a unit that every match consumes.
 *
 * Every path from the first instruction to the last goes through an
 * instruction that no jump from before it lands beyond. The body of an
 * assertion is jumped over by the assertion, so nothing in one counts, and
 * neither does a character that a class or a choice could stand in for.
 *
 * The last such unit is taken, because the search for where to begin already
 * looks for the first; and never the one that search is looking for.
 */
static void find_required(GRX_Work * work, GRX_UnitProgram * units) {
  uint32_t furthest = 0;
  for (uint32_t pc = 0; pc < units->count && grx_work(work, 1) == GRX_OK;
      pc++) {
    const GRX_UnitInst * inst = &units->insts[pc];
    uint32_t target = 0;
    switch (inst->op) {
      case GRX_UOP_CHAR:
        if (furthest <= pc && single_unit(inst->x)
            && inst->x != units->start_single) {
          units->required = inst->x;
        }
        break;
      case GRX_UOP_SPLIT:
      case GRX_UOP_LOOP:
        target = inst->x > inst->y ? inst->x : inst->y;
        break;
      case GRX_UOP_JMP:
        target = inst->x;
        break;
      case GRX_UOP_TALLY_STEP:
      case GRX_UOP_TALLY_STEP_LAZY:
      case GRX_UOP_LOOK:
      case GRX_UOP_LOOK_NOT:
        target = inst->y;
        break;
      default:
        break;
    }
    furthest = target > furthest ? target : furthest;
  }
}

GRX_Result grx_units_build(
    const GRX_Regex * regex, int anchored, GRX_Work * work,
    GRX_UnitProgram ** out_units) {
  *out_units = NULL;
  const GRX_Program * program = &regex->program;
  const GRX_Allocator * allocator = regex->allocator;
  size_t count = program->insts.count;
  uint64_t slots
      = ((uint64_t)regex->capture_count + 1) * 2 + program->register_count;
  size_t classes = grx_class_table_count(&program->classes);
  if (count >= MAX_INSTRUCTIONS || slots >= GRX_INDEX_NONE
      || classes >= GRX_INDEX_NONE / 2) {
    return GRX_ERR_LIMIT;
  }

  GRX_UnitProgram * units
      = gcu_allocator_calloc(allocator, 1, sizeof(GRX_UnitProgram));
  if (!units) {
    return GRX_ERR_OOM;
  }
  units->allocator = allocator;
  units->count = (uint32_t)count;
  units->captures = ((uint32_t)regex->capture_count + 1) * 2;
  units->slots = (uint32_t)slots;
  units->code_points = (program->flags & GRX_PROGRAM_CODE_UNITS) == 0;
  units->anchored = anchored || regex->facts.anchored_start;
  units->min_length = regex->facts.min_length;
  units->start_single = GRX_INDEX_NONE;
  units->required = GRX_INDEX_NONE;
  units->insts = gcu_allocator_calloc(allocator, count, sizeof(GRX_UnitInst));
  units->classes = gcu_allocator_calloc(
      allocator, classes ? classes * 2 : 1, sizeof(GRX_UnitClass));
  // One flag per class entry while translating, then one per instruction
  // while walking; and the walk's own list, which holds each at most once.
  size_t flags = classes * 2 > count ? classes * 2 : count;
  unsigned char * seen = gcu_allocator_calloc(allocator, flags, 1);
  uint32_t * pending = gcu_allocator_calloc(allocator, count, sizeof(uint32_t));
  units->tallies
      = gcu_allocator_calloc(allocator, count, sizeof(GRX_UnitTally));

  GRX_Result result = GRX_OK;
  if (!units->insts || !units->classes || !units->tallies || !seen
      || !pending) {
    result = GRX_ERR_OOM;
  }
  for (uint32_t pc = 0; pc < units->count && result == GRX_OK; pc++) {
    result = grx_work(work, 2);
    if (result == GRX_OK
        && !translate(work, units, seen, program, grx_program_at(program, pc),
            &units->insts[pc])) {
      result = GRX_ERR_UNSUPPORTED;
    }
  }
  if (result == GRX_OK) {
    find_loops(work, units);
    memset(seen, 0, flags);
    find_start(work, units, seen, pending);
    find_required(work, units);
  }

  gcu_allocator_free(allocator, pending);
  gcu_allocator_free(allocator, seen);
  if (result != GRX_OK) {
    grx_units_free(units);
    return result;
  }
  *out_units = units;
  return GRX_OK;
}

void grx_units_free(GRX_UnitProgram * units) {
  if (!units) {
    return;
  }

  const GRX_Allocator * allocator = units->allocator;
  gcu_allocator_free(allocator, units->tallies);
  gcu_allocator_free(allocator, units->classes);
  gcu_allocator_free(allocator, units->insts);
  gcu_allocator_free(allocator, units);
}
