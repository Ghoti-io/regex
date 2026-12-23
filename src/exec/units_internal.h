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
 * The code-unit program: what a regex compiled with GRX_OPT_UTF16 runs.
 *
 * Built from a GRX_Program once, at compile time, by src/compile/units.c, and
 * run by src/exec/exec_units.c. It is the same instructions at the same
 * indices, checked - an opcode the engine does not have is refused when the
 * pattern is compiled and not when it is matched - and prepared: a class
 * carries a bitmap, a loop over one character is one instruction, and the set
 * of units a match can begin with is worked out.
 *
 * Separate from the program the other engines run because those read UTF-8,
 * and everything here is about not doing that.
 */

#ifndef GHOTI_IO_GRX_SRC_EXEC_UNITS_INTERNAL_H
#define GHOTI_IO_GRX_SRC_EXEC_UNITS_INTERNAL_H

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/core.h>
#include <stddef.h>
#include <stdint.h>

#include "../compile/compile_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Words of a 256-bit set. */
#define GRX_UNIT_SET_WORDS 8

/** Whether an 8-bit value is in a 256-bit set. */
#define GRX_UNIT_SET_HAS(set, value) \
  (((set)[(value) >> 5] >> ((value) & 31u)) & 1u)

/** Put an 8-bit value in a 256-bit set. */
#define GRX_UNIT_SET_ADD(set, value) \
  ((set)[(value) >> 5] |= (uint32_t)1 << ((value) & 31u))

/**
 * @brief One instruction of the unit engine.
 *
 * Operands are `x` and `y`. A consuming instruction has a form for each
 * direction, because a lookbehind's body runs right to left.
 */
typedef enum {
  GRX_UOP_MATCH = 0,  ///< The program, or an assertion's body, succeeded.
  GRX_UOP_CHAR,       ///< Consume the character `x`.
  GRX_UOP_CHAR_BACK,  ///< The same, leftwards.
  GRX_UOP_CLASS,      ///< Consume a character of class `x`.
  GRX_UOP_CLASS_BACK, ///< The same, leftwards.
  GRX_UOP_ANY,        ///< Consume any character.
  GRX_UOP_ANY_BACK,   ///< The same, leftwards.
  GRX_UOP_SPLIT,      ///< Try `x`, then `y`.
  /**
   * A greedy loop over one consuming instruction, which is the next one; `y`
   * is where it exits. Stands where the loop's SPLIT stood.
   */
  GRX_UOP_LOOP,
  GRX_UOP_JMP,            ///< Continue at `x`.
  GRX_UOP_SET,            ///< Put the position in slot `x`.
  GRX_UOP_CLEAR,          ///< Unset slots `x` up to, not including, `y`.
  GRX_UOP_PROGRESS,       ///< Fail if the position is what slot `x` holds.
  GRX_UOP_START,          ///< At the start of the subject.
  GRX_UOP_END,            ///< At the end of it.
  GRX_UOP_LINE_START,     ///< At the start, or after a character of class `x`.
  GRX_UOP_LINE_END,       ///< At the end, or before one.
  GRX_UOP_BOUNDARY,       ///< Between a character of class `x` and one outside.
  GRX_UOP_NOT_BOUNDARY,   ///< Anywhere else.
  GRX_UOP_BACKREF,        ///< Match what group `x` captured; `y` is the fold.
  GRX_UOP_BACKREF_BACK,   ///< The same, leftwards.
  /** The same where a name has several groups; `x` is a list's offset. */
  GRX_UOP_BACKREF_ANY,
  GRX_UOP_BACKREF_ANY_BACK, ///< The same, leftwards.
  GRX_UOP_LOOK,           ///< The body follows; continue at `y` if it matches.
  GRX_UOP_LOOK_NOT,       ///< Continue at `y` if it does not.
  GRX_UOP_TALLY_INIT,     ///< Zero slot `x`.
  /** Leave for `y` or go to the next instruction; `x` is a tally. */
  GRX_UOP_TALLY_STEP,
  GRX_UOP_TALLY_STEP_LAZY, ///< The same, leaving first.
  GRX_UOP_TALLY_ENTER,    ///< Add one to tally `x`'s slot.
  GRX_UOP_TALLY_CHECK,    ///< Fail an optional iteration that took nothing.
  GRX_UOP_COUNT           ///< Closes the enum; not an instruction.
} GRX_UnitOp;

