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
 * Matching over UTF-16 and Latin-1 text, in steps the caller chooses the size
 * of.
 *
 * A @ref GRX_Run is one search in progress. It is started at an offset, and
 * then stepped: each grx_run_step() does at most the work it is given and says
 * whether the search is over. Between steps the whole of the search is in the
 * run object - nothing of it is on the C stack - so the caller may do anything
 * in between, including never coming back.
 *
 * ```c
 * GRX_TextView subject = {units, length, GRX_TEXT_UTF16};
 * GRX_RunStatus status = GRX_RUN_MORE;
 * grx_run_start(run, last_index, GRX_RUN_NONE);
 * while (status == GRX_RUN_MORE) {
 *   GRX_Result result = grx_run_step(run, &subject, 100000, &status);
 *   if (result != GRX_OK) { ... }
 *   // ... poll whatever wants polling ...
 * }
 * if (status == GRX_RUN_MATCHED) {
 *   GRX_Capture whole;
 *   grx_match_span(grx_run_match(run), &whole);
 * }
 * ```
 *
 * The regex must have been compiled with GRX_OPT_UTF16. Offsets, in and out,
 * are code units. Without GRX_OPT_UTF a character *is* a code unit, so a match
 * may begin and end between the halves of a surrogate pair; with it a
 * character is a code point, and an unpaired surrogate is one.
 *
 * **Where a run starts inside a pair.** With GRX_OPT_UTF, an offset between
 * the halves of a pair names the character the pair is. The first attempt is
 * made at that character, and if it matches, the match is reported as
 * beginning at the offset that was asked for. A match that consumed nothing
 * is reported as empty there too. The captures are reported where they are.
 *
 * **Work** is counted by what the pattern and the subject make the search do:
 * one for an instruction, one for each sixteen characters a loop or a scan
 * passes over, and one for each sixteen entries put back or compared. The scans
 * are the engine's own and not the pattern's: for a position a match can begin
 * at, and, in a search that has gone on for a while and is not sticky, ahead
 * for a character that every match must contain. So a search can cost less than
 * the pattern read literally would, and what one costs may change with the
 * version of the library. It is the same number on every machine, for both
 * encodings of the same text, and whatever sizes of step it was done in.
 */

#ifndef GHOTI_IO_GRX_RUN_H
#define GHOTI_IO_GRX_RUN_H

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/compile.h>
#include <ghoti.io/regex/core.h>
#include <ghoti.io/regex/exec.h>
#include <ghoti.io/regex/macros.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief A search in progress, and the storage it works in.
 *
 * Reusable: starting it again keeps the storage. Used by one thread at a
 * time; any number of runs may share one regex.
 */
typedef struct GRX_Run GRX_Run;

/** @brief How to search. */
typedef enum {
  GRX_RUN_NONE = 0,             ///< The first match at or after the offset.
  GRX_RUN_ANCHORED = GRX_BIT(0) ///< A match at the offset or none: sticky.
} GRX_RunFlag;

/** @brief What a step came to. */
typedef enum {
  GRX_RUN_MORE = 0, ///< The step's work is used up and the search is not over.
  GRX_RUN_MATCHED,  ///< There is a match; grx_run_match() has it.
  GRX_RUN_NO_MATCH  ///< There is none.
} GRX_RunStatus;

/** The amount of work that means "until it is over". */
#define GRX_RUN_UNBOUNDED UINT64_MAX

/**
 * @brief Create a run for a regex.
 *
 * Of the limits, `max_steps` caps the work of one search however many steps it
 * takes, `max_backtrack` the alternatives it may hold at once,
 * `max_match_memory` the bytes of its two stacks and `max_subject_length` the
 * subject, in units. The two stacks grow by doubling, so a search can be
 * refused at half of `max_match_memory`.
 *
 * @param regex The regex, compiled with GRX_OPT_UTF16. Every call on the run
 *   needs it alive except grx_run_destroy(). NULL is invalid.
 * @param limits Caps to apply, copied. NULL uses grx_limits_default().
 * @param allocator Allocator for everything the run holds. NULL uses the
 *   default.
 * @param out_run Receives the run on success.
 * @return GRX_OK, GRX_ERR_UNSUPPORTED for a regex compiled without
 *   GRX_OPT_UTF16, GRX_ERR_INVALID, or GRX_ERR_OOM.
 */
