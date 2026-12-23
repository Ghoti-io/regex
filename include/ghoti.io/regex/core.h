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
 * Core types, result codes, diagnostics, and limits for the Ghoti.io Regex
 * library.
 */

#ifndef GHOTI_IO_GRX_CORE_H
#define GHOTI_IO_GRX_CORE_H

#include <ghoti.io/regex/allocator.h>
#include <ghoti.io/regex/macros.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Result code for regex library operations.
 *
 * The first nine are a fixed vocabulary every library in this suite shares,
 * so a caller who learns them once can read any of them: `OK` is zero and
 * every other value is a failure.
 * GRX_ERR_SYNTAX is this library's one addition, and it is there because a
 * malformed pattern is the failure a regex library exists to report: folding
 * it into GRX_ERR_FORMAT would make "this is not a pattern I can parse" and
 * "this dialect does not have that construct" indistinguishable to a caller
 * that wants to show the user where the pattern went wrong. It always arrives
 * with an offset into the pattern; see @ref GRX_Error.
 *
 * Three of these carry a precise meaning here, and the difference matters to
 * a caller deciding what to tell a user (documentation/design.md section 6.4):
 * GRX_ERR_SYNTAX is "this dialect rejects this text", GRX_ERR_UNSUPPORTED is
 * "this dialect accepts it and this library does not yet", and
 * GRX_ERR_INVALID is a wrong argument - which includes a subject that is not
 * the encoding the caller declared.
 */
typedef enum {
  GRX_OK = 0,           ///< Operation succeeded.
  GRX_ERR_IO,           ///< I/O error (read/write/seek failed).
  GRX_ERR_FORMAT,       ///< Unrecognized or invalid format.
  GRX_ERR_UNSUPPORTED,  ///< Feature or construct not supported.
  GRX_ERR_LIMIT,        ///< Resource or size limit exceeded.
  GRX_ERR_CORRUPT,      ///< Corrupt or invalid data.
  GRX_ERR_OOM,          ///< Out of memory.
  GRX_ERR_INVALID,      ///< Invalid argument.
  GRX_ERR_INTERNAL,     ///< Internal library error.
  GRX_ERR_SYNTAX,       ///< The pattern is not valid in the chosen dialect.
  GRX_RESULT_COUNT
} GRX_Result;

/**
 * @brief Convert a result code to a human-readable string.
 *
 * The returned string is statically allocated and must not be freed.
 *
 * @param result The result code.
 * @return A description of the result code, never NULL.
 */
GRX_API const char * grx_result_string(GRX_Result result);

/**
 * @brief The specific thing that went wrong.
 *
 * A result code says which of nine kinds of failure occurred; a diagnostic
 * says which failure. It exists so that a test asserts
 * `GRX_DIAG_UNMATCHED_PAREN` rather than a message string, which means the
 * messages can be reworded, translated or made more precise without breaking
 * a single test - and so that a caller can react to one particular failure
 * without parsing English.
 *
 * The constants are grouped by the phase that raises them. Every limit has
 * its own diagnostic, because "a limit was exceeded" is not actionable and
 * "max_nesting_depth was exceeded" is.
 *
 * Adding one is: a constant here, before the COUNT that closes its group's
 * enum, and a row in the catalogue in src/core/diag.c. The two are checked
 * against each other by DiagnosticCatalogueIsComplete in
 * tests/unit/test_diag.cpp.
 */
