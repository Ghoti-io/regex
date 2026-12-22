/**
 * @file
 *
 * libFuzzer harness for the code-unit engine, in steps, and for a polled
 * compile.
 *
 * Two promises are checked, and each is a differential with the library as its
 * own reference. A search done in steps of any size gives the answer, the
 * captures and the work of the same search done in one. A compile that is
 * polled gives the regex, the error and the work of one that is not, at any
 * interval, and one that is stopped gives nothing. A subject below U+0100 has
 * to give the same again as Latin-1.
 *
 * The input is five bytes and then UTF-16 code units, little-endian so that a
 * seed means the same everywhere:
 *
 *   0  options: i, m, s, u, v, y and two for limits
 *   1  bits 0-5 the size of a step, less one; 6 the edition; 7 whether
 *      pattern units are one byte
 *   2  the polling interval, less one
 *   3  the length of the pattern, in units
 *   4  the offset to start at
 *
 * Build with: make fuzz-run
 * Run:        make fuzz-run-run FUZZ_TIME=300
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <ghoti.io/regex/regex.h>

#include "fuzz_syntax.h"

namespace fuzz_run {

/** Say what differed, and stop here: this is what a campaign looks for. */
[[noreturn]] static void differ(const char * what) {
  fprintf(stderr, "fuzz_run: %s\n", what);
  abort();
}

/** Counts its calls, and says to stop at one of them. */
struct Poll {
  uint64_t calls = 0;
  uint64_t stop_at = 0;
  uint64_t last = 0;
};

static int poll(void * context, uint64_t work) {
  Poll * poll = static_cast<Poll *>(context);
  if (work <= poll->last) {
    differ("the compile polled without having worked");
  }
  if (poll->stop_at && poll->calls >= poll->stop_at) {
    differ("the compile polled after it was stopped");
  }
  poll->last = work;
  return ++poll->calls == poll->stop_at;
}

/** What a compile gave, with what is needed to compare two of them. */
struct Compiled {
  GRX_Regex * regex = nullptr;
  GRX_Result result = GRX_OK;
  GRX_Error error = {};
  uint64_t work = 0;

  Compiled() = default;
  Compiled(const Compiled &) = delete;
  ~Compiled() { grx_regex_free(regex); }
};

static void same_compile(const Compiled & a, const Compiled & b) {
  if (a.result != b.result || a.error.diag != b.error.diag
      || a.error.offset != b.error.offset || a.error.length != b.error.length
      || strcmp(a.error.message, b.error.message) != 0) {
    differ("a polled compile gave another result");
  }
  if (!a.regex != !b.regex
      || grx_regex_program_size(a.regex) != grx_regex_program_size(b.regex)
      || grx_regex_capture_count(a.regex)
          != grx_regex_capture_count(b.regex)) {
    differ("a polled compile gave another regex");
  }
}

/** What a search gave. */
struct Found {
  GRX_Result result = GRX_OK;
  GRX_RunStatus status = GRX_RUN_MORE;
  GRX_Diag diag = GRX_DIAG_NONE;
  uint64_t work = 0;
  std::vector<GRX_Capture> groups;
};

static Found search(GRX_Run * run, const GRX_Regex * regex,
    const GRX_TextView & subject, size_t begin, uint32_t flags,
    uint64_t step) {
  Found found;
  if (grx_run_start(run, begin, flags) != GRX_OK) {
    differ("a run could not be started");
  }
  while (found.result == GRX_OK && found.status == GRX_RUN_MORE) {
    uint64_t before = grx_run_work(run);
    found.result = grx_run_step(run, &subject, step, &found.status);
    uint64_t done = grx_run_work(run) - before;
    if (done > step) {
      differ("a step did more work than it was given");
    }
    if (!done && found.result == GRX_OK && found.status == GRX_RUN_MORE) {
      differ("a step did nothing");
    }
  }
  const GRX_Match * match = grx_run_match(run);
  found.work = grx_run_work(run);
  found.diag = grx_match_error(match)->diag;
  if (found.status == GRX_RUN_MATCHED) {
    for (size_t i = 0; i <= grx_regex_capture_count(regex); i++) {
      GRX_Capture span = {GRX_NPOS, GRX_NPOS};
      (void)grx_match_group(match, i, &span);
      if (span.start != GRX_NPOS
          && (span.end > subject.length || span.start > span.end)) {
        differ("a span is not in the subject");
      }
      found.groups.push_back(span);
    }
  }
  return found;
}

static void same_search(const Found & a, const Found & b, const char * what) {
  int same = a.result == b.result && a.status == b.status && a.diag == b.diag
      && a.work == b.work && a.groups.size() == b.groups.size();
  for (size_t i = 0; same && i < a.groups.size(); i++) {
    same = a.groups[i].start == b.groups[i].start
        && a.groups[i].end == b.groups[i].end;
  }
  if (!same) {
    differ(what);
  }
}

