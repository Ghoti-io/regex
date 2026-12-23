/**
 * @file
 *
 * run.h: matching over UTF-16 and Latin-1 in steps.
 *
 * tests/conformance/test_units.cpp asks whether the answers are a JavaScript
 * engine's. This asks about everything a vector cannot say: what is a
 * character, where a search may start, what a step may cost, and what happens
 * to a search that is moved, abandoned, limited or refused memory.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "test_helpers.h"

#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/asan_interface.h>
#define GRX_TEST_ASAN 1
#endif

namespace {

const uint32_t U = GRX_OPT_UTF;

GRX_TextView view(const std::u16string & text) {
  return {text.data(), text.size(), GRX_TEXT_UTF16};
}

GRX_TextView latin1(const std::string & text) {
  return {text.data(), text.size(), GRX_TEXT_LATIN1};
}

/** A compiled pattern and a run of it. */
struct Runner {
  GRX_Regex * regex = nullptr;
  GRX_Run * run = nullptr;
  GRX_Error error;

  explicit Runner(const std::u16string & pattern, uint32_t options = 0,
      const GRX_Limits * limits = nullptr) {
    GRX_TextView source = view(pattern);
    EXPECT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                  options | GRX_OPT_UTF16, nullptr, nullptr, nullptr, &error,
                  &regex),
        GRX_OK)
        << error.message;
    EXPECT_EQ(grx_run_create(regex, limits, nullptr, &run), GRX_OK);
  }
  ~Runner() {
    grx_run_destroy(run);
    grx_regex_free(regex);
  }
  Runner() = default;
  Runner(const Runner &) = delete;
  Runner & operator=(const Runner &) = delete;

  /** The current answer: spans, "nomatch", or a diagnostic. */
  std::string answer(GRX_Result result, GRX_RunStatus status) const {
    const GRX_Match * match = grx_run_match(run);
    if (result != GRX_OK) {
      return std::string("error ") + std::to_string(result) + "/"
          + std::to_string(grx_match_error(match)->diag);
    }
    if (status != GRX_RUN_MATCHED) {
      return status == GRX_RUN_NO_MATCH ? "nomatch" : "more";
    }
    std::string out;
    for (size_t i = 0; i < grx_match_count(match); i++) {
      GRX_Capture capture;
      EXPECT_EQ(grx_match_group(match, i, &capture), GRX_OK);
      out += i ? " " : "";
      out += capture.start == GRX_NPOS
          ? std::string("-")
          : std::to_string(capture.start) + "-" + std::to_string(capture.end);
    }
    return out;
  }

  std::string search(const GRX_TextView & subject, size_t begin = 0,
      uint32_t flags = GRX_RUN_NONE, uint64_t step = GRX_RUN_UNBOUNDED) {
    EXPECT_EQ(grx_run_start(run, begin, flags), GRX_OK);
    GRX_RunStatus status = GRX_RUN_MORE;
    GRX_Result result = GRX_OK;
    while (result == GRX_OK && status == GRX_RUN_MORE) {
      result = grx_run_step(run, &subject, step, &status);
    }
    return answer(result, status);
  }

  std::string search(const std::u16string & subject, size_t begin = 0,
      uint32_t flags = GRX_RUN_NONE, uint64_t step = GRX_RUN_UNBOUNDED) {
    return search(view(subject), begin, flags, step);
  }

  /** Every match, as RegExp.prototype[Symbol.matchAll] finds them. */
  std::vector<std::string> all(
      const GRX_TextView & subject, uint64_t * out_work = nullptr) {
    std::vector<std::string> out;
    uint64_t work = 0;
    for (size_t at = 0; at <= subject.length;) {
      std::string one = search(subject, at);
      work += grx_run_work(run);
      GRX_Capture whole;
      if (grx_match_span(grx_run_match(run), &whole) != GRX_OK
          || whole.start == GRX_NPOS) {
        break;
      }
      out.push_back(one);
      at = whole.end > whole.start || whole.end > at
          ? whole.end
          : grx_regex_next_index(regex, &subject, at);
    }
    if (out_work) {
      *out_work = work;
    }
    return out;
  }
};

std::string narrow(const char16_t * text) {
  std::string out;
  for (; *text; text++) {
    out += static_cast<char>(*text);
  }
  return out;
}

GRX_Limits unlimited() {
  GRX_Limits limits;
  grx_limits_default(&limits);
  limits.max_steps = 0;
  limits.max_backtrack = 0;
  limits.max_match_memory = 0;
  return limits;
}

std::u16string repeat(const std::u16string & text, size_t count) {
  std::u16string out;
  for (size_t i = 0; i < count; i++) {
    out += text;
  }
  return out;
}

} // namespace

// --------------------------------------------------------------------------
// Counts
// --------------------------------------------------------------------------

TEST(RunCounts, NoCountIsTooLargeForASubjectOfCodeUnits) {
  GRX_Limits limits = unlimited();
  limits.max_repeat_count = 0;
  const struct {
    const char16_t * pattern;
    const char16_t * subject;
    const char * expected;
  } rows[] = {
      {u"a{5000000}", u"aaaa", "nomatch"},
      {u"a{9007199254740991}", u"aaaa", "nomatch"},
      {u"a{18446744073709551616,}", u"aaaa", "nomatch"},
      {u"a{0,2147483648}", u"aaab", "0-3"},
      {u"a{0,99999999999999999999}", u"aaab", "0-3"},
      {u"a{2,4294967296}?", u"aaab", "0-2"},
      {u"(?:){4294967294}b", u"ab", "1-2"},
      {u"(){9007199254740991}", u"a", "0-0 0-0"},
      {u"(?=(a)){4294967296}a", u"a", "0-1 0-1"},
      {u"(?:\\b){99999999999999999999}a", u"a", "0-1"},
      {u"(?:ab){0,2147483648}c", u"ababc", "0-5"},
      {u"(a|b){0,2147483648}", u"abab", "0-4 3-4"},
      {u"(a|b){2147483648}", u"abab", "nomatch"},
      {u"((a{1000}){1000}){1000}", u"aaaa", "nomatch"},
  };
  for (const auto & row : rows) {
    SCOPED_TRACE(narrow(row.pattern));
    const std::u16string pattern = row.pattern;
    GRX_TextView source = view(pattern);
    GRX_Regex * regex = nullptr;
    GRX_Run * run = nullptr;
    GRX_Error error;
    ASSERT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                  GRX_OPT_UTF16, nullptr, &limits, nullptr, &error, &regex),
        GRX_OK)
        << error.message;
    ASSERT_EQ(grx_run_create(regex, nullptr, nullptr, &run), GRX_OK);
    Runner runner;
    runner.regex = regex;
    runner.run = run;
    EXPECT_EQ(runner.search(std::u16string(row.subject)), row.expected);
  }
}

