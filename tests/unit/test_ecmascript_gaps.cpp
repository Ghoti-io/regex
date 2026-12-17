/**
 * @file
 *
 * The known differences between the ECMAScript front end and ECMA-262, 17th
 * edition, as tests that fail when one of them changes.
 *
 * documentation/ecmascript-audit.md describes each id. These are expected
 * failures and not skips: every case is run, and the test fails both when the
 * library starts giving the required answer and when it gives any third one.
 * A fix therefore cannot land without the case becoming an ordinary test and
 * the row leaving the audit.
 *
 * Cases that are a pattern and a subject are rows of
 * tests/data/ecmascript_gaps/gaps.tsv. The ones here need the API itself: a
 * step budget, a callout, or an entry point that does not exist yet.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "test_helpers.h"

namespace {

std::string read_file(const std::string & path) {
  std::ifstream in(path, std::ios::binary);
  EXPECT_TRUE(in.good()) << "cannot read " << path;
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}

std::vector<std::string> split(const std::string & text,
    const std::string & separator) {
  std::vector<std::string> out;
  size_t from = 0;
  for (size_t at; (at = text.find(separator, from)) != std::string::npos;
      from = at + separator.size()) {
    out.push_back(text.substr(from, at - from));
  }
  out.push_back(text.substr(from));
  return out;
}

/** <U+XXXX> to UTF-8, and a surrogate to its three WTF-8 bytes. */
std::string decode(const std::string & text) {
  std::string out;
  for (size_t at = 0; at < text.size();) {
    if (text.compare(at, 3, "<U+") != 0) {
      out += text[at++];
      continue;
    }
    size_t end = text.find('>', at);
    unsigned long c = std::strtoul(text.c_str() + at + 3, nullptr, 16);
    at = end + 1;
    if (c < 0x80) {
      out += static_cast<char>(c);
    }
    else if (c < 0x800) {
      out += static_cast<char>(0xC0 | (c >> 6));
      out += static_cast<char>(0x80 | (c & 0x3F));
    }
    else if (c < 0x10000) {
      out += static_cast<char>(0xE0 | (c >> 12));
      out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (c & 0x3F));
    }
    else {
      out += static_cast<char>(0xF0 | (c >> 18));
      out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
      out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (c & 0x3F));
    }
  }
  return out;
}

std::string refusal(GRX_Result result) {
  switch (result) {
  case GRX_ERR_SYNTAX:
    return "syntax";
  case GRX_ERR_UNSUPPORTED:
    return "unsupported";
  case GRX_ERR_LIMIT:
    return "limit";
  case GRX_ERR_INVALID:
    return "invalid";
  default:
    return "result " + std::to_string(static_cast<int>(result));
  }
}

std::string spans(const GRX_Match * match) {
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

struct Compiled {
  GRX_Regex * regex = nullptr;
  GRX_Match * match = nullptr;
  GRX_Result result = GRX_OK;

  Compiled(const std::string & pattern, const std::string & flags,
      uint32_t extra = 0) {
    uint32_t options = 0;
    result = grx_options_parse(
        GRX_SYNTAX_ECMASCRIPT, flags.c_str(), &options, nullptr);
    if (result == GRX_OK) {
      result = grx_regex_compile_with_allocator(pattern.data(), pattern.size(),
          GRX_SYNTAX_ECMASCRIPT, options | extra, nullptr, nullptr, nullptr,
          &regex);
    }
    if (result == GRX_OK) {
      EXPECT_EQ(grx_match_create(regex, nullptr, &match), GRX_OK);
    }
  }
  ~Compiled() {
    grx_match_destroy(match);
    grx_regex_free(regex);
  }
  Compiled(const Compiled &) = delete;
  Compiled & operator=(const Compiled &) = delete;
};

/** What the library answers today, in the notation gaps.tsv uses. */
std::string answer(const std::string & mode, const std::string & option,
    const std::string & flags, const std::string & pattern,
    const std::string & subject) {
  Compiled c(pattern, flags == "-" ? "" : flags,
      option == "wtf8" ? static_cast<uint32_t>(GRX_OPT_WTF8) : 0u);
  if (c.result != GRX_OK) {
    return "compile:" + refusal(c.result);
  }
  int matched = 0;
  GRX_Result result = grx_regex_search_ex(c.regex, subject.data(),
      subject.size(), nullptr, c.match, &matched);
  std::string out;
  while (result == GRX_OK && matched) {
    out += out.empty() ? "" : ";";
    out += spans(c.match);
    if (mode != "all") {
      return out;
    }
    result = grx_regex_search_next(c.regex, subject.data(), subject.size(),
        nullptr, c.match, &matched);
  }
  if (result != GRX_OK) {
    return "search:" + refusal(result);
  }
  return out.empty() ? "nomatch" : out;
}

struct Row {
  std::string id, mode, option, flags, pattern, subject, required, unit, today;
};

std::vector<Row> gap_rows() {
  std::vector<Row> rows;
  std::istringstream in(read_file(grxtest::data("ecmascript_gaps/gaps.tsv")));
  for (std::string line; std::getline(in, line);) {
    if (line.empty() || line[0] == '#') {
      continue;
    }
    std::vector<std::string> f = split(line, "\t");
    EXPECT_EQ(f.size(), 10u) << line;
    if (f.size() == 10) {
      rows.push_back({f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8]});
    }
  }
  return rows;
}

