/**
 * @file
 *
 * A compile that asks its caller whether to go on.
 *
 * What is promised is that asking changes nothing: the same regex, the same
 * error and the same work at every interval. And that being told to stop is
 * obeyed soon, wherever the compile was, with nothing left behind.
 *
 * How soon is said in work and not in time, so that it can be a test. What
 * that work costs was measured once and is in documentation/design.md.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "test_helpers.h"

namespace {

using grxtest::capture_dump;
using grxtest::CountingAllocator;
using grxtest::FailingAllocator;

std::string times(const std::string & unit, size_t count) {
  std::string out;
  while (count--) {
    out += unit;
  }
  return out;
}

struct Case {
  std::string pattern;
  const char * flags;
  GRX_Syntax syntax = GRX_SYNTAX_ECMASCRIPT;
};

/** One of everything a compile does, and patterns it refuses at each stage. */
std::vector<Case> cases() {
  std::vector<Case> out;
  for (const char * flags : {"", "i", "u", "iu", "v", "iv", "ms"}) {
    for (const char * pattern : {"", "abc", "a|bc|(d)", "(?:a{2,5}b?)*?c+",
             "[a-z0-9_]+[^\\w\\s]", "\\w\\W\\d\\s", "(?<n>a)\\k<n>",
             "(?:(?<n>a)|(?<n>b))\\k<n>", "(a)\\1", "(?=a)(?!b)(?<=c)(?<!d)e",
             "^\\b.$", "(?i:k)(?-i:k)", "\\u017f\\u212a\\xdf", "(((((x)))))",
             "(?:(?:a*)*)*", "[\\ud83d\\ude00-\\ud83d\\ude4f]",
             // Refused: by the grammar, at its end, and for its names.
             "(a", "a)", "[b-a]", "a**", "(?<n>a)(?<n>b)", "\\k<m>(?<n>a)",
             "a{3,2}"}) {
      out.push_back({pattern, flags});
    }
  }
  for (const char * flags : {"u", "iu", "v", "iv"}) {
    out.push_back({"\\p{Lu}\\P{L}[\\p{Script=Greek}\\d]", flags});
    out.push_back({"\\p{Nonsense}", flags});
  }
  for (const char * flags : {"v", "iv"}) {
    out.push_back({"[\\p{L}--[a-z]][\\w&&\\d][^\\p{Lu}]", flags});
    out.push_back({"[\\q{abc|d|}--d]", flags});
    out.push_back({"[\\p{RGI_Emoji_Flag_Sequence}&&\\q{\\u{1f1fa}\\u{1f1f8}}]",
        flags});
  }
  // The other dialects go through the same code.
  out.push_back({"(?|(a)|(b))(?1)(*SKIP)c{2,3}+", "", GRX_SYNTAX_PCRE});
  out.push_back({"(?<=a|bc)\\X[[:alpha:]]", "i", GRX_SYNTAX_PERL});
  out.push_back({"\\(a*\\)\\1", "", GRX_SYNTAX_POSIX_BRE});
  out.push_back({"\\v(foo|bar)@<!baz\\zs", "", GRX_SYNTAX_VIM_NFA});
  out.push_back({"[a-z&&[^b]]++", "", GRX_SYNTAX_JAVA});
  // Refused by a limit in the middle of lowering and of generating.
  out.push_back({"(?:a{255}){255}{3}", "", GRX_SYNTAX_PCRE});
  out.push_back({"(?:(?:a{255}b){255}){255}", ""});
  out.push_back({times("(", 300) + times(")", 300), ""});
  return out;
}

struct Poll {
  uint64_t calls = 0;
  uint64_t stop_at = 0;
  uint64_t last = 0;
  uint64_t farthest = 0; ///< The most work between two calls.
};

int poll(void * context, uint64_t work) {
  Poll * self = static_cast<Poll *>(context);
  EXPECT_GT(work, self->last);
  EXPECT_TRUE(!self->stop_at || self->calls < self->stop_at)
      << "asked again after saying stop";
  self->farthest = std::max(self->farthest, work - self->last);
  self->last = work;
  return ++self->calls == self->stop_at;
}

