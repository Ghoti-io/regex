# Audit of the ECMAScript front end against ECMA-262, 17th edition

This page records what `GRX_SYNTAX_ECMASCRIPT` does and does not do when the
caller is implementing JavaScript's `RegExp`: clause 22.2 of ECMA-262, 17th
edition (ES2026). It was made on 2026-12-17.

[dialects.md](dialects.md) section 8 describes the dialect and section 6 the
deviations chosen for a caller whose strings are UTF-8. A JavaScript engine is
a different caller: its strings are sequences of UTF-16 code units, and it has
no latitude about answers. It compiles with `GRX_OPT_UTF16` and matches with
`run.h`, which has none of those deviations. What the audit found missing for
it has been built since.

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
| Sticky at an offset | `GRX_RUN_ANCHORED`; over UTF-8, `grx_regex_match()` at the offset. A lookbehind sees the text before it. A sticky global loop is `grx_regex_search_next()` on a regex compiled with `GRX_OPT_ANCHORED` |
| Empty matches | `grx_regex_next_index()` is AdvanceStringIndex. `grx_regex_search_next()` follows the rule with `u` or `v`; without them, ES-05 |
| `lastIndex` and offsets | Code units in `run.h`, never converted. Bytes in `exec.h`: ES-06 |
| Match indices | Every group, named and duplicate named groups included, in the same units |
| Named and duplicate named groups | No difference found. `grx_regex_capture_name()` gives each group's name by index, which is what orders a `groups` object. V8 14.6 refuses the same duplicate names this library refuses |
| Modifiers | No difference found |
| Lookbehind | No difference found |
| Property escapes | No difference found. `make check-oracle-properties` and `check-oracle-string-properties` compare every table with V8 |
| Set notation (`v`) | No difference found from the specification. V8 and SpiderMonkey do not fold a one-character `\q{}` under `i`; this library and JavaScriptCore do ([dialects.md](dialects.md) section 8.6.1) |
| Canonicalize | Literals, classes and negated classes agree with all three engines for every code point that has a case relation (2,927), with and without `u` and `v`, and a backreference relates the same pairs (`make check-oracle-backref-folds`) |
| Early errors | No difference found. `{m,n}` with `m` greater than `n` is a SyntaxError however long the numbers are |
| Repetition counts | A count over `max_repeat_count`, or of 2^32-1 or more, is `GRX_ERR_LIMIT` ([dialects.md](dialects.md) section 6) |
| Subject encoding and lone surrogates | UTF-16 and Latin-1 in `run.h`, a lone surrogate being a character like any other in both modes. `exec.h` takes UTF-8, and WTF-8 with `u` or `v`: ES-01 to ES-04 |
| A budget with a distinct result | `grx_run_step()` does at most the work it is given and says `GRX_RUN_MORE`; the next step goes on from there, and the answer and the total do not depend on the sizes of the steps. `GRX_Limits::max_steps` ends a search with `GRX_ERR_LIMIT`, and `grx_match_error()` says which limit |
| Static bounds | Told from an exhausted budget by when they are reported (at compile) and by their own `GRX_Diag`. The result code is `GRX_ERR_LIMIT` for both |
| Interrupt | A match, between any two steps. A compile, whenever its `GRX_CompilePoll` is called; that ends it, and it cannot be suspended ([design.md](design.md) section 3.8) |

One point where this library and SpiderMonkey follow the text and V8 and
JavaScriptCore do not: `/\B/u` on `"0"`, an astral character and `"B"` has no
match. With `u` the matcher's input is code points (22.2.7.2), so there is no
position inside the pair. V8 and JavaScriptCore report index 2.

One point where the engines differ from each other and the text decides. With
`u` or `v`, a `lastIndex` between the halves of a pair: the input of 22.2.7.2
is code points, so the attempt is made at the code point holding that unit,
and `index` and the start of `[0]` are `lastIndex` itself. V8 and SpiderMonkey
report the start of the pair; JavaScriptCore reports no match. `run.h` does what
the text says. The text also has a match that consumed nothing end before it
begins there, which it cannot mean; `run.h` reports it as empty at `lastIndex`.

One point where all three engines differ from the text, and from themselves:
`/\p{ASCII}/iv` on U+212A. With `v` and `i` the set of a property is
case-folded, and U+212A folds to "k", which is in it. The engines say so of
`/[a-z]/iv`, and V8 and SpiderMonkey of `/\p{ASCII}/iu`; this library does in all
three.

## 4. Gaps

None is open.

### 4.1 What the UTF-8 entry points answer differently

