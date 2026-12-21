/**
 * @file
 *
 * Patterns given as text in an encoding other than UTF-8, and the edition a
 * caller asks for.
 *
 * Two claims. The same pattern is the same pattern whichever encoding it
 * comes in, which the ECMAScript corpus is large enough to say something
 * about; and every offset counts the units the caller gave, which needs the
 * expected number written down.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <cstdint>
#include <string>
#include <vector>

#include "test_helpers.h"

namespace {

/** UTF-8, or WTF-8, to UTF-16 code units. */
std::u16string to_utf16(const std::string & text) {
  std::u16string out;
  for (size_t i = 0; i < text.size();) {
    unsigned char c = static_cast<unsigned char>(text[i]);
    size_t width = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    char32_t value = width == 1 ? c : c & (0xFFu >> (width + 1));
    for (size_t k = 1; k < width; k++) {
      value = (value << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3Fu);
    }
    if (value >= 0x10000) {
      out += static_cast<char16_t>(0xD800 + ((value - 0x10000) >> 10));
      out += static_cast<char16_t>(0xDC00 + ((value - 0x10000) & 0x3FF));
    }
    else {
      out += static_cast<char16_t>(value);
    }
    i += width;
  }
  return out;
}

GRX_TextView view(const std::u16string & text) {
  return {text.data(), text.size(), GRX_TEXT_UTF16};
}

GRX_TextView latin1(const std::string & text) {
  return {text.data(), text.size(), GRX_TEXT_LATIN1};
}

GRX_TextView utf8(const std::string & text) {
  return {text.data(), text.size(), GRX_TEXT_UTF8};
}

struct Parsed {
  GRX_Pattern * pattern = nullptr;
  GRX_Error error;
  GRX_Result result;

  Parsed(const GRX_TextView & text, GRX_Syntax syntax, uint32_t options = 0,
      const GRX_DialectOptions * dialect = nullptr,
      const GRX_Limits * limits = nullptr) {
    result = grx_pattern_parse_text(&text, syntax, options, dialect, limits,
        nullptr, &error, &pattern);
  }
  ~Parsed() { grx_pattern_free(pattern); }
  Parsed(const Parsed &) = delete;
  Parsed & operator=(const Parsed &) = delete;

  std::string dump() const {
    return grxtest::capture_dump(
        [&](FILE * out) { grx_pattern_dump(pattern, out); });
  }
};

/** A dump without its `@offset+length` fields. */
std::string without_offsets(const std::string & dump) {
  std::string out;
  for (size_t i = 0; i < dump.size(); i++) {
    if (dump[i] == '@') {
      while (i + 1 < dump.size()
          && (dump[i + 1] == '+'
              || (dump[i + 1] >= '0' && dump[i + 1] <= '9'))) {
        i++;
      }
      continue;
    }
    out += dump[i];
  }
  return out;
}

bool ascii(const std::string & text) {
  for (char c : text) {
    if (static_cast<unsigned char>(c) >= 0x80) {
      return false;
    }
  }
  return true;
}

struct Case {
  const char * pattern;
  uint32_t options;
};

const Case PATTERNS[] = {
    {"", 0}, {"abc", 0}, {"(a+)|[b-d]{2,3}?", 0}, {"(?<n>x)\\k<n>", 0},
    {"\u00E9+", 0}, {"[\u00E0-\u00FF]\u00B5", 0}, {"\u20AC(\u20AC)", 0},
    {"\U0001F600+[\U0001F600-\U0001F64F]", GRX_OPT_UTF},
    {"(?<\u00E9t\u00E9>\u00E9)\\k<\u00E9t\u00E9>", 0},
    {"\\p{L}\u00E9(?=\u20AC)", GRX_OPT_UTF},
};

} // namespace

TEST(PatternText, TheSamePatternIsTheSameTreeInEveryEncoding) {
  size_t wide = 0;
  size_t narrow = 0;
  for (const Case & c : PATTERNS) {
    SCOPED_TRACE(c.pattern);
    std::string text = c.pattern;
    Parsed from_utf8(utf8(text), GRX_SYNTAX_ECMASCRIPT, c.options);
    ASSERT_EQ(from_utf8.result, GRX_OK) << from_utf8.error.message;
    std::u16string units = to_utf16(text);
    Parsed from_utf16(view(units), GRX_SYNTAX_ECMASCRIPT, c.options);
    ASSERT_EQ(from_utf16.result, GRX_OK) << from_utf16.error.message;
    if (ascii(text)) {
      EXPECT_EQ(from_utf16.dump(), from_utf8.dump());
    }
    else {
      wide++;
      EXPECT_EQ(without_offsets(from_utf16.dump()),
          without_offsets(from_utf8.dump()));
      EXPECT_NE(from_utf16.dump(), from_utf8.dump())
          << "the offsets are still in bytes";
    }

    std::string bytes;
    bool fits = true;
    for (char16_t unit : units) {
      fits = fits && unit < 0x100;
      bytes += static_cast<char>(unit);
    }
    if (fits) {
      narrow++;
      Parsed from_latin1(latin1(bytes), GRX_SYNTAX_ECMASCRIPT, c.options);
      ASSERT_EQ(from_latin1.result, GRX_OK) << from_latin1.error.message;
      EXPECT_EQ(from_latin1.dump(), from_utf16.dump());
    }
  }
  EXPECT_GE(wide, 5u);
  EXPECT_GE(narrow, 5u);
}

