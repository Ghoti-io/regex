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
 * Pattern text in any encoding, handed to a parser that reads one.
 *
 * The parser and every front end walk bytes of UTF-8, and they can keep doing
 * so because every character that means something to any dialect's grammar is
 * ASCII. Text in another encoding is therefore rewritten once, up front, and
 * what the caller must not notice is the rewriting: an offset in an error, in
 * a tree or in a later compile error counts the units the caller gave.
 *
 * A map from each rewritten byte back to the unit it came from is what does
 * that. It is only built when the two can differ - text that is all ASCII has
 * the same offsets either way - and it lives only as long as the parse.
 */

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/core.h>
#include <ghoti.io/regex/pattern.h>
#include <ghoti.io/regex/syntax.h>
#include <stddef.h>
#include <stdint.h>

#include "../core/core_internal.h"
#include "../syntax/syntax_internal.h"
#include "../unicode/unicode_internal.h"
#include "parse_internal.h"

/** The caller's text, rewritten for the parser. */
typedef struct Rewritten {
  char * text;    ///< UTF-8, or WTF-8 where the source has lone surrogates.
  size_t length;  ///< Its bytes.
  /**
   * For each byte, and for the end, the source unit it came from. NULL where
   * the two offsets are the same number.
   */
  size_t * origin;
} Rewritten;

static int is_lead(uint32_t unit) {
  return unit >= 0xD800u && unit <= 0xDBFFu;
}

static int is_trail(uint32_t unit) {
  return unit >= 0xDC00u && unit <= 0xDFFFu;
}

/** One unit of Latin-1 or UTF-16 text. */
static uint32_t unit_at(const GRX_TextView * source, size_t index) {
  return source->encoding == GRX_TEXT_UTF16
      ? ((const uint16_t *)source->data)[index]
      : ((const uint8_t *)source->data)[index];
}

/** Read one character of the source, joining a surrogate pair. */
static uint32_t character_at(
    const GRX_TextView * source, size_t index, size_t * out_units) {
  uint32_t unit = unit_at(source, index);
  *out_units = 1;
  if (is_lead(unit) && index + 1 < source->length) {
    uint32_t next = unit_at(source, index + 1);
    if (is_trail(next)) {
      *out_units = 2;
      return 0x10000u + ((unit - 0xD800u) << 10) + (next - 0xDC00u);
    }
  }
  return unit;
}

/**
 * Rewrite the source as UTF-8, and record where each byte came from.
 *
 * Two passes over one loop: the first counts, the second writes, and both
 * take their widths from the same encoder, so they cannot disagree.
 */
static GRX_Result rewrite(const GRX_TextView * source,
    const GRX_Allocator * allocator, Rewritten * out) {
  *out = (Rewritten) {NULL, 0, NULL};

  size_t bytes = 0;
  for (int writing = 0; writing < 2; writing++) {
    size_t at = 0;
    size_t units = 0;
    for (size_t i = 0; i < source->length; i += units) {
      char encoded[4];
      size_t width = grx_unicode_utf8_encode(
          character_at(source, i, &units), encoded, 1);
      if (!width) {
        return GRX_ERR_INTERNAL;
      }
      if (writing) {
        for (size_t k = 0; k < width; k++) {
          out->text[at + k] = encoded[k];
          if (out->origin) {
            out->origin[at + k] = i;
          }
        }
      }
      if (at > SIZE_MAX - width) {
        return GRX_ERR_OOM;
      }
      at += width;
    }
    if (writing) {
      if (out->origin) {
        out->origin[at] = source->length;
      }
      break;
    }

    bytes = at;
    // Every byte of ASCII text is its own unit, and no other text comes out
    // exactly as many bytes long as it went in units.
    int same = bytes == source->length;
    if (!same && bytes >= SIZE_MAX / sizeof(size_t)) {
      return GRX_ERR_OOM;
    }
    out->length = bytes;
    out->text = gcu_allocator_malloc(allocator, bytes ? bytes : 1);
    if (!out->text) {
      return GRX_ERR_OOM;
    }
    if (!same) {
      out->origin
          = gcu_allocator_malloc(allocator, (bytes + 1) * sizeof(size_t));
      if (!out->origin) {
        return GRX_ERR_OOM;
      }
    }
  }

  return GRX_OK;
}

/** Turn one offset and length in rewritten bytes into source units. */
static void restore(
    const Rewritten * rewritten, size_t * offset, size_t * length) {
  if (!rewritten->origin || *offset == GRX_NPOS) {
    return;
  }

  size_t begin = *offset < rewritten->length ? *offset : rewritten->length;
  size_t rest = rewritten->length - begin;
  size_t end = begin + (*length < rest ? *length : rest);
  size_t from = rewritten->origin[begin];
  size_t to = rewritten->origin[end];
  // A span that stops inside a character covers all of it: the parser points
  // at one byte of a character it could not read.
  if (end < rewritten->length && end > begin
      && rewritten->origin[end - 1] == to) {
    do {
      end++;
    } while (rewritten->origin[end] == to);
    to = rewritten->origin[end];
  }
  *offset = from;
  *length = to - from;
}