`exec.h` and `subst.h` read UTF-8 and report bytes, and for a caller whose text
is UTF-8 that is the point of them. These are the differences from ECMA-262
that come with it. None of them is in `run.h`, where each was a gap until it
existed. `tests/data/ecmascript_gaps/gaps.tsv` has the cases of ES-01 to ES-07,
and `tests/unit/test_ecmascript_gaps.cpp` holds both sides: `run.h` gives the
required answer, and the UTF-8 entry points still give the one recorded.
`make check-oracle-ecmascript-gaps` asks the three engines for the required
answer of every row.

| Id | Difference | Clause | Example |
| --- | --- | --- | --- |
| ES-01 | Without `u` or `v`, the subject is read as code points, not code units | 22.2.7.2 | `/^.$/` matches an emoji; `/^..$/` does not. A match cannot begin or end inside a pair, so `/\ud83d/` finds nothing in one |
| ES-02 | Without `u`, a surrogate pair written as two escapes matches nothing | 22.2.2 | `/^\ud83d\ude00$/` does not match the emoji it spells |
| ES-03 | Without `u`, an astral character in the pattern is one atom, not two | 22.2.1 | `/^<emoji>+/` takes two emoji where an engine takes one |
| ES-04 | Without `u`, a lone surrogate cannot be given, in the subject or the pattern | 6.1.4 | `/a.b/` on `"a\uD800b"` is `GRX_ERR_INVALID`, and `GRX_OPT_WTF8` is refused without `GRX_OPT_UTF` |
| ES-05 | Without `u` or `v`, an empty match advances by a code point | 22.2.7.3 | `/(?:)/g` on an emoji gives two matches, not three |
| ES-06 | Offsets, in and out, are bytes | 22.2.7.2 | `/b/` on `"éb"` is at 2, not 1 |
| ES-07 | Match indices are bytes | 22.2.7.7, 22.2.7.8 | as ES-06, for every group |
| ES-11 | The step budget does not charge the scan for a place to start | - | `/b/u` over 100,000 `a` finishes under `max_steps` of 10 |
| ES-12 | A search that runs out of budget keeps no state and cannot be continued | - | every further call stops at the same step |
| ES-13 | Nothing can interrupt a running ECMAScript match | - | the callout fires only at `(?C)`, which the dialect does not have |

### 4.2 Fixed

ES-08, ES-09 and ES-10 were wrong answers under any caller and are fixed: a
backreference under `i` now compares by the folding in force where it stands,
and a repetition count is read whole, however long, and refused when it is
past a limit. ES-15 was that no edition or feature could be asked for; section
1 is how one is. ES-14 was that a compile could not be interrupted, and one can
be long: 64 KB of pattern inside the default limits took eight seconds.
`grx_regex_compile_polled()` asks its caller as it goes. Their cases are
ordinary tests (`tests/unit/test_exec.cpp`, `tests/unit/test_limits.cpp`,
`tests/unit/test_text.cpp`, `tests/unit/test_polled_compile.cpp`) and their ids
are not reused.

## 5. What a JavaScript host does

- Remove `g` and `y` before `grx_options_parse()`. `lastIndex` goes to
  `grx_run_start()` with `GRX_RUN_ANCHORED` for `y`, and
  `grx_regex_next_index()` moves it past an empty match.
- Compile with `grx_regex_compile_polled()` and `GRX_OPT_UTF16`, naming the
  edition it is written to, and end from the hook a compile that has gone on
  too long. `grx_pattern_parse_polled()` is for a literal whose errors are
  wanted before it is run. Either needs the native stack that
  `GRX_COMPILE_STACK_BASE` and `GRX_COMPILE_STACK_PER_LEVEL` say.
- Pass a string's units as they are, UTF-16 or Latin-1. A step takes them again,
  so a string may move or change width between steps.
- Choose `GRX_Limits`. The defaults refuse valid patterns, `/a{100000}/`
  among them, and `max_steps`, `max_backtrack` and `max_match_memory` end
  searches a JavaScript engine would go on with
  ([dialects.md](dialects.md) section 7). A host that polls between steps can
  set `max_steps` and `max_backtrack` to 0.
- Keep `max_nesting_depth` set. It is what bounds the parser's use of the C
  stack, and a pattern nested 200,000 deep with no limit crashes the process.
- Provide `RegExp.escape`, the `source` and `flags` getters and the protocol
  methods, `replace` and `split` among them: `grx_regex_replace()` and
  `grx_regex_split()` take UTF-8, and do not make the calls to a user's `exec`
  that JavaScript requires.

## 6. What this audit did not do

It did not run test262's execution tests, which need a JavaScript engine; the
imported vectors cover its patterns and early errors
([testing.md](testing.md) section 7). The comparisons of section 3 marked "no
difference found" are the existing gates and a sample of generated patterns,
not a proof.