TEST(RunCounts, ACountedLoopAnswersAsCopiesWould) {
  const std::u16string a100 = repeat(u"a", 100);
  EXPECT_EQ(Runner(u"^a{70}").search(a100), "0-70");
  EXPECT_EQ(Runner(u"^a{70,80}").search(a100), "0-80");
  EXPECT_EQ(Runner(u"^a{70,80}?").search(a100), "0-70");
  EXPECT_EQ(Runner(u"^a{70,}").search(a100), "0-100");
  EXPECT_EQ(Runner(u"^a{101}").search(a100), "nomatch");
  EXPECT_EQ(Runner(u"^(a{0,70})a{40}$").search(a100), "0-100 0-60");
  EXPECT_EQ(Runner(u"^(?:(a)|b){70}").search(repeat(u"ab", 40)),
      "0-70 -");
  EXPECT_EQ(Runner(u"^((?:x|y){70}z){2}$")
                .search(repeat(repeat(u"xy", 35) + u"z", 2)),
      "0-142 71-142");
  // An optional iteration that takes nothing is refused.
  EXPECT_EQ(Runner(u"^(a*){0,70}b").search(u"aab"), "0-3 0-2");
  EXPECT_EQ(Runner(u"^(a|){0,70}$").search(u"aa"), "0-2 1-2");
  // A lookbehind runs its loop from right to left.
  EXPECT_EQ(Runner(u"(?<=a{70})b").search(a100 + u"b"), "100-101");
}

// --------------------------------------------------------------------------
// What a character is
// --------------------------------------------------------------------------

TEST(RunUnits, WithoutUACharacterIsACodeUnit) {
  const std::u16string face = u"\xD83D\xDE00";
  EXPECT_EQ(Runner(u"^.$").search(face), "nomatch");
  EXPECT_EQ(Runner(u"^..$").search(face), "0-2");
  EXPECT_EQ(Runner(u"\\ud83d").search(face), "0-1");
  EXPECT_EQ(Runner(u"\\ude00").search(face), "1-2");
  EXPECT_EQ(Runner(u"^\\ud83d\\ude00$").search(face), "0-2");
  EXPECT_EQ(Runner(u"(?<=\\ud83d).").search(face), "1-2");
  EXPECT_EQ(Runner(u"[^a]").search(face, 1), "1-2");
  EXPECT_EQ(Runner(u"(.)\\1").search(u"\xD83D\xDE00\xDE00"), "1-3 1-2");
  EXPECT_EQ(Runner(face + u"+").search(u"\xD83D\xDE00\xDE00\xD83D"), "0-3");
  EXPECT_EQ(Runner(u"^[" + face + u"]$").search(face), "nomatch");
  EXPECT_EQ(Runner(u"^[" + face + u"]$").search(u"\xDE00"), "0-1");
  EXPECT_EQ(Runner(u"").all(view(face)),
      (std::vector<std::string> {"0-0", "1-1", "2-2"}));
}

TEST(RunUnits, WithUACharacterIsACodePointAndALoneSurrogateIsOne) {
  const std::u16string face = u"\xD83D\xDE00";
  EXPECT_EQ(Runner(u"^.$", U).search(face), "0-2");
  EXPECT_EQ(Runner(u"\\ud83d", U).search(face), "nomatch");
  EXPECT_EQ(Runner(u"\\ude00", U).search(face), "nomatch");
  EXPECT_EQ(Runner(u"^\\ud83d\\ude00$", U).search(face), "0-2");
  EXPECT_EQ(Runner(u"\\ud83d", U).search(u"a\xD83D" u"b"), "1-2");
  EXPECT_EQ(Runner(u"\\ude00", U).search(u"\xDE00\xD83D"), "0-1");
  EXPECT_EQ(Runner(u"^...$", U).search(u"\xDE00\xD83D\xD83D\xDE00"), "0-4");
  EXPECT_EQ(Runner(u"\xD83D", U).search(u"\xD83D\xD83D\xDE00"), "0-1");
  EXPECT_EQ(Runner(u"(?<=^.)a", U).search(face + u"a"), "2-3");
  // Half of a pair is not what a lone half captured.
  EXPECT_EQ(Runner(u"^(\\ud83d)a\\1", U).search(u"\xD83D" u"a\xD83D\xDE00"),
      "nomatch");
  EXPECT_EQ(Runner(u"(?<=\\1a(\\ude00))$", U).search(face + u"a\xDE00"),
      "nomatch");
  EXPECT_EQ(Runner(u"(?<=\\1a(\\ude00))$", U).search(u"\xDE00" u"a\xDE00"),
      "3-3 2-3");
  EXPECT_EQ(Runner(u"", U).all(view(face)),
      (std::vector<std::string> {"0-0", "2-2"}));
}

TEST(RunUnits, ALoneSurrogateAtEveryPositionIsMatchedThere) {
  for (char16_t half : {u'\xD800', u'\xDBFF', u'\xDC00', u'\xDFFF'}) {
    for (size_t at = 0; at < 40; at++) {
      std::u16string subject(40, u'x');
      subject[at] = half;
      std::string want = std::to_string(at) + "-" + std::to_string(at + 1);
      EXPECT_EQ(Runner(u"[\\ud800-\\udfff]").search(subject), want);
      EXPECT_EQ(Runner(u"[\\ud800-\\udfff]", U).search(subject), want);
      EXPECT_EQ(Runner(u"\\p{Cs}", U).search(subject), want);
      EXPECT_EQ(Runner(std::u16string(1, half)).search(subject), want);
      EXPECT_EQ(Runner(u"[^x]", U).search(subject), want);
    }
  }
}

TEST(RunUnits, ASearchFindsAnAstralCharacterWhereverItIs) {
  // The scan looks at units, and the character is known by its first.
  for (const char16_t * pattern : {u"\xD83D\xDE00", u"[\\u{1F600}-\\u{1F602}]",
           u"\\p{Emoji}", u"[^a]", u"(?:\\u{1F600}|b)", u"[\\u{10000}-\\u{10FFFF}]"}) {
    Runner r(pattern, U);
    for (size_t at = 0; at < 40; at++) {
      std::u16string subject
          = std::u16string(at, u'a') + u"\xD83D\xDE00" + u"aa";
      EXPECT_EQ(r.search(subject),
          std::to_string(at) + "-" + std::to_string(at + 2));
    }
  }
}

TEST(RunUnits, ALoopDoesNotStopBetweenTheHalvesOfAPair) {
  // What follows the loop is a lone half, which the pair's halves are not.
  const std::u16string text = u"a\xD83D\xDE00\xD83D\xDE00";
  EXPECT_EQ(Runner(u"^.*\\ude00", U).search(text), "nomatch");
  EXPECT_EQ(Runner(u"^.*\\ud83d", U).search(text), "nomatch");
  EXPECT_EQ(Runner(u"^.*\\ude00", U).search(text + u"\xDE00"), "0-6");
  EXPECT_EQ(Runner(u"^.*\\ude00").search(text), "0-5");
}

