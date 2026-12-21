# Audit of the ECMAScript front end against ECMA-262, 17th edition

This page records what `GRX_SYNTAX_ECMASCRIPT` does and does not do when the
caller is implementing JavaScript's `RegExp`: clause 22.2 of ECMA-262, 17th
edition (ES2026). It was made on 2026-12-17.

[dialects.md](dialects.md) section 8 describes the dialect and section 6 the
deviations chosen for a caller whose strings are UTF-8. A JavaScript engine is
a different caller: its strings are sequences of UTF-16 code units, and it has
no latitude about answers. Several things that are reasonable deviations for
the first caller are gaps for the second.

## 1. The edition

A caller names the edition it wants in `GRX_DialectOptions`, which
`grx_pattern_parse_text()` and `grx_regex_compile_text()` take: 16 and 17 are
accepted, 0 is the newest, and any other number is refused rather than answered
from another edition. The feature bits beside it are for proposed syntax; there
is none, so each is refused.

The dialect is written against the 16th edition. Clause 22.2 of the 17th was
compared with it line by line. Every difference is editorial: rewording of
algorithm steps, and types added to the String Iterator's internal slots. No
pattern syntax, early error, matching step or `RegExp` method changed its
behaviour. Both editions call for the current Unicode version; the tables here
are Unicode 17.0.0.

## 2. References

| Engine | Pin | Note |
| --- | --- | --- |
| V8 | Node 26.13.1, V8 14.6.202.34, run with `--regexp-interpret-all` | the dialect's oracle |
| JavaScriptCore | WebKitGTK 2.54.0 | its own matcher |
| SpiderMonkey | Mozilla's jsshell 158.0.1 | its matcher is V8's irregexp, so about matching it is not independent of V8 |

The pins are in `tools/oracle/containers/IMAGES`. The specification decides
where an engine and it differ. All three engines were run; none was read.

## 3. Verdicts

| Topic | Verdict |
| --- | --- |
| Flags `d g i m s u v y` | `i m s u v` are options. `d` is accepted and changes nothing, because spans are always recorded. `g` and `y` are search modes and `grx_options_parse()` refuses them, so a caller removes them first. Repeated, unknown and conflicting letters are refused |
| Sticky at an offset | `grx_regex_match()` at the offset. A lookbehind sees the text before it. A sticky global loop is `grx_regex_search_next()` on a regex compiled with `GRX_OPT_ANCHORED` |
| Empty matches | The rule of 22.2 with `u` or `v`. Without them, ES-05 |
| `lastIndex` and offsets | Bytes: ES-06 |
| Match indices | Every group, named and duplicate named groups included, in bytes: ES-07 |
| Named and duplicate named groups | No difference found. `grx_regex_capture_name()` gives each group's name by index, which is what orders a `groups` object. V8 14.6 refuses the same duplicate names this library refuses |
| Modifiers | No difference found |
| Lookbehind | No difference found, except through ES-01 |
| Property escapes | No difference found. `make check-oracle-properties` and `check-oracle-string-properties` compare every table with V8 |
| Set notation (`v`) | No difference found from the specification. V8 and SpiderMonkey do not fold a one-character `\q{}` under `i`; this library and JavaScriptCore do ([dialects.md](dialects.md) section 8.6.1) |
| Canonicalize | Literals, classes and negated classes agree with all three engines for every code point that has a case relation (2,927), with and without `u` and `v`, and a backreference relates the same pairs (`make check-oracle-backref-folds`) |
| Early errors | No difference found. `{m,n}` with `m` greater than `n` is a SyntaxError however long the numbers are |
| Repetition counts | A count over `max_repeat_count`, or of 2^32-1 or more, is `GRX_ERR_LIMIT` ([dialects.md](dialects.md) section 6) |
| Subject encoding and lone surrogates | UTF-8, and WTF-8 on request. With `u` or `v` and `GRX_OPT_WTF8`, lone surrogates match as the engines match them. Without `u`, ES-01 to ES-04 |
| A budget with a distinct result | `GRX_Limits::max_steps` ends a search with `GRX_ERR_LIMIT`, and `grx_match_error()` says which limit. It accumulates over the starting positions of one search and starts again at the next. It does not charge scanning, ES-11, and nothing resumes, ES-12 |
| Static bounds | Told from an exhausted budget by when they are reported (at compile) and by their own `GRX_Diag`. The result code is `GRX_ERR_LIMIT` for both |
| Interrupt | ES-13 for a match, ES-14 for a compile |

