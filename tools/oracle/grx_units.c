/**
 * @file
 *
 * run.h as an oracle driver: ECMAScript over UTF-16, in code units.
 *
 * Reads `<flags>\t<mode>\t<index>\t<step>\t<pattern hex>\t<subject hex>`
 * lines, where the hex is four digits a code unit, and writes one line of
 * JSON for each: an array of matches, each an array of `[start,end]` or
 * `null`; or a string, "syntax" when the pattern was refused.
 *
 *   search   the first match at or after `index`
 *   sticky   the match at `index`, if there is one
 *   all      every match, from the start
 *
 * Each search is made three times: in steps of `step` units of work, in one,
 * and, when every unit of the subject is below U+0100, over Latin-1. The three
 * must agree about the answer and about the work, and the line is
 * "inconsistent" when they do not - which no reference answers, so it cannot
 * be mistaken for one.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <ghoti.io/regex/regex.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** The longest line the driver will read. */
#define MAX_LINE (1 << 20)

/** One hex digit to its value, or -1. */
static int hex_digit(int c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  return -1;
}

/** Decode code units. Returns 0 when the field is not a whole number. */
static int read_units(const char * text, uint16_t * out, size_t * out_count) {
  size_t length = strlen(text);
  if (length % 4) {
    return 0;
  }
  for (size_t i = 0; i < length; i++) {
    int digit = hex_digit((unsigned char)text[i]);
    if (digit < 0) {
      return 0;
    }
    out[i / 4] = (uint16_t)((unsigned)out[i / 4] << 4 | (unsigned)digit);
  }
  *out_count = length / 4;
  return 1;
}

/** Search once, to the end, in steps of `step`. */
static GRX_Result search(GRX_Run * run, const GRX_TextView * subject,
    size_t index, uint32_t flags, uint64_t step, GRX_RunStatus * out_status) {
  GRX_Result result = grx_run_start(run, index, flags);
  *out_status = GRX_RUN_MORE;
  while (result == GRX_OK && *out_status == GRX_RUN_MORE) {
    result = grx_run_step(run, subject, step, out_status);
  }
  return result;
}

/** Whether two runs of one regex came to the same thing. */
static int same(const GRX_Run * a, const GRX_Run * b) {
  const GRX_Match * left = grx_run_match(a);
  const GRX_Match * right = grx_run_match(b);
  for (size_t i = 0; i < grx_match_count(left); i++) {
    GRX_Capture one;
    GRX_Capture two;
    grx_match_group(left, i, &one);
    grx_match_group(right, i, &two);
    if (one.start != two.start || one.end != two.end) {
      return 0;
    }
  }
  return grx_run_work(a) == grx_run_work(b);
}

static void print_match(const GRX_Match * match) {
  putchar('[');
  for (size_t i = 0; i < grx_match_count(match); i++) {
    GRX_Capture capture;
    grx_match_group(match, i, &capture);
    if (i) {
      putchar(',');
    }
    if (capture.start == GRX_NPOS) {
      printf("null");
    }
    else {
      printf("[%zu,%zu]", capture.start, capture.end);
    }
  }
  putchar(']');
}

/** Everything a line needs, so that one place can release it. */
typedef struct Work {
  GRX_Regex * regex;
  GRX_Run * runs[2];
  uint16_t * pattern;
  uint16_t * subject;
  unsigned char * narrow;
} Work;

