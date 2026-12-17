/**
 * @file
 *
 * Replacement and splitting, against Node.
 *
 * Every expectation here was produced by running the same pattern, subject
 * and template through Node 22.23 and writing down what came back. That
 * matters more than usual for this package, because a replacement template
 * is a grammar nobody remembers correctly: `$12` means group 1 followed by
 * the digit 2 in a pattern with two groups and group 12 in a pattern with
 * twelve, `$<x>` is literal text in a pattern with no named groups and the
 * empty string in a pattern that has some, and `$0` is never a reference at
 * all. None of those would have been written this way from memory.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <string>
#include <vector>

#include "test_helpers.h"

namespace {

/** A compiled regex that frees itself. */
class Regex {
public:
  Regex(const char * pattern, uint32_t options = GRX_OPT_UTF,
      GRX_Syntax syntax = GRX_SYNTAX_ECMASCRIPT) {
    result_ = grx_regex_compile(pattern, syntax, options, &regex_);
  }
  Regex(const Regex &) = delete;
  Regex & operator=(const Regex &) = delete;
  ~Regex() { grx_regex_free(regex_); }

  GRX_Regex * get() const { return regex_; }
  bool ok() const { return result_ == GRX_OK; }

private:
  GRX_Regex * regex_ = nullptr;
  GRX_Result result_ = GRX_ERR_INTERNAL;
};

/** `subject.replace(new RegExp(pattern, flags), replacement)`. */
std::string replaced(const char * pattern, const std::string & subject,
    const std::string & replacement, uint32_t flags = GRX_REPLACE_GLOBAL,
    GRX_Engine engine = GRX_ENGINE_AUTO,
    GRX_Syntax syntax = GRX_SYNTAX_ECMASCRIPT) {
  Regex regex(pattern, syntax == GRX_SYNTAX_ECMASCRIPT ? GRX_OPT_UTF : 0,
      syntax);
  if (!regex.ok()) {
    return "<compile failed>";
  }

  GRX_SearchOptions options;
  grx_search_options_default(&options);
  options.engine = engine;

  GRX_Text text {};
  GRX_Error error;
  grx_error_clear(&error);
  GRX_Result result = grx_regex_replace(regex.get(), subject.data(),
      subject.size(), replacement.data(), replacement.size(), flags,
      &options, nullptr, &error, &text);
  if (result != GRX_OK) {
    return std::string("<error ") + grx_diag_string(error.diag) + ">";
  }

  std::string out(text.data, text.length);
  // The buffer is NUL-terminated as well as counted, and a test is the right
  // place to say so: a caller will printf it.
  EXPECT_EQ(text.data[text.length], '\0');
  grx_text_free(&text);
  EXPECT_EQ(text.data, nullptr);
  return out;
}

/** `subject.split(new RegExp(pattern, "u"))`, rendered like JSON. */
std::string split_into(const char * pattern, const std::string & subject,
    size_t limit = GRX_NPOS, GRX_Engine engine = GRX_ENGINE_AUTO,
    GRX_Syntax syntax = GRX_SYNTAX_ECMASCRIPT) {
  Regex regex(pattern, syntax == GRX_SYNTAX_ECMASCRIPT ? GRX_OPT_UTF : 0,
      syntax);
  if (!regex.ok()) {
    return "<compile failed>";
  }

  GRX_SearchOptions options;
  grx_search_options_default(&options);
  options.engine = engine;

  GRX_Split split {};
  GRX_Result result = grx_regex_split(regex.get(), subject.data(),
      subject.size(), limit, &options, nullptr, nullptr, &split);
  if (result != GRX_OK) {
    return "<error>";
  }

  std::string out = "[";
  for (size_t i = 0; i < split.count; i++) {
    if (i) {
      out += ",";
    }
    if (split.pieces[i].start == GRX_NPOS) {
      out += "null";
      continue;
    }
    out += "\"";
    out += subject.substr(split.pieces[i].start,
        split.pieces[i].end - split.pieces[i].start);
    out += "\"";
  }
  out += "]";
  grx_split_free(&split);
  EXPECT_EQ(split.pieces, nullptr);
  return out;
}

} // namespace

namespace {
std::string java_split(const char * pattern, const std::string & subject,
    int32_t limit) {
  Regex regex(pattern, 0, GRX_SYNTAX_JAVA);
  if (!regex.ok()) return "<compile failed>";
  GRX_Split split {};
  if (grx_regex_split_java(regex.get(), subject.data(), subject.size(), limit,
          nullptr, nullptr, nullptr, &split) != GRX_OK) return "<error>";
  std::string out = "[";
  for (size_t i = 0; i < split.count; ++i) {
    if (i) out += ",";
    out += "\"" + subject.substr(split.pieces[i].start,
        split.pieces[i].end - split.pieces[i].start) + "\"";
  }
  out += "]";
  grx_split_free(&split);
  return out;
}
}

TEST(Subst, JavaSplitSignedLimitsAndBoundaries) {
  EXPECT_EQ(java_split(",", "a,b,", 0), "[\"a\",\"b\"]");
  EXPECT_EQ(java_split(",", "a,b,", -1), "[\"a\",\"b\",\"\"]");
  EXPECT_EQ(java_split(",", "a,b,", 2), "[\"a\",\"b,\"]");
  EXPECT_EQ(java_split("(,)", "a,b", 0), "[\"a\",\"b\"]");
  EXPECT_EQ(java_split("(?=a)", "abc", 0), "[\"abc\"]");
  EXPECT_EQ(java_split("", "ab", -1), "[\"a\",\"b\",\"\"]");
  EXPECT_EQ(java_split("$", "ab", -1), "[\"ab\",\"\"]");
  EXPECT_EQ(java_split(",", "", 0), "[\"\"]");
  EXPECT_EQ(java_split(",", "", -1), "[\"\"]");
  EXPECT_EQ(java_split(",", ",a,", 0), "[\"\",\"a\"]");
  EXPECT_EQ(java_split(",", ",a,", -1), "[\"\",\"a\",\"\"]");
}

TEST(Subst, JavaSplitOldApiAndDialectGuard) {
  Regex java(",", 0, GRX_SYNTAX_JAVA);
  Regex ecma(",");
  ASSERT_TRUE(java.ok());
  ASSERT_TRUE(ecma.ok());
  GRX_Split split {};
  EXPECT_EQ(grx_regex_split_java(ecma.get(), "a,b", 3, -1, nullptr,
                nullptr, nullptr, &split), GRX_ERR_INVALID);
  EXPECT_EQ(grx_regex_split(java.get(), "a,b,", 4, INT32_MAX + size_t{1},
                nullptr, nullptr, nullptr, &split), GRX_ERR_INVALID);
  for (size_t limit : {size_t{0}, GRX_NPOS}) {
    ASSERT_EQ(grx_regex_split(java.get(), "a,b,", 4, limit, nullptr,
                  nullptr, nullptr, &split), GRX_OK);
    ASSERT_EQ(split.count, 2u);
    EXPECT_EQ(split.pieces[0].start, 0u);
    EXPECT_EQ(split.pieces[0].end, 1u);
    EXPECT_EQ(split.pieces[1].start, 2u);
    EXPECT_EQ(split.pieces[1].end, 3u);
    grx_split_free(&split);
  }
  ASSERT_EQ(grx_regex_split(java.get(), "a,b,", 4, 2, nullptr,
                nullptr, nullptr, &split), GRX_OK);
  EXPECT_EQ(split.count, 2u);
  EXPECT_EQ(split.pieces[1].end, 4u);
  grx_split_free(&split);
}

