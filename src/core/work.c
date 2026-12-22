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
 * Counting a compile's work. See work_internal.h.
 */

#include <ghoti.io/regex/macros.h>

#include <ghoti.io/regex/core.h>
#include <ghoti.io/regex/pattern.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "work_internal.h"

GRX_Result grx_work_poll(GRX_Work * work) {
  if (work->stopped) {
    return GRX_ERR_LIMIT;
  }
  if (!work->poll) {
    return GRX_OK; // Counted for its total alone.
  }
  uint64_t interval = work->poll->interval ? work->poll->interval
                                           : GRX_COMPILE_POLL_INTERVAL;
  // From here and not from the mark that was passed, so that one large charge
  // is one question.
  work->next = work->total > UINT64_MAX - interval ? UINT64_MAX
                                                   : work->total + interval;
  if (work->poll->poll && work->poll->poll(work->poll->context, work->total)) {
    work->stopped = 1;
    return GRX_ERR_LIMIT;
  }
  return GRX_OK;
}

GRX_Result grx_work_copy(GRX_Work * work, void * to, const void * from,
    size_t count, size_t size, size_t each) {
  if (!work) {
    if (count) {
      memcpy(to, from, count * size);
    }
    return GRX_OK;
  }
  const size_t block = (size_t)GRX_WORK_COPY * 16;
  for (size_t at = 0; at < count; at += block) {
    size_t now = count - at < block ? count - at : block;
    memcpy((unsigned char *)to + at * size,
        (const unsigned char *)from + at * size, now * size);
    GRX_Result result = grx_work(work, now / each + 1);
    if (result != GRX_OK) {
      return result;
    }
  }
  return GRX_OK;
}
