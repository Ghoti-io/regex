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
 * The code-unit engine: a backtracker over UTF-16 and Latin-1 whose whole
 * state is data, so that it can stop anywhere and go on.
 *
 * **State.** The slots - capture boundaries and loop registers - and two
 * stacks. The *choices* are what is left to try: an alternative, a loop that
 * can give characters back, or an assertion that is being tried. The *trail*
 * is every slot's earlier value, in the order they were overwritten. A choice
 * remembers how long the trail was, and returning to it puts back everything
 * past that. An assertion that succeeds drops the choices its body left by
 * cutting that stack, which costs nothing, and keeps the trail, which is what
 * lets a choice made before the assertion undo the body's captures.
 *
 * **Work.** Every pass around a loop in this file whose length the pattern or
 * the subject decides takes one from the budget first, and stops there when
 * there is none. What a pass does is bounded by a constant: one instruction,
 * or BLOCK characters, slots or trail entries. There are no exceptions to
 * keep in mind, and two consequences: a step never does more than it was
 * given, and the total does not depend on the sizes of the steps, because a
 * pass that was not started takes nothing.
 *
 * **Three copies.** Reading a character is what this engine does most, and
 * how depends on two things that do not change during a step: the width of a
 * unit and whether a surrogate pair is one character. So the loop is written
 * once, as an inline function of those two, and compiled for each.
 */

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/core.h>
#include <ghoti.io/regex/exec.h>
#include <ghoti.io/regex/run.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../core/core_internal.h"
#include "../unicode/unicode_internal.h"
#include "exec_internal.h"
#include "units_internal.h"

/** A slot nothing has written, and no position: subjects are shorter. */
#define UNSET UINT32_MAX

/** How many characters, slots or trail entries one unit of work covers. */
#define BLOCK 16u

/**
 * How much work a search does before it looks ahead for the unit that every
 * match consumes; after that it looks at twice the total, and twice that.
 *
 * Most searches of a loop over every match are done well within this and pay
 * nothing for it. One that is not has, at any time, done at most twice what it
 * had done when it last looked.
 */
#define LOOK_AHEAD 64u

/** What a choice is, in the top two bits of the word that names its place. */
#define CHOICE_ALTERNATIVE 0u        ///< Continue at the instruction.
#define CHOICE_LOOP ((uint32_t)1 << 30) ///< A LOOP that can give back.
#define CHOICE_LOOK ((uint32_t)2 << 30) ///< An assertion being tried.
#define CHOICE_KIND ((uint32_t)3 << 30)

/** @brief Something left to try. */
typedef struct Choice {
  uint32_t place;    ///< An instruction, and a CHOICE_* kind.
  uint32_t position; ///< Where in the subject.
  uint32_t trail;    ///< How long the trail was.
  /** LOOP: where the loop began. LOOK: the assertion around this one. */
  uint32_t extra;
} Choice;

/** @brief A slot's value before it was overwritten. */
typedef struct Undo {
  uint32_t slot;
  uint32_t value;
} Undo;

/** Entries in a stack's first segment, as a power of two. */
#define SEGMENT_SHIFT 6u
#define SEGMENT_FIRST ((uint32_t)1 << SEGMENT_SHIFT)
/** Enough segments, each twice the last, for any 32-bit index. */
#define SEGMENTS (32u - SEGMENT_SHIFT)

/**
 * @brief A stack that grows without moving what is in it.
 *
 * In segments, each twice the size of the last, because growing by copying
 * would be work proportional to the search so far in the middle of a step
 * that promised not to do any.
 */
typedef struct Stack {
  void * segment[SEGMENTS];
  uint32_t allocated; ///< How many there are, kept from one search to the next.
  uint32_t segments; ///< How many this search has come to use.
  uint32_t capacity; ///< The entries those hold together.
  uint32_t count;    ///< Entries in use.
} Stack;

/** @brief Where a run stopped. */
typedef enum {
  PHASE_IDLE = 0, ///< Not started.
  PHASE_BEGIN,    ///< Started; no step yet.
  PHASE_SCAN,     ///< Looking for a position to try.
  PHASE_RUN,      ///< Between two instructions.
  PHASE_CLEAR,    ///< Unsetting a long range of slots.
  PHASE_CONSUME,  ///< In a loop, taking characters.
  PHASE_GIVE,     ///< In a loop, looking for a place to leave it.
  PHASE_CHOOSE,   ///< Finding which of a name's groups took part.
  PHASE_COMPARE,  ///< Comparing a backreference.
  PHASE_FAIL,     ///< About to return to the last choice.
  PHASE_UNDO,     ///< Putting slots back on the way there.
  PHASE_MATCHED,  ///< Over: there is a match.
  PHASE_NO_MATCH, ///< Over: there is none.
  PHASE_FAILED    ///< Over: `result` says why.
} Phase;

struct GRX_Run {
  const GRX_Allocator * allocator;
  const GRX_Regex * regex;
  const GRX_UnitProgram * program;
  GRX_Limits limits;
  GRX_Match * match;

  uint32_t * slots;
  Stack choices;
  Stack trail;
  size_t used;        ///< Bytes of the segments this search has come to use.
  size_t held;        ///< Bytes of all of them.