GRX_API GRX_Result grx_run_create(const GRX_Regex * regex,
    const GRX_Limits * limits, const GRX_Allocator * allocator,
    GRX_Run ** out_run);

/**
 * @brief Begin a search, abandoning any the run was in the middle of.
 *
 * Costs time proportional to the pattern's groups and nothing for the search
 * it abandons.
 *
 * @param run The run. NULL is invalid.
 * @param begin The offset to start at, in units.
 * @param flags GRX_RunFlag bits.
 * @return GRX_OK, or GRX_ERR_INVALID.
 */
GRX_API GRX_Result grx_run_start(GRX_Run * run, size_t begin, uint32_t flags);

/**
 * @brief Do some of the search.
 *
 * The subject is passed each time and not remembered, because what must stay
 * the same is the text and not where it is: a caller whose strings move, or
 * change from Latin-1 to UTF-16, between steps passes the new view. Its length
 * must not change.
 *
 * Once a search is over, or has failed, further steps repeat the answer.
 *
 * @param run A started run. NULL is invalid.
 * @param subject The text, in GRX_TEXT_LATIN1 or GRX_TEXT_UTF16.
 * @param work The most work to do, or GRX_RUN_UNBOUNDED. A step given none
 *   does none.
 * @param out_status Receives how it stands. Required.
 * @return GRX_OK; GRX_ERR_LIMIT when the search has reached one of its limits,
 *   which grx_match_error() names; GRX_ERR_OOM; or GRX_ERR_INVALID for a run
 *   that was not started, a subject in another encoding or of another length,
 *   or an offset past its end.
 */
GRX_API GRX_Result grx_run_step(GRX_Run * run, const GRX_TextView * subject,
    uint64_t work, GRX_RunStatus * out_status);

/**
 * @brief The work the current search has done so far.
 *
 * @param run The run. NULL returns 0.
 * @return The work, over all its steps.
 */
GRX_API uint64_t grx_run_work(const GRX_Run * run);

/**
 * @brief The match a search found.
 *
 * Owned by the run and overwritten by its next search. Every accessor in
 * exec.h reads it: grx_match_group() for every group's span,
 * grx_match_group_named() for the one of several groups with a name that took
 * part, grx_match_error() for why a search failed.
 *
 * @param run The run.
 * @return The match object, holding no match until a step has said
 *   GRX_RUN_MATCHED. NULL only for a NULL run.
 */
GRX_API const GRX_Match * grx_run_match(const GRX_Run * run);

/**
 * @brief Release a run, whatever it was doing.
 *
 * Never reads the regex the run was made for, so the two may be released in
 * either order. The allocator the run was made with has to be usable still.
 *
 * @param run The run. NULL is ignored.
 */
GRX_API void grx_run_destroy(GRX_Run * run);

/**
 * @brief The offset of the character after the one at an offset.
 *
 * What a loop over every match adds after an empty one, so that it moves on:
 * ECMA-262's AdvanceStringIndex. One unit, or two for a surrogate pair when
 * the regex was compiled with GRX_OPT_UTF.
 *
 * @param regex The regex. NULL advances by one unit.
 * @param subject The text the offset is into. NULL advances by one unit.
 * @param index The offset. One at or past the end advances by one unit.
 * @return The next offset.
 */
GRX_API size_t grx_regex_next_index(
    const GRX_Regex * regex, const GRX_TextView * subject, size_t index);

#ifdef __cplusplus
}
#endif

#endif // GHOTI_IO_GRX_RUN_H