struct Outcome {
  GRX_Result result = GRX_OK;
  GRX_Diag diag = GRX_DIAG_NONE;
  size_t offset = 0;
  size_t length = 0;
  std::string message;
  std::string dump;
  uint64_t work = 0;

  bool operator==(const Outcome & other) const {
    return result == other.result && diag == other.diag
        && offset == other.offset && length == other.length
        && message == other.message && dump == other.dump;
  }
};

uint32_t options_of(const Case & c, bool utf16) {
  uint32_t options = 0;
  EXPECT_EQ(grx_options_parse(c.syntax, c.flags, &options, nullptr), GRX_OK);
  return utf16 && c.syntax == GRX_SYNTAX_ECMASCRIPT
      ? options | (uint32_t)GRX_OPT_UTF16
      : options;
}

Outcome compile(const Case & c, bool utf16, const GRX_CompilePoll * hook,
    const GRX_Allocator * allocator = nullptr, bool polled = true) {
  const GRX_TextView text
      = {c.pattern.data(), c.pattern.size(), GRX_TEXT_UTF8};
  GRX_Error error;
  grx_error_clear(&error);
  GRX_Regex * regex = nullptr;
  Outcome out;
  out.result = polled
      ? grx_regex_compile_polled(&text, c.syntax, options_of(c, utf16),
            nullptr, nullptr, allocator, hook, &out.work, &error, &regex)
      : grx_regex_compile_text(&text, c.syntax, options_of(c, utf16), nullptr,
            nullptr, allocator, &error, &regex);
  out.diag = error.diag;
  out.offset = error.offset;
  out.length = error.length;
  out.message = error.message;
  EXPECT_EQ(regex != nullptr, out.result == GRX_OK);
  if (regex) {
    out.dump = capture_dump([&](FILE * f) { (void)grx_regex_dump(regex, f); });
    grx_regex_free(regex);
  }
  return out;
}

TEST(PolledCompile, GivesTheSameAtEveryInterval) {
  uint64_t asked = 0;
  for (const Case & c : cases()) {
    for (bool utf16 : {false, true}) {
      SCOPED_TRACE(c.pattern.substr(0, 60) + " /" + c.flags);
      Outcome plain = compile(c, utf16, nullptr, nullptr, false);
      Outcome counted = compile(c, utf16, nullptr);
      EXPECT_TRUE(counted == plain);
      for (uint64_t interval : {1u, 7u, 100u, 0u}) {
        Poll state;
        GRX_CompilePoll hook = {poll, &state, interval};
        Outcome polled = compile(c, utf16, &hook);
        EXPECT_TRUE(polled == plain) << "interval " << interval;
        EXPECT_EQ(polled.work, counted.work) << "interval " << interval;
        EXPECT_LE(state.last, polled.work);
        asked += state.calls;
      }
    }
  }
  EXPECT_GT(asked, 100000u);
}

TEST(PolledCompile, StopsWhereverItIsToldToAndLeavesNothing) {
  for (const Case & c : cases()) {
    for (bool utf16 : {false, true}) {
      SCOPED_TRACE(c.pattern.substr(0, 60) + " /" + c.flags);
      Poll free;
      GRX_CompilePoll hook = {poll, &free, 1};
      compile(c, utf16, &hook);
      // Every one of them, until there are so many that a sample has to do.
      uint64_t stride = 1 + free.calls / 150;
      for (uint64_t at = 1; at <= free.calls; at += stride) {
        CountingAllocator allocator;
        Poll state;
        state.stop_at = at;
        hook.context = &state;
        Outcome stopped = compile(c, utf16, &hook, allocator.get());
        ASSERT_EQ(stopped.result, GRX_ERR_LIMIT) << "at " << at;
        ASSERT_EQ(stopped.diag, GRX_DIAG_COMPILE_STOPPED) << "at " << at;
        ASSERT_EQ(stopped.offset, GRX_NPOS);
        ASSERT_EQ(state.calls, at);
        ASSERT_EQ(allocator.live(), 0) << "at " << at;
      }
    }
  }
}