typedef enum {
  GRX_DIAG_NONE = 0, ///< No diagnostic; the operation succeeded.

  // Lexical: the pattern text is malformed.
  GRX_DIAG_UNMATCHED_OPEN_PAREN,   ///< `(` with no `)`.
  GRX_DIAG_UNMATCHED_CLOSE_PAREN,  ///< `)` with no `(`.
  GRX_DIAG_UNMATCHED_OPEN_BRACKET, ///< `[` with no `]`.
  GRX_DIAG_UNMATCHED_OPEN_BRACE,   ///< `{` with no `}` where one is required.
  GRX_DIAG_TRAILING_BACKSLASH,     ///< The pattern ends in `\`.
  GRX_DIAG_UNTERMINATED_COMMENT,   ///< `(?#` with no `)`.
  GRX_DIAG_UNTERMINATED_QUOTE,     ///< `\Q` with no `\E` where one is needed.
  GRX_DIAG_UNTERMINATED_NAME,      ///< A group name with no closing delimiter.

  // Quantifiers.
  GRX_DIAG_NOTHING_TO_REPEAT,      ///< A quantifier with no preceding atom.
  GRX_DIAG_DOUBLE_QUANTIFIER,      ///< `a**`, where the dialect forbids it.
  GRX_DIAG_QUANTIFIER_OUT_OF_ORDER, ///< `{3,1}`: the minimum exceeds the max.
  GRX_DIAG_QUANTIFIED_ASSERTION,   ///< A quantifier on a zero-width assertion.
  GRX_DIAG_INVALID_QUANTIFIER,     ///< `a{,3}`: a `{` that is not a quantifier.
  /**
   * @brief A repeat count above what the dialect's grammar allows.
   *
   * PCRE2 and Perl stop at 65535 and call it "number too big in {}
   * quantifier" - a property of the dialect that no caller can raise, which
   * is what separates it from GRX_DIAG_LIMIT_REPEAT_COUNT and
   * GRX_Limits::max_repeat_count.
   */
  GRX_DIAG_REPEAT_COUNT_TOO_LARGE,

  // Escapes and code points.
  GRX_DIAG_INVALID_ESCAPE,         ///< An escape this dialect does not define.
  GRX_DIAG_INVALID_HEX_ESCAPE,     ///< `\x` without the digits it requires.
  GRX_DIAG_INVALID_OCTAL_ESCAPE,   ///< `\o` or `\0` malformed.
  GRX_DIAG_INVALID_UNICODE_ESCAPE, ///< `\u` malformed.
  GRX_DIAG_INVALID_CONTROL_ESCAPE, ///< `\c` without the letter it requires.
  GRX_DIAG_CODEPOINT_OUT_OF_RANGE, ///< Above U+10FFFF, or a surrogate.
  GRX_DIAG_UNKNOWN_CHARACTER_NAME, ///< `\N{...}` names no character.
  GRX_DIAG_INVALID_UTF8_IN_PATTERN, ///< The pattern is not valid UTF-8.
  GRX_DIAG_UNESCAPED_METACHARACTER, ///< `{` where the dialect requires `\{`.

  // Character classes.
  GRX_DIAG_INVALID_CLASS_RANGE,    ///< `[z-a]`: the endpoints are reversed.
  GRX_DIAG_INVALID_CLASS_ITEM,     ///< An item this dialect does not allow.
  GRX_DIAG_EMPTY_CLASS,            ///< `[]` where the dialect requires an item.
  GRX_DIAG_CLASS_ESCAPE_IN_RANGE,  ///< `[\d-z]` where the dialect forbids it.
  GRX_DIAG_UNKNOWN_POSIX_CLASS,    ///< `[[:nosuch:]]`.
  GRX_DIAG_UNKNOWN_PROPERTY,       ///< `\p{Nosuch}`.
  GRX_DIAG_INVALID_PROPERTY_SYNTAX, ///< `\p` malformed.
  GRX_DIAG_INVALID_CLASS_SET_OP,   ///< A set operation mixed with union.
  /**
   * @brief A class expression nested deeper than the dialect allows.
   *
   * PCRE2 caps `(?[...])` at fourteen levels and calls it a compile error
   * rather than a resource limit, which is why this is GRX_ERR_SYNTAX and
   * not GRX_DIAG_LIMIT_NESTING_DEPTH: the cap belongs to the dialect and no
   * caller can raise it. GRX_Limits::max_nesting_depth still applies on top,
   * for a caller who wants a tighter one.
   */
  GRX_DIAG_CLASS_NESTING_TOO_DEEP,

  // Groups, names and references.
  GRX_DIAG_INVALID_GROUP_NAME,     ///< A name the dialect's grammar rejects.
  GRX_DIAG_DUPLICATE_GROUP_NAME,   ///< A name used twice, where that is wrong.
  GRX_DIAG_UNKNOWN_GROUP_NAME,     ///< A reference to a name no group has.
  GRX_DIAG_INVALID_BACKREFERENCE,  ///< A reference to a group that cannot be.
  GRX_DIAG_FORWARD_BACKREFERENCE,  ///< A reference to a later group.
  GRX_DIAG_INVALID_GROUP_SYNTAX,   ///< `(?` followed by nothing meaningful.
  GRX_DIAG_INVALID_CONDITION,      ///< A conditional's condition is malformed.
  GRX_DIAG_INVALID_RECURSION,      ///< A recursion or subroutine target.

  // Flags and options.
  GRX_DIAG_UNKNOWN_FLAG,           ///< A letter this dialect's alphabet lacks.
  GRX_DIAG_DUPLICATE_FLAG,         ///< The same flag twice.
  GRX_DIAG_CONFLICTING_FLAGS,      ///< `u` and `v` together, for instance.
  GRX_DIAG_SEARCH_FLAG_IN_PATTERN, ///< `g` or `y`: a search mode, not a flag.

  // Lookaround.
  GRX_DIAG_VARIABLE_LOOKBEHIND,    ///< A lookbehind the dialect requires fixed.
  GRX_DIAG_INVALID_LOOKAROUND,     ///< A lookaround this dialect does not have.

  // Dialect: the construct exists, but not here or not yet.
  GRX_DIAG_NOT_IN_DIALECT,         ///< This dialect does not have it.
  GRX_DIAG_DIALECT_NOT_IMPLEMENTED, ///< The dialect is named but not built.
  GRX_DIAG_CONSTRUCT_NOT_IMPLEMENTED, ///< This library does not have it yet.

  // Limits. One per GRX_Limits field, so the message can name the field a
  // caller has to raise.
  GRX_DIAG_LIMIT_PATTERN_LENGTH,   ///< max_pattern_length.
  GRX_DIAG_LIMIT_NESTING_DEPTH,    ///< max_nesting_depth.
  GRX_DIAG_LIMIT_NODES,            ///< max_nodes.
  GRX_DIAG_LIMIT_PROGRAM_SIZE,     ///< max_program_size.
  GRX_DIAG_LIMIT_CAPTURES,         ///< max_captures.
  GRX_DIAG_LIMIT_REPEAT_COUNT,     ///< max_repeat_count, or a count of 2^32-1 or more.
  GRX_DIAG_LIMIT_CLASS_RANGES,     ///< max_class_ranges.
  GRX_DIAG_LIMIT_LOOKBEHIND_LENGTH, ///< max_lookbehind_length.
  GRX_DIAG_LIMIT_RECURSION_DEPTH,  ///< max_recursion_depth.
  GRX_DIAG_LIMIT_SUBJECT_LENGTH,   ///< max_subject_length.
  GRX_DIAG_LIMIT_STEPS,            ///< max_steps.
  GRX_DIAG_LIMIT_BACKTRACK,        ///< max_backtrack.
  GRX_DIAG_LIMIT_MATCH_MEMORY,     ///< max_match_memory.

  // Replacement templates. A template is a second small language with its
  // own per-dialect grammar (documentation/dialects.md section 5.11), so it
  // gets its own offsets and its own diagnostics rather than borrowing the
  // pattern's.
  GRX_DIAG_INVALID_TEMPLATE,       ///< The replacement template is malformed.
  GRX_DIAG_TEMPLATE_UNKNOWN_GROUP, ///< It names a group the regex does not have.
  GRX_DIAG_TEMPLATE_UNSET_GROUP,   ///< It names a group that did not participate.

  // Everything else.
  GRX_DIAG_OUT_OF_MEMORY,          ///< The allocator returned NULL.
  GRX_DIAG_INVALID_ARGUMENT,       ///< A caller-supplied argument is wrong.
  GRX_DIAG_INVALID_SUBJECT_UTF8,   ///< The subject is not valid UTF-8.
  GRX_DIAG_INTERNAL,               ///< An invariant of this library failed.
  /**
   * A @ref GRX_CalloutFn returned something other than GRX_OK.
   *
   * Out of group order because it was added after the rest, and appending
   * is what keeps every other enumerator's value where it was.
   *
   * The result code the search returns is the callout's own, so this is the
   * part that says where it came from: without it a callout returning
   * GRX_ERR_OOM and the allocator failing are one record.
   */
  GRX_DIAG_CALLOUT_STOPPED,

  /**
   * @brief An option this dialect cannot honour, or a precondition it lacks.
   *
   * Appended for the same reason GRX_DIAG_CALLOUT_STOPPED was: every other
   * enumerator keeps the value it had.
   *
   * Two failures share it and the *result* tells them apart.
   * GRX_ERR_UNSUPPORTED is a dialect that cannot do what was asked -
   * GRX_OPT_WTF8 on a dialect whose reference has no unpaired surrogates.
   * GRX_ERR_INVALID is a caller who asked for a combination that means
   * nothing, such as GRX_OPT_WTF8 without GRX_OPT_UTF.
   */
  GRX_DIAG_OPTION_NOT_SUPPORTED,

  /** Vim's previous-substitute operator needs session state a string API lacks.
   * Appended to preserve every existing diagnostic value. Its category stays
   * GRX_ERR_UNSUPPORTED, distinct from malformed syntax and unbuilt features.
   */
  GRX_DIAG_PREVIOUS_SUBSTITUTE_UNAVAILABLE,

  /**
   * @brief GRX_DialectOptions named an edition this library does not have.
   *
   * GRX_ERR_UNSUPPORTED. A dialect whose rules are not published in editions
   * has none to name.
   */
  GRX_DIAG_EDITION_NOT_SUPPORTED,

  /** GRX_DialectOptions asked for a feature the dialect does not have. */
  GRX_DIAG_FEATURE_NOT_SUPPORTED,

  /** A @ref GRX_CompilePoll said to stop. GRX_ERR_LIMIT. */
  GRX_DIAG_COMPILE_STOPPED,

  GRX_DIAG_COUNT ///< Closes the enum; not a diagnostic.
} GRX_Diag;