TEST(Subst, JavaSplitReturnsByteSpansIncludingEmptyField) {
  Regex regex(",", 0, GRX_SYNTAX_JAVA);
  ASSERT_TRUE(regex.ok());
  const std::string subject = "é,a,";
  GRX_Split split {};
  ASSERT_EQ(grx_regex_split_java(regex.get(), subject.data(), subject.size(),
                -1, nullptr, nullptr, nullptr, &split), GRX_OK);
  ASSERT_EQ(split.count, 3u);
  EXPECT_EQ(split.pieces[0].start, 0u);
  EXPECT_EQ(split.pieces[0].end, 2u);
  EXPECT_EQ(split.pieces[1].start, 3u);
  EXPECT_EQ(split.pieces[1].end, 4u);
  EXPECT_EQ(split.pieces[2].start, 5u);
  EXPECT_EQ(split.pieces[2].end, 5u);
  grx_split_free(&split);
}

// --------------------------------------------------------------------------
// The owned results
// --------------------------------------------------------------------------

TEST(Subst, FreeingToleratesNullAndZero) {
  grx_text_free(nullptr);
  grx_split_free(nullptr);

  GRX_Text text {};
  GRX_Split split {};
  grx_text_free(&text);
  grx_split_free(&split);
  EXPECT_EQ(text.data, nullptr);
  EXPECT_EQ(split.pieces, nullptr);
}

TEST(Subst, RejectsNullArguments) {
  Regex regex("a");
  ASSERT_TRUE(regex.ok());
  GRX_Text text {};
  GRX_Split split {};

  EXPECT_EQ(grx_regex_replace(nullptr, "a", 1, "b", 1, 0, nullptr, nullptr,
                nullptr, &text),
      GRX_ERR_INVALID);
  EXPECT_EQ(grx_regex_replace(regex.get(), "a", 1, "b", 1, 0, nullptr,
                nullptr, nullptr, nullptr),
      GRX_ERR_INVALID);
  EXPECT_EQ(grx_regex_replace(regex.get(), nullptr, 1, "b", 1, 0, nullptr,
                nullptr, nullptr, &text),
      GRX_ERR_INVALID);
  EXPECT_EQ(grx_regex_replace(regex.get(), "a", 1, nullptr, 1, 0, nullptr,
                nullptr, nullptr, &text),
      GRX_ERR_INVALID);
  EXPECT_EQ(grx_regex_replace(regex.get(), "a", 1, "b", 1, 0x40u, nullptr,
                nullptr, nullptr, &text),
      GRX_ERR_INVALID);

  EXPECT_EQ(grx_regex_split(nullptr, "a", 1, GRX_NPOS, nullptr, nullptr,
                nullptr, &split),
      GRX_ERR_INVALID);
  EXPECT_EQ(grx_regex_split(regex.get(), "a", 1, GRX_NPOS, nullptr, nullptr,
                nullptr, nullptr),
      GRX_ERR_INVALID);
}

// --------------------------------------------------------------------------
// The template grammar
// --------------------------------------------------------------------------