  Phase phase;
  GRX_Result result;  ///< For PHASE_FAILED.
  uint64_t work;      ///< Done by this search.
  size_t length;      ///< The subject's, once a step has said it.
  size_t asked;       ///< The offset the search was started at.
  uint32_t flags;     ///< GRX_RunFlag bits.

  uint32_t start;     ///< Where the current attempt began.
  uint64_t look_at;   ///< The work at which to look ahead; UINT64_MAX: never.
  uint32_t assured;   ///< Past the unit last found by looking ahead.
  uint32_t ahead;     ///< Where looking ahead has come to, or UNSET.
  uint32_t pc;        ///< The instruction, or the one a phase belongs to.
  uint32_t position;  ///< Where in the subject.
  uint32_t look;      ///< The innermost assertion's choice, or UNSET.
  /** What a phase counts with; each says what it puts here. */
  uint32_t cursor;
  uint32_t cursor_end;
};

// --------------------------------------------------------------------------
// The stacks
// --------------------------------------------------------------------------

/** The entry at an index, which must be allocated. */
static inline void * stack_at(
    const Stack * stack, uint32_t index, size_t entry) {
  uint32_t shifted = index + SEGMENT_FIRST;
  uint32_t segment = 31u - (uint32_t)__builtin_clz(shifted) - SEGMENT_SHIFT;
  size_t offset = shifted - (SEGMENT_FIRST << segment);
  return (char *)stack->segment[segment] + offset * entry;
}

static inline Choice * choice_at(const GRX_Run * run, uint32_t index) {
  return stack_at(&run->choices, index, sizeof(Choice));
}

static inline Undo * undo_at(const GRX_Run * run, uint32_t index) {
  return stack_at(&run->trail, index, sizeof(Undo));
}

/** End the search with a failure, and say which. */
static void fail_run(GRX_Run * run, GRX_Result result, GRX_Diag diag) {
  run->phase = PHASE_FAILED;
  run->result = result;
  grx_error_set(&run->match->error, result, diag, GRX_NPOS, 0);
}

/** The bytes of a stack's segment. */
static size_t segment_bytes(uint32_t segment, size_t entry) {
  return ((size_t)SEGMENT_FIRST << segment) * entry;
}

/** Free the segments a search has not come to use, down to `keep` of them. */
static void stack_trim(
    GRX_Run * run, Stack * stack, size_t entry, uint32_t keep) {
  while (stack->allocated > keep) {
    stack->allocated--;
    run->held -= segment_bytes(stack->allocated, entry);
    gcu_allocator_free(run->allocator, stack->segment[stack->allocated]);
  }
}

/**
 * Give a full stack another segment. Returns 0 when the search has failed.
 *
 * The limit is on what this search uses, so that whether it is refused does
 * not depend on the searches before it. What those left behind is given back
 * where keeping it would take the run past the limit.
 */
static int stack_grow(GRX_Run * run, Stack * stack, size_t entry) {
  uint32_t segment = stack->segments;
  size_t limit = run->limits.max_match_memory;
  if (segment == SEGMENTS - 1
      || (size_t)SEGMENT_FIRST << segment > SIZE_MAX / 2 / entry
      || segment_bytes(segment, entry) > SIZE_MAX - run->used
      || (limit && run->used + segment_bytes(segment, entry) > limit)) {
    fail_run(run, GRX_ERR_LIMIT, GRX_DIAG_LIMIT_MATCH_MEMORY);
    return 0;
  }
  size_t size = segment_bytes(segment, entry);
  if (segment == stack->allocated) {
    if (limit && size > limit - run->held) {
      stack_trim(run, &run->choices, sizeof(Choice), run->choices.segments);
      stack_trim(run, &run->trail, sizeof(Undo), run->trail.segments);
    }
    void * fresh = gcu_allocator_malloc(run->allocator, size);
    if (!fresh) {
      fail_run(run, GRX_ERR_OOM, GRX_DIAG_OUT_OF_MEMORY);
      return 0;
    }
    stack->segment[stack->allocated++] = fresh;
    run->held += size;
  }
  stack->segments++;
  stack->capacity += SEGMENT_FIRST << segment;
  run->used += size;
  return 1;
}

static inline int push_choice(GRX_Run * run, uint32_t place, uint32_t position,
    uint32_t extra) {
  Stack * stack = &run->choices;
  if (run->limits.max_backtrack && stack->count >= run->limits.max_backtrack) {
    fail_run(run, GRX_ERR_LIMIT, GRX_DIAG_LIMIT_BACKTRACK);
    return 0;
  }
  if (stack->count == stack->capacity
      && !stack_grow(run, stack, sizeof(Choice))) {
    return 0;
  }
  Choice * choice = choice_at(run, stack->count++);
  choice->place = place;
  choice->position = position;
  choice->trail = run->trail.count;
  choice->extra = extra;
  return 1;
}

/** Overwrite a slot, remembering what it held. */
static inline int set_slot(GRX_Run * run, uint32_t slot, uint32_t value) {
  Stack * stack = &run->trail;
  if (stack->count == stack->capacity
      && !stack_grow(run, stack, sizeof(Undo))) {
    return 0;
  }
  Undo * undo = undo_at(run, stack->count++);
  undo->slot = slot;
  undo->value = run->slots[slot];
  run->slots[slot] = value;
  return 1;
}