/**
 * @brief The English text for a diagnostic.
 *
 * The returned string is statically allocated and must not be freed. It is a
 * sentence fragment naming the problem ("unmatched opening parenthesis"), not
 * a full message: @ref GRX_Error::message is where the position and any
 * specifics are assembled.
 *
 * @param diag The diagnostic.
 * @return Its text, or "unknown diagnostic" for a value out of range. Never
 *   NULL.
 */
GRX_API const char * grx_diag_string(GRX_Diag diag);

/**
 * @brief The offset value meaning "no position".
 *
 * Used for an unset capture group and for an error with no meaningful
 * position in the pattern.
 */
#define GRX_NPOS ((size_t)-1)

/**
 * @brief How the characters of a @ref GRX_TextView are stored.
 */
typedef enum {
  /**
   * Bytes of UTF-8. An unpaired surrogate may appear in its three-byte form
   * where the caller has asked for that (GRX_OPT_WTF8); a pair of them may
   * not, because a pair is one four-byte character.
   */
  GRX_TEXT_UTF8 = 0,
  /** One byte per character, U+0000 to U+00FF: the low half of UTF-16. */
  GRX_TEXT_LATIN1,
  /**
   * `uint16_t` code units in the machine's own byte order, any sequence of
   * them: an unpaired surrogate is text here, as it is in JavaScript.
   */
  GRX_TEXT_UTF16,
  GRX_TEXT_ENCODING_COUNT ///< Closes the enum; not an encoding.
} GRX_TextEncoding;

