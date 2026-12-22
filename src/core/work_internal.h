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
 * The work a compile has done, and the caller's chance to end it.
 *
 * Every loop of a compile whose length the pattern decides charges here, in
 * units of about one small step: a character read, a node or an instruction
 * visited, a range compared, sixteen elements copied. The count depends on the
 * pattern, the options and the limits, and on nothing about the machine.
 *
 * Stopping is sticky. Once the caller has asked for it every charge fails, so
 * each phase leaves by the path it already has for a failure, and a function
 * that has none can charge and carry on: whoever is above it fails on the
 * next. What a phase then reports is not looked at. The entry point asks
 * grx_work_stopped() and answers for all of them.
 */

#ifndef GHOTI_IO_GRX_SRC_CORE_WORK_INTERNAL_H
#define GHOTI_IO_GRX_SRC_CORE_WORK_INTERNAL_H

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/core.h>
#include <ghoti.io/regex/pattern.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** How many small elements - ranges, characters - one unit moves. */
#define GRX_WORK_COPY 16u

/** @brief A compile's work so far. A NULL one is a compile nobody polls. */
typedef struct GRX_Work {
  uint64_t total;               ///< Units done.
  uint64_t next;                ///< The total at which to ask again.
  const GRX_CompilePoll * poll; ///< Whom to ask.
  int stopped;                  ///< The caller said to stop.
} GRX_Work;

/**
 * @brief Ask the caller, now that the total has reached `next`.
 *
 * @param work The count. Not NULL.
 * @return GRX_OK, or GRX_ERR_LIMIT to stop.
 */
GRX_Result grx_work_poll(GRX_Work * work);

/**
 * @brief Count work, asking the caller when an interval has gone by.
 *
 * @param work The count. NULL counts nothing.
 * @param units What was done, or is about to be.
 * @return GRX_OK, or GRX_ERR_LIMIT once the caller has stopped the compile.
 */
static inline GRX_Result grx_work(GRX_Work * work, uint64_t units) {
  if (!work) {
    return GRX_OK;
  }
  work->total += units;
  if (work->total < work->next && !work->stopped) {
    return GRX_OK;
  }
  return grx_work_poll(work);
}

/**
 * @brief Start a count, if there is anybody to count for.
 *
 * @param work Storage for it.
 * @param poll Whom to ask, or NULL.
 * @param out_total Where the caller wants the total, or NULL.
 * @return `work`, or NULL when nobody wants to know and nothing is counted.
 */
static inline GRX_Work * grx_work_begin(
    GRX_Work * work, const GRX_CompilePoll * poll, const uint64_t * out_total) {
  uint64_t interval = poll && poll->interval ? poll->interval
                                             : GRX_COMPILE_POLL_INTERVAL;
  work->total = 0;
  work->next = poll ? interval : UINT64_MAX;
  work->poll = poll;
  work->stopped = 0;
  return poll || out_total ? work : NULL;
}

/** @brief Whether the caller has stopped the compile. */
static inline int grx_work_stopped(const GRX_Work * work) {
  return work && work->stopped;
}

/**
 * @brief memcpy() that charges as it goes, and leaves off when it is stopped.
 *
 * @param work The count. NULL counts nothing.
 * @param to Destination.
 * @param from Source, not overlapping it.
 * @param count Elements.
 * @param size Bytes of each.
 * @param each Elements to a unit: GRX_WORK_COPY, or 1 where they are large or
 *   the memory they go to is new, which costs more than the copying.
 * @return GRX_OK, or GRX_ERR_LIMIT with the destination part filled.
 */
GRX_Result grx_work_copy(GRX_Work * work, void * to, const void * from,
    size_t count, size_t size, size_t each);

#ifdef __cplusplus
}
#endif

#endif // GHOTI_IO_GRX_SRC_CORE_WORK_INTERNAL_H