// --------------------------------------------------------------------------
// Reading the subject
// --------------------------------------------------------------------------

/** Inlined whatever the optimizer thinks: the constants are the point. */
#define VARIANT static inline __attribute__((always_inline))

VARIANT uint32_t unit_at(const void * data, size_t index, int wide) {
  return wide ? ((const uint16_t *)data)[index]
              : ((const uint8_t *)data)[index];
}

static inline int is_lead(uint32_t unit) { return (unit & 0xFC00u) == 0xD800u; }

static inline int is_trail(uint32_t unit) {
  return (unit & 0xFC00u) == 0xDC00u;
}

/** The character at a position before the end, and how many units it is. */
VARIANT uint32_t read_forward(const void * data, size_t length,
    size_t position, uint32_t * units, int wide, int pairs) {
  uint32_t unit = unit_at(data, position, wide);
  *units = 1;
  if (pairs && is_lead(unit) && position + 1 < length) {
    uint32_t next = unit_at(data, position + 1, wide);
    if (is_trail(next)) {
      *units = 2;
      return 0x10000u + ((unit - 0xD800u) << 10) + (next - 0xDC00u);
    }
  }
  return unit;
}

/** The character before a position after the start. */
VARIANT uint32_t read_backward(const void * data, size_t position,
    uint32_t * units, int wide, int pairs) {
  uint32_t unit = unit_at(data, position - 1, wide);
  *units = 1;
  if (pairs && is_trail(unit) && position > 1) {
    uint32_t before = unit_at(data, position - 2, wide);
    if (is_lead(before)) {
      *units = 2;
      return 0x10000u + ((before - 0xD800u) << 10) + (unit - 0xDC00u);
    }
  }
  return unit;
}

/** Whether a position is between the halves of a pair. */
static int inside_pair(const GRX_TextView * subject, size_t position) {
  return subject->encoding == GRX_TEXT_UTF16 && position
      && position < subject->length
      && is_trail(((const uint16_t *)subject->data)[position])
      && is_lead(((const uint16_t *)subject->data)[position - 1]);
}

// --------------------------------------------------------------------------
// Instructions
// --------------------------------------------------------------------------

/** Whether a consuming instruction takes a character. */
VARIANT int takes(const GRX_UnitProgram * program, const GRX_UnitInst * inst,
    uint32_t character) {
  switch (inst->op) {
    case GRX_UOP_CHAR:
    case GRX_UOP_CHAR_BACK:
      return character == inst->x;
    case GRX_UOP_CLASS:
    case GRX_UOP_CLASS_BACK:
      return grx_unit_class_has(&program->classes[inst->x], character);
    default:
      return 1;
  }
}

/**
 * Whether an alternative is already known to fail here.
 *
 * Only for one that begins by consuming a character. Asked where a SPLIT
 * would otherwise leave a choice behind that has nothing in it.
 */
VARIANT int fails_at(const GRX_UnitProgram * program, uint32_t pc,
    const void * data, size_t length, size_t position, int wide, int pairs) {
  const GRX_UnitInst * inst = &program->insts[pc];
  if (inst->op != GRX_UOP_CHAR && inst->op != GRX_UOP_CLASS) {
    return 0;
  }
  if (position >= length) {
    return 1;
  }
  uint32_t units = 0;
  return !takes(program, inst,
      read_forward(data, length, position, &units, wide, pairs));
}

/** Whether a word boundary, by class `inst->x`, is at a position. */
VARIANT int boundary_at(const GRX_UnitProgram * program,
    const GRX_UnitInst * inst, const void * data, size_t length,
    size_t position, int wide, int pairs) {
  const GRX_UnitClass * word = &program->classes[inst->x];
  uint32_t units = 0;
  int before = position > 0
      && grx_unit_class_has(
          word, read_backward(data, position, &units, wide, pairs));
  int after = position < length
      && grx_unit_class_has(
          word, read_forward(data, length, position, &units, wide, pairs));
  return before != after;
}

/** Whether a group has taken part in the match so far. */
static inline int has_group(const GRX_Run * run, uint32_t group) {
  return run->slots[group * 2] != UNSET && run->slots[group * 2 + 1] != UNSET;
}

/**
 * Point `cursor` and `cursor_end` at what a group captured, in the direction
 * the reference is compared in.
 */
static inline void point_at_group(
    GRX_Run * run, const GRX_UnitInst * inst, uint32_t group) {
  int back = inst->op == GRX_UOP_BACKREF_BACK
      || inst->op == GRX_UOP_BACKREF_ANY_BACK;
  run->cursor = run->slots[group * 2 + (back ? 1 : 0)];
  run->cursor_end = run->slots[group * 2 + (back ? 0 : 1)];
}

// --------------------------------------------------------------------------
// The machine
// --------------------------------------------------------------------------