/**
 * @brief Text the caller owns, in the encoding the caller has it in.
 *
 * A borrowed view: nothing here is copied, freed or kept past the call it is
 * passed to. An offset into a view counts its own units - bytes for UTF-8 and
 * Latin-1, 16-bit code units for UTF-16.
 */
typedef struct GRX_TextView {
  const void * data;  ///< The first unit. May be NULL only when `length` is 0.
                      ///< For GRX_TEXT_UTF16, aligned as a `uint16_t`.
  size_t length;      ///< How many units, not how many bytes.
  GRX_TextEncoding encoding; ///< How the units are to be read.
} GRX_TextView;

/**
 * @brief Where a compile failed, and why, in terms the caller can show a user.
 *
 * Filled in only on failure. On success every field is left as
 * GRX_OK / GRX_DIAG_NONE / GRX_NPOS / 0 / an empty string, so a caller may
 * reuse one across several compiles without clearing it.
 *
 * `offset` and `length` together delimit the offending construct, so that a
 * caller can underline it rather than pointing at a single byte. Every
 * GRX_ERR_SYNTAX, GRX_ERR_UNSUPPORTED and compile-time GRX_ERR_LIMIT carries
 * an offset; a match-time limit does not, because "ran out of steps" has no
 * position in the pattern, and reports its exhausted count through the match
 * object instead.
 */