TEST(RunUnits, ThePatternMayComeAsUtf8) {
  std::string pattern = "\U0001F600+\u00E9";
  GRX_TextView source = {pattern.data(), pattern.size(), GRX_TEXT_UTF8};
  std::u16string subject = u"\xD83D\xDE00\xDE00\u00E9";
  for (uint32_t options : {0u, U}) {
    GRX_Regex * regex = nullptr;
    ASSERT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                  options | GRX_OPT_UTF16, nullptr, nullptr, nullptr, nullptr,
                  &regex),
        GRX_OK);
    GRX_Run * run = nullptr;
    ASSERT_EQ(grx_run_create(regex, nullptr, nullptr, &run), GRX_OK);
    ASSERT_EQ(grx_run_start(run, 0, GRX_RUN_NONE), GRX_OK);
    GRX_TextView text = view(subject);
    GRX_RunStatus status;
    ASSERT_EQ(grx_run_step(run, &text, GRX_RUN_UNBOUNDED, &status), GRX_OK);
    EXPECT_EQ(status, options ? GRX_RUN_NO_MATCH : GRX_RUN_MATCHED);
    grx_run_destroy(run);
    grx_regex_free(regex);
  }

  // A pair in UTF-8 spelled as two characters, and a stray byte.
  for (std::string bad : {"ab\xED\xA0\xBD\xED\xB8\x80", "ab\xFF"}) {
    GRX_TextView text = {bad.data(), bad.size(), GRX_TEXT_UTF8};
    GRX_Regex * regex = nullptr;
    GRX_Error error;
    EXPECT_EQ(grx_regex_compile_text(&text, GRX_SYNTAX_ECMASCRIPT,
                  GRX_OPT_UTF16, nullptr, nullptr, nullptr, &error, &regex),
        GRX_ERR_SYNTAX);
    EXPECT_EQ(error.diag, GRX_DIAG_INVALID_UTF8_IN_PATTERN);
    EXPECT_EQ(error.offset, 2u);
  }
}

TEST(RunUnits, AnErrorPastASplitCharacterIsWhereItWasWritten) {
  std::u16string pattern = u"\xD83D\xDE00\u20AC(";
  GRX_TextView source = view(pattern);
  GRX_Regex * regex = nullptr;
  GRX_Error error;
  EXPECT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                GRX_OPT_UTF16, nullptr, nullptr, nullptr, &error, &regex),
      GRX_ERR_SYNTAX);
  EXPECT_EQ(error.offset, 3u);

  // And one that begins at the second half: a range whose ends are reversed.
  pattern = u"[\xD83D\xDE00-a]";
  source = view(pattern);
  EXPECT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                GRX_OPT_UTF16, nullptr, nullptr, nullptr, &error, &regex),
      GRX_ERR_SYNTAX);
  EXPECT_EQ(error.offset, 2u) << error.message;
  EXPECT_EQ(error.offset + error.length, 5u);
}

TEST(RunUnits, AGroupNameMayHoldAnAstralLetterInEitherMode) {
  for (uint32_t options : {0u, U}) {
    Runner r(u"(?<\xD835\xDC9C>a)\\k<\xD835\xDC9C>", options);
    EXPECT_EQ(r.search(u"aa"), "0-2 0-1");
    size_t index = 0;
    EXPECT_EQ(grx_regex_capture_index(r.regex, "\U0001D49C", &index),
        GRX_OK);
    EXPECT_EQ(index, 1u);
  }
}

TEST(RunUnits, TheFactsAreInUnits) {
  GRX_Facts facts;
  Runner a(u"\u20AC{3}");
  grx_facts_init(&facts);
  ASSERT_EQ(grx_regex_facts(a.regex, &facts), GRX_OK);
  EXPECT_EQ(facts.min_length, 3u);
  EXPECT_EQ(facts.max_length, 3u);
  Runner b(u"\xD83D\xDE00.", U);
  grx_facts_init(&facts);
  ASSERT_EQ(grx_regex_facts(b.regex, &facts), GRX_OK);
  EXPECT_EQ(facts.min_length, 3u);
  EXPECT_EQ(facts.max_length, 4u);
}

// --------------------------------------------------------------------------
// Where a search starts
// --------------------------------------------------------------------------

TEST(RunStart, InsideAPairWithUTheCharacterIsTheOneItIsIn) {
  const std::u16string text = u"\xD83D\xDE00" u"a";
  // The match is reported from the offset asked for; its groups are not moved.
  EXPECT_EQ(Runner(u"(.)", U).search(text, 1), "1-2 0-2");
  EXPECT_EQ(Runner(u"(.)", U).search(text, 1, GRX_RUN_ANCHORED), "1-2 0-2");
  EXPECT_EQ(Runner(u"\\ude00", U).search(text, 1), "nomatch");
  EXPECT_EQ(Runner(u"", U).search(text, 1), "1-1");
  EXPECT_EQ(Runner(u"(?=(.))", U).search(text, 1), "1-1 0-2");
  EXPECT_EQ(Runner(u"^", U).search(text, 1), "1-1");
  // Failing there goes on to the next character, and not back over this one.
  EXPECT_EQ(Runner(u"a", U).search(text, 1), "2-3");
  EXPECT_EQ(Runner(u"a", U).search(text, 1, GRX_RUN_ANCHORED), "nomatch");
  // Without `u` there is no pair to be inside.
  EXPECT_EQ(Runner(u"(.)").search(text, 1), "1-2 1-2");
  EXPECT_EQ(Runner(u"^").search(text, 1), "nomatch");
}

TEST(RunStart, NextIndexStepsOverAPairOnlyWithU) {
  Runner unit(u"a");
  Runner point(u"a", U);
  std::u16string text = u"\xD83D\xDE00\xD83D";
  GRX_TextView subject = view(text);
  EXPECT_EQ(grx_regex_next_index(unit.regex, &subject, 0), 1u);
  EXPECT_EQ(grx_regex_next_index(point.regex, &subject, 0), 2u);
  EXPECT_EQ(grx_regex_next_index(point.regex, &subject, 1), 2u);
  EXPECT_EQ(grx_regex_next_index(point.regex, &subject, 2), 3u);
  EXPECT_EQ(grx_regex_next_index(point.regex, &subject, 3), 4u);
  EXPECT_EQ(grx_regex_next_index(nullptr, &subject, 0), 1u);
  EXPECT_EQ(grx_regex_next_index(point.regex, nullptr, 0), 1u);
}

TEST(RunStart, AnchoredTriesTheOffsetAlone) {
  EXPECT_EQ(Runner(u"b").search(u"abb", 0, GRX_RUN_ANCHORED), "nomatch");
  EXPECT_EQ(Runner(u"b").search(u"abb", 1, GRX_RUN_ANCHORED), "1-2");
  EXPECT_EQ(Runner(u"b", GRX_OPT_ANCHORED).search(u"abb"), "nomatch");
  EXPECT_EQ(Runner(u"^b", GRX_OPT_MULTILINE).search(u"a\nb", 1), "2-3");
  EXPECT_EQ(Runner(u"$").search(u"abb", 3), "3-3");
}