/** Publish a match: every slot pair is a group's span. */
static void publish(GRX_Run * run) {
  GRX_Match * match = run->match;
  for (size_t i = 0; i < match->count; i++) {
    uint32_t start = run->slots[i * 2];
    uint32_t end = run->slots[i * 2 + 1];
    if (start != UNSET && end != UNSET) {
      match->captures[i] = (GRX_Capture) {start, end};
    }
  }
  // Only where the search was asked to begin inside a pair and matched at the
  // pair: the caller is told the offset it gave.
  if (match->captures[0].start < run->asked) {
    match->captures[0].start = run->asked;
    if (match->captures[0].end < run->asked) {
      match->captures[0].end = run->asked;
    }
  }
  match->matched = 1;
}

/** Take one unit of work, or stop here and carry on from `where`. */
#define TAKE(where) \
  do { \
    if (!budget) { \
      run->phase = (where); \
      goto stop; \
    } \
    budget--; \
  } while (0)

/**
 * Run until the search is over or the budget is spent.
 *
 * The labels are the phases, and each begins with the TAKE that can stop in
 * it. Everything a phase needs is in the run before its label is reached;
 * `pc` and `position` are held in locals and written back at `stop`.
 *
 * @return What is left of the budget.
 */
VARIANT uint64_t machine(GRX_Run * run, const void * data, uint64_t budget,
    int wide, int pairs) {
  const GRX_UnitProgram * program = run->program;
  const GRX_UnitInst * insts = program->insts;
  const uint32_t length = (uint32_t)run->length;
  uint32_t pc = run->pc;
  uint32_t position = run->position;
  uint32_t units = 0;

  switch (run->phase) {
    case PHASE_SCAN: goto scan;
    case PHASE_RUN: goto run;
    case PHASE_CLEAR: goto clear;
    case PHASE_CONSUME: goto consume;
    case PHASE_GIVE: goto give;
    case PHASE_CHOOSE: goto choose;
    case PHASE_COMPARE: goto compare;
    case PHASE_FAIL: goto fail;
    case PHASE_UNDO: goto undo;
    default: return budget;
  }

scan:
  // From `start`, the next position a match could begin at. The first block
  // is taken even where every position is worth trying, so that an attempt
  // always costs something.
  TAKE(PHASE_SCAN);
  {
    uint32_t at = run->start;
    if (length - at < program->min_length) {
      run->phase = PHASE_NO_MATCH;
      goto stop;
    }
    if (program->start_known && !(run->flags & GRX_RUN_ANCHORED)
        && !program->anchored) {
      // The positions with room for a match after them, and no others: every
      // way of scanning has to look at the same ones to cost the same.
      uint32_t past = length - (uint32_t)program->min_length + 1;
      past = past < length ? past : length;
      uint32_t end = past - at > BLOCK ? at + BLOCK : past;
      int found = 0;
      if (!wide && program->start_single != GRX_INDEX_NONE) {
        // A byte search, over as many blocks as there is work for, and then
        // charged for the blocks it looked in.
        uint64_t most = budget < length ? (budget + 1) * BLOCK : length;
        size_t span = past - at < most ? past - at : (size_t)most;
        const uint8_t * from = (const uint8_t *)data + at;
        const uint8_t * hit
            = span ? memchr(from, (int)program->start_single, span) : NULL;
        size_t looked = hit ? (size_t)(hit - from) + 1 : span;
        budget -= looked ? (looked - 1) / BLOCK : 0;
        found = hit != NULL;
        at += (uint32_t)(found ? looked - 1 : looked);
      }
      else {
        for (; at < end; at++) {
          uint32_t unit = unit_at(data, at, wide);
          if (!(wide && unit >= 0x100u
                      ? GRX_UNIT_SET_HAS(program->start_high, unit >> 8)
                      : GRX_UNIT_SET_HAS(program->start_low, unit))) {
            continue;
          }
          if (pairs && is_trail(unit) && at
              && is_lead(unit_at(data, at - 1, wide))) {
            continue; // The second half of a character already passed.
          }
          found = 1;
          break;
        }
      }
      run->start = at;
      if (!found) {
        if (at >= past) {
          run->phase = PHASE_NO_MATCH;
          goto stop;
        }
        goto scan;
      }
    }
    pc = 0;
    position = at;
  }

run:
  TAKE(PHASE_RUN);
  {
    const GRX_UnitInst * inst = &insts[pc];
    switch (inst->op) {
      case GRX_UOP_CHAR:
      case GRX_UOP_CLASS:
      case GRX_UOP_ANY:
        if (position >= length
            || !takes(program, inst,
                read_forward(data, length, position, &units, wide, pairs))) {
          goto fail;
        }
        position += units;
        pc++;
        goto run;

      case GRX_UOP_CHAR_BACK:
      case GRX_UOP_CLASS_BACK:
      case GRX_UOP_ANY_BACK:
        if (!position
            || !takes(program, inst,
                read_backward(data, position, &units, wide, pairs))) {
          goto fail;
        }
        position -= units;
        pc++;
        goto run;

      case GRX_UOP_SPLIT:
        if (fails_at(
                program, inst->x, data, length, position, wide, pairs)) {
          pc = inst->y;
          goto run;
        }
        if (!fails_at(
                program, inst->y, data, length, position, wide, pairs)
            && !push_choice(
                run, inst->y | CHOICE_ALTERNATIVE, position, 0)) {
          goto stop;
        }
        pc = inst->x;
        goto run;

      case GRX_UOP_LOOP:
        // `cursor` is where the loop began, and `position` how far it is.
        run->cursor = position;
        goto consume;

      case GRX_UOP_JMP:
        pc = inst->x;
        goto run;

      case GRX_UOP_SET:
        if (!set_slot(run, inst->x, position)) {
          goto stop;
        }
        pc++;
        goto run;

      case GRX_UOP_CLEAR:
        // `cursor` is the next slot. A short range is done here and now.
        run->cursor = inst->x;
        if (inst->y - inst->x > BLOCK) {
          goto clear;
        }
        for (uint32_t slot = inst->x; slot < inst->y; slot++) {
          if (run->slots[slot] != UNSET && !set_slot(run, slot, UNSET)) {
            goto stop;
          }
        }
        pc++;
        goto run;

      case GRX_UOP_TALLY_INIT:
        if (!set_slot(run, inst->x, 0)) {
          goto stop;
        }
        pc++;
        goto run;

      case GRX_UOP_TALLY_STEP:
      case GRX_UOP_TALLY_STEP_LAZY: {
        // The TALLY_ENTER is next. A choice records the trail as it is
        // before that one counts, so taking it undoes the count.
        const GRX_UnitTally * tally = &program->tallies[inst->x];
        uint32_t done = run->slots[tally->slot];
        if (done < tally->min) {
          pc++;
          goto run;
        }
        if (tally->max != UINT32_MAX && done >= tally->max) {
          pc = inst->y;
          goto run;
        }
        int lazy = inst->op == GRX_UOP_TALLY_STEP_LAZY;
        if (!push_choice(run, (lazy ? pc + 1 : inst->y) | CHOICE_ALTERNATIVE,
                position, 0)) {
          goto stop;
        }
        pc = lazy ? inst->y : pc + 1;
        goto run;
      }

      case GRX_UOP_TALLY_ENTER: {
        const GRX_UnitTally * tally = &program->tallies[inst->x];
        uint32_t done = run->slots[tally->slot];
        // Held short of UINT32_MAX, which no minimum exceeds.
        if (done < UINT32_MAX - 1u && !set_slot(run, tally->slot, done + 1u)) {
          goto stop;
        }
        pc++;
        goto run;
      }

      case GRX_UOP_TALLY_CHECK: {
        const GRX_UnitTally * tally = &program->tallies[inst->x];
        if (run->slots[tally->slot] > tally->min
            && run->slots[tally->slot + 1] == position) {
          goto fail;
        }
        pc++;
        goto run;
      }

      case GRX_UOP_PROGRESS:
        if (run->slots[inst->x] == position) {
          goto fail;
        }
        pc++;
        goto run;

      case GRX_UOP_START:
        if (position) {
          goto fail;
        }
        pc++;
        goto run;

      case GRX_UOP_END:
        if (position != length) {
          goto fail;
        }
        pc++;
        goto run;

      case GRX_UOP_LINE_START:
        if (position
            && !grx_unit_class_has(&program->classes[inst->x],
                read_backward(data, position, &units, wide, pairs))) {
          goto fail;
        }
        pc++;
        goto run;

      case GRX_UOP_LINE_END:
        if (position != length
            && !grx_unit_class_has(&program->classes[inst->x],
                read_forward(data, length, position, &units, wide, pairs))) {
          goto fail;
        }
        pc++;
        goto run;

      case GRX_UOP_BOUNDARY:
      case GRX_UOP_NOT_BOUNDARY:
        if (boundary_at(program, inst, data, length, position, wide, pairs)
            != (inst->op == GRX_UOP_BOUNDARY)) {
          goto fail;
        }
        pc++;
        goto run;

      case GRX_UOP_BACKREF:
      case GRX_UOP_BACKREF_BACK:
        if (!has_group(run, inst->x)) {
          pc++; // A group that took no part matches the empty string.
          goto run;
        }
        point_at_group(run, inst, inst->x);
        goto compare;

      case GRX_UOP_BACKREF_ANY:
      case GRX_UOP_BACKREF_ANY_BACK:
        // `cursor` is how many of the name's groups have been looked at.
        run->cursor = 0;
        goto choose;

      case GRX_UOP_LOOK:
      case GRX_UOP_LOOK_NOT: {
        uint32_t index = run->choices.count;
        if (!push_choice(run, pc | CHOICE_LOOK, position, run->look)) {
          goto stop;
        }
        run->look = index;
        pc++;
        goto run;
      }

      case GRX_UOP_MATCH:
      default: {
        if (run->look == UNSET) {
          run->phase = PHASE_MATCHED;
          goto stop;
        }
        // An assertion's body matched. Whatever it left to try is dropped,
        // and its own entry with it.
        const Choice * look = choice_at(run, run->look);
        const GRX_UnitInst * assertion = &insts[look->place & ~CHOICE_KIND];
        position = look->position;
        run->choices.count = run->look;
        run->look = look->extra;
        if (assertion->op == GRX_UOP_LOOK_NOT) {
          goto fail;
        }
        pc = assertion->y;
        goto run;
      }
    }
  }

clear:
  TAKE(PHASE_CLEAR);
  {
    uint32_t end = insts[pc].y;
    uint32_t stop = end - run->cursor > BLOCK ? run->cursor + BLOCK : end;
    for (; run->cursor < stop; run->cursor++) {
      if (run->slots[run->cursor] != UNSET
          && !set_slot(run, run->cursor, UNSET)) {
        goto stop;
      }
    }
    if (run->cursor < end) {
      goto clear;
    }
    pc++;
    goto run;
  }

consume:
  TAKE(PHASE_CONSUME);
  {
    const GRX_UnitInst * body = &insts[pc + 1];
    uint32_t taken = 0;
    while (taken < BLOCK && position < length
        && takes(program, body,
            read_forward(data, length, position, &units, wide, pairs))) {
      position += units;
      taken++;
    }
    if (taken == BLOCK) {
      goto consume;
    }
  }

leave:
  // The loop has got as far as `position` and could stop anywhere back to
  // `cursor`. Not a phase: it does a constant amount and goes on.
  if (insts[pc].next != GRX_INDEX_NONE) {
    goto give;
  }
  if (position > run->cursor
      && !push_choice(run, pc | CHOICE_LOOP, position, run->cursor)) {
    goto stop;
  }
  pc = insts[pc].y;
  goto run;

give:
  // Back to the nearest place where the character that has to follow stands.
  TAKE(PHASE_GIVE);
  {
    uint32_t next = insts[pc].next;
    for (uint32_t looked = 0; looked < BLOCK; looked++) {
      if (position < length && unit_at(data, position, wide) == next) {
        if (position > run->cursor
            && !push_choice(run, pc | CHOICE_LOOP, position, run->cursor)) {
          goto stop;
        }
        pc = insts[pc].y;
        goto run;
      }
      if (position <= run->cursor) {
        goto fail;
      }
      // By units even where a character is two: `next` is never a surrogate,
      // so it does not stand between the halves of a pair.
      position--;
    }
    goto give;
  }

choose:
  // At most one can have taken part, because the grammar only allows a name
  // twice in different alternatives.
  TAKE(PHASE_CHOOSE);
  {
    const GRX_UnitInst * inst = &insts[pc];
    size_t count = 0;
    const uint32_t * groups
        = grx_program_scan_list(&run->regex->program, inst->x, &count);
    for (uint32_t i = 0; i < BLOCK && run->cursor < count; i++) {
      uint32_t group = groups[run->cursor++];
      if (has_group(run, group)) {
        point_at_group(run, inst, group);
        goto compare;
      }
    }
    if (run->cursor < count) {
      goto choose;
    }
    pc++;
    goto run;
  }

compare:
  // `cursor` walks what the group captured, towards `cursor_end`, while
  // `position` walks the subject.
  TAKE(PHASE_COMPARE);
  {
    const GRX_UnitInst * inst = &insts[pc];
    int back = inst->op == GRX_UOP_BACKREF_BACK
        || inst->op == GRX_UOP_BACKREF_ANY_BACK;
    // A fold is a table lookup or two, so a folded character is a pass.
    uint32_t most = inst->y ? 1 : BLOCK;
    for (uint32_t i = 0; i < most
        && (back ? run->cursor > run->cursor_end
                 : run->cursor < run->cursor_end);
        i++) {
      uint32_t captured = 0;
      uint32_t found = 0;
      uint32_t captured_units = 0;
      if (back) {
        if (!position) {
          goto fail;
        }
        captured = read_backward(
            data, run->cursor, &captured_units, wide, pairs);
        found = read_backward(data, position, &units, wide, pairs);
        run->cursor -= captured_units;
        position -= units;
      }
      else {
        if (position >= length) {
          goto fail;
        }
        captured = read_forward(
            data, length, run->cursor, &captured_units, wide, pairs);
        found = read_forward(data, length, position, &units, wide, pairs);
        run->cursor += captured_units;
        position += units;
      }
      if (captured != found
          && !(inst->y
              && grx_unicode_fold_same(
                  (GRX_FoldKind)inst->y, captured, found))) {
        goto fail;
      }
    }
    if (back ? run->cursor > run->cursor_end
             : run->cursor < run->cursor_end) {
      goto compare;
    }
    pc++;
    goto run;
  }

fail:
  TAKE(PHASE_FAIL);
  // `cursor` is how long the trail was when the choice was made.
  run->cursor = run->choices.count
      ? choice_at(run, run->choices.count - 1)->trail
      : 0;
  if (run->trail.count == run->cursor) {
    goto resume;
  }

undo:
  TAKE(PHASE_UNDO);
  for (uint32_t i = 0; i < BLOCK && run->trail.count > run->cursor; i++) {
    const Undo * undo = undo_at(run, --run->trail.count);
    run->slots[undo->slot] = undo->value;
  }
  if (run->trail.count > run->cursor) {
    goto undo;
  }

resume:
  if (!run->choices.count) {
    // Nothing left to try from here, so from the next character.
    if ((run->flags & GRX_RUN_ANCHORED) || program->anchored
        || run->start >= length) {
      run->phase = PHASE_NO_MATCH;
      goto stop;
    }
    read_forward(data, length, run->start, &units, wide, pairs);
    run->start += units;
    goto scan;
  }
  {
    const Choice * choice = choice_at(run, --run->choices.count);
    pc = choice->place & ~CHOICE_KIND;
    position = choice->position;
    switch (choice->place & CHOICE_KIND) {
      case CHOICE_LOOP:
        run->cursor = choice->extra;
        read_backward(data, position, &units, wide, pairs);
        position -= units;
        goto leave;
      case CHOICE_LOOK:
        // The body has nothing left to try, so it does not match.
        run->look = choice->extra;
        if (insts[pc].op == GRX_UOP_LOOK) {
          goto fail;
        }
        pc = insts[pc].y;
        goto run;
      default:
        goto run;
    }
  }

stop:
  run->pc = pc;
  run->position = position;
  return budget;
}

