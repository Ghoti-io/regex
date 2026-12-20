/**
 * @file
 *
 * This library's Unicode property tables, dumped for comparison.
 *
 * `--list` prints every canonical property name, one per line, and
 * `--list-numeric` prints the Numeric_Value ones as `nv=<value>`. Otherwise
 * each input line is a property name and each output line is
 * `<name>\t<lo>-<hi> <lo>-<hi> ...` in hexadecimal, or `<name>\tunknown`.
 *
 * `--perl` resolves those input lines under Perl's spelling rule instead of
 * ECMAScript's. Only `nv` needs it - it is the one property no strict
 * dialect can reach - and it means the differ measures the lookup a pattern
 * actually performs, rational parser included, rather than the table behind
 * it.
 *
 * `--matching <dialect>` asks about a *pattern* instead, which is where the
 * options a property is compiled under show: each input line is
 * `<flags>\t<pattern>`, the flags in the dialect's own letters, and each output
 * line is the flags, the pattern and the ranges of the scalar values the
 * pattern matches whole, or `refused`. Used by
 * tools/oracle/caseless_property_diff.py.
 *
 * Ranges rather than code points, because a property is stored as ranges and
 * printing 1.1 million lines to compare 700 would be slower than the
 * comparison. Used by tools/oracle/property_diff.py and
 * tools/oracle/numeric_property_diff.py.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <ghoti.io/regex/regex.h>
#include <stdio.h>
#include <string.h>

#include "../../src/unicode/tables/tables_internal.h"
#include "../../src/unicode/unicode_internal.h"

/** The longest property name this tool will read. */
#define MAX_NAME 256

/** One property's code points, materialised from ghoti.io-unicode. */
static GUNI_Range ranges[GRX_PROPERTY_RANGES_MAX];

/** Every scalar value in order, as one UTF-8 subject. */
static char every_scalar[4 * 0x110000];
static size_t every_scalar_length = 0;

static void build_subject(void) {
  for (uint32_t codepoint = 0; codepoint <= 0x10FFFF; codepoint++) {
    if (codepoint >= 0xD800 && codepoint <= 0xDFFF) {
      continue;
    }
    char * out = every_scalar + every_scalar_length;
    if (codepoint < 0x80) {
      out[0] = (char)codepoint;
      every_scalar_length += 1;
    }
    else if (codepoint < 0x800) {
      out[0] = (char)(0xC0 | (codepoint >> 6));
      out[1] = (char)(0x80 | (codepoint & 0x3F));
      every_scalar_length += 2;
    }
    else if (codepoint < 0x10000) {
      out[0] = (char)(0xE0 | (codepoint >> 12));
      out[1] = (char)(0x80 | ((codepoint >> 6) & 0x3F));
      out[2] = (char)(0x80 | (codepoint & 0x3F));
      every_scalar_length += 3;
    }
    else {
      out[0] = (char)(0xF0 | (codepoint >> 18));
      out[1] = (char)(0x80 | ((codepoint >> 12) & 0x3F));
      out[2] = (char)(0x80 | ((codepoint >> 6) & 0x3F));
      out[3] = (char)(0x80 | (codepoint & 0x3F));
      every_scalar_length += 4;
    }
  }
}

/** The scalar value whose UTF-8 starts at `bytes`. */
static uint32_t decode(const char * bytes) {
  const unsigned char * b = (const unsigned char *)bytes;
  if (b[0] < 0x80) {
    return b[0];
  }
  if (b[0] < 0xE0) {
    return ((uint32_t)(b[0] & 0x1F) << 6) | (b[1] & 0x3F);
  }
  if (b[0] < 0xF0) {
    return ((uint32_t)(b[0] & 0x0F) << 12) | ((uint32_t)(b[1] & 0x3F) << 6)
        | (b[2] & 0x3F);
  }
  return ((uint32_t)(b[0] & 0x07) << 18) | ((uint32_t)(b[1] & 0x3F) << 12)
      | ((uint32_t)(b[2] & 0x3F) << 6) | (b[3] & 0x3F);
}

/**
 * The scalar values a one-character pattern matches, as ranges.
 *
 * Found by searching one subject that holds them all, which is many times
 * faster than a search each. A match of any other length than one scalar
 * value is a failure: the pattern was not of the kind this can answer for.
 */
static int print_matching(const GRX_Regex * regex) {
  GRX_Match * match = NULL;
  if (grx_match_create(regex, NULL, &match) != GRX_OK) {
    return 1;
  }
  GRX_SearchOptions options;
  grx_search_options_default(&options);
  uint32_t first = 0;
  uint32_t last = 0;
  int open = 0;
  int printed = 0;
  int failed = 0;
  int found = 0;
  GRX_Result result = grx_regex_search_ex(
      regex, every_scalar, every_scalar_length, &options, match, &found);
  while (result == GRX_OK && found) {
    GRX_Capture whole = {0};
    if (grx_match_group(match, 0, &whole) != GRX_OK
        || whole.end <= whole.start) {
      failed = 1;
      break;
    }
    uint32_t codepoint = decode(every_scalar + whole.start);
    size_t width = codepoint < 0x80 ? 1 : codepoint < 0x800 ? 2
        : codepoint < 0x10000 ? 3 : 4;
    if (whole.end - whole.start != width) {
      failed = 1;
      break;
    }
    if (open && codepoint != last + 1) {
      printf("%s%X-%X", printed ? " " : "", first, last);
      printed = 1;
      open = 0;
    }
    if (!open) {
      first = codepoint;
      open = 1;
    }
    last = codepoint;
    result = grx_regex_search_next(
        regex, every_scalar, every_scalar_length, &options, match, &found);
  }
  if (open) {
    printf("%s%X-%X", printed ? " " : "", first, last);
  }
  grx_match_destroy(match);
  return failed || result != GRX_OK;
}