static void one(const uint8_t * data, size_t size) {
  if (size < 5) {
    return;
  }
  uint32_t options = GRX_OPT_UTF16;
  options |= data[0] & 0x01 ? (uint32_t)GRX_OPT_CASELESS : 0;
  options |= data[0] & 0x02 ? (uint32_t)GRX_OPT_MULTILINE : 0;
  options |= data[0] & 0x04 ? (uint32_t)GRX_OPT_DOTALL : 0;
  options |= data[0] & 0x08 ? (uint32_t)GRX_OPT_UTF : 0;
  options |= data[0] & 0x10
      ? (uint32_t)GRX_OPT_UTF | (uint32_t)GRX_OPT_UNICODE_SETS
      : 0;
  uint32_t flags = data[0] & 0x20 ? (uint32_t)GRX_RUN_ANCHORED
                                  : (uint32_t)GRX_RUN_NONE;
  uint64_t step = (uint64_t)(data[1] & 0x3F) + 1;
  uint64_t interval = (uint64_t)data[2] + 1;

  // Small, so that a run explores shapes and not one budget, and small enough
  // to be reached: a limit has to fall on the same unit of work however the
  // search was cut up.
  GRX_Limits limits;
  grx_limits_default(&limits);
  limits.max_steps = data[0] & 0x40 ? 300 : 20000;
  limits.max_program_size = 4096;
  limits.max_class_ranges = 4096;
  if (data[0] & 0x80) {
    limits.max_match_memory = 4096;
    limits.max_nesting_depth = 8;
    limits.max_nodes = 64;
  }

  GRX_DialectOptions dialect = {};
  dialect.edition = data[1] & 0x40 ? 16 : 17;
  size_t pattern_length = data[3];
  size_t begin = data[4];
  int narrow = (data[1] & 0x80) != 0;
  data += 5;
  size -= 5;

  std::vector<uint16_t> pattern;
  while (pattern.size() < pattern_length && size > (narrow ? 0u : 1u)) {
    pattern.push_back(
        (uint16_t)(data[0] | (narrow ? 0 : (unsigned)data[1] << 8)));
    data += narrow ? 1 : 2;
    size -= narrow ? 1 : 2;
  }
  std::vector<uint16_t> units;
  std::string bytes;
  int latin1 = 1;
  for (; size > 1; data += 2, size -= 2) {
    units.push_back((uint16_t)(data[0] | (unsigned)data[1] << 8));
    latin1 = latin1 && !data[1];
    bytes.push_back((char)data[0]);
  }

  const GRX_TextView source
      = {pattern.data(), pattern.size(), GRX_TEXT_UTF16};
  auto compile = [&](Compiled & out, const GRX_CompilePoll * poll) {
    out.result = grx_regex_compile_polled(&source, GRX_SYNTAX_ECMASCRIPT,
        options, &dialect, &limits, nullptr, poll, &out.work, &out.error,
        &out.regex);
  };

  Compiled plain;
  plain.result = grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
      options, &dialect, &limits, nullptr, &plain.error, &plain.regex);
  Compiled counted;
  compile(counted, nullptr);
  same_compile(plain, counted);
  Poll state;
  GRX_CompilePoll hook = {poll, &state, interval};
  Compiled polled;
  compile(polled, &hook);
  same_compile(plain, polled);
  if (polled.work != counted.work) {
    differ("polling a compile changed its work");
  }
  if (state.calls) {
    // Somewhere in the middle, chosen by the input.
    Poll stopping;
    stopping.stop_at = 1 + (interval * 7 + step) % state.calls;
    hook.context = &stopping;
    Compiled stopped;
    compile(stopped, &hook);
    if (stopped.regex || stopped.result != GRX_ERR_LIMIT
        || stopped.error.diag != GRX_DIAG_COMPILE_STOPPED) {
      differ("a compile that was stopped did not say so");
    }
  }
  if (!plain.regex) {
    return;
  }

  GRX_Run * run = nullptr;
  if (grx_run_create(plain.regex, &limits, nullptr, &run) != GRX_OK) {
    differ("a regex compiled for the engine cannot be run by it");
  }
  const GRX_TextView wide = {units.data(), units.size(), GRX_TEXT_UTF16};
  begin = begin > units.size() ? units.size() : begin;
  Found whole
      = search(run, plain.regex, wide, begin, flags, GRX_RUN_UNBOUNDED);
  same_search(whole, search(run, plain.regex, wide, begin, flags, step),
      "a search in steps gave another answer");
  if (latin1) {
    const GRX_TextView thin = {bytes.data(), bytes.size(), GRX_TEXT_LATIN1};
    same_search(whole,
        search(run, plain.regex, thin, begin, flags, GRX_RUN_UNBOUNDED),
        "Latin-1 gave another answer");
    same_search(whole, search(run, plain.regex, thin, begin, flags, step),
        "Latin-1 in steps gave another answer");
  }
  grx_run_destroy(run);
}

} // namespace fuzz_run

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
  fuzz_run::one(data, size);
  return 0;
}