static uint64_t run_latin1(
    GRX_Run * run, const void * data, uint64_t budget) {
  // Nothing below U+0100 is a surrogate, so the two readings are one.
  return machine(run, data, budget, 0, 0);
}

static uint64_t run_units(GRX_Run * run, const void * data, uint64_t budget) {
  return machine(run, data, budget, 1, 0);
}

static uint64_t run_points(GRX_Run * run, const void * data, uint64_t budget) {
  return machine(run, data, budget, 1, 1);
}

// --------------------------------------------------------------------------
// The public functions
// --------------------------------------------------------------------------

GRX_Result grx_run_create(const GRX_Regex * regex, const GRX_Limits * limits,
    const GRX_Allocator * allocator, GRX_Run ** out_run) {
  if (!regex || !out_run) {
    return GRX_ERR_INVALID;
  }
  *out_run = NULL;
  if (!regex->units) {
    return GRX_ERR_UNSUPPORTED;
  }
  if (!allocator) {
    allocator = grx_allocator_default();
  }

  GRX_Run * run = gcu_allocator_calloc(allocator, 1, sizeof(GRX_Run));
  if (!run) {
    return GRX_ERR_OOM;
  }
  run->allocator = allocator;
  run->regex = regex;
  run->program = regex->units;
  run->phase = PHASE_IDLE;
  if (limits) {
    run->limits = *limits;
  }
  else {
    grx_limits_default(&run->limits);
  }
  run->slots = gcu_allocator_calloc(
      allocator, run->program->slots, sizeof(uint32_t));
  GRX_Result result = run->slots
      ? grx_match_create(regex, allocator, &run->match)
      : GRX_ERR_OOM;
  if (result != GRX_OK) {
    grx_run_destroy(run);
    return result;
  }

  *out_run = run;
  return GRX_OK;
}