TEST(PatternText, NodeOffsetsCountTheCallersUnits) {
  // A literal of three units, a group of three and a class of five.
  std::u16string text = u"\u00E9\u20ACz(\u20AC)[\u20AC-\u20AF]";
  Parsed parsed(view(text), GRX_SYNTAX_ECMASCRIPT);
  ASSERT_EQ(parsed.result, GRX_OK);
  std::string dump = parsed.dump();
  EXPECT_NE(dump.find("group @3+3"), std::string::npos) << dump;
  EXPECT_NE(dump.find("class @6+5"), std::string::npos) << dump;
}

TEST(PatternText, ErrorOffsetsCountTheCallersUnits) {
  struct {
    const char16_t * pattern;
    uint32_t options;
    GRX_Diag diag;
    size_t offset;
  } cases[] = {
      {u"\u20AC\u20AC(", 0, GRX_DIAG_UNMATCHED_OPEN_PAREN, 2},
      {u"\u20AC\u20AC)", 0, GRX_DIAG_UNMATCHED_CLOSE_PAREN, 2},
      {u"\u00E9**", 0, GRX_DIAG_DOUBLE_QUANTIFIER, 2},
      {u"\U0001F600\\p{Nope}", GRX_OPT_UTF, GRX_DIAG_UNKNOWN_PROPERTY, 2},
      // A lone surrogate is refused where it stands, without GRX_OPT_WTF8.
      {u"\u20ACa\xD800" u"b", GRX_OPT_UTF, GRX_DIAG_INVALID_UTF8_IN_PATTERN, 2},
  };
  for (const auto & c : cases) {
    std::u16string text = c.pattern;
    Parsed parsed(view(text), GRX_SYNTAX_ECMASCRIPT, c.options);
    EXPECT_EQ(parsed.result, GRX_ERR_SYNTAX);
    EXPECT_EQ(parsed.error.diag, c.diag) << parsed.error.message;
    EXPECT_EQ(parsed.error.offset, c.offset) << parsed.error.message;
    EXPECT_GE(parsed.error.length, 1u);
    EXPECT_LE(parsed.error.offset + parsed.error.length, text.size());
    EXPECT_NE(std::string(parsed.error.message)
                  .find("offset " + std::to_string(c.offset)),
        std::string::npos)
        << parsed.error.message;
  }
}

TEST(PatternText, ACompileErrorAfterTheParseIsInTheCallersUnitsToo) {
  GRX_Limits limits;
  grx_limits_default(&limits);
  limits.max_program_size = 40;
  std::u16string text = u"\u20AC\u20AC\u20AC(?:ab){100}";
  GRX_TextView source = view(text);
  GRX_Error error;
  GRX_Regex * regex = nullptr;
  EXPECT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT, 0, nullptr,
                &limits, nullptr, &error, &regex),
      GRX_ERR_LIMIT);
  EXPECT_EQ(error.diag, GRX_DIAG_LIMIT_PROGRAM_SIZE);
  ASSERT_NE(error.offset, GRX_NPOS);
  EXPECT_GE(error.offset, 3u);
  EXPECT_LE(error.offset + error.length, text.size());
}

TEST(PatternText, TheLengthLimitCountsTheCallersUnits) {
  GRX_Limits limits;
  grx_limits_default(&limits);
  limits.max_pattern_length = 4;
  std::u16string fits(4, u'\u20AC');
  std::u16string over(5, u'\u20AC');
  Parsed a(view(fits), GRX_SYNTAX_ECMASCRIPT, 0, nullptr, &limits);
  EXPECT_EQ(a.result, GRX_OK);
  Parsed b(view(over), GRX_SYNTAX_ECMASCRIPT, 0, nullptr, &limits);
  EXPECT_EQ(b.result, GRX_ERR_LIMIT);
  EXPECT_EQ(b.error.diag, GRX_DIAG_LIMIT_PATTERN_LENGTH);
}

TEST(PatternText, AnyDialectTakesAnyEncoding) {
  // PCRE's callout carries an offset of its own into the pattern.
  std::u16string text = u"\u20AC(?C\"s\")b";
  GRX_TextView source = view(text);
  GRX_Regex * regex = nullptr;
  ASSERT_EQ(grx_regex_compile_text(&source, GRX_SYNTAX_PCRE, GRX_OPT_UTF,
                nullptr, nullptr, nullptr, nullptr, &regex),
      GRX_OK);
  GRX_SearchOptions options;
  grx_search_options_default(&options);
  std::vector<size_t> seen;
  options.callout = [](const GRX_Callout * at, int *, void * data) {
    auto * out = static_cast<std::vector<size_t> *>(data);
    out->push_back(at->string_offset);
    out->push_back(at->pattern_offset);
    return GRX_OK;
  };
  options.callout_data = &seen;
  int matched = 0;
  std::string subject = "\u20ACb";
  EXPECT_EQ(grx_regex_search_ex(regex, subject.data(), subject.size(),
                &options, nullptr, &matched),
      GRX_OK);
  EXPECT_TRUE(matched);
  EXPECT_EQ(seen, (std::vector<size_t> {5, 8}));
  grx_regex_free(regex);
}