// --------------------------------------------------------------------------
// Constructs the vectors have few of, or none
// --------------------------------------------------------------------------

TEST(RunMachine, ALongListOfGroupsWithOneNameIsLookedThrough) {
  std::u16string pattern = u"^(?:";
  std::string want;
  for (int i = 0; i < 40; i++) {
    pattern += i ? u"|" : u"";
    pattern += u"(?<n>" + std::u16string(1, char16_t(0x4E00 + i)) + u")";
  }
  pattern += u")\\k<n>$";
  Runner r(pattern);
  for (size_t i = 0; i < 40; i++) {
    std::u16string subject(2, char16_t(0x4E00 + i));
    std::string whole = r.search(subject);
    EXPECT_EQ(whole.substr(0, 3), "0-2");
    uint64_t work = grx_run_work(r.run);
    EXPECT_EQ(r.search(subject, 0, GRX_RUN_NONE, 1), whole);
    EXPECT_EQ(grx_run_work(r.run), work);
    GRX_Capture capture;
    ASSERT_EQ(grx_match_group_named(
                  grx_run_match(r.run), "n", &capture),
        GRX_OK);
    EXPECT_EQ(capture.start, 0u);
    EXPECT_EQ(capture.end, 1u);
    EXPECT_EQ(r.search(subject + u"x"), "nomatch");
  }
}

TEST(RunMachine, ALoopOverManyGroupsUnsetsThemAll) {
  // Sixty-four slots a pass, which is more than one unit of work unsets.
  std::u16string pattern = u"^(?:";
  for (int i = 0; i < 32; i++) {
    pattern += u"(" + std::u16string(1, char16_t(0x4E00 + i)) + u")?";
  }
  pattern += u"z)*$";
  Runner r(pattern);
  std::u16string all;
  for (int i = 0; i < 32; i++) {
    all += char16_t(0x4E00 + i);
  }
  std::string want = "0-34";
  for (int i = 0; i < 32; i++) {
    want += " -";
  }
  EXPECT_EQ(r.search(all + u"zz"), want);
  uint64_t work = grx_run_work(r.run);
  EXPECT_EQ(r.search(all + u"zz", 0, GRX_RUN_NONE, 1), want);
  EXPECT_EQ(grx_run_work(r.run), work);
  // And puts them back when the second pass turns out not to be wanted.
  Runner back(pattern.substr(0, pattern.size() - 1) + u"!");
  std::string kept = back.search(all + u"z!z");
  EXPECT_EQ(kept.substr(0, 8), "0-34 0-1");
  EXPECT_EQ(kept.find('-', kept.size() - 1), std::string::npos) << kept;
}

TEST(RunMachine, ALoopGivesBackToWhateverFollowsIt) {
  EXPECT_EQ(Runner(u"^a*ab").search(u"aaaaab"), "0-6");
  EXPECT_EQ(Runner(u"^.*x(.*)y").search(repeat(u"xy", 30)), "0-60 59-59");
  EXPECT_EQ(Runner(u"^[^b]*b").search(repeat(u"a", 100) + u"b"), "0-101");
  EXPECT_EQ(Runner(u"^.*(..)$", U).search(repeat(u"\xD83D\xDE00", 40)),
      "0-80 76-80");
  EXPECT_EQ(Runner(u"^.*a", U).search(u"a" + repeat(u"\xD83D\xDE00", 40)),
      "0-1");
  EXPECT_EQ(Runner(u"^.*?a").search(repeat(u"b", 40) + u"aa"), "0-41");
  EXPECT_EQ(Runner(u"^(?:a?)*?b").search(u"aab"), "0-3");
}

TEST(RunMachine, AnAssertionKeepsItsGroupsAndForgetsItsChoices) {
  EXPECT_EQ(Runner(u"(?=(a+))a*b\\1").search(u"baaabac"), "3-6 3-4");
  EXPECT_EQ(Runner(u"(?!(a)b)\\1a").search(u"abac"), "2-3 -");
  EXPECT_EQ(Runner(u"(?<=(\\d+)(\\d+))$").search(u"1053"), "4-4 0-1 1-4");
  EXPECT_EQ(Runner(u"(?<!(^|[ab]))\\w{2}").search(u"abcdef"), "3-5 -");
  EXPECT_EQ(Runner(u"(?=(?:(a)|b)(?!c))..").search(u"acbd"), "2-4 -");
  EXPECT_EQ(
      Runner(u"\u212A\\1(k)?", GRX_OPT_CASELESS | U).search(u"kK"), "0-2 1-2");
}

// --------------------------------------------------------------------------
// Steps
// --------------------------------------------------------------------------

TEST(RunSteps, TheTextMayMoveAndChangeWidthBetweenSteps) {
  Runner r(u"(x+x+)+y|(\\w+)\\s\\2$");
  std::string narrow = "xxxxxxxxxxx one two two";
  std::u16string wide(narrow.begin(), narrow.end());
  std::string want = r.search(wide);
  uint64_t work = grx_run_work(r.run);
  EXPECT_EQ(want, "16-23 - 16-19");

  ASSERT_EQ(grx_run_start(r.run, 0, GRX_RUN_NONE), GRX_OK);
  GRX_RunStatus status = GRX_RUN_MORE;
  size_t steps = 0;
  while (status == GRX_RUN_MORE) {
    // Every copy is gone, and scribbled over, before the next step.
    if (steps % 2) {
      std::vector<char16_t> copy(wide.begin(), wide.end());
      GRX_TextView text = {copy.data(), copy.size(), GRX_TEXT_UTF16};
      ASSERT_EQ(grx_run_step(r.run, &text, 3, &status), GRX_OK);
      copy.assign(copy.size(), u'?');
    }
    else {
      std::vector<char> copy(narrow.begin(), narrow.end());
      GRX_TextView text = {copy.data(), copy.size(), GRX_TEXT_LATIN1};
      ASSERT_EQ(grx_run_step(r.run, &text, 3, &status), GRX_OK);
      copy.assign(copy.size(), '?');
    }
    steps++;
  }
  EXPECT_EQ(r.answer(GRX_OK, status), want);
  EXPECT_EQ(grx_run_work(r.run), work);
  EXPECT_GT(steps, 100u);
}