TEST(Subst, JavaReplacementTemplates) {
  constexpr GRX_Syntax java = GRX_SYNTAX_JAVA;
  EXPECT_EQ(replaced("(a)", "a", "$0/$1/$12", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "a/a/a2");
  EXPECT_EQ(replaced("(a)(b)", "ab", "$12", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "a2");
  EXPECT_EQ(replaced("(?<x>a)", "a", "${x}$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "aa");
  EXPECT_EQ(replaced("(a)?b", "b", "<$1>", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "<>");
  EXPECT_EQ(replaced("a", "a", "\\$\\\\\\q", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "$\\q");
  EXPECT_EQ(replaced("a", "aa", "<$0>", GRX_REPLACE_NONE,
                GRX_ENGINE_AUTO, java), "<a>a");
  EXPECT_EQ(replaced("", "é", "X", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "XéX");
  EXPECT_EQ(replaced("(😀)", "😀😀", "<$1>", GRX_REPLACE_NONE,
                GRX_ENGINE_AUTO, java), "<😀>😀");
  EXPECT_EQ(replaced("😀", "😀", "\\😀", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "😀");
  EXPECT_EQ(replaced("a", "a", "$0\\q", GRX_REPLACE_LITERAL,
                GRX_ENGINE_AUTO, java), "$0\\q");
  // Java only reads a malformed template when at least one match exists.
  EXPECT_EQ(replaced("a", "bbb", "$", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, java), "bbb");
}

TEST(Subst, JavaTemplateErrorsHaveByteOffsets) {
  Regex regex("(a)", 0, GRX_SYNTAX_JAVA);
  ASSERT_TRUE(regex.ok());
  struct Row {
    const char * replacement;
    GRX_Diag diag;
    size_t offset;
    size_t length;
  };
  const Row rows[] = {
    {"é$2", GRX_DIAG_TEMPLATE_UNKNOWN_GROUP, 2, 2},
    {"é$", GRX_DIAG_INVALID_TEMPLATE, 2, 1},
    {"é\\", GRX_DIAG_INVALID_TEMPLATE, 2, 1},
    {"é${missing}", GRX_DIAG_TEMPLATE_UNKNOWN_GROUP, 2, 10},
    {"é${}", GRX_DIAG_INVALID_TEMPLATE, 2, 3},
    {"é${x", GRX_DIAG_INVALID_TEMPLATE, 2, 3},
    {"é${1}", GRX_DIAG_INVALID_TEMPLATE, 2, 4},
  };
  for (const Row & row : rows) {
    GRX_Text out {};
    GRX_Error error;
    grx_error_clear(&error);
    const std::string replacement(row.replacement);
    EXPECT_EQ(grx_regex_replace(regex.get(), "a", 1, replacement.data(),
                  replacement.size(), GRX_REPLACE_GLOBAL, nullptr, nullptr,
                  &error, &out), GRX_ERR_SYNTAX);
    EXPECT_EQ(error.diag, row.diag);
    EXPECT_EQ(error.offset, row.offset);
    EXPECT_EQ(error.length, row.length);
    grx_text_free(&out);
  }
}

TEST(Replace, PlainTextAndTheFirstMatchOnly) {
  EXPECT_EQ(replaced("a", "banana", "X", GRX_REPLACE_NONE), "bXnana");
  EXPECT_EQ(replaced("a", "banana", "X"), "bXnXnX");
  EXPECT_EQ(replaced("z", "banana", "X"), "banana");
  EXPECT_EQ(replaced("a", "banana", ""), "bnn");
}

TEST(Replace, GroupsByNumber) {
  EXPECT_EQ(replaced("(a)(b)", "abab", "[$1|$2]"), "[a|b][a|b]");
  // A group that did not participate substitutes nothing, and is not an
  // error: `(a)|(b)` has two groups and each match has one of them.
  EXPECT_EQ(replaced("(a)|(b)", "ab", "[$1$2]"), "[a][b]");
}

TEST(Replace, TwoDigitsAreTriedBeforeOne) {
  // The rule nobody remembers. With two groups, `$12` is group 1 then a
  // literal "2"; with eleven, `$10` is group 10 and `$11` is group 11.
  EXPECT_EQ(replaced("(a)(b)", "abab", "$0 $3 $12"), "$0 $3 a2$0 $3 a2");
  EXPECT_EQ(replaced("(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)", "abcdefghijk",
                "$10|$11|$1"),
      "j|k|a");
}

TEST(Replace, AReferenceToAGroupThatDoesNotExistIsLiteralText) {
  // ECMAScript's rule, and a good one: a caller who mistypes gets their
  // template back rather than silence. Group 0 is never addressable by
  // number, so `$0` is literal too.
  EXPECT_EQ(replaced("b", "abc", "$99"), "a$99c");
  EXPECT_EQ(replaced("b", "abc", "$0"), "a$0c");
  EXPECT_EQ(replaced("b", "abc", "$"), "a$c");
  EXPECT_EQ(replaced("b", "abc", "$z"), "a$zc");
}

TEST(Replace, TheWholeMatchAndItsSurroundings) {
  EXPECT_EQ(replaced("(a)", "ab", "$$ $& $` $'"), "$ a  bb");
}

TEST(Replace, GroupsByName) {
  // Three spellings, three different meanings, all of them Node's.
  EXPECT_EQ(replaced("(?<x>a)", "ab", "$<x>"), "ab");
  // A name the pattern does not have, in a pattern that has names: empty.
  EXPECT_EQ(replaced("(?<x>a)", "ab", "$<y>"), "b");
  // No closing `>`: literal text.
  EXPECT_EQ(replaced("(?<x>a)", "ab", "$<x"), "$<xb");
  // No named groups in the pattern at all: literal text, not a reference.
  EXPECT_EQ(replaced("(a)", "ab", "$<x>"), "$<x>b");
}

/** `replaced()` under the PCRE2 dialect, which has its own template grammar. */
std::string pcre_replaced(const char * pattern, const std::string & subject,
    const std::string & replacement) {
  return replaced(pattern, subject, replacement, GRX_REPLACE_GLOBAL,
      GRX_ENGINE_AUTO, GRX_SYNTAX_PCRE);
}

TEST(Replace, ThePcreTemplateGrammarIsNotEcmaScripts) {
  // Six differences, all of them found by generating templates and asking
  // pcre2_substitute() - tools/oracle/replace_diff.py - and none of them
  // reachable from the imported corpus, which carries patterns and subjects
  // and no templates at all. The row had been written from a reading of the
  // documentation and checked by hand on the forms somebody thought to try.

  // 1. The whole match, three ways. The row had none of them, so `$&`
  //    substituted the two characters `$&`.
  EXPECT_EQ(pcre_replaced("(a)", "xay", "<$&>"), "x<a>y");
  EXPECT_EQ(pcre_replaced("(a)", "xay", "<$0>"), "x<a>y");
  EXPECT_EQ(pcre_replaced("(a)", "xay", "<${0}>"), "x<a>y");

  // 2. The context forms, and `$_` for the whole subject - which is not the
  //    whole *match* and needed a piece of its own.
  EXPECT_EQ(pcre_replaced("(a)", "xay", "<$`>"), "x<x>y");
  EXPECT_EQ(pcre_replaced("(a)", "xay", "<$\'>"), "x<y>y");
  EXPECT_EQ(pcre_replaced("(a)", "xay", "<$_>"), "x<xay>y");

  // 3. A sigil that begins no complete reference is an error, where
  //    ECMAScript makes it ordinary text.
  EXPECT_EQ(pcre_replaced("(a)", "xay", "$"), "<error malformed replacement template>");
  EXPECT_EQ(pcre_replaced("(a)", "xay", "${1"), "<error malformed replacement template>");
  EXPECT_EQ(pcre_replaced("(a)", "xay", "${}"), "<error malformed replacement template>");
  EXPECT_EQ(replaced("(a)", "xay", "$"), "x$y");
  EXPECT_EQ(replaced("(a)", "xay", "${1"), "x${1y");

  // 4. `$<digits>` takes every digit and does not fall back to a shorter
  //    prefix, so `$12` with one group is an error rather than `$1` and "2".
  //    A leading zero belongs to the number: `$01` is group 1.
  EXPECT_EQ(pcre_replaced("(a)", "za", "$12"),
      "<error replacement template names a group the pattern does not have>");
  EXPECT_EQ(pcre_replaced("(a)", "za", "$01"), "za");
  EXPECT_EQ(pcre_replaced("(a)", "za", "$1x"), "zax");
  // ECMAScript keeps its own rule, which the test above this one states.
  EXPECT_EQ(replaced("(a)", "za", "$12"), "za2");

  // 5. `$<name>`, which the row did not have, and an unknown name in it,
  //    which is an error here and the empty string in ECMAScript.
  EXPECT_EQ(pcre_replaced("(?<n>a)", "xay", "<$<n>>"), "x<a>y");
  EXPECT_EQ(pcre_replaced("(?<n>a)", "xay", "<$<nope>>"),
      "<error replacement template names a group the pattern does not have>");

  // 6. A group that exists and did not participate is an error - PCRE2's
  //    default, the one template rule that cannot be settled until there is
  //    a match, which is why it is checked here against two subjects.
  EXPECT_EQ(pcre_replaced("(a)?b", "xaby", "<$1>"), "x<a>y");
  EXPECT_EQ(pcre_replaced("(a)?b", "xby", "<$1>"),
      "<error replacement template names a group that did not participate>");
  EXPECT_EQ(replaced("(a)?b", "xby", "<$1>"), "x<>y");
}

TEST(Replace, ANameSharedByTwoGroupsTakesTheOneThatMatched) {
  // The same rule the engine follows for a backreference, asked of a
  // template: `(?J)` lets one name belong to several groups and the
  // reference means the first of them that is *set*. The name is therefore
  // resolved when the substitution happens and not when the template is
  // read, which is what GRX_TPL_GROUP_NAMED exists for - before it, the name
  // became the first group's number and a match through the second branch
  // substituted nothing.
  EXPECT_EQ(pcre_replaced("(?J)(?<n>a)|(?<n>b)", "xay", "<$<n>>"), "x<a>y");
  EXPECT_EQ(pcre_replaced("(?J)(?<n>a)|(?<n>b)", "xby", "<$<n>>"), "x<b>y");
  EXPECT_EQ(pcre_replaced("(?J)(?<n>a)|(?<n>b)", "xby", "<${n}>"), "x<b>y");
  EXPECT_EQ(pcre_replaced("(?J)(?<n>a)|(?<n>b)", "xby", "<$n>"), "x<b>y");
}

TEST(Replace, LiteralModeTakesNoTemplateAtAll) {
  // What a caller substituting text they did not write needs: `$&` in user
  // input must not become the match.
  EXPECT_EQ(replaced("b", "abc", "$& $1 $$",
                GRX_REPLACE_GLOBAL | GRX_REPLACE_LITERAL),
      "a$& $1 $$c");
}

TEST(Replace, EmptyMatchesFollowTheDialectsIterationRule) {
  // The reason WP-15 came first. These are Node's, and each is a loop that
  // would not terminate under a rule that failed to advance.
  EXPECT_EQ(replaced("a*", "aab", "X"), "XXbX");
  EXPECT_EQ(replaced("a*", "ba", "X"), "XbXX");
  EXPECT_EQ(replaced("", "abc", "-"), "-a-b-c-");
}

TEST(Replace, BothEnginesAgree) {
  const char * const patterns[] = {"a", "a*", "(a)(b)", "(a)|(b)", "a??"};
  for (const char * pattern : patterns) {
    EXPECT_EQ(replaced(pattern, "abab", "[$&:$1]", GRX_REPLACE_GLOBAL,
                  GRX_ENGINE_PIKE),
        replaced(pattern, "abab", "[$&:$1]", GRX_REPLACE_GLOBAL,
            GRX_ENGINE_BACKTRACK))
        << pattern;
  }
}

TEST(Replace, TheWindowBoundsWhatIsReplacedAndWhatIsReturned) {
  Regex regex("a");
  ASSERT_TRUE(regex.ok());

  GRX_SearchOptions options;
  grx_search_options_default(&options);
  options.begin = 1;
  options.end = 4;

  GRX_Text text {};
  ASSERT_EQ(grx_regex_replace(regex.get(), "aaaaa", 5, "X", 1,
                GRX_REPLACE_GLOBAL, &options, nullptr, nullptr, &text),
      GRX_OK);
  // The first `a` is before `begin` and is copied through; the last is past
  // `end` and is not part of the subject for this call.
  EXPECT_EQ(std::string(text.data, text.length), "aXXX");
  grx_text_free(&text);
}

TEST(Replace, ASubjectContainingNulSurvives) {
  // `length` is authoritative, not the terminator: a subject may hold a NUL
  // and a caller counting bytes must get all of them back.
  Regex regex("b");
  ASSERT_TRUE(regex.ok());
  const std::string subject("a\0b\0c", 5);

  GRX_Text text {};
  ASSERT_EQ(grx_regex_replace(regex.get(), subject.data(), subject.size(),
                "X", 1, GRX_REPLACE_GLOBAL, nullptr, nullptr, nullptr, &text),
      GRX_OK);
  EXPECT_EQ(text.length, 5u);
  EXPECT_EQ(std::string(text.data, text.length), std::string("a\0X\0c", 5));
  grx_text_free(&text);
}

TEST(Replace, AStrayLimitIsReported) {
  Regex regex("(a+)+b");
  ASSERT_TRUE(regex.ok());

  GRX_Limits limits;
  grx_limits_default(&limits);
  limits.max_steps = 500;

  GRX_SearchOptions options;
  grx_search_options_default(&options);
  options.limits = &limits;
  options.engine = GRX_ENGINE_BACKTRACK;

  // The leading `b` is a decoy. `(a+)+b` requires a `b` in every match, so a
  // subject of nothing but `a` is answered by the prefilter and the run that
  // is supposed to exhaust max_steps never starts - and this gate then fails
  // twice over, once on the status and once as a leak, because the call it
  // expected to fail returns a buffer the test does not free.
  const std::string subject = "b" + std::string(40, 'a');
  GRX_Text text {};
  EXPECT_EQ(grx_regex_replace(regex.get(), subject.data(), subject.size(),
                "X", 1, GRX_REPLACE_GLOBAL, &options, nullptr, nullptr,
                &text),
      GRX_ERR_LIMIT);
  // Nothing was allocated for the caller to free, which is the suite's rule
  // for a failed call.
  EXPECT_EQ(text.data, nullptr);
}

// --------------------------------------------------------------------------
// Splitting
// --------------------------------------------------------------------------

TEST(Split, MatchesNode) {
  EXPECT_EQ(split_into(",", "a,b,c"), "[\"a\",\"b\",\"c\"]");
  EXPECT_EQ(split_into(",", ""), "[\"\"]");
  EXPECT_EQ(split_into("", "abc"), "[\"a\",\"b\",\"c\"]");
  EXPECT_EQ(split_into("", ""), "[]");
  EXPECT_EQ(split_into(",", ",a,"), "[\"\",\"a\",\"\"]");
  EXPECT_EQ(split_into(",", "a,,b"), "[\"a\",\"\",\"b\"]");
  EXPECT_EQ(split_into("b", "b"), "[\"\",\"\"]");
}

TEST(Split, CapturingGroupsAppearBetweenThePieces) {
  EXPECT_EQ(split_into("(,)", "a,b"), "[\"a\",\",\",\"b\"]");
  EXPECT_EQ(split_into("(\\d)", "a1b2c"),
      "[\"a\",\"1\",\"b\",\"2\",\"c\"]");
  EXPECT_EQ(split_into("(b)", "b"), "[\"\",\"b\",\"\"]");
  // A group that did not participate is `undefined` in ECMAScript, and an
  // unset span here - which is why the pieces are GRX_Capture and not
  // pointers into the subject.
  EXPECT_EQ(split_into("(a)|(b)", "xaybz"),
      "[\"x\",\"a\",null,\"y\",null,\"b\",\"z\"]");
}

TEST(Split, AnEmptyMatchWhereAPieceBeginsIsNotASeparator) {
  // Without this rule `x*` would split "abc" into an empty piece before
  // every character as well as the characters.
  EXPECT_EQ(split_into("x*", "abc"), "[\"a\",\"b\",\"c\"]");
  EXPECT_EQ(split_into("a*", "baac"), "[\"b\",\"c\"]");
  EXPECT_EQ(split_into("\\s*", "a b"), "[\"a\",\"b\"]");
}

TEST(Split, TheLimitCountsPiecesIncludingCaptures) {
  EXPECT_EQ(split_into(",", "a,b,c", 0), "[]");
  EXPECT_EQ(split_into(",", "a,b,c", 1), "[\"a\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 2), "[\"a\",\"b\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 99), "[\"a\",\"b\",\"c\"]");
  EXPECT_EQ(split_into("(,)", "a,b,c", 2), "[\"a\",\",\"]");
}

TEST(Split, TheRulesInteract) {
  // Every case here came out of tools/oracle/split_diff.py's vocabulary
  // rather than out of a reading of ECMA-262, and each is an *interaction*
  // between two of the four rules - which is what the six tests above do not
  // reach, because each of those states one rule on its own.

  // The limit runs out between a piece and the captures spliced after it, so
  // the separator is reported half-way through.
  EXPECT_EQ(split_into("(,)(;)?", "a,b", 2), "[\"a\",\",\"]");
  EXPECT_EQ(split_into("(,)(;)?", "a,b", 3), "[\"a\",\",\",null]");

  // An empty match immediately after a non-empty one. `b*` matches empty at
  // 0 where the piece begins, then "b" at 1, then empty at 2 where the next
  // piece begins - the skip rule fires twice, on either side of a separator.
  EXPECT_EQ(split_into("b*", "abc"), "[\"a\",\"c\"]");
  EXPECT_EQ(split_into("b*", "abb"), "[\"a\",\"\"]");
  EXPECT_EQ(split_into("x?", "ax"), "[\"a\",\"\"]");

  // A zero-width assertion is a separator wherever it is not at a piece
  // boundary, which puts the whole of the subject in the pieces.
  EXPECT_EQ(split_into("(?=b)", "abc"), "[\"a\",\"bc\"]");
  EXPECT_EQ(split_into("(?=,)", ",a,"), "[\",a\",\",\"]");

  // An alternation with an empty branch: the empty branch is preferred and
  // skipped at every piece boundary, so the non-empty one still separates.
  EXPECT_EQ(split_into(",|", "a,b"), "[\"a\",\"b\"]");

  // A group that participates on one branch and not the other, with the
  // trailing empty piece the end-of-subject rule adds.
  EXPECT_EQ(split_into("(a)|(b)", "xayb"),
      "[\"x\",\"a\",null,\"y\",null,\"b\",\"\"]");
}

TEST(Split, BothEnginesAgree) {
  const char * const patterns[] = {",", "", "x*", "(a)|(b)", "a*", "(,)"};
  const char * const subjects[] = {"a,b,c", "", "abc", "xaybz", ",a,"};
  for (const char * pattern : patterns) {
    for (const char * subject : subjects) {
      EXPECT_EQ(split_into(pattern, subject, GRX_NPOS, GRX_ENGINE_PIKE),
          split_into(pattern, subject, GRX_NPOS, GRX_ENGINE_BACKTRACK))
          << "/" << pattern << "/ on \"" << subject << "\"";
    }
  }
}

TEST(Split, AstralCharactersAreNotCutInHalf) {
  // Splitting on the empty pattern walks the subject one *character* at a
  // time; a byte at a time would hand back offsets inside a UTF-8 sequence.
  const std::string subject = "\xF0\x9F\x98\x80\xF0\x9F\x98\x81";
  Regex regex("");
  ASSERT_TRUE(regex.ok());

  GRX_Split split {};
  ASSERT_EQ(grx_regex_split(regex.get(), subject.data(), subject.size(),
                GRX_NPOS, nullptr, nullptr, nullptr, &split),
      GRX_OK);
  ASSERT_EQ(split.count, 2u);
  EXPECT_EQ(split.pieces[0].start, 0u);
  EXPECT_EQ(split.pieces[0].end, 4u);
  EXPECT_EQ(split.pieces[1].start, 4u);
  EXPECT_EQ(split.pieces[1].end, 8u);
  grx_split_free(&split);
}

/**
 * Replace and split apply the limits they are handed.
 *
 * Both take a GRX_SearchOptions, which carries a GRX_Limits, and both are
 * loops over grx_regex_search_next(). Whether the limits survive that
 * plumbing is the kind of thing that is obviously true from reading the code
 * and worth checking anyway: a caller who tunes limits for a hostile subject
 * and then calls replace on it has to get the same protection, and the
 * failure mode is silent - it would simply use the defaults.
 */
TEST(Subst, LimitsReachReplaceAndSplit) {
  const std::string subject = "aaaa bbbb aaaa bbbb aaaa";
  Regex regex("a+");
  ASSERT_TRUE(regex.ok());

  struct Case {
    const char * name;
    size_t max_steps;
    size_t max_subject_length;
    GRX_Result expected;
  };
  const Case cases[] = {
    {"defaults", 10000000, 0, GRX_OK},
    {"max_steps=1", 1, 0, GRX_ERR_LIMIT},
    {"max_subject_length under the subject", 10000000, 4, GRX_ERR_LIMIT},
  };

  for (const Case & one : cases) {
    GRX_Limits limits;
    grx_limits_default(&limits);
    limits.max_steps = one.max_steps;
    limits.max_subject_length = one.max_subject_length;

    GRX_SearchOptions options;
    grx_search_options_default(&options);
    options.limits = &limits;

    GRX_Text text {};
    EXPECT_EQ(grx_regex_replace(regex.get(), subject.data(), subject.size(),
                  "X", 1, GRX_REPLACE_GLOBAL, &options, nullptr, nullptr,
                  &text),
        one.expected)
        << "replace, " << one.name;
    if (one.expected == GRX_OK) {
      EXPECT_EQ(std::string(text.data, text.length), "X bbbb X bbbb X");
      grx_text_free(&text);
    }

    GRX_Split split {};
    EXPECT_EQ(grx_regex_split(regex.get(), subject.data(), subject.size(),
                  GRX_NPOS, &options, nullptr, nullptr, &split),
        one.expected)
        << "split, " << one.name;
    if (one.expected == GRX_OK) {
      EXPECT_EQ(split.count, 4u);
      grx_split_free(&split);
    }
  }
}

// `\g<N>` wrapped at 2^32, so `\g<4294967297>` was group one. CPython calls it
// an invalid group reference.
TEST(Subst, ALongGroupNumberDoesNotWrap) {
  GRX_Regex * regex = nullptr;
  ASSERT_EQ(grx_regex_compile_with_allocator("(a)", 3, GRX_SYNTAX_PYTHON, 0,
                nullptr, nullptr, nullptr, &regex),
      GRX_OK);
  for (const char * replacement : {"\\g<4294967297>", "\\g<4294967296>",
           "\\g<18446744073709551617>"}) {
    GRX_Error error;
    grx_error_clear(&error);
    GRX_Text out = {};
    EXPECT_EQ(grx_regex_replace(regex, "a", 1, replacement,
                  std::strlen(replacement), GRX_REPLACE_NONE, nullptr, nullptr,
                  &error, &out),
        GRX_ERR_SYNTAX) << replacement;
    EXPECT_EQ(error.diag, GRX_DIAG_TEMPLATE_UNKNOWN_GROUP) << replacement;
  }
  grx_regex_free(regex);
}

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

/**
 * Perl splits the way perl does, which is not the way ECMAScript does.
 *
 * `grx_regex_split()` applied ECMA-262 22.2.6.14 whatever the dialect until
 * splitting became a profile axis (GRX_SplitRule). Five rules differ, and
 * every one of them is checked here against what perl 5.40.1 actually
 * answers rather than against perlfunc's description of it.
 *
 * Two of the five were found by tools/oracle/split_diff.py after
 * twenty-four hand-written probe cases had agreed with perl exactly, which
 * is the argument for the generator in one sentence.
 */
TEST(Split, PerlSplitsLikePerl) {
  const GRX_Syntax perl = GRX_SYNTAX_PERL;
  const size_t none = GRX_NPOS;

  // 1. An empty subject yields nothing in perl, whatever the pattern does,
  //    where ECMAScript yields one empty piece unless the pattern matches
  //    empty.
  EXPECT_EQ(split_into(",", "", none, GRX_ENGINE_AUTO, perl), "[]");
  EXPECT_EQ(split_into("x*", "", none, GRX_ENGINE_AUTO, perl), "[]");
  EXPECT_EQ(split_into(",", ""), "[\"\"]");

  // 2. Trailing empties are dropped when no limit was given. perl drops
  //    *elements* and not fields: `split /(a)|(b)/, "xa"` gives "x", "a"
  //    there, the empty field and the unset capture behind it both gone,
  //    where a negative limit gives "x", "a", undef, "".
  EXPECT_EQ(split_into(",", "a,b,,", none, GRX_ENGINE_AUTO, perl),
      "[\"a\",\"b\"]");
  EXPECT_EQ(split_into("(a)|(b)", "xa", none, GRX_ENGINE_AUTO, perl),
      "[\"x\",\"a\"]");
  // A trailing capture that is *not* empty stands, which is what makes the
  // rule about emptiness rather than about being a capture.
  EXPECT_EQ(split_into("(,)", "a,b,,", none, GRX_ENGINE_AUTO, perl),
      "[\"a\",\",\",\"b\",\",\",\"\",\",\"]");
  // A positive limit turns the drop off, as perl's positive LIMIT does.
  EXPECT_EQ(split_into(",", "a,b,,", 10, GRX_ENGINE_AUTO, perl),
      "[\"a\",\"b\",\"\",\"\"]");

  // 3. `limit` counts fields and not the captures between them, and the last
  //    field is the unsplit remainder rather than a truncation.
  EXPECT_EQ(split_into(",", "a,b,c", 2, GRX_ENGINE_AUTO, perl),
      "[\"a\",\"b,c\"]");
  EXPECT_EQ(split_into("(,)", "a,b,c", 2, GRX_ENGINE_AUTO, perl),
      "[\"a\",\",\",\"b,c\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 2), "[\"a\",\"b\"]");

  // 4. Zero means *no limit* in perl and *no pieces* in ECMAScript - the
  //    same spelling for opposite things - and perl's zero also drops
  //    trailing empties, being its absent LIMIT under another name.
  EXPECT_EQ(split_into(",", "a,b,,", 0, GRX_ENGINE_AUTO, perl),
      "[\"a\",\"b\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 0), "[]");

  // 5. A zero-width match at the very end of the subject is a separator in
  //    perl and not in ECMAScript, whose loop never looks there. Visible
  //    only with a positive limit, because otherwise rule 2 removes the
  //    field again - which is why the probe cases missed it.
  EXPECT_EQ(split_into("$", "aab", 5, GRX_ENGINE_AUTO, perl),
      "[\"aab\",\"\"]");
  EXPECT_EQ(split_into("x*", "ab", 5, GRX_ENGINE_AUTO, perl),
      "[\"a\",\"b\",\"\"]");
  EXPECT_EQ(split_into("$", "aab", 5), "[\"aab\"]");
  EXPECT_EQ(split_into("$", "aab", none, GRX_ENGINE_AUTO, perl), "[\"aab\"]");

  // The rules they share, so that making perl differ did not make it differ
  // everywhere: captures appear between the pieces, and an empty match where
  // a piece begins is not a separator.
  EXPECT_EQ(split_into("(,)", "a,b", none, GRX_ENGINE_AUTO, perl),
      "[\"a\",\",\",\"b\"]");
  EXPECT_EQ(split_into("b*", "abc", none, GRX_ENGINE_AUTO, perl),
      "[\"a\",\"c\"]");

  // PCRE2, POSIX and GNU define no split of their own, so they take the
  // library's default rather than a claim about them.
  EXPECT_EQ(split_into(",", "a,b,,", none, GRX_ENGINE_AUTO, GRX_SYNTAX_PCRE),
      "[\"a\",\"b\",\"\",\"\"]");
}

TEST(Split, PythonSplitsLikePython) {
  // The third rule, and it had no unit test at all until 2026-09-26 -
  // `tools/oracle/split_diff.py --dialect python` was the whole of the gate,
  // which is a gate that needs a container engine. Every expectation below
  // was taken from the pinned CPython 3.14.7 through
  // `tools/oracle/python_match.py split`, not from this library.
  //
  // It is a third *answer* and not a blend: on four of the seven rows below
  // it agrees with neither ECMAScript nor perl.
  const GRX_Syntax python = GRX_SYNTAX_PYTHON;
  const size_t none = GRX_NPOS;

  // 1. `maxsplit` counts SPLITS, and the remainder is the last piece. The
  //    same number means opposite things in the two libraries: ECMAScript's
  //    second argument is a cap on *pieces* and throws the rest away.
  EXPECT_EQ(split_into(",", "a,b,c", 1, GRX_ENGINE_AUTO, python),
      "[\"a\",\"b,c\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 2, GRX_ENGINE_AUTO, python),
      "[\"a\",\"b\",\"c\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 1), "[\"a\"]");
  // A capture between the pieces does not count against it, because it is
  // not a split.
  EXPECT_EQ(split_into("(,)", "a,b,c", 1, GRX_ENGINE_AUTO, python),
      "[\"a\",\",\",\"b,c\"]");

  // 2. Zero means NO LIMIT, as perl's does and as ECMAScript's does not -
  //    the one spelling that means "none at all" there.
  EXPECT_EQ(split_into(",", "a,b,c", 0, GRX_ENGINE_AUTO, python),
      "[\"a\",\"b\",\"c\"]");
  EXPECT_EQ(split_into(",", "a,b,c", 0), "[]");

  // 3. Trailing empties are KEPT, where perl drops them.
  EXPECT_EQ(split_into(",", "a,b,,", none, GRX_ENGINE_AUTO, python),
      "[\"a\",\"b\",\"\",\"\"]");
  EXPECT_EQ(split_into("(a)|(b)", "xa", none, GRX_ENGINE_AUTO, python),
      "[\"x\",\"a\",null,\"\"]");
  EXPECT_EQ(split_into(",", ",a,", none, GRX_ENGINE_AUTO, python),
      "[\"\",\"a\",\"\"]");

  // 4. An empty subject: one empty piece, unless the pattern matches empty,
  //    in which case TWO. perl gives none either way and ECMAScript gives
  //    one and none - so all three differ here, which is the row that makes
  //    "a third rule" more than a manner of speaking.
  EXPECT_EQ(split_into(",", "", none, GRX_ENGINE_AUTO, python), "[\"\"]");
  EXPECT_EQ(split_into("x*", "", none, GRX_ENGINE_AUTO, python),
      "[\"\",\"\"]");
  EXPECT_EQ(split_into("x*", ""), "[]");

  // 5. Every match separates, INCLUDING a zero-width one where a piece
  //    begins. That is the rule `re` gained in 3.7, and it is the opposite
  //    of ECMAScript's - which is why `x*` over "ab" is four pieces here and
  //    two there.
  EXPECT_EQ(split_into("x*", "ab", none, GRX_ENGINE_AUTO, python),
      "[\"\",\"a\",\"b\",\"\"]");
  EXPECT_EQ(split_into("b*", "abc", none, GRX_ENGINE_AUTO, python),
      "[\"\",\"a\",\"\",\"c\",\"\"]");
  EXPECT_EQ(split_into("x*", "ab"), "[\"a\",\"b\"]");
  EXPECT_EQ(split_into("b*", "abc"), "[\"a\",\"c\"]");
  // Including one at the very end of the subject, which perl needs a
  // positive limit to show and ECMAScript never looks for.
  EXPECT_EQ(split_into("$", "aab", none, GRX_ENGINE_AUTO, python),
      "[\"aab\",\"\"]");
  EXPECT_EQ(split_into("$", "aab"), "[\"aab\"]");

  // The rule all three share, so that making Python differ did not make it
  // differ everywhere.
  EXPECT_EQ(split_into("(,)", "a,b", none, GRX_ENGINE_AUTO, python),
      "[\"a\",\",\",\"b\"]");
}

/**
 * `split /^/` is `split /^/m`, and which patterns that covers.
 *
 * perlfunc states it as a rule about the pattern `/^/`, which reads like a
 * rule about the source text and is not: `(?:^)` and `(?i)^` are different
 * text and get it, `(^)` is barely different and does not. perl was asked
 * rather than read, and the rule that fits every answer is "the pattern is
 * *nothing but* a `^`" - a property of what it compiled to.
 *
 * `\A` is the case that makes the test non-trivial. It is the same *kind* of
 * assertion as a non-multiline `^` and must not get the flag, which is only
 * decidable because lowering marks the line-anchor spellings -
 * GRX_INST_LINE_ANCHOR, the flag NOTBOL needed for the same reason.
 */
TEST(Split, PerlTreatsABareCaretAsMultiline) {
  const GRX_Syntax perl = GRX_SYNTAX_PERL;
  const size_t none = GRX_NPOS;
  const std::string lines = "a\nb\nc";

  // Nothing but a `^`, however it is spelled.
  EXPECT_EQ(split_into("^", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\n\",\"b\n\",\"c\"]");
  EXPECT_EQ(split_into("(?:^)", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\n\",\"b\n\",\"c\"]");
  EXPECT_EQ(split_into("(?:(?:^))", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\n\",\"b\n\",\"c\"]");
  EXPECT_EQ(split_into("(?i)^", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\n\",\"b\n\",\"c\"]");

  // Anything more than a `^` is not. A capture, an alternation, a literal -
  // and `\A`, which is not a line anchor at all.
  EXPECT_EQ(split_into("(^)", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\nb\nc\"]");
  EXPECT_EQ(split_into("^|x", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\nb\nc\"]");
  EXPECT_EQ(split_into("\\A", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"a\nb\nc\"]");
  EXPECT_EQ(split_into("^a", lines, none, GRX_ENGINE_AUTO, perl),
      "[\"\",\"\nb\nc\"]");

  // ECMAScript has no such rule: `^` there is the start of the subject and
  // splits nothing.
  EXPECT_EQ(split_into("^", lines), "[\"a\nb\nc\"]");
}

/**
 * Perl's replacement case operators.
 *
 * Every answer here came from putting the same template to the pinned perl
 * through tools/corpus/perl_subst.pl, which exists because perl's replacement
 * is not a template grammar but an interpolated string: `$1`, `\U` and `\Q`
 * are operators of its double-quotish pass, so asking perl what a replacement
 * does means letting perl interpolate it.
 *
 * Four of these rules separate Perl's operators from Vim's, which share the
 * spelling and the applier and agree on none of them.
 */
TEST(Subst, BothVimProfilesShareStringReplacementRules) {
  for (GRX_Syntax syntax : {GRX_SYNTAX_VIM_BACKTRACK, GRX_SYNTAX_VIM_NFA}) {
    SCOPED_TRACE(grx_syntax_name(syntax));
    EXPECT_EQ(replaced("\\(x\\)", "x", "\\Uab\\lcd", GRX_REPLACE_GLOBAL,
                  GRX_ENGINE_AUTO, syntax), "ABcD");
    EXPECT_EQ(replaced("\\(.\\)", "abc", "[&-\\1]", GRX_REPLACE_GLOBAL,
                  GRX_ENGINE_AUTO, syntax), "[a-a][b-b][c-c]");
    EXPECT_EQ(replaced("b*", "ab", "<>", GRX_REPLACE_GLOBAL,
                  GRX_ENGINE_AUTO, syntax), "<>a<>");
  }
}

TEST(Subst, PerlsReplacementCaseOperators) {
  const GRX_Syntax perl = GRX_SYNTAX_PERL;
  const GRX_Syntax vim = GRX_SYNTAX_VIM_BACKTRACK;

  // The five, over a group and over plain text.
  EXPECT_EQ(replaced("(.)", "abc", "\\U$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABC");
  EXPECT_EQ(replaced("(\\w+)", "hello world", "\\u$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "Hello World");
  EXPECT_EQ(replaced("(\\w+)", "AB cd", "\\L$1\\E!", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ab! cd!");
  EXPECT_EQ(replaced("(.)", "A", "\\l$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "a");

  // 1. **The full mapping.** U+00DF upper-cases to "SS": one character in,
  //    two out. Vim's `\U` leaves it alone, which is the same applier reading
  //    a different dialect.
  EXPECT_EQ(replaced("(.)", "\xC3\x9F", "\\U$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "SS");
  EXPECT_EQ(replaced("(.)", "\xC3\x9F", "\\u$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "Ss");
  EXPECT_EQ(replaced("\\(.\\)", "\xC3\x9F", "\\U\\1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, vim), "\xC3\x9F");

  // 2. **A run outranks a one-shot**, where vim's one-shot suspends the run.
  //    Only *inside* a run: a one-shot armed first still applies, and one
  //    after an `\E` does too.
  EXPECT_EQ(replaced("(x)", "x", "\\Uab\\lcd", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABCD");
  EXPECT_EQ(replaced("\\(x\\)", "x", "\\Uab\\lcd", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, vim), "ABcD");
  EXPECT_EQ(replaced("(x)", "x", "\\l\\Uab", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "aB");
  EXPECT_EQ(replaced("(x)", "x", "\\Uab\\E\\lCD", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABcD");

  // 3. **The first one-shot wins**, where vim's last one does. Not the
  //    upper-caser: `\l\uAB` is "aB".
  EXPECT_EQ(replaced("(x)", "x", "\\u\\lab", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "Ab");
  EXPECT_EQ(replaced("(x)", "x", "\\l\\uAB", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "aB");
  EXPECT_EQ(replaced("(x)", "x", "\\u\\l\\uab", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "Ab");

  // 4. **They nest and `\E` pops one**, where vim's `\E` clears everything.
  //    A case run replaces a case run and a `\Q` stacks, which is what
  //    decides which entry an `\E` ends.
  EXPECT_EQ(replaced("(x)", "x", "\\Uab\\Qc.d\\Ee.f", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABC\\.DE.F");
  EXPECT_EQ(replaced("(x)", "x", "\\Q\\Uab\\Ec.d", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABc\\.d");
  EXPECT_EQ(replaced("(x)", "x", "\\Uab\\Lcd\\Eef", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABcdef");
  EXPECT_EQ(replaced("(x)", "x", "\\Uab\\Qcd\\Uef\\Egh",
                GRX_REPLACE_GLOBAL, GRX_ENGINE_AUTO, perl), "ABCDEFgh");
  EXPECT_EQ(replaced("(x)", "x", "\\Ua\\Qb\\Ec\\Ed", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABCd");
  EXPECT_EQ(replaced("\\(x\\)", "x", "\\Uab\\ecd", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, vim), "ABcd");

  // `\F` is the seventh letter and a third *run*: a case **fold**, which no
  // other dialect here has and which dialects.md section 5.11 did not list
  // until the printable alphabet was enumerated against perl. The fold of
  // U+00DF is "ss" where its lowercase is U+00DF, so it is not `\L` by
  // another name, and it replaces a case run as `\L` does.
  EXPECT_EQ(replaced("(.+)", "AB", "\\F$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ab");
  EXPECT_EQ(replaced("(.+)", "\xC3\x9F", "\\F$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ss");
  EXPECT_EQ(replaced("(.+)", "\xC3\x9F", "\\L$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "\xC3\x9F");
  EXPECT_EQ(replaced("(.+)", "AB", "\\U$1\\F$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABab");
  EXPECT_EQ(replaced("(.+)", "AB", "\\FAB\\ECD", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "abCD");

  // `\Q` quotes every ASCII character that is not a word character, and
  // composes with a case run in either order.
  EXPECT_EQ(replaced("(.+)", "a.b c-d_e", "\\Q$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "a\\.b\\ c\\-d_e");
  EXPECT_EQ(replaced("(.+)", "ab.c", "\\Q\\U$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "AB\\.C");
  EXPECT_EQ(replaced("(.+)", "AB.c", "\\U\\Q$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "AB\\.C");

  // `\e` is **not** a terminator here, which is the sixth letter against
  // vim's seventh and why the two dialects need two tables. What it *is* in
  // perl is U+001B - the replacement being double-quotish - and this library
  // has not built that: `\Uab\ecd` is "AB\x1BCD" in perl and "ABECD" here,
  // the `\e` having become the letter "e" that the `\U` run then
  // upper-cased. The same gap covers `\t`, `\n`, `\x41` and `\x{42}`,
  // which perl decodes and this library reads as the bare letter; dialects.md
  // section 5.11 records it and `replace_diff.py` counts the rows rather than
  // leaving them out. Asserted as it is so that building it fails here.
  EXPECT_EQ(replaced("(x)", "x", "\\Uab\\ecd", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "ABECD");
  EXPECT_EQ(replaced("(x)", "x", "a\\tb", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "atb");

  // And the escape-anything rule still has what is left: `\$` is a dollar
  // and `\q` is a "q", which is what stops these six from being a licence.
  EXPECT_EQ(replaced("(x)", "x", "\\$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "$1");
  EXPECT_EQ(replaced("(x)", "x", "\\qz", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, perl), "qz");

  // PCRE2 has these only under PCRE2_SUBSTITUTE_EXTENDED, which this library
  // does not expose, so `\U` there is the two characters as written.
  EXPECT_EQ(replaced("(x)", "x", "\\U$1", GRX_REPLACE_GLOBAL,
                GRX_ENGINE_AUTO, GRX_SYNTAX_PCRE), "\\Ux");
}

TEST(Subst, ConcatenationJoinsASurrogatePairItCreated) {
  // **WTF-8 is not closed under concatenation**, and a replacement is
  // concatenation. A piece ending in an unpaired high surrogate and a piece
  // beginning with an unpaired low one are each valid WTF-8; put them
  // together and the six bytes between them spell a pair the CESU-8 way,
  // which this library refuses as *input*. So the output has to be joined,
  // or grx_regex_replace() hands back a string grx_regex_search() will not
  // take - which is what it did.
  //
  // The row is from check-oracle-replace's ecmascript arm, the first run
  // with unpaired surrogates in its subjects: `/(a)(b)(c)/u` with the
  // template `` $`X- `` over U+DC00 U+D800 "abcc". The prefix is written
  // twice, so the second copy's leading low surrogate lands against the
  // first copy's trailing high one.
  //
  // node's answer holds the joined character, and it could not do otherwise:
  // a JavaScript string is UTF-16, so concatenating [..., D800] with
  // [DC00, ...] *is* a string whose two units are one supplementary
  // character. This is the reference's behaviour rather than a tidy-up.
  const std::string high = "\xED\xA0\x80";          // U+D800
  const std::string low = "\xED\xB0\x80";           // U+DC00
  const std::string pair = "\xF0\x90\x80\x80";      // U+10000, the two joined
  const std::string subject = low + high + "abcc";
  const uint32_t options = GRX_OPT_UTF | GRX_OPT_WTF8;

  GRX_Regex * regex = nullptr;
  GRX_Error error;
  ASSERT_EQ(grx_regex_compile_with_allocator("(a)(b)(c)", 9,
                GRX_SYNTAX_ECMASCRIPT, options, nullptr, nullptr, &error,
                &regex),
      GRX_OK);
  GRX_Text text {};
  ASSERT_EQ(grx_regex_replace(regex, subject.data(), subject.size(), "$`X-",
                4, GRX_REPLACE_GLOBAL, nullptr, nullptr, &error, &text),
      GRX_OK);
  const std::string got(text.data, text.length);
  EXPECT_EQ(got, low + pair + high + "X-c");

  // And the point of it: the answer is something this library will read.
  // Before the join it was nine bytes that came back
  // GRX_DIAG_INVALID_SUBJECT_UTF8, which is a round trip a caller is
  // entitled to.
  GRX_Regex * dot = nullptr;
  ASSERT_EQ(grx_regex_compile_with_allocator(".", 1, GRX_SYNTAX_ECMASCRIPT,
                options, nullptr, nullptr, &error, &dot),
      GRX_OK);
  GRX_Match * match = nullptr;
  ASSERT_EQ(grx_match_create(dot, nullptr, &match), GRX_OK);
  int matched = 0;
  EXPECT_EQ(grx_regex_search(dot, got.data(), got.size(), 0, GRX_ENGINE_AUTO,
                nullptr, match, &matched),
      GRX_OK);
  EXPECT_TRUE(matched);
  grx_match_destroy(match);
  grx_regex_free(dot);
  grx_text_free(&text);

  // Without the option nothing is joined, because nothing can have been
  // built: a subject holding an unpaired surrogate is refused outright, and
  // the pass is skipped for every caller who did not ask.
  GRX_Regex * strict = nullptr;
  ASSERT_EQ(grx_regex_compile_with_allocator("(a)(b)(c)", 9,
                GRX_SYNTAX_ECMASCRIPT, GRX_OPT_UTF, nullptr, nullptr, &error,
                &strict),
      GRX_OK);
  GRX_Text refused {};
  EXPECT_EQ(grx_regex_replace(strict, subject.data(), subject.size(), "$`X-",
                4, GRX_REPLACE_GLOBAL, nullptr, nullptr, &error, &refused),
      GRX_ERR_INVALID);
  grx_regex_free(strict);

  // A pair already written as the four-byte scalar is left alone, and a high
  // surrogate that is *not* followed by a low one stays as itself: the join
  // must not reach either.
  GRX_Text other {};
  const std::string keeps = high + "-" + low;
  ASSERT_EQ(grx_regex_replace(regex, keeps.data(), keeps.size(), "X", 1,
                GRX_REPLACE_GLOBAL, nullptr, nullptr, &error, &other),
      GRX_OK);
  EXPECT_EQ(std::string(other.data, other.length), keeps);
  grx_text_free(&other);
  grx_regex_free(regex);
}