TEST(PatternText, BadViewsAreRefused) {
  GRX_Pattern * pattern = nullptr;
  auto parse = [&](const GRX_TextView * text) {
    return grx_pattern_parse_text(text, GRX_SYNTAX_ECMASCRIPT, 0, nullptr,
        nullptr, nullptr, nullptr, &pattern);
  };
  EXPECT_EQ(parse(nullptr), GRX_ERR_INVALID);
  GRX_TextView text = {nullptr, 1, GRX_TEXT_UTF16};
  EXPECT_EQ(parse(&text), GRX_ERR_INVALID);
  text = {"a", 1, GRX_TEXT_ENCODING_COUNT};
  EXPECT_EQ(parse(&text), GRX_ERR_INVALID);
  text = {nullptr, 0, GRX_TEXT_UTF16};
  EXPECT_EQ(parse(&text), GRX_OK);
  grx_pattern_free(pattern);
}

TEST(PatternText, EveryAllocationFailureIsReportedAndNothingLeaks) {
  std::u16string text = u"(?<n>\u20AC+)[\u20AC-\u20AF]{2}\\k<n>";
  GRX_TextView source = view(text);
  long failures = 0;
  for (long n = 1;; n++) {
    ASSERT_LT(n, 10000);
    grxtest::FailingAllocator allocator(n);
    GRX_Regex * regex = nullptr;
    GRX_Error error;
    GRX_Result result = grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
        0, nullptr, nullptr, allocator.get(), &error, &regex);
    grx_regex_free(regex);
    EXPECT_EQ(allocator.live(), 0) << "allocation " << n;
    if (!allocator.failed()) {
      EXPECT_EQ(result, GRX_OK);
      break;
    }
    if (result != GRX_OK) {
      failures++;
      EXPECT_EQ(result, GRX_ERR_OOM);
      EXPECT_EQ(error.diag, GRX_DIAG_OUT_OF_MEMORY);
    }
  }
  EXPECT_GT(failures, 5);
}

TEST(Edition, TheAcceptedOnesAndNoOthers) {
  EXPECT_EQ(grx_syntax_edition(GRX_SYNTAX_ECMASCRIPT), 17u);
  EXPECT_EQ(grx_syntax_edition(GRX_SYNTAX_PERL), 0u);
  EXPECT_EQ(grx_syntax_edition(GRX_SYNTAX_COUNT), 0u);

  std::string text = "(?i:a)(?:(?<n>a)|(?<n>b))";
  for (uint32_t edition = 0; edition < 40; edition++) {
    GRX_DialectOptions dialect = {edition, 0};
    Parsed parsed(utf8(text), GRX_SYNTAX_ECMASCRIPT, 0, &dialect);
    if (edition == 0 || edition == 16 || edition == 17) {
      EXPECT_EQ(parsed.result, GRX_OK) << edition;
    }
    else {
      EXPECT_EQ(parsed.result, GRX_ERR_UNSUPPORTED) << edition;
      EXPECT_EQ(parsed.error.diag, GRX_DIAG_EDITION_NOT_SUPPORTED) << edition;
    }
  }
}

TEST(Edition, ADialectWithoutEditionsRefusesOne) {
  for (int syntax = 0; syntax < GRX_SYNTAX_COUNT; syntax++) {
    if (grx_syntax_edition(static_cast<GRX_Syntax>(syntax))) {
      continue;
    }
    GRX_DialectOptions dialect = {17, 0};
    Parsed parsed(utf8("a"), static_cast<GRX_Syntax>(syntax), 0, &dialect);
    EXPECT_EQ(parsed.result, GRX_ERR_UNSUPPORTED) << syntax;
    EXPECT_EQ(parsed.error.diag, GRX_DIAG_EDITION_NOT_SUPPORTED) << syntax;
  }
}

TEST(Edition, NoFeatureBitIsAcceptedToday) {
  for (int bit = 0; bit < 64; bit++) {
    GRX_DialectOptions dialect = {17, uint64_t {1} << bit};
    Parsed parsed(utf8("a"), GRX_SYNTAX_ECMASCRIPT, 0, &dialect);
    EXPECT_EQ(parsed.result, GRX_ERR_UNSUPPORTED) << bit;
    EXPECT_EQ(parsed.error.diag, GRX_DIAG_FEATURE_NOT_SUPPORTED) << bit;
  }
}

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