/** Every offset the tree holds, in the caller's units. */
static void restore_pattern(
    const Rewritten * rewritten, GRX_Pattern * pattern) {
  if (!rewritten->origin) {
    return;
  }

  for (size_t i = 0; i < pattern->nodes.count; i++) {
    GRX_Node * node = grx_pattern_node(pattern, (uint32_t)i);
    if (node->kind == GRX_NODE_CALLOUT) {
      // The one node with a second offset of its own; see the payload table.
      size_t string = node->max;
      size_t none = 0;
      restore(rewritten, &string, &none);
      node->max = (uint32_t)string;
    }
    restore(rewritten, &node->offset, &node->length);
  }
  for (size_t i = 0; i < pattern->class_items.count; i++) {
    GRX_ClassItem * item
        = GRX_ARENA_AT(GRX_ClassItem, &pattern->class_items, i);
    restore(rewritten, &item->offset, &item->length);
  }
}

/** Whether the dialect has what the caller asked it to be. */
static GRX_Result check_dialect(GRX_Syntax syntax,
    const GRX_DialectOptions * dialect, GRX_Error * out_error) {
  if (!dialect) {
    return GRX_OK;
  }

  GRX_Profile profile;
  GRX_Result result = grx_syntax_profile(syntax, &profile);
  if (result != GRX_OK) {
    return result;
  }
  if (dialect->edition
      && (!profile.edition_last || dialect->edition < profile.edition_first
          || dialect->edition > profile.edition_last)) {
    return grx_error_set(out_error, GRX_ERR_UNSUPPORTED,
        GRX_DIAG_EDITION_NOT_SUPPORTED, GRX_NPOS, 0);
  }
  if (dialect->features) {
    return grx_error_set(out_error, GRX_ERR_UNSUPPORTED,
        GRX_DIAG_FEATURE_NOT_SUPPORTED, GRX_NPOS, 0);
  }
  return GRX_OK;
}

GRX_Result grx_parse_source(const GRX_TextView * source, GRX_Syntax syntax,
    uint32_t options, const GRX_DialectOptions * dialect,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    GRX_Error * out_error, GRX_Pattern ** out_pattern) {
  if (!source || !out_pattern || !limits || !allocator
      || (!source->data && source->length)
      || (unsigned)source->encoding >= (unsigned)GRX_TEXT_ENCODING_COUNT) {
    return GRX_ERR_INVALID;
  }
  *out_pattern = NULL;

  GRX_Result result = check_dialect(syntax, dialect, out_error);
  if (result != GRX_OK) {
    return result;
  }
  if (source->encoding == GRX_TEXT_UTF8) {
    return grx_parse_pattern(source->data, source->length, syntax, options,
        limits, allocator, out_error, out_pattern);
  }

  // Checked here as well as in the parser, because the limit counts what the
  // caller gave and the rewriting must not run on text it refuses.
  if (limits->max_pattern_length
      && source->length > limits->max_pattern_length) {
    return grx_error_set(out_error, GRX_ERR_LIMIT,
        GRX_DIAG_LIMIT_PATTERN_LENGTH, limits->max_pattern_length, 0);
  }
  GRX_Limits inner = *limits;
  inner.max_pattern_length = 0;

  Rewritten rewritten;
  result = rewrite(source, allocator, &rewritten);
  if (result != GRX_OK) {
    grx_error_set(out_error, result, GRX_DIAG_OUT_OF_MEMORY, GRX_NPOS, 0);
  }
  else {
    GRX_Error error;
    grx_error_clear(&error);
    result = grx_parse_pattern(rewritten.text, rewritten.length, syntax,
        options, &inner, allocator, &error, out_pattern);
    if (result == GRX_OK) {
      restore_pattern(&rewritten, *out_pattern);
      (*out_pattern)->text_length = source->length;
    }
    else if (error.diag != GRX_DIAG_NONE) {
      // Set again rather than patched, because the message spells the offset.
      // The capture limit is the one diagnostic whose offset is not a
      // position: it carries the cap.
      if (error.diag != GRX_DIAG_LIMIT_CAPTURES) {
        restore(&rewritten, &error.offset, &error.length);
      }
      grx_error_set(
          out_error, result, error.diag, error.offset, error.length);
    }
  }

  gcu_allocator_free(allocator, rewritten.origin);
  gcu_allocator_free(allocator, rewritten.text);
  return result;
}
