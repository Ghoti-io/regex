/**
 * @file
 *
 * Every ECMAScript vector again, through the code-unit engine.
 *
 * The vectors were answered by JavaScript engines, whose strings are UTF-16,
 * and written down in bytes. Here the subject is turned back into what the
 * reference was given, the expected spans with it, and the answer has to be
 * theirs in every way there is of asking: in one step, in steps of one unit
 * of work, in Latin-1 where the text allows it, and changing between the two
 * widths as it goes. All of them have to cost the same work, too: that is
 * what makes a budget mean something.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <cstdint>
#include <string>
#include <vector>

#include "test_helpers.h"

#include "rxt.h"

namespace {

/** A subject in every form it is wanted in. */
struct Text {
  bool valid = true;            ///< Well-formed WTF-8.
  bool narrow = true;           ///< Fits Latin-1.
  std::u16string units;
  std::string bytes;            ///< Latin-1, when `narrow`.
  std::vector<size_t> unit_of;  ///< For each byte offset, or npos inside.
};

Text convert(const std::string & text) {
  Text out;
  out.unit_of.assign(text.size() + 1, std::string::npos);
  for (size_t i = 0; i < text.size();) {
    unsigned char c = static_cast<unsigned char>(text[i]);
    size_t width = c < 0x80 ? 1 : c < 0xC2 ? 0 : c < 0xE0 ? 2 : c < 0xF0 ? 3
        : c < 0xF5 ? 4 : 0;
    if (!width || i + width > text.size()) {
      out.valid = false;
      return out;
    }
    char32_t value = width == 1 ? c : c & (0xFFu >> (width + 1));
    for (size_t k = 1; k < width; k++) {
      value = (value << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3Fu);
    }
    out.unit_of[i] = out.units.size();
    if (value >= 0x10000) {
      out.units += static_cast<char16_t>(0xD800 + ((value - 0x10000) >> 10));
      out.units += static_cast<char16_t>(0xDC00 + ((value - 0x10000) & 0x3FF));
    }
    else {
      out.units += static_cast<char16_t>(value);
    }
    i += width;
  }
  out.unit_of[text.size()] = out.units.size();
  for (char16_t unit : out.units) {
    out.narrow = out.narrow && unit < 0x100;
    out.bytes += static_cast<char>(unit);
  }
  return out;
}

struct Answer {
  std::string text;
  uint64_t work = 0;
};

/** Search once, in steps of `step`, changing width each step if `mixed`. */
Answer ask(GRX_Run * run, const Text & subject, uint64_t step, bool narrow,
    bool mixed) {
  GRX_TextView wide
      = {subject.units.data(), subject.units.size(), GRX_TEXT_UTF16};
  GRX_TextView thin
      = {subject.bytes.data(), subject.bytes.size(), GRX_TEXT_LATIN1};
  Answer answer;
  EXPECT_EQ(grx_run_start(run, 0, GRX_RUN_NONE), GRX_OK);
  GRX_RunStatus status = GRX_RUN_MORE;
  while (status == GRX_RUN_MORE) {
    uint64_t before = grx_run_work(run);
    GRX_Result result
        = grx_run_step(run, narrow ? &thin : &wide, step, &status);
    if (result != GRX_OK) {
      answer.text = grx_diag_string(grx_match_error(grx_run_match(run))->diag);
      break;
    }
    uint64_t did = grx_run_work(run) - before;
    if (did > step || (status == GRX_RUN_MORE && did != step)) {
      answer.text = "a step of " + std::to_string(step) + " did "
          + std::to_string(did);
      return answer;
    }
    narrow = mixed ? !narrow : narrow;
  }
  answer.work = grx_run_work(run);
  if (status == GRX_RUN_NO_MATCH) {
    answer.text = "nomatch";
  }
  const GRX_Match * match = grx_run_match(run);
  for (size_t i = 0; status == GRX_RUN_MATCHED && i < grx_match_count(match);
      i++) {
    GRX_Capture capture;
    EXPECT_EQ(grx_match_group(match, i, &capture), GRX_OK);
    answer.text += i ? " " : "";
    answer.text += capture.start == GRX_NPOS
        ? std::string("-")
        : std::to_string(capture.start) + "-" + std::to_string(capture.end);
  }
  return answer;
}