void grx_run_destroy(GRX_Run * run) {
  if (!run) {
    return;
  }

  const GRX_Allocator * allocator = run->allocator;
  stack_trim(run, &run->choices, sizeof(Choice), 0);
  stack_trim(run, &run->trail, sizeof(Undo), 0);
  gcu_allocator_free(allocator, run->slots);
  grx_match_destroy(run->match);
  gcu_allocator_free(allocator, run);
}

/** Leave the match object holding no match and no error. */
static void clear_match(GRX_Match * match) {
  for (size_t i = 0; i < match->count; i++) {
    match->captures[i] = (GRX_Capture) {GRX_NPOS, GRX_NPOS};
  }
  match->matched = 0;
  match->steps = 0;
  match->engine = GRX_ENGINE_BACKTRACK;
  grx_error_clear(&match->error);
}

GRX_Result grx_run_start(GRX_Run * run, size_t begin, uint32_t flags) {
  if (!run || (flags & ~(uint32_t)GRX_RUN_ANCHORED)) {
    return GRX_ERR_INVALID;
  }

  for (uint32_t i = 0; i < run->program->slots; i++) {
    run->slots[i] = UNSET;
  }
  run->choices.count = run->choices.segments = run->choices.capacity = 0;
  run->trail.count = run->trail.segments = run->trail.capacity = 0;
  run->used = 0;
  run->look = UNSET;
  // An anchored search looks at one position and is asked again at the next,
  // so looking ahead from each would cost the square of the text.
  run->look_at = run->program->required == GRX_INDEX_NONE
          || (flags & GRX_RUN_ANCHORED)
      ? UINT64_MAX
      : LOOK_AHEAD;
  run->assured = 0;
  run->ahead = UNSET;
  run->phase = PHASE_BEGIN;
  run->result = GRX_OK;
  run->work = 0;
  run->asked = begin;
  run->flags = flags;
  clear_match(run->match);
  run->match->searched_from = begin;
  return GRX_OK;
}