/** The ids whose cases are C++ below rather than rows of the file. */
const char * const CODE_GAPS[] = {
    "ES-11", "ES-12", "ES-13", "ES-14", "ES-15"};

GRX_Limits steps(size_t max_steps) {
  GRX_Limits limits;
  grx_limits_default(&limits);
  limits.max_steps = max_steps;
  return limits;
}

/**
 * Every GRX_API function a public header declares: the identifier before the
 * first `(` after each GRX_API. Not std::regex, which GCC 16 cannot compile
 * under the sanitizers with -Werror.
 */
std::set<std::string> declared(const std::string & header) {
  std::string text = read_file(std::string(GRX_REPO_ROOT)
      + "/include/ghoti.io/regex/" + header);
  std::set<std::string> names;
  for (size_t at = 0; (at = text.find("\nGRX_API ", at)) != std::string::npos;
      at++) {
    size_t end = text.find('(', at);
    while (end > at && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
      end--;
    }
    size_t begin = end;
    while (begin > at
        && (std::isalnum(static_cast<unsigned char>(text[begin - 1]))
            || text[begin - 1] == '_')) {
      begin--;
    }
    names.insert(text.substr(begin, end - begin));
  }
  return names;
}

} // namespace

TEST(EcmascriptGaps, EveryRowStillAnswersAsRecorded) {
  std::vector<Row> rows = gap_rows();
  ASSERT_FALSE(rows.empty());
  for (const Row & row : rows) {
    SCOPED_TRACE(row.id + " /" + row.pattern + "/" + row.flags + " on \""
        + row.subject + "\" (" + row.mode + ", " + row.option + ")");
    std::vector<std::string> required = split(row.required, " | ");
    std::string got = answer(row.mode, row.option, row.flags,
        decode(row.pattern), decode(row.subject));
    bool fixed = false;
    for (const std::string & one : required) {
      // Today's answer is in bytes. A required answer in code units can spell
      // the same digits only where the two encodings agree, which no row may.
      EXPECT_NE(one, row.today) << "a row that records no difference";
      fixed = fixed || got == one;
    }
    EXPECT_FALSE(fixed)
        << "this gap is fixed: make the case an ordinary test, delete its "
           "row, and update documentation/ecmascript-audit.md";
    if (!fixed) {
      EXPECT_EQ(got, row.today)
          << "the answer changed and is still not the required one ("
          << row.required << ", in " << row.unit << ")";
    }
  }
}

// ES-11. The budget is in steps, and a scan for a place to start is not
// charged, so a search can read any amount of subject under any budget.
TEST(EcmascriptGaps, TheStepBudgetDoesNotChargeAScan) {
  Compiled c("b", "u");
  ASSERT_EQ(c.result, GRX_OK);
  std::string subject(100000, 'a');
  GRX_Limits limits = steps(10);
  int matched = 1;
  EXPECT_EQ(grx_regex_search(c.regex, subject.data(), subject.size(), 0,
                GRX_ENGINE_AUTO, &limits, c.match, &matched),
      GRX_OK)
      << "ES-11 may be fixed: the budget now ends this search";
  EXPECT_FALSE(matched);
  EXPECT_LT(grx_match_steps(c.match), 10u)
      << "ES-11 may be fixed: the scan is now charged";
}

// ES-12. A search that exhausts its budget keeps no state: asking again does
// the same work and stops at the same place.
TEST(EcmascriptGaps, AnExhaustedSearchCannotBeContinued) {
  // Some 300,000 steps in all: the backreference keeps the backtracker from
  // remembering states it has already failed in.
  Compiled c("(a+)+\\1$", "");
  ASSERT_EQ(c.result, GRX_OK);
  std::string subject = std::string(14, 'a') + "!";
  GRX_Limits limits = steps(1000);
  int matched = 0;
  size_t first = 0;
  // Far more calls than the whole search needs, 1000 steps at a time.
  for (int call = 0; call < 1000; call++) {
    GRX_Result result = grx_regex_search(c.regex, subject.data(),
        subject.size(), 0, GRX_ENGINE_BACKTRACK, &limits, c.match, &matched);
    ASSERT_EQ(result, GRX_ERR_LIMIT)
        << "ES-12 is fixed: repeated calls finish the search";
    if (call == 0) {
      first = grx_match_steps(c.match);
    }
    ASSERT_EQ(grx_match_steps(c.match), first);
  }
  // The control: the search does finish when the budget covers it.
  GRX_Limits enough = steps(0);
  EXPECT_EQ(grx_regex_search(c.regex, subject.data(), subject.size(), 0,
                GRX_ENGINE_BACKTRACK, &enough, c.match, &matched),
      GRX_OK);
  EXPECT_FALSE(matched);
}