TEST(RunSteps, AnAbandonedSearchLeavesNothingBehind) {
  const std::u16string subject = u"aaaaaaaaaaaaaaaaaaaa!";
  Runner fresh(u"(a+)+$|(?=(a))(a)!");
  std::string want = fresh.search(subject);
  uint64_t work = grx_run_work(fresh.run);
  GRX_TextView text = view(subject);
  Runner r(u"(a+)+$|(?=(a))(a)!");
  for (uint64_t stop = 0; stop < 400; stop++) {
    ASSERT_EQ(grx_run_start(r.run, 0, GRX_RUN_NONE), GRX_OK);
    GRX_RunStatus status;
    ASSERT_EQ(grx_run_step(r.run, &text, stop, &status), GRX_OK);
    ASSERT_EQ(status, GRX_RUN_MORE);
    ASSERT_EQ(grx_run_work(r.run), stop);
    GRX_Capture whole;
    EXPECT_NE(grx_match_span(grx_run_match(r.run), &whole) == GRX_OK
            && whole.start != GRX_NPOS,
        true);
  }
  EXPECT_EQ(r.search(subject), want);
  EXPECT_EQ(grx_run_work(r.run), work);
}

TEST(RunSteps, AFinishedSearchRepeatsItsAnswer) {
  Runner r(u"b");
  std::u16string subject = u"ab";
  EXPECT_EQ(r.search(subject), "1-2");
  uint64_t work = grx_run_work(r.run);
  GRX_TextView text = view(subject);
  GRX_RunStatus status = GRX_RUN_MORE;
  EXPECT_EQ(grx_run_step(r.run, &text, 100, &status), GRX_OK);
  EXPECT_EQ(status, GRX_RUN_MATCHED);
  EXPECT_EQ(grx_run_work(r.run), work);
}

TEST(RunSteps, ScansLoopsAndComparisonsAreAllCharged) {
  const size_t size = 160000;
  struct {
    const char16_t * pattern;
    uint32_t options;
    std::u16string subject;
    uint64_t least;
  } cases[] = {
      // A scan for a unit, in both ways of doing it, and a loop.
      {u"b", 0, std::u16string(size, u'a'), size / 16},
      {u"[bc]", 0, std::u16string(size, u'a'), size / 16},
      {u"^a*", 0, std::u16string(size, u'a'), size / 16},
      // A loop giving characters back, to a literal it never finds.
      {u"^a*b|^c", 0, std::u16string(size, u'a'), size / 8},
      // A scan ahead for a unit that is not there, and one that is.
      {u"^.*?b", 0, std::u16string(size, u'a'), size / 16},
      {u"a.*?b", 0, std::u16string(size, u'a') + u"b", size / 16},
      {u"^a*\u0416", 0, std::u16string(size, u'a'), size / 16},
      // A backreference, exact and folded, forwards and backwards.
      {u"^(a*)b\\1$", 0,
          std::u16string(size / 2, u'a') + u"b"
              + std::u16string(size / 2, u'a'),
          size / 16},
      {u"^(a*)b\\1$", GRX_OPT_CASELESS,
          std::u16string(size / 2, u'a') + u"b"
              + std::u16string(size / 2, u'A'),
          size / 2},
      {u"$(?<=^\\1b(a*))", 0,
          std::u16string(size / 2, u'a') + u"b"
              + std::u16string(size / 2, u'a'),
          size / 16},
  };
  GRX_Limits limits = unlimited();
  for (const auto & c : cases) {
    Runner r(c.pattern, c.options, &limits);
    std::string want = r.search(c.subject);
    uint64_t work = grx_run_work(r.run);
    EXPECT_GE(work, c.least);
    EXPECT_EQ(grx_match_steps(grx_run_match(r.run)), work);

    std::string narrow(c.subject.begin(), c.subject.end());
    EXPECT_EQ(r.search(latin1(narrow)), want);
    EXPECT_EQ(grx_run_work(r.run), work) << "Latin-1 costs something else";
    EXPECT_EQ(r.search(latin1(narrow), 0, GRX_RUN_NONE, 5), want);
    EXPECT_EQ(grx_run_work(r.run), work) << "steps cost something else";
    EXPECT_EQ(r.search(c.subject, 0, GRX_RUN_NONE, 1), want);
    EXPECT_EQ(grx_run_work(r.run), work) << "steps cost something else";
  }
}

TEST(RunSteps, ACharacterThatEveryMatchNeedsIsLookedForFirst) {
  // Without one ahead there is nothing to try, which costs a scan and not the
  // attempt, or the attempt from each position, that would have found out.
  size_t size = 1 << 14;
  GRX_Limits limits = unlimited();
  limits.max_steps = 1 << 20; // One of them would otherwise never end.
  std::u16string text(size, u'a');
  for (const char16_t * pattern :
      {u"^.*?Z", u"a.*?Z", u"(a+)+Z", u"(?:a|a)*?Z\\w?", u"a.*\u0416",
          u"(?=a)(a*)\\1Zb?"}) {
    Runner r(pattern, 0, &limits);
    EXPECT_EQ(r.search(text), "nomatch");
    EXPECT_LE(grx_run_work(r.run), size / 16 + 64);
    // Where it is there the search is the search it was.
    EXPECT_EQ(r.search(std::u16string(u"aaaaZ\u0416")).substr(0, 2), "0-");
  }
}

TEST(RunSteps, ACharacterThatSomeMatchesDoNotNeedRulesNothingOut) {
  struct {
    const char16_t * pattern;
    uint32_t options;
    const char16_t * subject;
    const char * want;
  } cases[] = {
      {u"a|Z", 0, u"xa", "1-2"}, {u"aZ?", 0, u"xa", "1-2"},
      {u"a(?:Z|b)", 0, u"xab", "1-3"}, {u"a(?:bZ)*", 0, u"xab", "1-2"},
      {u"a(?!Z)b*", 0, u"xab", "1-3"}, {u"(?<!Z)ab", 0, u"xab", "1-3"},
      {u"a(?:(?=Z)|b)", 0, u"xab", "1-3"},
      {u"aZ", GRX_OPT_CASELESS, u"xaz", "1-3"},
      // Needed, but behind the match and not in what is left of the text.
      {u"(?<=Z)ab", 0, u"Zab", "1-3"},
      // An astral character is not one unit, and half of one is not a match.
      {u"a\\u{1F600}", U, u"xa\xD83D\xDE00", "1-4"},
      {u"a\\uD83D", 0, u"xa\xD83D\xDE00", "1-3"},
      {u"a\\uD83D", U, u"xa\xD83D\xDE00", "nomatch"},
  };
  for (const auto & c : cases) {
    Runner r(c.pattern, c.options);
    EXPECT_EQ(r.search(std::u16string(c.subject)), c.want)
        << "case " << (&c - cases);
  }
}