/** Check the first subject a search is given, and place its first attempt. */
static GRX_Result begin_run(GRX_Run * run, const GRX_TextView * subject) {
  if (run->asked > subject->length) {
    return GRX_ERR_INVALID;
  }
  run->length = subject->length;
  size_t limit = run->limits.max_subject_length;
  if (subject->length >= UNSET || (limit && subject->length > limit)) {
    fail_run(run, GRX_ERR_LIMIT, GRX_DIAG_LIMIT_SUBJECT_LENGTH);
    return GRX_OK;
  }
  run->start = (uint32_t)run->asked;
  if (run->program->code_points && inside_pair(subject, run->asked)) {
    run->start--;
  }
  run->phase = PHASE_SCAN;
  return GRX_OK;
}

/**
 * Look ahead for the unit that every match consumes.
 *
 * From the attempt being made, or the last one, so that no match still to be
 * found begins earlier. Where there is no such unit the search is over. A loop
 * over every match looks at each unit about once: a match from here reaches the
 * unit this finds, and the next search begins after it.
 *
 * @return What is left of the budget, which is not 0 to begin with.
 */
static uint64_t look_ahead(
    GRX_Run * run, const GRX_TextView * subject, uint64_t budget) {
  uint32_t required = run->program->required;
  uint32_t at = run->ahead;
  size_t left = run->length - at;
  size_t span = budget < left / BLOCK + 1 ? (size_t)budget * BLOCK : left;
  size_t looked = 0;
  int found = 0;
  if (subject->encoding == GRX_TEXT_LATIN1) {
    const uint8_t * from = (const uint8_t *)subject->data + at;
    const uint8_t * hit = span && required < 0x100u
        ? memchr(from, (int)required, span)
        : NULL;
    found = hit != NULL;
    looked = hit ? (size_t)(hit - from) : span;
  }
  else {
    const uint16_t * from = (const uint16_t *)subject->data + at;
    while (looked < span && from[looked] != required) {
      looked++;
    }
    found = looked < span;
  }
  budget -= looked ? (looked + (found ? 1 : 0) - 1) / BLOCK + 1 : 1;
  run->ahead = at + (uint32_t)looked;
  if (found) {
    run->assured = run->ahead + 1;
    run->ahead = UNSET;
  }
  else if (run->ahead >= run->length) {
    run->phase = PHASE_NO_MATCH;
  }
  return budget;
}