One point where this library and SpiderMonkey follow the text and V8 and
JavaScriptCore do not: `/\B/u` on `"0"`, an astral character and `"B"` has no
match. With `u` the matcher's input is code points (22.2.7.2), so there is no
position inside the pair. V8 and JavaScriptCore report index 2.

One point where the engines differ from each other and the text decides. With
`u` or `v`, a `lastIndex` between the halves of a pair: the input of 22.2.7.2
is code points, so the attempt is made at the code point holding that unit,
and `index` and the start of `[0]` are `lastIndex` itself. V8 and SpiderMonkey
report the start of the pair; JavaScriptCore reports no match. Today a byte
offset inside a character is `GRX_ERR_INVALID`, and `grx_match_error()` gives
no diagnostic for it; ES-06 is where this belongs.

## 4. Gaps

Each has a test that fails when the answer changes:
`tests/data/ecmascript_gaps/gaps.tsv` for ES-01 to ES-07 and
`tests/unit/test_ecmascript_gaps.cpp` for the rest.
`make check-oracle-ecmascript-gaps` asks the three engines for the required
answer of every row in the file.

| Id | Gap | Clause | Example |
| --- | --- | --- | --- |
| ES-01 | Without `u` or `v`, the subject is read as code points, not code units | 22.2.7.2 | `/^.$/` matches an emoji; `/^..$/` does not. A match cannot begin or end inside a pair, so `/\ud83d/` finds nothing in one |
| ES-02 | Without `u`, a surrogate pair written as two escapes matches nothing | 22.2.2 | `/^😀$/` does not match the emoji it spells |
| ES-03 | Without `u`, an astral character in the pattern is one atom, not two | 22.2.1 | `/^<emoji>+/` takes two emoji where an engine takes one |
| ES-04 | Without `u`, a lone surrogate cannot be given, in the subject or the pattern | 6.1.4 | `/a.b/` on `"a\uD800b"` is `GRX_ERR_INVALID`, and `GRX_OPT_WTF8` is refused without `GRX_OPT_UTF` |
| ES-05 | Without `u` or `v`, an empty match advances by a code point | 22.2.7.3 | `/(?:)/g` on an emoji gives two matches, not three |
| ES-06 | Offsets, in and out, are bytes, and no entry point takes UTF-16 | 22.2.7.2 | `/b/` on `"éb"` is at 2, not 1 |
| ES-07 | Match indices are bytes | 22.2.7.7, 22.2.7.8 | as ES-06, for every group |
| ES-11 | The step budget does not charge the scan for a place to start | - | `/b/u` over 100,000 `a` finishes under `max_steps` of 10 |
| ES-12 | A search that runs out of budget keeps no state and cannot be continued | - | every further call stops at the same step |
| ES-13 | Nothing can interrupt a running ECMAScript match | - | the callout fires only at `(?C)`, which the dialect does not have |
| ES-14 | A compile cannot be polled or interrupted | - | `grx_regex_compile_with_allocator()` takes no hook |

ES-08, ES-09 and ES-10 were wrong answers under any caller and are fixed: a
backreference under `i` now compares by the folding in force where it stands,
and a repetition count is read whole, however long, and refused when it is
past a limit. ES-15 was that no edition or feature could be asked for; section
1 is how one is. Their cases are ordinary tests (`tests/unit/test_exec.cpp`,
`tests/unit/test_limits.cpp`, `tests/unit/test_text.cpp`) and their ids are not
reused.

## 5. What a JavaScript host must do today

These are not gaps: the library does what it is asked, and the host has to ask.

- Remove `g` and `y` before `grx_options_parse()`, and implement `lastIndex`.
- Add `GRX_OPT_WTF8` with `u` or `v` if its strings can hold lone surrogates.
- Choose `GRX_Limits`. The defaults refuse valid patterns, `/a{100000}/`
  among them, and `max_backtrack` bounds how long a subject some patterns can
  search ([dialects.md](dialects.md) section 7).
- Keep `max_nesting_depth` set. It is what bounds the parser's use of the C
  stack, and a pattern nested 200,000 deep with no limit crashes the process.
- Provide `RegExp.escape`, the `source` and `flags` getters and the protocol
  methods. `grx_regex_replace()` and `grx_regex_split()` implement the
  templates and the splitting of the built-in methods, not the calls to a
  user's `exec` that JavaScript requires.

## 6. What this audit did not do

It did not run test262's execution tests, which need a JavaScript engine; the
imported vectors cover its patterns and early errors
([testing.md](testing.md) section 7). The comparisons of section 3 marked "no
difference found" are the existing gates and a sample of generated patterns,
not a proof.