// ES-13. The only hook into a running match is the callout, which fires at
// `(?C)`, a construct ECMAScript does not have.
TEST(EcmascriptGaps, ARunningMatchCannotBeInterrupted) {
  Compiled c("(a+)+$", "");
  ASSERT_EQ(c.result, GRX_OK);
  std::string subject = std::string(12, 'a') + "!";
  int calls = 0;
  GRX_SearchOptions options;
  grx_search_options_default(&options);
  options.callout = [](const GRX_Callout *, int *, void * data) {
    ++*static_cast<int *>(data);
    return GRX_ERR_LIMIT;
  };
  options.callout_data = &calls;
  int matched = 0;
  EXPECT_EQ(grx_regex_search_ex(c.regex, subject.data(), subject.size(),
                &options, c.match, &matched),
      GRX_OK);
  EXPECT_EQ(calls, 0) << "ES-13 is fixed: the caller's hook ran";
}

// ES-14 and ES-15, and the gaps that will be closed by a new entry point
// rather than by a changed answer (ES-06, ES-07, ES-11, ES-12, ES-13): no
// case above can see an API arrive, so these pin the API as it stands.
TEST(EcmascriptGaps, TheApiStillLacksWhatTheAuditSaysItLacks) {
  const std::set<std::string> exec = {"grx_match_count", "grx_match_create",
      "grx_match_destroy", "grx_match_dump", "grx_match_engine",
      "grx_match_error", "grx_match_group", "grx_match_group_named",
      "grx_match_mark", "grx_match_span", "grx_match_steps",
      "grx_regex_match", "grx_regex_match_ex", "grx_regex_search",
      "grx_regex_search_ex", "grx_regex_search_next",
      "grx_search_options_default"};
  EXPECT_EQ(declared("exec.h"), exec)
      << "exec.h changed: if the new function takes UTF-16, continues a match "
         "or interrupts one, move ES-06, ES-07 and ES-11 to ES-13 onto it";

  const std::set<std::string> compile = {"grx_facts_init",
      "grx_regex_capture_count", "grx_regex_capture_index",
      "grx_regex_capture_name", "grx_regex_compile",
      "grx_regex_compile_pattern", "grx_regex_compile_with_allocator",
      "grx_regex_dump", "grx_regex_facts", "grx_regex_free",
      "grx_regex_program_size", "grx_regex_syntax"};
  EXPECT_EQ(declared("compile.h"), compile)
      << "compile.h changed: see whether ES-14 (a compile that can be polled) "
         "or ES-15 (an edition argument) is now closed";

  // ES-06: no entry point takes 16-bit code units.
  for (const char * header : {"exec.h", "compile.h", "subst.h", "pattern.h"}) {
    std::string text = read_file(
        std::string(GRX_REPO_ROOT) + "/include/ghoti.io/regex/" + header);
    EXPECT_EQ(text.find("uint16_t"), std::string::npos) << header;
    EXPECT_EQ(text.find("char16_t"), std::string::npos) << header;
    // ES-15: nothing names an edition.
    EXPECT_EQ(text.find("edition"), std::string::npos) << header;
  }

  // A new member is the other way a hook or a budget could arrive.
  EXPECT_EQ(sizeof(GRX_SearchOptions), 2 * sizeof(size_t)
          + 2 * sizeof(uint32_t) + 3 * sizeof(void *))
      << "GRX_SearchOptions changed: see ES-11 to ES-13";
}

TEST(EcmascriptGaps, TheAuditAndTheTestsNameTheSameGaps) {
  std::set<std::string> tested;
  for (const Row & row : gap_rows()) {
    tested.insert(row.id);
  }
  for (const char * id : CODE_GAPS) {
    tested.insert(id);
  }

  std::set<std::string> written;
  std::istringstream in(read_file(
      std::string(GRX_REPO_ROOT) + "/documentation/ecmascript-audit.md"));
  for (std::string line; std::getline(in, line);) {
    // A row of the audit's gap table: "| ES-NN | ...".
    if (line.rfind("| ES-", 0) == 0) {
      written.insert(line.substr(2, line.find(' ', 2) - 2));
    }
  }
  ASSERT_FALSE(written.empty());
  EXPECT_EQ(written, tested);
}

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