/** Patterns whose compile is long inside the default limits, one per reason. */
std::vector<Case> long_cases() {
  std::vector<Case> out = {
      {times("a", 65536), "i"},
      {times("\\p{L}", 5000), ""},
      {times("[\\p{L}]", 800), "iv"},
      {times("[\\p{L}&&\\p{Lu}]", 400), "iv"},
      {"[" + times("\\p{L}\\p{N}\\P{Lu}", 700) + "]", "iv"},
      {times("\\p{RGI_Emoji}", 5), "iv"},
      {"[\\p{RGI_Emoji}" + times("&&\\p{RGI_Emoji}", 12) + "]", "v"},
      {times("a{64}", 2000), ""},
      {times("(?:ab?){60}", 700), ""},
      {times("(?:a|b)*", 3000), "u"},
      {times("(?<=ab)", 4000), ""},
  };
  std::string names;
  for (int i = 0; i < 900; i++) {
    names += "(?<n" + std::to_string(i) + ">a)";
  }
  out.push_back({names + times("\\k<n899>", 3000), ""});
  out.push_back(
      {"(?:" + times("(?<n>a)|", 900) + "b)" + times("\\k<n>", 200), ""});
  std::string scattered = "[";
  for (int i = 0; i < 4000; i++) {
    char escape[8];
    snprintf(escape, sizeof escape, "\\u%04x", 0x100 + (i * 7919) % 50000);
    scattered += escape;
  }
  out.push_back({scattered + "]", "i"});
  std::string words;
  for (int i = 0; i < 8000; i++) {
    words += "w" + std::to_string(i) + "|";
  }
  out.push_back({words, ""});
  return out;
}

TEST(PolledCompile, IsAskedOftenAndStopsSoonHoweverLongThePattern) {
  // No charge is larger than a class has ranges to be scanned, and once told
  // to stop there is nothing left to do but unwind. A loop that forgot to look
  // would go on charging to its end, which for these is millions.
  constexpr uint64_t kCharge = 1024;
  constexpr uint64_t kUnwind = 2048;
  for (const Case & c : long_cases()) {
    SCOPED_TRACE(c.pattern.substr(0, 40) + " /" + c.flags);
    Poll free;
    GRX_CompilePoll hook = {poll, &free, 0};
    Outcome whole = compile(c, true, &hook);
    EXPECT_GT(whole.work, 100000u) << "not long, so not in this list";
    EXPECT_LE(free.farthest, GRX_COMPILE_POLL_INTERVAL + kCharge);
    for (uint64_t part = 0; part < 24; part++) {
      Poll state;
      state.stop_at = 1 + free.calls * part / 24;
      hook.context = &state;
      Outcome stopped = compile(c, true, &hook);
      ASSERT_EQ(stopped.diag, GRX_DIAG_COMPILE_STOPPED);
      EXPECT_LE(stopped.work - state.last, kUnwind)
          << "stopped at call " << state.stop_at << " of " << free.calls;
    }
  }
}

TEST(PolledCompile, SurvivesRunningOutOfMemoryAtAnyPoint) {
  size_t failures = 0;
  for (const Case & c :
      {Case {"(?<n>a)[\\p{L}--b]{2}\\k<n>", "iv"}, Case {"a|(b)*", ""}}) {
    for (long at = 1;; at++) {
      FailingAllocator allocator(at);
      Poll state;
      GRX_CompilePoll hook = {poll, &state, 5};
      Outcome out = compile(c, true, &hook, allocator.get());
      ASSERT_EQ(allocator.live(), 0) << "at " << at;
      if (!allocator.failed()) {
        EXPECT_EQ(out.result, GRX_OK);
        break;
      }
      if (out.result != GRX_OK) { // One that only saves time may do without.
        ASSERT_EQ(out.result, GRX_ERR_OOM) << "at " << at;
        ASSERT_EQ(out.diag, GRX_DIAG_OUT_OF_MEMORY) << "at " << at;
        failures++;
      }
    }
  }
  EXPECT_GT(failures, 50u);
}