/** What the record expects, in units. */
std::string expected(
    const grxtest::Record & record, const Text & subject, size_t groups) {
  if (record.expectation == grxtest::Expectation::NoMatch) {
    return "nomatch";
  }
  std::string out;
  for (size_t i = 0; i < groups; i++) {
    out += i ? " " : "";
    if (i >= record.spans.size() || !record.spans[i].set) {
      out += "-";
      continue;
    }
    size_t start = subject.unit_of.at(record.spans[i].start);
    size_t end = subject.unit_of.at(record.spans[i].end);
    EXPECT_NE(start, std::string::npos);
    EXPECT_NE(end, std::string::npos);
    out += std::to_string(start) + "-" + std::to_string(end);
  }
  return out;
}

} // namespace

TEST(UnitConformance, EveryEcmascriptVectorAgreesHoweverItIsRun) {
  size_t matched = 0;
  size_t refused = 0;
  size_t compiled = 0;
  size_t narrow = 0;
  size_t passed_over = 0;
  size_t failures = 0;
  for (const std::string & path :
      grxtest::find_vector_files(grxtest::data("vectors/ecmascript"))) {
    grxtest::VectorFile file;
    std::string error;
    ASSERT_TRUE(grxtest::read_vector_file(path, &file, &error)) << error;
    for (const grxtest::Record & record : file.records) {
      if (record.syntax != GRX_SYNTAX_ECMASCRIPT || !record.skip.empty()
          || record.has_limits
          || record.expectation == grxtest::Expectation::Limit) {
        passed_over++; // A limit is about the other engines' accounting.
        continue;
      }
      Text pattern = convert(record.pattern);
      Text subject = convert(record.subject);
      if (!pattern.valid || !subject.valid) {
        passed_over++;
        continue;
      }
      GRX_TextView source
          = {pattern.units.data(), pattern.units.size(), GRX_TEXT_UTF16};
      GRX_Regex * regex = nullptr;
      GRX_Error diag;
      GRX_Result result = grx_regex_compile_text(&source, record.syntax,
          record.options | GRX_OPT_UTF16, nullptr, nullptr, nullptr, &diag,
          &regex);
      std::string wrong;
      switch (record.expectation) {
        case grxtest::Expectation::Error:
        case grxtest::Expectation::Refused:
          refused++;
          if (result == GRX_OK) {
            wrong = "it compiled";
          }
          break;
        case grxtest::Expectation::Compiles:
          compiled++;
          if (result != GRX_OK) {
            wrong = diag.message;
          }
          break;
        default: {
          if (result != GRX_OK) {
            wrong = diag.message;
            break;
          }
          matched++;
          GRX_Limits limits;
          grx_limits_default(&limits);
          limits.max_backtrack = 0;
          limits.max_match_memory = 0;
          GRX_Run * run = nullptr;
          ASSERT_EQ(grx_run_create(regex, &limits, nullptr, &run), GRX_OK);
          std::string want = expected(record, subject,
              grx_match_count(grx_run_match(run)));
          Answer whole = ask(run, subject, GRX_RUN_UNBOUNDED, false, false);
          std::vector<Answer> others = {ask(run, subject, 1, false, false),
              ask(run, subject, 7, false, false)};
          if (subject.narrow) {
            narrow++;
            others.push_back(
                ask(run, subject, GRX_RUN_UNBOUNDED, true, false));
            others.push_back(ask(run, subject, 1, true, true));
          }
          if (whole.text != want) {
            wrong = "answered " + whole.text + ", not " + want;
          }
          for (const Answer & other : others) {
            if (other.text != whole.text || other.work != whole.work) {
              wrong += "; another way: " + other.text + " for "
                  + std::to_string(other.work) + ", not "
                  + std::to_string(whole.work);
            }
          }
          grx_run_destroy(run);
        }
      }
      grx_regex_free(regex);
      if (!wrong.empty() && failures++ < 40) {
        ADD_FAILURE() << record.source << ":" << record.line << "\n"
                      << record.text << wrong;
      }
    }
  }
  printf("[ units    ] %zu matched, %zu of them in Latin-1 too; %zu compiled, "
         "%zu refused, %zu passed over\n",
      matched, narrow, compiled, refused, passed_over);
  EXPECT_EQ(failures, 0u);
  EXPECT_GT(matched, 1000u);
  EXPECT_GT(narrow, 1000u);
  EXPECT_GT(refused, 100u);
}

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