/** @brief One instruction. */
typedef struct GRX_UnitInst {
  uint32_t op; ///< A @ref GRX_UnitOp.
  uint32_t x;  ///< First operand.
  uint32_t y;  ///< Second operand.
  /**
   * LOOP: the one character that can follow the loop, or GRX_INDEX_NONE when
   * there are several or it is not one 16-bit unit. Giving characters back
   * goes straight to the next place it stands.
   */
  uint32_t next;
} GRX_UnitInst;

/** @brief The bounds of a counted loop, and the slot that counts it. */
typedef struct GRX_UnitTally {
  uint32_t min;
  uint32_t max;  ///< UINT32_MAX for none.
  uint32_t slot; ///< The next slot holds where the iteration began.
} GRX_UnitTally;

/** @brief A character class, as the unit engine tests it. */
typedef struct GRX_UnitClass {
  uint32_t low[GRX_UNIT_SET_WORDS]; ///< Membership below U+0100, `negated`
                                    ///< already applied.
  const GRX_CharRange * ranges;     ///< The program's own ranges.
  uint32_t count;                   ///< How many.
  uint32_t negated;                 ///< Non-zero when the ranges are excluded.
} GRX_UnitClass;

/** @brief The prepared program. Immutable, like the regex that owns it. */
typedef struct GRX_UnitProgram {
  const GRX_Allocator * allocator; ///< Where it came from.
  GRX_UnitInst * insts;            ///< One per instruction of the program.
  uint32_t count;                  ///< How many.
  GRX_UnitClass * classes;         ///< Two per class: as is, then negated.
  GRX_UnitTally * tallies;         ///< By instruction, for TALLY ones only.
  uint32_t captures;               ///< Capture slots: two per group.
  uint32_t slots;                  ///< Those, then the progress registers.
  int code_points;                 ///< A character is a code point, not a unit.
  int anchored;                    ///< Only the first position can match.
  size_t min_length;               ///< The fewest units a match can span.
  /**
   * What a match can begin with: units below U+0100 by value, and the rest by
   * their high byte. A superset. Meaningless unless `start_known`.
   */
  uint32_t start_low[GRX_UNIT_SET_WORDS];
  uint32_t start_high[GRX_UNIT_SET_WORDS];
  int start_known;
  /** The only unit a match can begin with, or GRX_INDEX_NONE. */
  uint32_t start_single;
  /**
   * A unit every match consumes, or GRX_INDEX_NONE. Where the subject has
   * none left there is nothing to try.
   */
  uint32_t required;
} GRX_UnitProgram;

/**
 * @brief Prepare a regex's program for the unit engine.
 *
 * @param regex The regex, with its program and facts filled in.
 * @param anchored Non-zero when the caller asked for the start offset alone.
 * @param work The compile's count, or NULL.
 * @param out_units Receives the prepared program.
 * @return GRX_OK, GRX_ERR_UNSUPPORTED for a program with an instruction the
 *   engine does not have, GRX_ERR_LIMIT, or GRX_ERR_OOM.
 */
GRX_Result grx_units_build(const GRX_Regex * regex, int anchored,
    GRX_Work * work, GRX_UnitProgram ** out_units);

/** @brief Release a prepared program. NULL is ignored. */
void grx_units_free(GRX_UnitProgram * units);

/** @brief Whether a class holds a character. */
static inline int grx_unit_class_has(
    const GRX_UnitClass * cls, uint32_t character) {
  if (character < 0x100u) {
    return (int)GRX_UNIT_SET_HAS(cls->low, character);
  }

  uint32_t low = 0;
  uint32_t high = cls->count;
  while (low < high) {
    uint32_t middle = low + (high - low) / 2;
    if (cls->ranges[middle].high < character) {
      low = middle + 1;
    }
    else {
      high = middle;
    }
  }
  int inside = low < cls->count && cls->ranges[low].low <= character;
  return inside != (cls->negated != 0);
}

#ifdef __cplusplus
}
#endif

#endif // GHOTI_IO_GRX_SRC_EXEC_UNITS_INTERNAL_H