TEST(PolledCompile, AParseAloneCanBePolledToo) {
  const std::string pattern = "(?<n>a)" + times("[b-y]{2}|", 400) + "\\k<n>";
  const GRX_TextView text = {pattern.data(), pattern.size(), GRX_TEXT_UTF8};
  auto parse = [&](const GRX_CompilePoll * hook, uint64_t * work,
                   const GRX_Allocator * allocator, GRX_Error * error,
                   GRX_Pattern ** out) {
    return grx_pattern_parse_polled(&text, GRX_SYNTAX_ECMASCRIPT, GRX_OPT_NONE,
        nullptr, nullptr, allocator, hook, work, error, out);
  };
  auto dump = [](const GRX_Pattern * parsed) {
    return capture_dump([&](FILE * f) { (void)grx_pattern_dump(parsed, f); });
  };

  GRX_Pattern * plain = nullptr;
  ASSERT_EQ(grx_pattern_parse_text(&text, GRX_SYNTAX_ECMASCRIPT, GRX_OPT_NONE,
                nullptr, nullptr, nullptr, nullptr, &plain),
      GRX_OK);
  Poll free;
  GRX_CompilePoll hook = {poll, &free, 50};
  uint64_t work = 0;
  GRX_Pattern * polled = nullptr;
  ASSERT_EQ(parse(&hook, &work, nullptr, nullptr, &polled), GRX_OK);
  EXPECT_EQ(dump(polled), dump(plain));
  EXPECT_GT(work, pattern.size());

  // What it leaves is an ordinary pattern, with no memory of who was asking.
  uint64_t calls = free.calls;
  GRX_Regex * regex = nullptr;
  EXPECT_EQ(
      grx_regex_compile_pattern(polled, nullptr, nullptr, nullptr, &regex),
      GRX_OK);
  EXPECT_EQ(free.calls, calls);
  grx_regex_free(regex);
  grx_pattern_free(polled);
  grx_pattern_free(plain);

  for (uint64_t at = 1; at <= calls; at++) {
    CountingAllocator allocator;
    Poll state;
    state.stop_at = at;
    hook.context = &state;
    GRX_Error error;
    grx_error_clear(&error);
    GRX_Pattern * none = nullptr;
    EXPECT_EQ(
        parse(&hook, &work, allocator.get(), &error, &none), GRX_ERR_LIMIT);
    EXPECT_EQ(error.diag, GRX_DIAG_COMPILE_STOPPED);
    EXPECT_EQ(none, nullptr);
    EXPECT_EQ(allocator.live(), 0);
  }
}

TEST(PolledCompile, AnswersBadArgumentsAndCountsWithoutAPoll) {
  const GRX_TextView text = {"a", 1, GRX_TEXT_UTF8};
  uint64_t work = 99;
  GRX_Regex * regex = nullptr;
  EXPECT_EQ(grx_regex_compile_polled(nullptr, GRX_SYNTAX_ECMASCRIPT, 0, nullptr,
                nullptr, nullptr, nullptr, &work, nullptr, &regex),
      GRX_ERR_INVALID);
  EXPECT_EQ(work, 0u);
  EXPECT_EQ(grx_regex_compile_polled(&text, GRX_SYNTAX_ECMASCRIPT, 0, nullptr,
                nullptr, nullptr, nullptr, &work, nullptr, nullptr),
      GRX_ERR_INVALID);
  // A hook with no function is asked nothing, and the work is counted.
  GRX_CompilePoll nobody = {nullptr, nullptr, 1};
  EXPECT_EQ(grx_regex_compile_polled(&text, GRX_SYNTAX_ECMASCRIPT, 0, nullptr,
                nullptr, nullptr, &nobody, &work, nullptr, &regex),
      GRX_OK);
  EXPECT_GT(work, 0u);
  grx_regex_free(regex);
}

} // namespace

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