typedef struct GRX_Error {
  GRX_Result code;   ///< The failing result code.
  GRX_Diag diag;     ///< Which specific failure, for a test or a caller.
  size_t offset;     ///< Offset into pattern or replacement template
                     ///< (per operation), or GRX_NPOS. In bytes, or in the
                     ///< units of the GRX_TextView the pattern came in.
  size_t length;     ///< Units spanned by the construct, or 0 if unknown.
  char message[192]; ///< NUL-terminated English description.
} GRX_Error;

/**
 * @brief Clear an error structure.
 *
 * @param error Structure to reset. NULL is ignored.
 */
GRX_API void grx_error_clear(GRX_Error * error);

/**
 * @brief Caps applied while parsing, compiling and matching, so that a hostile
 * pattern or subject cannot make the library allocate or run without bound.
 *
 * Zero means "no limit" for every field. Pass NULL to a compile or match
 * function to use grx_limits_default().
 *
 * The three that are not about memory are the ones that matter most here. A
 * regular expression is the one input where a *small* pattern can cost
 * unbounded time: `(a+)+$` against a few dozen `a`s is the standard
 * demonstration. max_steps and max_backtrack are what turn that from a hang
 * into GRX_ERR_LIMIT.
 *
 * Each field is enforced at one place and reported with its own diagnostic,
 * so that a caller who has to raise one is told which. See
 * documentation/design.md section 6.2 for the table of where each is checked.
 */
typedef struct GRX_Limits {
  size_t max_pattern_length; ///< Longest accepted pattern, in bytes, or in the
                             ///< units of the GRX_TextView it came in.
  size_t max_nesting_depth;  ///< Cap on nested groups and alternations.
  size_t max_nodes;          ///< Cap on parsed syntax-tree nodes.
  size_t max_program_size;   ///< Cap on compiled instructions.
  size_t max_captures;       ///< Cap on capturing groups.
  /**
   * Largest accepted bound in `{m,n}`, the lower one as much as the upper.
   * A count of 2^32-1 or more is refused even at zero, which is unlimited:
   * there is nothing to hold it in. Under GRX_OPT_UTF16 it is not: see
   * that option.
   */
  size_t max_repeat_count;
  size_t max_class_ranges;   ///< Cap on ranges in one character class.
  size_t max_lookbehind_length; ///< Cap on the length of a lookbehind body.
  size_t max_recursion_depth; ///< Cap on nested recursion and subroutine calls.
  size_t max_steps;          ///< Cap on engine steps for one match attempt; for
                             ///< a GRX_Run, on the work of one search.
  size_t max_backtrack;      ///< Cap on backtracking stack depth.
  size_t max_match_memory;   ///< Cap on live engine scratch payload bytes; 0 is unlimited.
  size_t max_subject_length; ///< Longest accepted subject, in bytes; for a
                             ///< GRX_Run, in units.
} GRX_Limits;

/**
 * @brief Fill in the default limits.
 *
 * Every field is a measured number rather than a guess; see
 * documentation/dialects.md section 7 for the report and the reasoning.
 * Two are zero on purpose - `max_subject_length`, because the caller
 * already chose how big their buffer is, and `max_lookbehind_length`,
 * because bounding a lookbehind is a caller's policy rather than a
 * dialect's rule.
 *
 * @param limits Structure to populate. NULL is ignored.
 */
GRX_API void grx_limits_default(GRX_Limits * limits);

/**
 * @brief Fill in limits that cap nothing.
 *
 * Every field zero, which each enforcement site reads as "no limit". The
 * opposite end of grx_limits_default(), and the shape a caller wants when
 * they are measuring what a pattern costs rather than defending against it -
 * `tools/limits/grx_limits.c` had written its own copy of this before it was
 * offered here.
 *
 * This is a loaded foot-gun and is meant to look like one. With `max_steps`
 * and `max_backtrack` at zero there is nothing between a backtracking engine
 * and an unbounded run: `(a+)+$` against thirty `a`s and a `!` will not
 * return. Use it on patterns you wrote, never on patterns you were given.
 *
 * @param limits Structure to populate. NULL is ignored.
 */
GRX_API void grx_limits_unlimited(GRX_Limits * limits);

#ifdef __cplusplus
}
#endif

#endif // GHOTI_IO_GRX_CORE_H