/** Answer each `<flags>\t<pattern>` line under one dialect. */
static int matching(const char * dialect) {
  GRX_Syntax syntax = GRX_SYNTAX_ECMASCRIPT;
  if (grx_syntax_from_name(dialect, &syntax) != GRX_OK) {
    fprintf(stderr, "grx_properties: unknown dialect %s\n", dialect);
    return 2;
  }
  build_subject();
  char line[MAX_NAME];
  while (fgets(line, (int)sizeof(line), stdin)) {
    size_t length = strlen(line);
    while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
      line[--length] = '\0';
    }
    char * tab = strchr(line, '\t');
    if (!tab) {
      fprintf(stderr, "grx_properties: no tab in %s\n", line);
      return 2;
    }
    *tab = '\0';
    const char * pattern = tab + 1;
    uint32_t options = 0;
    GRX_Error error;
    grx_error_clear(&error);
    GRX_Regex * regex = NULL;
    if (grx_options_parse(syntax, line, &options, &error) != GRX_OK
        || grx_regex_compile_with_allocator(pattern, strlen(pattern), syntax,
               options, NULL, NULL, &error, &regex) != GRX_OK) {
      printf("%s\t%s\trefused\n", line, pattern);
      continue;
    }
    printf("%s\t%s\t", line, pattern);
    int failed = print_matching(regex);
    grx_regex_free(regex);
    printf("\n");
    if (failed) {
      fprintf(stderr, "grx_properties: a search failed for %s\n", pattern);
      return 1;
    }
  }
  return 0;
}

int main(int argc, char ** argv) {
  if (argc > 2 && strcmp(argv[1], "--matching") == 0) {
    return matching(argv[2]);
  }

  if (argc > 1 && strcmp(argv[1], "--list-numeric") == 0) {
    for (uint32_t index = 0; index < grx_unicode_property_count; index++) {
      if (grx_unicode_properties[index].kind == GRX_UPROP_NV) {
        printf("nv=%s\n", grx_unicode_properties[index].name);
      }
    }
    return 0;
  }

  if (argc > 1 && strcmp(argv[1], "--list") == 0) {
    // Qualified where the kind needs it. A script value has no lone spelling
    // - `\p{Greek}` is a SyntaxError - so listing the bare name would give a
    // comparison harness a name neither side can look up, and 364 of the 454
    // properties would silently drop out of the check.
    for (uint32_t index = 0; index < grx_unicode_property_count; index++) {
      const GRX_UnicodeProperty * property = &grx_unicode_properties[index];
      // Numeric_Value is left out rather than listed and skipped. The
      // reference on the other side of this list is Node, which has no such
      // property, so every one of its 144 values would answer "unsupported"
      // on both sides and pad the count with comparisons that never happen.
      // Perl is the only engine that implements it, and
      // tools/oracle/numeric_property_diff.py is where it is checked.
      if (property->kind == GRX_UPROP_NV) {
        continue;
      }
      switch (property->kind) {
        case GRX_UPROP_SCRIPT:
          printf("Script=%s\n", property->name);
          break;
        case GRX_UPROP_SCX:
          printf("Script_Extensions=%s\n", property->name);
          break;
        case GRX_UPROP_GC:
          printf("General_Category=%s\n", property->name);
          break;
        default:
          printf("%s\n", property->name);
          break;
      }
    }
    return 0;
  }

  GRX_PropertyMatch match = GRX_PROPERTY_STRICT;
  if (argc > 1 && strcmp(argv[1], "--perl") == 0) {
    match = GRX_PROPERTY_LOOSE_PERL;
  }
  else if (argc > 1 && strcmp(argv[1], "--java") == 0) {
    match = GRX_PROPERTY_JAVA;
  }

  char line[MAX_NAME];
  while (fgets(line, (int)sizeof(line), stdin)) {
    size_t length = strlen(line);
    while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
      line[--length] = '\0';
    }
    if (!length) {
      continue;
    }

    // The same three shapes `\p{...}` accepts, so that a qualified name in
    // the list resolves the way a pattern would spell it.
    const char * equals = memchr(line, '=', length);
    uint32_t property = 0;
    GRX_Result result = equals
        ? grx_unicode_property_lookup(line, (size_t)(equals - line),
              equals + 1, length - (size_t)(equals - line) - 1,
              match, &property)
        : grx_unicode_property_lookup(
              line, length, NULL, 0, match, &property);
    if (result != GRX_OK) {
      printf("%s\tunknown\n", line);
      continue;
    }

    size_t count = 0;
    if (grx_unicode_property_ranges(
            property, ranges, GRX_PROPERTY_RANGES_MAX, &count) != GRX_OK) {
      // Not "unknown": the name resolved and the set did not come back, so
      // reporting it as a name nobody has would put a real fault into the
      // bucket the harness counts as agreement.
      fprintf(stderr, "%s: resolved but has no set (%zu ranges needed)\n",
          line, count);
      return 1;
    }
    printf("%s\t", line);
    for (size_t i = 0; i < count; i++) {
      printf("%s%X-%X", i ? " " : "", ranges[i].first, ranges[i].last);
    }
    printf("\n");
  }

  return 0;
}