TEST(RunSteps, ManyShortSearchesOfALongTextDoNotEachReadItAll) {
  // A tokenizer: sticky, at every offset, for something that needs a character
  // far away or nowhere. And every match of a pattern that needs one.
  std::u16string text = repeat(u"ab ", 4000);
  GRX_TextView subject = view(text);
  uint64_t work = 0;
  Runner first(u"b.*?Z");
  for (size_t at = 0; at < 200; at++) {
    first.search(subject, at, GRX_RUN_ANCHORED, GRX_RUN_UNBOUNDED);
    work += at % 3 == 1 ? 0 : grx_run_work(first.run);
  }
  EXPECT_LE(work, 200u * 8) << "a position it cannot begin at costs little";

  Runner near(u"b(?: ab){40}Z");
  work = 0;
  for (size_t at = 0; at < 200; at++) {
    near.search(subject, at, GRX_RUN_ANCHORED, GRX_RUN_UNBOUNDED);
    work += grx_run_work(near.run);
  }
  EXPECT_LE(work, 200u * 100) << "a sticky search does not look past itself";

  Runner words(u"a.*?b");
  EXPECT_EQ(words.all(subject, &work).size(), 4000u);
  EXPECT_LE(work, 4000u * 16);
}

TEST(RunSteps, EveryMatchOfALongTextCostsInProportionToIt) {
  // Offsets are never converted, so nothing is read again for each match.
  struct {
    const char16_t * pattern;
    uint32_t options;
  } cases[] = {{u"\u00E9", 0}, {u"\\w+", U}, {u"(?:)", U},
      {u"(?<=(.))(.)", U}, {u"[a-z]?", 0}};
  for (const auto & c : cases) {
    Runner r(c.pattern, c.options);
    uint64_t work[2] = {0, 0};
    size_t matches[2] = {0, 0};
    for (size_t i = 0; i < 2; i++) {
      std::u16string subject = repeat(u"ab \u00E9\xD83D\xDE00", 500u << i);
      GRX_TextView text = view(subject);
      matches[i] = r.all(text, &work[i]).size();
    }
    EXPECT_GT(matches[0], 499u);
    EXPECT_GE(matches[1], 2 * matches[0] - 2);
    EXPECT_LE(work[1], 2 * work[0] + 16);
  }
}

// --------------------------------------------------------------------------
// Limits, refusals and memory
// --------------------------------------------------------------------------

TEST(RunLimits, EachOneEndsTheSearchAndItStaysEnded) {
  const std::u16string subject = std::u16string(30, u'a') + u"!";
  GRX_TextView text = view(subject);
  struct {
    size_t GRX_Limits::* limit;
    size_t value;
    GRX_Diag diag;
  } cases[] = {
      {&GRX_Limits::max_steps, 5000, GRX_DIAG_LIMIT_STEPS},
      {&GRX_Limits::max_backtrack, 10, GRX_DIAG_LIMIT_BACKTRACK},
      {&GRX_Limits::max_match_memory, 2000, GRX_DIAG_LIMIT_MATCH_MEMORY},
      {&GRX_Limits::max_subject_length, 30, GRX_DIAG_LIMIT_SUBJECT_LENGTH},
  };
  for (const auto & c : cases) {
    GRX_Limits limits = unlimited();
    limits.*c.limit = c.value;
    Runner r(u"(?:(a)|a)+$", 0, &limits);
    std::string want = "error " + std::to_string(GRX_ERR_LIMIT) + "/"
        + std::to_string(c.diag);
    EXPECT_EQ(r.search(subject), want);
    uint64_t work = grx_run_work(r.run);
    EXPECT_EQ(r.search(subject, 0, GRX_RUN_NONE, 1), want);
    EXPECT_EQ(grx_run_work(r.run), work);
    GRX_RunStatus status;
    EXPECT_EQ(grx_run_step(r.run, &text, 100, &status), GRX_ERR_LIMIT);
    EXPECT_EQ(grx_run_work(r.run), work);
    // It is the search that is over, and not the run.
    EXPECT_EQ(r.search(u"a"), "0-1 0-1");
  }
}

TEST(RunLimits, TheMemoryLimitDoesNotRememberTheLastSearch) {
  // One arm needs choices and no trail to speak of, the other a trail.
  const std::u16string pattern = u"^(?:(?:a|aa)*!|(?:c(d)|c(e))*!)";
  const std::u16string first = repeat(u"a", 1500) + u"!";
  const std::u16string second = repeat(u"cd", 600) + u"!";
  bool refused = false;
  bool allowed = false;
  for (size_t bytes = 1000; bytes < 200000; bytes += bytes / 7) {
    GRX_Limits limits = unlimited();
    limits.max_match_memory = bytes;
    std::string want = Runner(pattern, 0, &limits).search(second);
    refused = refused || want.compare(0, 5, "error") == 0;
    allowed = allowed || want.compare(0, 5, "error") != 0;
    Runner used(pattern, 0, &limits);
    used.search(first);
    EXPECT_EQ(used.search(second), want) << bytes;
    used.search(first);
    EXPECT_EQ(used.search(second), want) << bytes;
  }
  EXPECT_TRUE(refused);
  EXPECT_TRUE(allowed);
}

TEST(RunLimits, AStepLimitIsExactlyTheWork) {
  Runner free(u"(a+)+b");
  const std::u16string subject = u"aaaaaaaab";
  std::string want = free.search(subject);
  GRX_Limits limits = unlimited();
  limits.max_steps = static_cast<size_t>(grx_run_work(free.run));
  EXPECT_EQ(Runner(u"(a+)+b", 0, &limits).search(subject), want);
  limits.max_steps--;
  EXPECT_NE(Runner(u"(a+)+b", 0, &limits).search(subject), want);

  // And finding nothing with the last of it is an answer, not a refusal.
  Runner none(u"(a+)+c");
  EXPECT_EQ(none.search(subject), "nomatch");
  limits.max_steps = static_cast<size_t>(grx_run_work(none.run));
  EXPECT_EQ(Runner(u"(a+)+c", 0, &limits).search(subject), "nomatch");
}