/** Go on with a search, for as much work as is given. */
static void run_for(
    GRX_Run * run, const GRX_TextView * subject, uint64_t budget) {
  while (budget && run->phase < PHASE_MATCHED) {
    // Where to look ahead is a total and not a place in the steps, so that
    // they do not decide it.
    if (run->ahead == UNSET && run->work >= run->look_at) {
      if (run->start >= run->assured) {
        run->ahead = run->start;
      }
      else {
        run->look_at = run->work * 2;
      }
    }
    uint64_t given = budget;
    uint64_t rest;
    if (run->ahead != UNSET) {
      rest = look_ahead(run, subject, given);
      if (run->ahead == UNSET) {
        run->look_at = (run->work + given - rest) * 2;
      }
    }
    else {
      uint64_t until = run->look_at - run->work;
      given = given < until ? given : until;
      rest = subject->encoding == GRX_TEXT_LATIN1
          ? run_latin1(run, subject->data, given)
          : run->program->code_points ? run_points(run, subject->data, given)
                                      : run_units(run, subject->data, given);
    }
    run->work += given - rest;
    budget -= given - rest;
  }
}

GRX_Result grx_run_step(GRX_Run * run, const GRX_TextView * subject,
    uint64_t work, GRX_RunStatus * out_status) {
  if (!run || !subject || !out_status || run->phase == PHASE_IDLE
      || (!subject->data && subject->length)
      || (subject->encoding != GRX_TEXT_LATIN1
          && subject->encoding != GRX_TEXT_UTF16)
      || (run->phase != PHASE_BEGIN && subject->length != run->length)) {
    return GRX_ERR_INVALID;
  }
  *out_status = GRX_RUN_MORE;

  if (run->phase == PHASE_BEGIN) {
    GRX_Result begun = begin_run(run, subject);
    if (begun != GRX_OK) {
      return begun;
    }
  }

  if (run->phase < PHASE_MATCHED) {
    uint64_t most = run->limits.max_steps ? run->limits.max_steps : UINT64_MAX;
    uint64_t left = most - run->work;
    run_for(run, subject, work < left ? work : left);
    run->match->steps
        = run->work < SIZE_MAX ? (size_t)run->work : SIZE_MAX;
    if (run->phase == PHASE_MATCHED) {
      publish(run);
    }
    else if (run->phase < PHASE_MATCHED && run->work == most) {
      fail_run(run, GRX_ERR_LIMIT, GRX_DIAG_LIMIT_STEPS);
    }
  }

  switch (run->phase) {
    case PHASE_FAILED:
      return run->result;
    case PHASE_MATCHED:
      *out_status = GRX_RUN_MATCHED;
      return GRX_OK;
    case PHASE_NO_MATCH:
      *out_status = GRX_RUN_NO_MATCH;
      return GRX_OK;
    default:
      return GRX_OK;
  }
}

uint64_t grx_run_work(const GRX_Run * run) { return run ? run->work : 0; }

const GRX_Match * grx_run_match(const GRX_Run * run) {
  return run ? run->match : NULL;
}

size_t grx_regex_next_index(
    const GRX_Regex * regex, const GRX_TextView * subject, size_t index) {
  if (regex && regex->units && regex->units->code_points && subject
      && inside_pair(subject, index + 1)) {
    return index + 2;
  }
  return index + 1;
}