/** Answer one line. Prints without its newline. */
static void answer(char ** fields, Work * work) {
  size_t pattern_count = 0;
  size_t subject_count = 0;
  size_t index = (size_t)strtoull(fields[2], NULL, 10);
  uint64_t step = strtoull(fields[3], NULL, 10);
  uint32_t options = 0;
  work->pattern = calloc(strlen(fields[4]) / 4 + 1, sizeof(uint16_t));
  work->subject = calloc(strlen(fields[5]) / 4 + 1, sizeof(uint16_t));
  work->narrow = calloc(strlen(fields[5]) / 4 + 1, 1);
  if (!work->pattern || !work->subject || !work->narrow || !step
      || !read_units(fields[4], work->pattern, &pattern_count)
      || !read_units(fields[5], work->subject, &subject_count)
      || grx_options_parse(GRX_SYNTAX_ECMASCRIPT, fields[0], &options, NULL)
          != GRX_OK) {
    printf("\"malformed\"");
    return;
  }

  GRX_TextView source = {work->pattern, pattern_count, GRX_TEXT_UTF16};
  if (grx_regex_compile_text(&source, GRX_SYNTAX_ECMASCRIPT,
          options | GRX_OPT_UTF16, NULL, NULL, NULL, NULL, &work->regex)
      != GRX_OK) {
    printf("\"syntax\"");
    return;
  }
  for (size_t i = 0; i < 2; i++) {
    if (grx_run_create(work->regex, NULL, NULL, &work->runs[i]) != GRX_OK) {
      printf("\"no memory\"");
      return;
    }
  }

  GRX_TextView wide = {work->subject, subject_count, GRX_TEXT_UTF16};
  GRX_TextView thin = {work->narrow, subject_count, GRX_TEXT_LATIN1};
  int fits = 1;
  for (size_t i = 0; i < subject_count; i++) {
    fits = fits && work->subject[i] < 0x100u;
    work->narrow[i] = (unsigned char)work->subject[i];
  }

  int all = strcmp(fields[1], "all") == 0;
  uint32_t flags = strcmp(fields[1], "sticky") == 0 ? GRX_RUN_ANCHORED
                                                    : GRX_RUN_NONE;
  // Printed at the end, so that a line is an answer or a complaint and never
  // half of one: a dry pass over every match, then the pass that prints.
  for (int printing = 0; printing < 2; printing++) {
    size_t at = all ? 0 : index;
    size_t found = 0;
    if (printing) {
      putchar('[');
    }
    while (at <= subject_count) {
      GRX_RunStatus status;
      GRX_Result result
          = search(work->runs[0], &wide, at, flags, step, &status);
      for (int width = 0; width < 1 + fits && !printing; width++) {
        GRX_RunStatus other;
        if (search(work->runs[1], width ? &thin : &wide, at, flags,
                GRX_RUN_UNBOUNDED, &other)
                != result
            || other != status || !same(work->runs[0], work->runs[1])) {
          printf("\"inconsistent\"");
          return;
        }
      }
      if (result != GRX_OK) {
        printf("\"%s\"", grx_result_string(result));
        return;
      }
      if (status != GRX_RUN_MATCHED) {
        break;
      }
      const GRX_Match * match = grx_run_match(work->runs[0]);
      if (printing) {
        if (found) {
          putchar(',');
        }
        print_match(match);
      }
      found++;
      if (!all) {
        break;
      }
      GRX_Capture whole;
      grx_match_span(match, &whole);
      at = whole.end > whole.start
          ? whole.end
          : grx_regex_next_index(work->regex, &wide, whole.end);
    }
    if (printing) {
      putchar(']');
    }
  }
}

int main(void) {
  char * line = malloc(MAX_LINE);
  if (!line) {
    fprintf(stderr, "grx_units: out of memory\n");
    return 2;
  }
  while (fgets(line, MAX_LINE, stdin)) {
    line[strcspn(line, "\r\n")] = '\0';
    char * fields[6] = {line, NULL, NULL, NULL, NULL, NULL};
    size_t count = 1;
    for (char * at = line; *at && count < 6; at++) {
      if (*at == '\t') {
        *at = '\0';
        fields[count++] = at + 1;
      }
    }
    if (count == 6) {
      Work work = {NULL, {NULL, NULL}, NULL, NULL, NULL};
      answer(fields, &work);
      grx_run_destroy(work.runs[0]);
      grx_run_destroy(work.runs[1]);
      grx_regex_free(work.regex);
      free(work.pattern);
      free(work.subject);
      free(work.narrow);
    }
    else {
      printf("\"malformed\"");
    }
    putchar('\n');
    fflush(stdout);
  }
  free(line);
  return 0;
}