TEST(RunLimits, WhatARunHoldsIsWithinTheMemoryLimit) {
  // The stacks of one search are kept for the next, which may want the other
  // one: what is held has to stay under the limit, and not each search's use.
  struct Meter {
    GRX_Allocator vtable {};
    std::map<void *, size_t> sizes;
    size_t live = 0;
    size_t peak = 0;
  } meter;
  meter.vtable.ctx = &meter;
  meter.vtable.malloc_fn = [](void * ctx, size_t size) -> void * {
    auto * self = static_cast<Meter *>(ctx);
    void * block = std::malloc(size ? size : 1);
    self->sizes[block] = size;
    self->live += size;
    self->peak = self->live > self->peak ? self->live : self->peak;
    return block;
  };
  meter.vtable.calloc_fn = [](void * ctx, size_t count, size_t size) -> void * {
    auto * self = static_cast<Meter *>(ctx);
    void * block = self->vtable.malloc_fn(ctx, count * size);
    std::memset(block, 0, count * size);
    return block;
  };
  meter.vtable.realloc_fn = [](void *, void *, size_t) -> void * {
    ADD_FAILURE() << "a run does not move its storage";
    return nullptr;
  };
  meter.vtable.free_fn = [](void * ctx, void * block) {
    auto * self = static_cast<Meter *>(ctx);
    if (block) {
      self->live -= self->sizes.at(block);
      self->sizes.erase(block);
      std::free(block);
    }
  };

  Runner compiled(u"^(?:(?:a|aa)*!|(?:c(d)|c(e))*!)");
  GRX_Limits limits = unlimited();
  limits.max_match_memory = 60000;
  GRX_Run * run = nullptr;
  ASSERT_EQ(grx_run_create(compiled.regex, &limits, &meter.vtable, &run),
      GRX_OK);
  const size_t fixed = meter.live;
  for (const std::u16string & subject : {repeat(u"a", 1500) + u"!",
           repeat(u"cd", 600) + u"!", repeat(u"a", 1500) + u"!"}) {
    GRX_TextView text = view(subject);
    GRX_RunStatus status;
    ASSERT_EQ(grx_run_start(run, 0, GRX_RUN_NONE), GRX_OK);
    ASSERT_EQ(grx_run_step(run, &text, GRX_RUN_UNBOUNDED, &status), GRX_OK);
    EXPECT_GT(meter.live, fixed + limits.max_match_memory / 2);
  }
  EXPECT_LE(meter.peak, fixed + limits.max_match_memory);
  grx_run_destroy(run);
  EXPECT_EQ(meter.live, 0u);
}

TEST(RunRefusals, EachRegexIsForOneKindOfSearch) {
  int matched = 7;
  GRX_Regex * bytes = nullptr;
  ASSERT_EQ(grx_regex_compile("a", GRX_SYNTAX_ECMASCRIPT, 0, &bytes),
      GRX_OK);
  GRX_Run * run = nullptr;
  EXPECT_EQ(grx_run_create(bytes, nullptr, nullptr, &run),
      GRX_ERR_UNSUPPORTED);
  EXPECT_EQ(run, nullptr);
  grx_regex_free(bytes);

  Runner r(u"a");
  GRX_Match * match = nullptr;
  ASSERT_EQ(grx_match_create(r.regex, nullptr, &match), GRX_OK);
  for (GRX_Engine engine : {GRX_ENGINE_AUTO, GRX_ENGINE_PIKE,
           GRX_ENGINE_BACKTRACK, GRX_ENGINE_BITSTATE, GRX_ENGINE_DFA}) {
    EXPECT_EQ(grx_regex_search(
                  r.regex, "a", 1, 0, engine, nullptr, match, &matched),
        GRX_ERR_UNSUPPORTED);
    EXPECT_EQ(grx_match_error(match)->diag, GRX_DIAG_OPTION_NOT_SUPPORTED);
    EXPECT_EQ(matched, 0);
  }
  EXPECT_EQ(grx_regex_match(r.regex, "a", 1, 0, GRX_ENGINE_AUTO, nullptr,
                match, &matched),
      GRX_ERR_UNSUPPORTED);
  grx_match_destroy(match);
}

TEST(RunRefusals, OnlyEcmascriptRunsOverUtf16) {
  for (int syntax = 0; syntax < GRX_SYNTAX_COUNT; syntax++) {
    GRX_Regex * regex = nullptr;
    GRX_Error error;
    GRX_Result result = grx_regex_compile_with_allocator("a", 1,
        static_cast<GRX_Syntax>(syntax), GRX_OPT_UTF16, nullptr, nullptr,
        &error, &regex);
    if (syntax == GRX_SYNTAX_ECMASCRIPT) {
      EXPECT_EQ(result, GRX_OK);
    }
    else {
      EXPECT_EQ(result, GRX_ERR_UNSUPPORTED) << syntax;
      EXPECT_EQ(error.diag, GRX_DIAG_OPTION_NOT_SUPPORTED) << syntax;
    }
    grx_regex_free(regex);
  }
}

TEST(RunRefusals, AMisusedRunSaysSo) {
  Runner r(u"a");
  std::u16string subject = u"xxa";
  GRX_TextView text = view(subject);
  GRX_RunStatus status;
  EXPECT_EQ(grx_run_step(r.run, &text, 1, &status), GRX_ERR_INVALID)
      << "never started";
  EXPECT_EQ(grx_run_start(r.run, 0, 2), GRX_ERR_INVALID);
  EXPECT_EQ(grx_run_start(nullptr, 0, 0), GRX_ERR_INVALID);
  ASSERT_EQ(grx_run_start(r.run, 4, GRX_RUN_NONE), GRX_OK);
  EXPECT_EQ(grx_run_step(r.run, &text, 1, &status), GRX_ERR_INVALID);
  ASSERT_EQ(grx_run_start(r.run, 0, GRX_RUN_NONE), GRX_OK);
  EXPECT_EQ(grx_run_step(r.run, &text, 0, &status), GRX_OK);
  EXPECT_EQ(status, GRX_RUN_MORE);
  GRX_TextView shorter = {subject.data(), 2, GRX_TEXT_UTF16};
  EXPECT_EQ(grx_run_step(r.run, &shorter, 1, &status), GRX_ERR_INVALID);
  GRX_TextView utf8 = {"xxa", 3, GRX_TEXT_UTF8};
  EXPECT_EQ(grx_run_step(r.run, &utf8, 1, &status), GRX_ERR_INVALID);
  GRX_TextView none = {nullptr, 3, GRX_TEXT_UTF16};
  EXPECT_EQ(grx_run_step(r.run, &none, 1, &status), GRX_ERR_INVALID);
  // None of which disturbed it.
  EXPECT_EQ(grx_run_step(r.run, &text, 100, &status), GRX_OK);
  EXPECT_EQ(status, GRX_RUN_MATCHED);

  GRX_TextView empty = {nullptr, 0, GRX_TEXT_UTF16};
  EXPECT_EQ(Runner(u"^$").search(empty), "0-0");
  EXPECT_EQ(grx_run_work(nullptr), 0u);
  EXPECT_EQ(grx_run_match(nullptr), nullptr);
  grx_run_destroy(nullptr);
}

TEST(RunMemory, EveryAllocationFailureIsReportedAndNothingLeaks) {
  std::u16string pattern = u"(?:(?<n>\xD83D\xDE00)|(?<n>b))+\\k<n>[^b]*$";
  std::u16string subject = repeat(u"\xD83D\xDE00" u"b", 200) + u"b";
  GRX_TextView source = view(pattern);
  GRX_TextView text = view(subject);
  long in_match = 0;
  for (long n = 1;; n++) {
    ASSERT_LT(n, 10000);
    grxtest::FailingAllocator allocator(n);
    GRX_Regex * regex = nullptr;
    GRX_Run * run = nullptr;
    GRX_Error error;
    GRX_RunStatus status = GRX_RUN_MORE;
    GRX_Result result = grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
        GRX_OPT_UTF16, nullptr, nullptr, allocator.get(), &error, &regex);
    if (result == GRX_OK) {
      result = grx_run_create(regex, nullptr, allocator.get(), &run);
    }
    if (result == GRX_OK) {
      EXPECT_EQ(grx_run_start(run, 0, GRX_RUN_NONE), GRX_OK);
      result = grx_run_step(run, &text, GRX_RUN_UNBOUNDED, &status);
      if (result != GRX_OK) {
        in_match++;
        EXPECT_EQ(grx_match_error(grx_run_match(run))->diag,
            GRX_DIAG_OUT_OF_MEMORY);
        // The run is usable again once there is memory.
        EXPECT_EQ(grx_run_start(run, 0, GRX_RUN_NONE), GRX_OK);
        EXPECT_EQ(
            grx_run_step(run, &text, GRX_RUN_UNBOUNDED, &status), GRX_OK);
      }
    }
    grx_run_destroy(run);
    grx_regex_free(regex);
    EXPECT_EQ(allocator.live(), 0) << "allocation " << n;
    if (!allocator.failed()) {
      EXPECT_EQ(result, GRX_OK);
      EXPECT_EQ(status, GRX_RUN_MATCHED);
      break;
    }
    if (result != GRX_OK) {
      EXPECT_EQ(result, GRX_ERR_OOM) << "allocation " << n;
    }
  }
  EXPECT_GE(in_match, 4);
}

TEST(RunMemory, AnUnfinishedRunCanBeDestroyed) {
  grxtest::CountingAllocator allocator;
  std::u16string pattern = u"(a|b)*[cd]";
  std::u16string subject = repeat(u"ab", 500);
  GRX_TextView source = view(pattern);
  GRX_TextView text = view(subject);
  GRX_Regex * regex = nullptr;
  ASSERT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                GRX_OPT_UTF16, nullptr, nullptr, allocator.get(), nullptr,
                &regex),
      GRX_OK);
  long before = allocator.live();
  GRX_Run * run = nullptr;
  ASSERT_EQ(grx_run_create(regex, nullptr, allocator.get(), &run), GRX_OK);
  ASSERT_EQ(grx_run_start(run, 0, GRX_RUN_NONE), GRX_OK);
  GRX_RunStatus status;
  ASSERT_EQ(grx_run_step(run, &text, 3000, &status), GRX_OK);
  EXPECT_EQ(status, GRX_RUN_MORE);
  EXPECT_GT(allocator.live(), before + 3);
  grx_run_destroy(run);
  EXPECT_EQ(allocator.live(), before);
  grx_regex_free(regex);
  EXPECT_EQ(allocator.live(), 0);
}

TEST(RunMemory, ARunCanBeDestroyedAfterItsRegex) {
  // Two objects of a collected heap die together and in no stated order, so
  // the promise is that destroying a run reads nothing of its regex. What is
  // given back here is overwritten and kept, so that a pointer read out of it
  // is not a pointer to anything; AddressSanitizer is told of every read.
  struct Poisoning {
    GRX_Allocator vtable {};
    std::map<void *, size_t> live;
    std::vector<std::pair<unsigned char *, size_t>> dead;
    ~Poisoning() {
      for (auto & block : dead) {
#ifdef GRX_TEST_ASAN
        __asan_unpoison_memory_region(block.first, block.second);
#endif
        std::free(block.first);
      }
    }
  } memory;
  memory.vtable.ctx = &memory;
  memory.vtable.malloc_fn = [](void * ctx, size_t size) -> void * {
    void * block = std::malloc(size ? size : 1);
    static_cast<Poisoning *>(ctx)->live[block] = size;
    return block;
  };
  memory.vtable.calloc_fn = [](void * ctx, size_t count,
                                size_t size) -> void * {
    void * block =
        static_cast<Poisoning *>(ctx)->vtable.malloc_fn(ctx, count * size);
    std::memset(block, 0, count * size);
    return block;
  };
  memory.vtable.free_fn = [](void * ctx, void * block) {
    auto * self = static_cast<Poisoning *>(ctx);
    if (block) {
      size_t size = self->live.at(block);
      self->live.erase(block);
      std::memset(block, 0xDD, size);
      self->dead.push_back({static_cast<unsigned char *>(block), size});
#ifdef GRX_TEST_ASAN
      __asan_poison_memory_region(block, size);
#endif
    }
  };
  memory.vtable.realloc_fn = [](void * ctx, void * block,
                                 size_t size) -> void * {
    auto * self = static_cast<Poisoning *>(ctx);
    void * moved = self->vtable.malloc_fn(ctx, size);
    if (block) {
      size_t old = self->live.at(block);
      std::memcpy(moved, block, old < size ? old : size);
      self->vtable.free_fn(ctx, block);
    }
    return moved;
  };

  // The class, because a character every match needs is looked for first.
  std::u16string pattern = u"(a*)*[bc]";
  std::u16string unmatched = repeat(u"a", 40);
  std::u16string matched = unmatched + u"b";
  GRX_TextView source = view(pattern);
  GRX_TextView long_way = view(unmatched);
  GRX_TextView text = view(matched);
  GRX_Regex * regex = nullptr;
  ASSERT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
                GRX_OPT_UTF16, nullptr, nullptr, &memory.vtable, nullptr,
                &regex),
      GRX_OK);
  GRX_Limits limits = unlimited();
  GRX_Run * runs[3] = {nullptr, nullptr, nullptr};
  for (GRX_Run *& run : runs) {
    ASSERT_EQ(
        grx_run_create(regex, &limits, &memory.vtable, &run), GRX_OK);
  }

  // The first is never started. The second is stopped with its stacks grown.
  GRX_RunStatus status;
  size_t before = memory.live.size();
  ASSERT_EQ(grx_run_start(runs[1], 0, GRX_RUN_NONE), GRX_OK);
  ASSERT_EQ(grx_run_step(runs[1], &long_way, 1000, &status), GRX_OK);
  ASSERT_EQ(status, GRX_RUN_MORE);
  ASSERT_GT(memory.live.size(), before);
  // The third is over, and holds a match and its groups.
  ASSERT_EQ(grx_run_start(runs[2], 0, GRX_RUN_NONE), GRX_OK);
  ASSERT_EQ(
      grx_run_step(runs[2], &text, GRX_RUN_UNBOUNDED, &status), GRX_OK);
  ASSERT_EQ(status, GRX_RUN_MATCHED);

  grx_regex_free(regex);
  for (GRX_Run * run : runs) {
    grx_run_destroy(run);
  }
  EXPECT_EQ(memory.live.size(), 0u);
  for (auto & block : memory.dead) {
#ifdef GRX_TEST_ASAN
    __asan_unpoison_memory_region(block.first, block.second);
#endif
    for (size_t i = 0; i < block.second; i++) {
      ASSERT_EQ(block.first[i], 0xDD) << "written after it was given back";
    }
  }
}

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
