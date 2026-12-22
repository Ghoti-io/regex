# Work packages

This page is two things a reader of the code needs: the **work packages**,
which source comments cite by number to say why a value is what it is and
what will change it, and the two definitions of **"done"**, which
`README.md`'s status table and the test suite are measured against.

It is not a schedule. What was on this page and is not published: who
owned which lane, the phase-to-milestone index, the argument about which
phases could overlap, the risk register, and the dated per-dialect reading
against §2. Those were addressed to whoever was doing the work rather than
to anyone who cloned the library - and the reading had gone stale in three
of its counts, which is what a count with no consumer does. What a reader
of the code does need from that material is the key below, naming the part
of the tree each package worked in.

A phase heading in §1 that is behind the code loses to
[dialects.md](dialects.md), which is what compiles today. The design is in
[design.md](design.md); when this page and that one disagree, the design
wins.

## 1. Work packages

Each package states what it produces, what it needs, and what "done" means.
"Done" always includes: tests that state the requirement (not the
observation), Valgrind and ASan+UBSan clean, `make check-symbols` green,
the design page updated if a decision changed, and the STUB-marked tests
the package makes obsolete deleted.

**How to read a heading.** `*core, M.*` is the part of the tree the package
worked in and roughly how much of it there was - **S** up to a week, **M**
two to four, **L** four to eight, as effort rather than calendar. The five
names are the parts the work was divided along, which are the same divisions
[design.md](design.md) §8 lays the tree out in:

| Name | The code it covers |
| --- | --- |
| **core** | `src/core`, `src/charclass`, `src/parse` (the parser skeleton), `src/ir`, `src/compile` |
| **engines** | `src/exec` |
| **front ends** | `src/syntax` and the dialect-specific parts of `src/parse` |
| **unicode** | `src/unicode`, `tools/unicode` |
| **conformance** | `tests/conformance`, `tests/data`, `tests/fuzz`, `tools/oracle` |

The surface work - substitution, iteration, the search options, the lint -
is small and moves between core and front ends by phase. `*text team, M.*`
is the one package `text` carried rather than this library.

### Phase 0: foundations

**WP-01 The contract: AST, IR, program, facts, diagnostics.** *core, M.*
**Landed.**
The data structures of [design.md](design.md) §3.1-3.4 as internal headers
with full Doxygen; the growable arenas; `GRX_Diag` and the message
catalogue; `GRX_Error` and `GRX_Limits` extended per §6; `GRX_Facts` and
`grx_regex_facts()`; `grx_pattern_dump()` and `grx_regex_dump()` producing
the formats the conformance runner will read. No parser, no engine.
*Done:* every other lane can write code against these headers without
asking questions; the dump formats are documented in `development.md`.
*Depends on:* nothing. **Start first.**

**WP-02 Unicode tables.** *unicode, M.* **Landed.** `tools/unicode/fetch.sh`,
`gen_tables.py` with its own tests, `UCD_VERSION` = 17.0.0, the generated
tables of [unicode.md](unicode.md) §3 (all but the grapheme rules and the
properties of strings, which are WP-12), the resolvers of §6, the fold
operations of §5, `grx_utf8_validate()`, reverse decoding,
`make check-unicode-tables`. *Done:* the C tests of [unicode.md](unicode.md)
§4 pass; the check target is byte-identical; the tables' size is recorded.
*Depends on:* nothing.

**WP-03 The semantic probe suite.** *conformance, M.* **Landed for the
dialects this machine can run** - Node, Perl, Python, pcre2test, GNU-style
grep and Vim. The cells for Java, .NET, Ruby, Go, Rust, Tcl and Emacs stay
marked **probe** until that dialect is implemented and an oracle is installed, which is the point:
a dialect this machine cannot run is a dialect this library cannot claim.
`tools/oracle/`: one
driver per available oracle (Node, Perl, Python, pcre2test, glibc `regcomp`
via a small C program, GNU grep/sed, Vim) that takes pattern, flags and
subject and prints spans or an error in one common form; `probe.py`, which
runs the discriminating cases of [testing.md](testing.md) §5 through every
driver and writes a report; then **every `probe` cell in
[dialects.md](dialects.md) §5 replaced by a value with the oracle's answer
cited**. Also a way to reach the absent oracles so those probes can
run when the dialect is implemented - written here as a CI recipe installing them
(OpenJDK, .NET, Ruby, Go, Rust, Tcl, Emacs), and since answered by pinned
images instead: OpenJDK, .NET, Go and Rust are in `tools/oracle/containers/IMAGES`,
and Ruby, Tcl and Emacs are not yet. *Done:* no `probe` cell remains for the implemented dialects; the report is
committed under `tests/data/probe/`. *Depends on:* nothing.

**WP-04 Conformance infrastructure.** *conformance, M.* **Landed**, less
the `make vectors-<dialect>` regeneration targets and the ReDoS corpus
runner. The `.rxt` vector
format of [testing.md](testing.md) §3 with its reader in C++; the gtest
runner that runs every vector under `tests/data/vectors/` on every eligible
engine and checks engine agreement; the `make vectors-<dialect>` targets
that regenerate from an oracle and are env-gated; the ReDoS corpus runner;
the structural check that no engine file includes `syntax.h`. Runs green on
zero vectors. Complete as of the corpus imports: `make vectors`, `make vectors-ecmascript`, `make vectors-pcre` and `make vectors-perl` regenerate each dialect's records, the reader takes `expect: compiles` for a corpus that states syntax verdicts and not spans, and the runner counts a dialect with no front end as skipped rather than failed so that a corpus can be imported before the front end that reads it. *Done:* a vector file with one deliberately wrong expectation
fails with a message naming the vector. *Depends on:* WP-01 for the dump
formats.

**WP-05 Character-class algebra.** *core, S.* **Landed.** `grx_charclass_add_range()`
for real; union, intersection, subtraction, symmetric difference,
complement; fold closure using WP-02's orbits; canonicalisation; the
`max_class_ranges` limit. *Done:* property-based tests against a bitmap
model over a sampled code-point space. *Depends on:* WP-02's fold table
(can start with the ASCII stub and switch). *As built:* the model is exact
rather than sampled - one bit per code point over the whole of Unicode, which
is 136 KB and a few milliseconds per operation - so there is no sample for a
boundary to fall outside of. The four set operations are one sweep
parameterised by a truth table, and closure walks the *orbit* table rather
than the class, so its cost is the size of the folding rather than the size of
the class.

### Phase 1: ECMAScript and the engines

**WP-06 The parser and the ECMAScript front end.** *front ends, L.*
**Landed**, all three modes. The
recursive-descent parser skeleton (groups, alternation, quantifiers,
classes, escapes, names, `max_nesting_depth`), the `GRX_Frontend` hook
interface with its default, and the ECMAScript hooks for legacy and Unicode
modes per [dialects.md](dialects.md) §8.2-8.3 and §8.5's syntax rules.
Produces AST. *Done:* every syntax rule in §8.2 and §8.3 has a test; the
pattern fuzzer runs eight hours clean with the dialect fixed to ECMAScript;
`grx_pattern_dump()` output for the test262 syntax tests matches the
accept/reject verdicts (WP-09 supplies the vectors, but the parser lane runs
them). *Depends on:* WP-01.

**WP-07 Lowering, analysis, codegen, and the Pike VM.** *core then
engines, L.* **Landed.** Lowering per [design.md](design.md) §3.2 with the ECMAScript
profile values; analysis per §3.3; codegen for the regular subset,
including repeat expansion under `max_program_size`, progress registers,
reverse-direction instructions; the Pike VM per §3.5.1 in leftmost-first
mode with copy-on-write registers; `GRX_ENGINE_AUTO` selection on
`is_regular`. *Done:* every regular-subset vector from WP-09 passes on the
Pike VM; a step-count test shows O(n·m) on `(a|aa)*b` against 10^5 `a`s.
*Depends on:* WP-01, WP-05; the ECMAScript AST from WP-06 to test end to
end (unit tests can build IR by hand before then).

**WP-08 The backtracker.** *engines, L.* **Landed**, less the
constructs WP-19 adds. Per [design.md](design.md) §3.5.2:
the frame stack, `max_steps`, `max_backtrack`, captures with undo,
lookahead and lookbehind (reverse execution), backreferences with the
`MATCH_EMPTY`/`FAIL` modes and caseless comparison, the empty-iteration and
capture-reset modes, `GRX_ENGINE_BACKTRACK` by name. Atomic groups,
possessives, conditionals, recursion and verbs are WP-19. *Done:* every
ECMAScript vector passes; every regular-subset vector gives identical spans
to the Pike VM; every pair in the ReDoS corpus returns `GRX_ERR_LIMIT`
within one second at default limits; the stack fuzzer (8 MB → 256 KB stack)
finds no overflow. *Depends on:* WP-01, WP-07's codegen.

**WP-09 ECMAScript conformance.** *conformance, M.* **Landed.** The test262 importer
of [testing.md](testing.md) §7 for the directories in
[dialects.md](dialects.md) §8.6, producing `.rxt` vectors run through Node
so the expectation is the oracle's, not the test's assumed one; the
property-escapes import, which is the real check on WP-02; the
random-pattern generator for ECMAScript with a nightly run against Node.
*Done:* the pass rate is published in `README.md`; every failure is either
a bug filed against WP-06/07/08 or a deviation recorded in
[dialects.md](dialects.md) §6. *Depends on:* WP-04; consumes WP-06/07/08.

`tools/corpus/import_test262.py` reads the `test/built-ins/RegExp`
tree and writes two files: the cases whose expectation test262 states in a
machine-readable form, which is a pass rate and is **394 of 394**, and the
patterns harvested from the files whose assertions are about JavaScript rather
than about the pattern, which is a corpus import and is 26,569 records over
4,566 expressions. The import found five defects on its first run, with every
differential gate green at the time; [dialects.md](dialects.md) §8.6 has
them.

One piece is deliberately not done. The package names the property-escapes
import as "the real check on WP-02", and `make check-oracle-properties`
already walks all 1,114,112 code points against Node for all 457 properties
with no disagreement - so committing a bounded sample of the same comparison
adds little. It is written down here rather than quietly dropped.

**WP-10 Fuzzing.** *conformance, S.* **Landed**, less the 24-hour soak.
`fuzz_subject` (pattern from the
corpus, subject fuzzed), `fuzz_crossengine` (aborts on engine
disagreement), the options-byte layout documented, corpus seeds derived
from the vectors, the small-stack run, a 24-hour soak of all three before
M1. *Done:* the soak is clean and the coverage report is read for the
branches it missed. *Depends on:* WP-08.

**WP-11 The `text` seam.** *text team, M.* **Landed.** A regular-expression
provider vtable in `GTEXT_JSON_Schema_Options` - `compile_fn`, `search_fn`,
`free_fn` and a `ctx`, spelled as the suite's other vtables are - with
`pattern` and `patternProperties` implemented against it and refused, exactly
as before, when no provider is present; the schema-compile error carries the
provider's own message in `context_snippet` and its offset in `offset`, with
`(size_t)-1` passed through rather than folded to 0, because a refusal about
the whole pattern has no position. In this repository,
`examples/json_schema_provider.c` is the adapter, `tools/jsonschema/` runs
JSON-Schema-Test-Suite's `pattern.json` and `patternProperties.json` through
`text` with this library behind it, and `make check-json-schema-suite` is the
gate. *Done:* 51 of 51 cases in draft2020-12 and 46 of 46 in draft7, none
skipped. (The gate began at the two `pattern` files this package names, which
between them could not have caught the byte-versus-character defect the
`maxLength` file found in `text` the same day; `JSON_SCHEMA_FILES` now carries
the two length files as well.)

Two decisions were made in the course of it that the sketch above did not
anticipate. `search_fn` has **three** answers rather than two: a search that
could not finish - a budget spent, an allocation refused - is not "no match",
and recording it as one would turn a denial-of-service defence into a wrong
validation result; it becomes `GTEXT_JSON_E_LIMIT`, which is neither
`GTEXT_JSON_OK` nor `GTEXT_JSON_E_SCHEMA`. And implementing
`patternProperties` meant fixing `additionalProperties`, which applies to the
properties that neither `properties` named *nor* any pattern matched: the
validator's comment said so while only half of it was true, because the other
half had nothing to be true about.
*Depended on:* WP-07 and WP-08 for a working `grx_regex_search()`.

**M1 - JSON Schema ready.** ECMAScript legacy and Unicode modes; both
engines; limits enforced; `text` validates `pattern` and
`patternProperties`; conformance rate published; fuzz soak clean.

Four of the six are done. `text` validates both keywords through this
library as of WP-11, all three engines are built and limits are measured and
enforced. Two remain, and they are the two that are claims about *numbers*
rather than about features: the conformance rate is published over this
library's own generated corpora and against Node, not over test262, which is
the second half of WP-09; and the longest fuzz campaign so far is thirty
minutes per harness per mode rather than the soak WP-10 asks for.

### Phase 2: the rest of ECMAScript, safety, surface

**WP-12 UnicodeSets mode.** *front ends + unicode, M.* **Landed**, less the
test262 `unicodeSets/` import, which waits on WP-09. `v`-flag syntax per
[dialects.md](dialects.md) §8.4; `GRX_NODE_CLASS_OP` and
`GRX_NODE_STRING_SET` through lowering (a string set lowers to an
alternation, longest first); the properties-of-strings tables and the
grapheme-break data. *Done:* test262 `unicodeSets/` vectors pass.
*Depends on:* WP-05, WP-06, WP-07.

**WP-13 The bit-state engine and engine selection.** *engines, M.*
**Landed.** Per
[design.md](design.md) §3.5.3; `max_match_memory`; the selection policy in
`exec.c` with its table of which facts route to which engine, and a test
per row. *Done:* equivalence with the backtracker on every vector it is
eligible for; the ReDoS corpus patterns without backreferences complete
with a match or no-match, not a limit. *Depends on:* WP-08.

**WP-14 Limits measured.** *conformance, S.* **Landed.** The two-corpus method of
[dialects.md](dialects.md) §7; defaults set; the measurements written into
§7. *Done:* no oracle-corpus pattern hits a default; every ReDoS pair hits
`max_steps` in bounded time. *Depends on:* WP-09, WP-10.

**WP-15 Search options and iteration.** *core, S.* **Landed.**
`GRX_SearchOptions`,
the `_ex` entry points, `NOTBOL`/`NOTEOL`/`NOTEMPTY`/`NOTEMPTY_ATSTART`/
`NO_UTF_CHECK`, the window, `grx_regex_search_next()` with the profile's
iteration rule. *Done:* the iteration vectors (every dialect's oracle's
"find all" output) pass for ECMAScript. *Depends on:* WP-07, WP-08.

**WP-16 Substitution and split.** *core, M.* **Landed.** `subst.h`; the template
grammar as a per-dialect table with the ECMAScript grammar first; unset and
missing group rules; `grx_regex_split()` with the dialect's rule for empty
matches and leading/trailing empties. *Done:* vectors from
`String.prototype.replace` and `split` in Node. *Depends on:* WP-15.

**WP-17 The JSON Schema lint.** *front ends, S, optional.* **Landed.**
`grx_pattern_lint()` reporting the first construct outside JSON Schema core
§6.4's subset with its offset. *Depends on:* WP-06.

**M2 - ECMAScript complete. Reached.** All three modes; three engines;
iteration, replace, split; limits measured. The one thing the milestone
named that is not done is WP-12's test262 `unicodeSets/` import, which is
part of WP-09 and is described there; `v` mode itself is checked against
Node over 960,000 patterns per seed instead.

### Phase 3: PCRE2 and Perl

**WP-18 The Perl-family front end and the PCRE2 profile.** *front ends,
L.* **Landed**, less the constructs named in
`tests/data/vectors/known-gaps.txt`. The default hooks become the PCRE2 hooks: everything in
[dialects.md](dialects.md) §9 "PCRE2"; the leading directives mapped to
options and limits; `\Q..\E`; extended modes; the class syntax of §5.12;
the numeric-escape rules of §5.7; branch reset and duplicate names;
`grx_options_parse()` for the PCRE2 alphabet. *Done:* pcre2test's
`testinput1` and `testinput2` syntax verdicts match. *Depends on:* WP-06's
skeleton.

**WP-19 The backtracker, completed.** *engines, L.* **Landed.** Atomic groups and
possessive quantifiers (as atomic), conditionals of every kind, recursion
and subroutines with capture frames and `max_recursion_depth`, `\K`, the
verbs with their exact backtracking semantics, `\G`. *Done:* `testinput1`
and `testinput2` match vectors pass on the backtracker; bit-state and Pike
equivalence holds on their eligible subsets. *Depends on:* WP-08, WP-18.

**WP-20 PCRE2 and Perl conformance.** *conformance, M.* **Landed.** The pcre2test format converter of [testing.md](testing.md) §7; Perl's
`re_tests` converter; both run through their oracles; random-pattern
generation for the Perl family. *Done:* rates published. *Depends on:*
WP-04.

The random-pattern generation was the last piece and it earned its place
immediately. `tools/oracle/perl_diff.py` puts generated patterns through
`tools/corpus/perl_match.pl` and this library side by side, and found
`(?^i:...)` applying the reset and dropping the letter after it: `^` put
`i` into the clear mask, the `i` put it into the set mask, and the caller
applied them as `(options | set) & ~clear`, so the clear won and the
construct silently meant `(?^:...)`. Neither imported corpus contains `(?^`
at all, which is the argument for a generator in one line. There was already
a test saying `(?^i)` compiles; asking whether a construct is accepted is
not asking whether it works.

`GRX_SYNTAX_PCRE` is generated against too, through
`tools/oracle/pcre2_match.c`. The first draft of this paragraph said it could
not be: `pcre2test` reports matched *text* rather than offsets and this
machine has no `pcre2.h`. The first half is still true and is why there is a
driver; the second turned out to be a fetch rather than a wall, since the
header is a configure template four version macros deep and the release is
already pinned. Linking the installed library means the pin, the header, the
`.so` and the imported `testinput` files are one version.

Two more defects came out of it. A backreference to a name shared by several
groups resolved to one group at lowering time, so
`(?(DEFINE)(?<n>a))(?<n>b)\k<n>` could never match - the DEFINE's group never
participates, and both references take the first group that is *set*, which
is the rule `grx_match_group_named()` already followed. `GRX_IR_AMBIGUOUS_REF`
had recorded the case since it was written and only the analyser read it,
which is the third instance of that shape after `escaped_specials` and
`GRX_PREFER_LEFTMOST_LONGEST`. And perl quantifies every control verb, as it
quantifies `\K` and the anchors; the rule had pcre2's half only.

It also found a defect in each reference - perl 5.40.1's branch-reset
regression, already pinned and described, and a pcre2 10.46 internal error
when a lookbehind stands beside an extended class. Both are excluded by name
and counted in every run, so an exclusion that stops applying is visible.

**WP-21 The Perl profile.** *front ends, S.* The differences from PCRE2 in
[dialects.md](dialects.md) §9 "Perl"; the folding deviation recorded;
`(?{})` refused with its diagnostic. *Done:* `re_tests` vectors pass.
*Depends on:* WP-18.

**WP-22 PCRE2 and Perl replacement templates.** *core, S.* **Landed**, less
PCRE2's extended substitution syntax. Both rows of
[dialects.md](dialects.md) section 5.11 are written and checked against their
references: `${n}`, `${name}` and the bare `$name` for PCRE2, `$+{name}` and
`\$` escaping for Perl, and the three different answers to a reference the
pattern has no group for - an error, nothing, and the text as written.

What is *not* here is `PCRE2_SUBSTITUTE_EXTENDED`: `\U`, `\L`, `${n:+a:b}`
and `$*MARK`. It is an option pcre2_substitute() reads only when asked, this
library does not expose it, and the ordinary grammar is what a caller gets by
default. Perl's `\U` and its kin are left out for a different reason - they
are string operators that happen to be legal in a replacement, and
implementing them without the rest of interpolation would be a grammar this
library invented. *Depends on:* WP-16.

**M3.** **Reached**, less what `tests/data/vectors/known-gaps.txt` names.
PCRE2 and Perl parse, compile, match and substitute; the engine feature set
is complete.

**The POSIX and GNU templates are here too**, which no package named and §2's
fifth condition wanted: `grx_regex_replace()` answered `GRX_ERR_UNSUPPORTED`
for four shipped dialects. POSIX defines no replacement syntax at all, so the
grammar is sed's `s` command - `&` for the whole match, `\&` for the literal
one, `\1` to `\9` a single digit at a time, and a total backslash escape -
with `\0` on the GNU rows only. `tools/oracle/sed_diff.py` and
`tools/oracle/grx_replace.c` measure it the way every other rule here is
measured; 396 cases, no disagreements.

### Phase 4: POSIX and GNU

**WP-23 The POSIX and GNU front end.** *front ends, M.* **Landed.**
Escaped-operator lexing, no escapes in brackets,
`[:class:]`/`[=e=]`/`[.x.]` with the single-character restriction, the BRE
anchor and `*` rules, GNU's escapes, `REG_NEWLINE` as `GRX_OPT_MULTILINE`.
*Depends on:* WP-06's skeleton.

The escaped-operator lexing turned out to be already designed: the spec
table had carried `escaped_specials` on the two BRE rows since it was
written, and nothing read it. Making it real is four questions in the shared
parser - is the group opener here, the closer, the alternation, the interval
- and the front end is then one reader for all four dialects.
`REG_NEWLINE` is only half done, and section 6 of [dialects.md](dialects.md)
says which half.

**WP-24 Leftmost-longest.** *engines, M.* **Landed.** The Pike VM's
longest mode; the backtracker's exhaustive mode for BRE backreferences
(exponential, and bounded); the documented submatch approximation.
*Depends on:* WP-07, WP-08.

The profile had said `GRX_PREFER_LEFTMOST_LONGEST` for these four rows since
the table was written and no engine read it - the same unread-constant shape
`escaped_specials` was - and the cost of that was larger than the one vector
that had found it. `a|ab` against "ab" is the smallest case: no
backreference, so it runs on the Pike VM, and it was answering 0-1 where both
references answer 0-2. Neither the imported corpus nor
`tools/oracle/posix_diff.py` contained it, because every alternation in the
differential's atom list had branches of the same length and Spencer's file
happens not to ask. Adding atoms that tell the two preferences apart is part
of this package for that reason.

The Pike VM stops cutting lower-priority threads at the first match and keeps
the leftmost-start, greatest-end one; it stays linear. The backtracker
searches *past* each match by reporting failure from `MATCH`, which is
exhaustive and exponential and bounded by `max_steps`, with one
short-circuit: a match that reaches the end of the subject ends the search.
The bit-state engine cannot do it at all and says so
([dialects.md](dialects.md) §5.1).

**WP-25 POSIX and GNU conformance.** *conformance, M.* **Landed** for GNU.
Spencer's test suite converted, with glibc as the oracle through
`tools/oracle/posix_match.c`; 429 vectors, **`gnu-ere` and `gnu-bre` at
100.00%** (270 and 159). grep and sed were not needed - both read glibc's
regex, so they are the same oracle behind another command. *Depends on:*
WP-04.

Those two figures read 98.15% and 99.37% here after they stopped being true.
They were the rate on the day WP-25 landed, written in the past tense of a
work package and then read as the present state of the library: `git log -p`
on `tests/data/vectors/known-gaps.txt` shows twelve distinct `gnu-*` and
`posix-*` entries added over its history and every one of them since removed,
so that all thirteen entries in it today are `perl`'s. A rate published in a
work package is a rate nobody re-derives, which is why
README.md carries the table now and `make test` prints it on
every run - the figure and the command that produces it in the same place.

**Landed** for POSIX too, as far as it can be. musl's regex sources are
fetched and compiled into `tools/oracle/musl_match.c`, giving a second
implementation that shares no code with glibc's - it descends from
Laurikari's TRE. The calibration said what it is worth: musl is *not* strict
POSIX either. Its basic RE takes `\|`, `\+` and `\?` exactly as glibc's
does, and it refuses the `[[.x.]]` and `[[=x=]]` POSIX requires. So neither
reference can decide alone, and the method is their agreement: 380 `posix-*`
vectors from the 420 of Spencer's 463 cases the two answer identically,
**`posix-ere` and `posix-bre` at 100.00%** (245 and 135; 97.96% and 99.26%
when this was written). The 41 they answer
differently are recorded as open questions rather than settled by picking a
side, and the 8 using a construct these dialects do not have are left out
because there the *dialect* differs and neither oracle speaks for it.

What is still not measured is what makes a POSIX row a POSIX row: refusing
the GNU operators. No implementation here does that, so the feature table's
`posix-*` entries remain built from the standard, and
[dialects.md](dialects.md) §6 says so rather than implying a rate covers it.

The second oracle paid for itself twice over. It made
`tools/oracle/posix_diff.py` a three-way check, and in making it one exposed
that the differential had never compared a *rejection*: `normalise_ours()`
did not map `compile <diag>` to `compile`, and no generated pattern was
ill-formed enough for anybody to reject, so half of what the tool exists to
ask had never been asked. Ill-formed atoms and the mapping together found the
anchor-quantifier rules in `src/syntax/posix.c`, which had been written for
`^` and `$` and left `\<`, `\>`, `\b` and `\B` alone - the third instance
of a rule stated in a comment and implemented for a subset.

**WP-26 Exact POSIX submatches.** *engines, L.* **Built.** Laurikari-style
tag comparison in both engines, behind a per-dialect axis:
`GRX_SUBMATCH_POSIX` for `posix-bre` and `posix-ere`, `GRX_SUBMATCH_FIRST_PATH`
for `gnu-bre` and `gnu-ere` - see [dialects.md](dialects.md) §5.1. The two
did not have to be chosen between, which is what the axis is for: §2 makes
glibc the definition of the GNU rows and glibc does not implement the
standard's rule, so each pair now follows its own reference.

**What it took, and what it was not.** The ten `known-gaps.txt` rows once
filed under "POSIX subexpression disambiguation" were an empty-iteration
rule (§5.5) and had already been fixed. What this package actually needed
was found by building a generator that could ask the question at all:
Spencer's imported vectors contain no case where two group assignments share
one extent, and `posix_diff.py` builds patterns for construct coverage, so
both had been reporting clean on a question neither could spell.

The comparison is on each group's **end**, in group-number order, and that
narrowness is the content of the package rather than a shortcut. Three
wrong versions were written first and each was caught by a different gate:
comparing starts as well shortens a subexpression that has no group around
it to defend itself (`[ab]a*(a|)`, caught by `posix_diff.py`); letting a set
group beat an unset one reports spans from an iteration that lost
(`a(b+|((c)*))+d`, caught by the conformance corpus); and in the Pike VM,
comparing before the overall start made a thread from a later start displace
an earlier one and changed the *extent* (caught by
`check-engine-equivalence`).

**The result worth stating.** `(a|ab)(c|bcd)(d*)` against "abcd" - Fowler's
canonical case - now answers `0-4 0-2 2-3 3-4` under `posix-ere`, which is
what POSIX requires and what **neither** glibc nor musl gives. Six such
patterns are carried by name in `tools/oracle/submatch_diff.py`, with the
answer each must produce, so the exemption cannot hide a defect.

**And how exactness is known at all.** Carrying six answers by name says the
exemption hides no defect; it does not say the rule is right everywhere else,
and no reference can, because on exactly the cases that discriminate the
references are the ones that are wrong. `tests/unit/test_submatch.cpp` is the
instrument that can: for a small extended RE over a small subject it
enumerates *every* division the pattern admits, and asks whether ours is one
the pattern can produce - a question with no reading of POSIX in it at all -
and then whether any achievable division beats ours under the rule. 46,896
comparisons over both engines, 6,468 of them with a real choice to make, and
nothing unsound or beaten. The oracle needed three corrections before it was
right, every one of which had it accusing a correct answer, so it opens by
being handed the division glibc and musl actually produce and required to
refuse it.

**What it costs.** `make bench` and [testing.md](testing.md) §13 carry the
table and the method. In short, against the same patterns compiled for the
other rule. The two optimisation columns predate the release build's move
from `-O0` to `-O2` on 2026-09-23 and are kept as measured; the ratios
between the two rules are what this table is for, and those are unaffected
by which level either column was taken at:

| workload | steps | -O0 | -O3 |
| --- | --- | --- | --- |
| divisions compete | +1.7% | +32.6% | +42.7% |
| one way to match | +0% | +6.6% | +2.7% |
| no capture group | +0% | none | none |

The rule itself does almost no work - engine steps, which are what
`max_steps` counts, barely move, and do not move at all where nothing
competes. What it charges is a per-arrival overhead, and two things keep it
off searches that cannot use it: a pattern with no capture group has no
division to compare and switches the rule off outright, and inside the Pike
VM the comparison state is kept only at instructions a thread can arrive at
twice - two in-edges, then forward closure, because a replacement is walked
onwards from. Without that second analysis the middle row was **41%** and
the bottom row was worse than the top one, which is what an unconditional
overhead looks like.

And one boundary: a program only the backtracker can run - a basic RE with a
backreference - keeps the first-path division, because the comparison costs
the short-circuit that stops `\(a*\)*\1` walking an exponential tree and
musl refuses such patterns outright, so no two references could decide the
answer anyway. [dialects.md](dialects.md) §6 carries that row.

**M4 - the implemented dialects.** Every implemented dialect at its published
conformance rate with every deviation listed; the invariants of
[design.md](design.md) §9 all enforced by a test; the API frozen.

### Phase 5: Python, Java, .NET and Ruby

One package per dialect, each *front ends, S-M* plus *conformance, S*:
**WP-30 Python** - **Built.** **WP-31 Java**, **WP-32 .NET**,
**WP-33 Ruby**. Each is: the probe cells for the dialect resolved, the
hooks, the profile row, the template grammar, vectors from the oracle, the
README row. .NET balancing groups are a separate, optional *engines, M*
package.

WP-30 landed without the corpus this line used to name: CPython removed
`Lib/test/re_tests.py` and Debian's `python3.13` ships no `test` package, so
the generator is the whole of the gate. That turned out to be the better
half anyway, because `re` is *importable* by the tool that writes the cases -
600,000 rows in under four seconds, where every other oracle here costs a
fork per batch.

**What it found, and where.** The profile row and the spec row had both been
written from reading rather than from measurement, long before the probe
existed, and it contradicted them at once: `empty_loop` was silently taking
ECMAScript's answer, exactly the
defect WP-21 had found and fixed on Perl's row; the template grammar was
absent; and the split rule was neither of the two values the enum had.

Four of the defects were in code Python does not own, and every one of them
had been reachable by an older differential for as long as that differential
had existed:

- **The prescan lost its group count** after any class holding an escape.
  `[\d](a)\1` was an invalid backreference in `perl` and `pcre` as well as
  in `python`; ECMAScript was immune only because `allow_empty_class` makes
  the test it is part of vacuous.
- **`GRX_LOOKBEHIND_FIXED` was read by nothing.** It chose an execution
  model and bounded nothing, so every variable-width lookbehind compiled
  under it. The Python differential could not see this either until its
  vocabulary was widened - it had been written on the assumption that the
  rule already held, which is a gate narrowed to match a belief.
- **`GRX_FEATURE_QUOTING` was read by nothing**, for the same reason: both
  dialects that reached the `\Q` code had the feature.
- **`digits_naming_a_group()` always fell back** to a shorter reading, which
  is ECMAScript's rule and not Python's.

And one enumerator changed status rather than behaviour.
`GRX_DIAG_FORWARD_BACKREFERENCE` was on `check_diagnostics.py`'s unproduced
list as a candidate for *removal*, on the ground that no dialect here made a
forward reference an error. Python does - a reference must name a group that
has **closed** - so the entry is gone and the diagnostic has a producer. It
is the argument against removing a public enumerator because nothing
currently reaches it.

### Phase 6: RE2 and Rust

**WP-34 RE2 and Go**, **WP-35 Rust**: **both built 2026-09-29.** The value
is the guarantee that a pattern accepted under these dialects is regular,
and `Linear.EveryPatternTheseDialectsAcceptRunsOnTheLinearEngine` is the
test that says so - it asks for `GRX_ENGINE_PIKE` *by name*, which reports
`GRX_ERR_UNSUPPORTED` for a program it cannot run, rather than letting
`GRX_ENGINE_AUTO` pick the backtracker and report a match either way.

**The front end is deny-by-default and is its own file**, which is the one
design decision here worth recording. These two are Perl-family *by
subtraction*, so the obvious route was two more flavours in `src/syntax/
perl.c` - and that file is accept-by-default: it reads a construct and then
asks `flavour()` whether this dialect keeps it, so a construct nobody
remembered to ask about is accepted. For a dialect whose whole character is
an absence that is the wrong default, and it fails silently in the direction
that matters. `src/syntax/re2.c` is shaped like `src/syntax/iregexp.c`
instead: what is not named is `GRX_DIAG_NOT_IN_DIALECT`.

**What the differential found, none of it reachable by reading either
project's documentation.** `tools/oracle/linear_diff.py` ran 28,000 rows
per dialect and went from 330 disagreements to 0 through these:

- **`\S` built a class matching nothing.** The negation is the item's
  `GRX_CLASS_ITEM_NEGATED` flag and not the enum's `NOT_` members, which
  lowering does not read.
- **`U` was silently ignored by `tools/oracle/grx_match.c`**, whose own
  comment warns that a letter its table does not know is dropped. 35 rows
  asked the reference for ungreedy matching and this library for greedy.
- **The empty-loop cell is not an empty-loop cell.** It read `BREAK`, then
  `BREAK_FIRST` once `(a*)*` over "b" and `(a|)*` over "aaaa" were
  measured - both measurements correct, and both answers wrong, because the
  question was. See below.
- **A counted repeat is not a loop at all.** Both engines expand `x{n,m}`,
  so `(a|){1,2}` over "a" reports group 1 as 1-1 where the loop rule would
  give 0-1. This had a profile field of its own until the mode below
  subsumed it.
- **Go widens `\w` under caseless and leaves `\b`'s word set alone**, which
  is a corner of the 2x2 that `caseless_widens_shorthands` documented with
  three references in it and no fourth. New field
  `caseless_leaves_boundary_narrow`.
- **Both fold a POSIX class under caseless, before negating it.** The
  comment in `src/ir/lower.c` said no dialect here reached past the class's
  name; now two do, and `(?i)[[:^alpha:]]` over U+017F is what fixes the
  order. New field `posix_classes_fold`.
- **The crate's shorthands are Unicode and its POSIX classes are not**,
  which `posix_class_is_wide()` had tied together. New field
  `posix_classes_stay_ascii`.
- **`(?-u)` refuses every atom that could match half a character** -
  `\D`, `\W`, `\S`, `[^a]`, `.`, `\p{L}` - because `regex::Regex` matches
  `&str`. It is not a fact about the grammar: `regex::bytes::Regex` takes
  all of them.

And two the **vectors** found that the differential's seed had not spelled,
which is the argument for keeping both: a negated set *expression* needs a
complement operation rather than the node flag (`[^a--b]`), and a nested
class in the middle of a member run has to become its own operand, because
a class node names a contiguous span of the item table.

**And one that neither found, which is the more useful story.** The run
above finished with a single disagreement, filed as a known gap: `(a*)+b`
under `U` reported group 1 as 1-2 where the crate said 0-2. One row in
105,000, and it read like a thread-priority oddity worth a line in
`known-gaps.txt` and no more.

It was a whole cell. Enumerating the shape rather than sampling it - twelve
bodies that can match empty, seven quantifiers, three tails, ten subjects -
finds 62 disagreements in 5,040 rows across 22 patterns, and `regexp` and
the crate agree with each other on every one of the 5,040. Some of them move
the overall match and not only the groups.

The rule behind them is that **neither reference backtracks**, so a loop
over a body that can match empty ends where the simulation has already
been. A fresh iteration that begins where a continuing one already stands is
not failed, broken or allowed: it arrives at a state the walk has reached
and is dropped there. `GRX_EMPTY_LOOP_SIMULATE` is that, and it is the only
mode in the enum that is a claim about the *program* rather than about an
instruction - a loop whose body can match empty is emitted as `(e+)?`, one
copy of the body with the split at its foot, and carries no progress
register. Both halves are load-bearing and a model of the two reproduces
99,000 random rows from `regexp` and 24,000 from the crate exactly.

It reaches the engines once: the path the simulation drops is a path a
backtracker completes, so such a program carries
`GRX_PROGRAM_SIMULATED_LOOP` and runs with the visited bitmap armed from the
first step rather than as an optimisation. Without that the backtracker
answered 347 of the 5,040 differently from the Pike VM.

Three things are worth taking from it and none of them is about regular
expressions:

- **A gate reported clean over a population it could not see.** The random
  pass reaches this shape only when it happens to put a nested empty loop
  next to something that forces the loop to give ground. It did that once.
- **A single surviving disagreement is a sample, not an outlier.** It was
  filed as one row because it was found as one row, and the filing said so
  honestly, and the honest description was still wrong by a factor of 62.
- **Two correct measurements chose a wrong cell twice.** `BREAK` and
  `BREAK_FIRST` each answered everything anyone had asked. The way out was
  not a better measurement of the same question.

`tools/oracle/linear_diff.py` now runs the cross-product alongside its
random pass, so the cell is covered by construction.

**Replacement, splitting and the search-all loop, added 2026-09-29.** The two
dialects compiled and matched before this and their template grammar was not
built, so `grx_regex_replace()` answered `GRX_ERR_UNSUPPORTED` and
`grx_regex_split()` took the library's default - condition 5 of §4 unmet for
both. All three axes are now measured against both references and gated:
`check-oracle-replace`, `check-oracle-split` and `check-oracle-iterate` each
grew two arms, at 1,080, 1,008 and 4,200 compared rows per dialect and zero
disagreements.

What the probing found, and none of it was in either project's
documentation:

- **The template's bare reference is one word run, classified after it is
  read.** `$1x` is the name `1x` and substitutes nothing, where PCRE2 - whose
  sigil and forms these otherwise share - reads group 1 and a literal "x".
  New bit `GRX_TMPL_BARE_RUN_ONLY`. The dialects page said "the name is
  parsed greedily, so `$1x` is the group named `1x`", which is the right
  observation with the wrong consequence attached.
- **`$0` and `${0}` are the whole match**, where the page said these two had
  no whole-match form at all; and `$&`, `` $` ``, `$'` and `$_` are *literal
  text*, where the Perl family reads all four.
- **The two dialects' templates differ in four spellings**, so they carry a
  row each: `$01` and `${00}` are a group and the whole match in the crate
  and missing names in Go, and `${&}` and `${}` are text in one and a missing
  name in the other. Two new bits for Go's half
  (`GRX_TMPL_NUMBER_NO_LEADING_ZERO`, `GRX_TMPL_BRACED_WORD_ONLY`) and one
  for the crate's (`GRX_TMPL_BRACED_EMPTY_NAME`).
- **Splitting is two more rules, not one shared one.** Both drop what the
  groups captured - which no other dialect here does - and both read `limit`
  as pieces with the last the unsplit remainder. They part over an empty
  match at either end of the subject: `a*` over "baac" is two pieces in Go
  and four in the crate. Six of fifteen probes move, so `GRX_SPLIT_GO` and
  `GRX_SPLIT_RUST`.
- **Go's empty-subject rule reads the length of the pattern's own source
  text.** `(?:)` over "" is one piece and the empty pattern over "" is none,
  and the two compile to the same program. `GRX_Regex::pattern_length` exists
  for that one cell, is documented as having exactly one reader, and says a
  second reader would be a sign the question was wrong.
- **The crate's iteration cell had never been measured.** It held
  `ADVANCE_ONE_SKIP_ABUTTING`, copied from Go's row, whose own citation was a
  sentence in `regexp`'s documentation. Both are now measured and both are
  right - which is the good case, and was not knowable beforehand.

And one thing that was not a library defect and would have read as three:
`tools/oracle/go_match.go` spells a caller's flags by prepending `(?ims)` to
the pattern, and Go's split rule reads the pattern's *length* - so an empty
pattern with a flag arrives four characters long and takes the branch an
empty one would not. The driver now refuses that row by name rather than
answering a different question from the one asked. A transport that changes
the thing the reference measures is the shape worth remembering here; the
same driver drops an unknown flag letter in silence rather than refusing it,
which is still open, and this is the second time its flag handling has
produced rows that mean nothing.

### Phase 7: Tcl, Vim and Emacs

The later Vim compatibility split replaces the single mixed profile with `vim-backtrack` and `vim-nfa`, sharing this grammar
and using independent forced reference engines. Current contracts are in
[dialects.md](dialects.md); the account below records the initial frontend.

**WP-36 Vim**: built 2026-09-23. The magic-level hook was indeed the work,
and it needed four new front-end hooks rather than one, because the four
levels move the line between operator and literal one character at a time
and the level is chosen *inside* the pattern:

- `operator_is_escaped()` generalises `GRX_SyntaxSpec::escaped_specials`
  from a whole-dialect flag to a per-operator, per-position answer;
- `read_repeat()` lets a dialect read repeats the shared four cannot
  describe - vim's lazy form is `\{-n,m}`, a minus *inside* the brace;
- `postfix_atom()` exists because vim's lookaround is postfix, which
  nothing else here is: `\(foo\)\@=` asserts over the group before it;
- `initial_options()` settles an option the pattern can set *backwards* -
  `\c` anywhere makes the whole pattern caseless, so `x\ca` matches "XA".

`GRX_SyntaxSpec::branch_and_operator` is a fifth addition and a grammar
level rather than a hook: vim's `\&` joins concatenations between `\|`
and concatenation, and `A\&B\&C` is built as `(?=A)(?=B)C`.

It found one defect in shared engine code, which is the second time a new
front end has. A lookaround restored the live capture slots when its body's
path was abandoned and left the *shadow* spans - the ones a backreference
reads - where the body had written them, so `(?=(a))$|(a)\1` matched "aa"
here, "a" in node, and nothing at all in pcre2test.

**Finished 2026-09-23**, when the deviations it had left were closed one at
a time: `\ze`, `\%[...]` over real atoms, `\%V`, `\%#` and the three
`\%23l` forms, the byte column `\%23c`, the screen column `\%23v`, the
byte bound on `\@123<=`, and the `:s` replacement with its six case
markers. Four of the five sets behind `\i`, `\k`, `\f` and `\p` had been
*sampled* and three were wrong; every one of the 52 class spellings is now
enumerated against vim a code point at a time, and so are its seven own
`[:name:]` classes, the display-width table `\%23v` needs, and the word
set `\<` and `\>` read - which is 'iskeyword' and not `\w`, and was five
ranges ending `{0xC0, 0x10FFFF}` and wrong by 5,464 code points.

Both of the rules it left are built. **A base and the composing characters
after it are one character** (WP-44, with `\Z`) and **`\<` and `\>` hold
where vim's character class changes** (WP-45); the subjects that ask about
each are back in the differential, the second as ordinary subjects and the
first as a block of one-atom patterns, for the reason WP-44 gives.

**WP-37 Tcl** (the `TCL_ARE` match preference is an engine mode, *engines,
M*), **WP-38 Emacs**.

**WP-48 RE/flex.** *front ends, M.* Named on 2026-09-29, out of phase order
for the same reason WP-47 was: it was asked for. Built so far: the enum
constant, the name, a provisional spec row, and the one profile cell whose
default was false rather than merely unprobed.

**The first task is an oracle, and it is most of the package.** Every other
dialect here is pinned to something this project installs. RE/flex is not
installed, and the `ugrep` that answered the probes behind its row was a
copy bundled inside a developer tool rather than an installed or pinned
build - [dialects.md](dialects.md) §2 says why that is evidence and not an
oracle. So: RE/flex 6.5.0 in
`tools/oracle/containers/`, driven through a small program against
`reflex::Matcher`, **not** through ugrep. The pin names the library and
ugrep is not it: ugrep gates capturing groups and lookaround behind `-P`,
and whether RE/flex's own matcher draws that line in the same place is the
first thing the container is for.

**Then the cells**, in this order, each being a place the provisional row is
knowingly thin:

- `NON_CAPTURING`, `INLINE_FLAGS` and `SCOPED_FLAGS`, where the reference
  and a probe disagree or the reference is silent. §3 records both readings
  rather than picking one.
- Whether the matcher has capturing groups **at all**. The RE/flex manual
  says "POSIX matchers do not generally support group capturing"; if that
  holds for `reflex::Matcher`, this is the only dialect here whose engine
  answers a span and nothing else, and `GRX_Profile::submatch` has no value
  for it. The package may have to add one rather than pick the less wrong
  of the two that exist.
- `\A` and `\Z`, which the help spells as beginning and end *of file*.
  §5.3's question is what they and `$` do around a final newline, and a
  line-oriented tool is the wrong thing to ask it of. Note there is no
  `\z`.
- `\i`, `\j`, `\k` - indent, nodent, dedent. No other dialect here has
  them and they have no meaning for a subject that is a string rather than
  a stream of lines with columns. The honest outcome may be that this
  library refuses them, the way it refuses `(?{})`.
- The four spellings that collide with the Perl family and mean something
  else: `\X`, `\v`, `\s`, and `[^...]` excluding the newline. A front end
  that inherited any of them from a neighbouring dialect would be wrong in
  a way no conformance percentage would show, because every one of them
  still compiles.

**What it must not do** is read RE/flex as POSIX ERE with extras. The
dialect exists because its matcher kept the lazy quantifier and never had
the backreference - the opposite pair from every other POSIX row here - and
a front end that got that backwards would accept `(a)\1` for an engine
that answers "error at position 8".

**WP-46 PCRE2's `a` charset modifiers**: **built 2026-09-24**. `(?aD)`,
`(?aS)`, `(?aW)`, `(?aP)` and `(?aT)` each narrow *one* thing to ASCII,
where this library had a single bit for the family. The split is five
option bits rather than five values of the `shorthands` enum, because the
enum answers for all three shorthands at once and `(?aD)\d` has to be ASCII
in the same pattern where `(?aD)\w` is not: `shorthands_for(kind)` combines
the dialect's width with the per-letter narrowing, once per shorthand, and
`GRX_OPT_ASCII_CLASSES` is defined as all five together so that Perl's
`/a`, Perl's `/l` and Python's `re.ASCII` keep one letter with one meaning.
[dialects.md](dialects.md) §5.15 carries the grammar and the measurements.

**Two defects came out of measuring for it**, neither on any list, both in
places a conformance number does not reach. `\h` and `\v` were being
narrowed by the same switch as `\d`, `\w` and `\s` - no reference narrows
them for anything, and nothing had ever asked. And `[[:xdigit:]]` under UCP
answered the ASCII 22 where both references answer 44: the table that maps
a POSIX name to its set carries the widening as a *property name*, no
property names that set, so `wide` was computed, was true, and fell through
to the narrow ranges with a plausible answer coming out. `(?aT)` exists to
narrow exactly that class, so it had nothing to narrow.

A full sweep of all fourteen POSIX names against pcre2test came with it and
found more. The seam is `punct`,
`graph`, `print` and `lower`, and it is a separate piece of work.

**The other deviation §6 carried for PCRE2 is built too**, the same day: a
subroutine call to a group defined inside a non-atomic lookbehind. A block's
instructions step the way its definition does, and one block cannot serve
both directions, so the block is now keyed on (group, definition,
direction). The copy is an exclusive-or applied on the way down rather than
a rewrite of the IR's direction flags, which is what makes it expressible at
all: a lookaround written inside the called group sets its body's direction
absolutely and has to keep it while everything around it turns over.
[dialects.md](dialects.md) §5.21 carries the rule.

With both of those gone, `perl_diff.library_deviation` had nothing left to
exclude and is deleted rather than left standing, and so are its controls.
The generator gained the deciding shape, which it had never built: over 400
draws it had produced a non-atomic lookbehind in four patterns and a call in
forty-four and **the two together in none**, so the run's "0 this library
does not implement" had been an answer about rows it never had.

`tools/oracle/perl_diff.py` generates all five spellings and their clear
forms, and its exclusion for them is gone rather than left standing over a
closed gap - a bucket that keeps accepting rows after its reason is gone is
how a later defect gets reported as known.

The later Vim compatibility split measures composing behavior separately
for each profile. The following WP-44 account describes the initial shared
cluster model; [dialects.md](dialects.md) records current engine-specific
settings and remaining limitations.

**WP-44 Vim's composing clusters**: **built 2026-09-23**, `\Z` with it. A
base and the composing characters after it are one character to vim, and
the set of marks was already here - the zero-cell column of
`src/unicode/display.c`, which `strchars(s, 1)` over every code point
returns identically - so the work was the rule rather than the data.

Lowering builds it, and the shape is what let every engine keep running
these programs: each atom that matches a character becomes `ATOM
(COMPOSING)* !COMPOSING`, where the assertion after the loop is what makes
the run *possessive* without an atomic group - a thread that stopped early
dies there. A literal takes no marks, which is vim's rule and which is why
`a.` over "a" U+0301 is 0-3. The two ends of the match are the same
assertion again: a composing character with something before it is in the
middle of a character, and no match begins or ends there. `\Z` sets
GRX_OPT_IGNORE_COMBINING from wherever it stands, as `\c` does, and then
the literal absorbs like everything else.

Two shapes are refused rather than guessed at, both where vim's rule is an
accident of where its reader takes a character: a composing character that
*begins* an atom, and one inside a collection - where its two engines
disagree with each other. Both are in [dialects.md](dialects.md) §6, which
also carries the reason the differential asks composing subjects of
one-atom patterns only: **vim's default engine shares one step length
between every thread alive at a position**, so a literal that matches a
cluster's base shortens the step for the atom that would have matched the
whole of it, and `a\|` beside a cluster branch finds nothing where `b\|`
beside the same branch finds it.

**WP-45 Vim's word classes**: **built 2026-09-23**. `\<` and `\>` hold
where vim's character *class* changes and not merely where a word begins -
`\>` holds between U+65E5 and "x", because both are 'iskeyword' characters
and a word set can see no boundary between two of those. Nine classes,
`charclass()` asked for every one of the 1,114,112 code points rather than
the signature sampling that first found the rule: 355 ranges of exception
to "keyword character" in `src/unicode/vim_class.c`, beside the width
table it is shaped like. Two assertion kinds rather than a flag, so that a
program dump says which rule it is running, chosen by a profile axis
([dialects.md](dialects.md) §5.19).

It removed a table rather than adding one. `\<` and `\>` were the only
readers of the word set the vim row named, so `GRX_SET_VIM_KEYWORD` and
`GRX_SHORTHANDS_VIM_KEYWORD` are gone and the copy that remains is the
front end's, where `\k` and `[:keyword:]` read it. That the two
enumerations agree - 1,108,520 code points, measured on different days
through different vim functions - is what a unit test now asserts a code
point at a time, because the boundary is only as right as their agreement.

**WP-47 I-Regexp (RFC 9485)**: **built 2026-09-26**, out of phase order
because `text` asked for it - JSONPath's `match()` and `search()` (RFC 9535
§2.4.6, §2.4.7) are specified over I-Regexp and over nothing else, so the
JSONPath seam cannot be finished without it. It is not on the dialect ladder
in either direction: I-Regexp is a *format* defined as XSD's syntax less
three things, not an implementation's dialect, and it is the first entry in
`GRX_Syntax` with no program to be measured against.

**A checking implementation** (RFC 9485 §3.1), which is the only kind worth
having here. A non-checking one maps the pattern onto another dialect by the
rewrites in §5 - and this library already has ECMAScript, so a caller wanting
that could do it themselves. What they cannot do for themselves is find out
that their pattern is not interoperable, which is the one thing a checking
front end adds. `documentation/dialects.md` §10.2 is the table of what it
refuses, one row per production of Figure 1.

**Two option bits carry the anchoring rather than the front end.** §4 gives
the dialect XSD's Boolean semantics - the whole string must match - and
JSONPath wants that *and* a substring search from the same pattern, so a
front end that wrapped the pattern could answer one question and not the
other. `GRX_OPT_ANCHORED_END` is new and lowers to a `\z` assertion;
`GRX_OPT_ANCHORED` already existed, was documented as "match only at the
start offset", and **was read by nothing at all** - a dialect with no anchors
of its own is what finally noticed. It is honoured by `exec()` rather than by
lowering, because a start offset is not offset zero and `\A` would be a
different rule.

**Three things it found in shared code**, none of them about this dialect:

- Seven vtable hooks are called with no NULL test, so a front end that omits
  one crashes from inside a parse rather than failing. `a**` was the pattern
  that found it. `EveryFrontEndFillsTheHooksTheParserCallsUnconditionally` in
  `tests/unit/test_parse.cpp` is the gate, armed by removing the hook.
- `grx_regex_replace()` answered `GRX_DIAG_DIALECT_NOT_IMPLEMENTED` for any
  dialect with no template sigil. That is right for a row not yet written and
  wrong for a dialect that *has* no replacement grammar - RFC 9485 defines a
  Boolean match and no substitution - so the two are now told apart, the
  second being `GRX_DIAG_NOT_IN_DIALECT`.
- `operator_is_escaped` is documented as "is this operator written with a
  backslash", and a dialect may instead not *have* the operator: `^` and `$`
  are ordinary characters here. The hook's contract now names both reasons.

**What is not built is the oracle**, and so there are no conformance vectors:
this is the only implemented dialect measured against a document rather than
against a reference this machine can run, which is the weakest arrangement in
the suite. §10.4 of [dialects.md](dialects.md) names the two that would fix
it - a published checking implementation for the syntax half, any XSD engine
for the semantic half, §5.2 making the mapping an identity - and until one is
pinned `tests/unit/test_iregexp.cpp` is the whole of the evidence.

### Phase 8: performance and translation

**WP-40 Prefilters.** **Built**, all four. `src/compile/prefilter.c` computes
the literal prefix, the required literal and the first-byte set, `min_length`
comes from the IR walk in `src/ir/analyze.c`, and every one of them reaches
the search rather than only the facts: the Pike VM and the backtracker
both step over a start position the byte set does not name, and an unanchored
search whose subject contains no occurrence of the required literal is
answered without running an engine at all - the one prefilter that can answer
for a pattern whose match begins with something unconstrained, which `.*foo`
is. The substring search is memchr over the needle's **last** byte rather
than `memmem`, which is a GNU extension where this library builds on three
platforms; §3.5.5 of [design.md](design.md) has the measurement that decided
the last byte over the first. `tools/bench/regex_bench.c` is the benchmark,
which `make bench` builds three times - against this library, against glibc
and against musl - and times on one workload.

**The fourth was the cheap one and it was the one left out.** A window
shorter than `min_length` has no match in it, which is one comparison against
a number computed at compile time and no scan of the subject at all. Until
2026-09-29 `min_length` reached `GRX_Facts`, where a caller could act on it,
and no search here ever did.

**Wiring it found that the number was wrong.** Two perl vectors failed the
moment the comparison went in - `^(\(+)?blah(?(1)(\)))$` against "blah" -
because a conditional with no `else` was measured as its one branch and not as
an alternation with an empty second arm. `min_length` came back 5 for a
pattern that matches four bytes. The analyser has stages for exactly this and
uses them for the assertion form of a conditional; the group-number form was
handed to the *alternation* stages, which have no absent arm to add, and the
two copies of one rule disagreed. `can_match_empty` is derived from the same
number, so it was wrong wherever the minimum was: `(a)?(?(1)bb)` claimed it
could not match empty. Both are fixed in `src/ir/analyze.c`, and
`Compile.AConditionalWithNoElseIsAnAlternativeOfLengthZero` and
`Compile.TheShortestMatchIsNeverLongerThanAMatch` state the rule and the
invariant behind it.

The lesson is about the published fact and not about the conditional: a
number nothing reads is a number nothing checks. It had been in `GRX_Facts`
and in the documented list of what the facts are *for* since WP-40, and the
first consumer found it wrong on the first run.

**WP-41 Lazy DFA.** **Built.** `src/exec/exec_dfa.c` is the fourth engine and
`GRX_ENGINE_DFA` is public. `GRX_ENGINE_AUTO` reaches for it ahead of the
Pike VM wherever it applies, and where it does not apply is exact rather than
approximate: the regular subset, leftmost-longest, no UTF mode, an unanchored
search, `GRX_EMPTY_OK`, no callout, and a match object to hold the state
cache - the conditions are enumerated on `GRX_ENGINE_DFA` in `exec.h`, and
naming the engine for a program it cannot run is `GRX_ERR_UNSUPPORTED` like
every other engine mismatch. A state is a *set* of program counters, so it
reports the extent and never which path found it, which is what makes the
second half of the package necessary: `src/exec/exec_onepass.c` reads the
groups off the bounded span in one table walk where the program is one-pass,
and where it is not the Pike VM runs over that span rather than over the
subject in front of it. Both are reported as `GRX_ENGINE_DFA`, because the
DFA is what decided where the match is. `tests/unit/test_dfa.cpp` and
`tests/unit/test_onepass.cpp` are the engines' own tests, and §3.5.4's
equivalence invariant reaches the DFA through `check-engine-equivalence`,
where `tools/oracle/engine_diff.py` lists it as the fourth engine and reports
zero disagreements over every dialect. §3.5.5 of [design.md](design.md) is
the long account, including what the one-pass table refuses and what the
measurement was.

**Two populations said they held every engine and held three.**
`tests/conformance/test_vectors.cpp` built its engine list as "every engine
that can run this program" and named three, so no checked-in vector was ever
answered by the DFA; `tests/fuzz/fuzz_crossengine.cpp` said the same words
over a `GRX_Engine engines[3]`, and its own comment records the bit-state
engine joining that array in WP-13 - the precedent was written at the site and
WP-41 did not follow it. Neither was a hole in the invariant, since
`check-engine-equivalence` runs `engine_diff.py` with all four engines in
`make test` and needs no reference implementation. But the vector corpus is
the one population made of patterns a reference implementation was actually
asked about rather than ones a generator invented, and the DFA had never seen
one.

Both now hold it, as of 2026-09-29. **466 of the 87,215 vectors are answered
by the lazy DFA** - 177 `gnu-ere`, 168 `posix-ere`, 63 `gnu-bre`, 58
`posix-bre` - and that is the whole of the leftmost-longest corpus, every
other dialect preferring leftmost-first and coming back
`GRX_ERR_UNSUPPORTED`. The count is printed on the conformance line beside the
excluded count and for the same reason, and `EXPECT_GT(total.dfa_rows, 0u)`
fails the suite if it ever reaches zero: 87,215 passes and an engine that
answered none of them is a result this file must not report as clean. The
fuzzer's array is sized by `GRX_ENGINE_COUNT` now rather than by however many
engines there were on the day it was written.

**WP-42 Translation**: `grx_pattern_translate(pattern, to_syntax)` from the
AST, with `GRX_ERR_UNSUPPORTED` naming the construct the target lacks. **Not
built**, and nothing has asked for it. **WP-43 UTF-16 offset helper** if a
consumer asks. **Not built, and superseded** for the consumer that did ask, a
JavaScript engine: WP-52 counts code units natively, which a helper over byte
spans could not have done for a match that ends inside a surrogate pair.

**WP-49 Positions inside a character, when the caller asks.** *engines, L.*
**Not built**; named 2026-10-20. A search may report a match boundary inside
a UTF-8 character, for a caller that sets a new option and for nobody else.

It exists because five differences in [dialects.md](dialects.md) §6 have one
cause: spans here are byte offsets and [design.md](design.md) §2 says a match
may not end inside a character, while every UTF-16 reference counts code
units and half a surrogate pair is a position those references have and this
library does not. ECMAScript's `.` without `u`; a zero-width assertion
landing between the halves, which bites **under** `u` and is therefore the row
that makes this a defect rather than a concession; Java's `Matcher.find()`
advancing one code unit, which §5.10 says this API "cannot represent";
Java's split-pair search rows, excluded; and PCRE2's `\C`, the only construct
in that dialect `pcre2test` accepts and this library refuses.

**The default contract does not move, and that is the whole design.** Any
offset this library returns today can slice the subject and yield valid
UTF-8, which is what makes a span safe to pass on without checking it.
Removing that globally would buy exactness for three dialects on subjects
holding a character above U+FFFF and make every other consumer wrong in a way
nothing tests. So this is an option bit, inert until set - `GRX_OPT_WTF8`'s
shape, and §6.1 records that precedent in its own words.

**ECMAScript no longer needs it.** WP-52 gives that dialect UTF-16 subjects,
where the positions exist without a rule being bent for them. What remains
is Java, .NET and PCRE2's `\C`; and for Java and .NET, WP-52's engine is the
other way to build this, once it has the instructions those dialects lower to.

**Built against ECMAScript, PCRE2 and Java, and judged by them.** Those three
have oracles, committed vectors and a red row today; .NET has no corpus at
all, so building this for .NET first would mean designing against a guess
with nothing to turn green. **Done** is each of the exclusions above flipping
from a skipped row to a compared one with its count at zero, and
`tools/oracle/check_exclusions.py` losing the blocks that guarded them - a
finish line that already exists rather than one this package invents.

**What it does not deliver**, measured rather than assumed: exact .NET
conformance. .NET's `\p{...}` cannot match a character above U+FFFF at all -
`\p{L}` declines U+10400, an unambiguous `Lu`, where Java matches it -
because that engine sees two surrogates and a surrogate is `Cs`. That is what
a class is tested *against* rather than where a boundary may *fall*, and
fixing it means the class machinery reading code units, which is design.md
§2's "UTF-16 or UTF-32 subjects" non-goal itself. The .NET row in §6 carries
all three differences and marks that third one as having no package.

**Nine completed dialects get re-verified by it**, which is the real cost and
the reason it is sized L: ECMAScript, PCRE2, Perl, Python, Vim, POSIX BRE/ERE,
GNU BRE/ERE, RE2 and Rust all answer through the same spans. *Depends on:*
nothing built; the measurements it needs are in
`tests/data/probe/dotnet.json`'s `unit` rows and the exclusions named above.

**WP-50 Caseless matching by lowercase mapping.** *unicode, M.* **Built
2026-12-17.** `GRX_FOLD_DOTNET`, orbits generated from
`Simple_Lowercase_Mapping` over the basic plane with U+0130 left out, for
.NET's `RegexOptions.IgnoreCase` (dialects.md §5.8). The same work gave Java
and Python their own foldings. `make check-oracle-literal-folds` asks the
references about every cased character.

**WP-51 Properties under a caseless mode, Java and .NET.** *unicode, S.*
**Built 2026-12-20.** Both references widen the cased categories under
case-insensitive matching by a rule that is not a folding closure; the JDK
folds no other property and .NET closes every other one under its lowercase
mapping (dialects.md §5.8). `make check-oracle-caseless-properties` asks both
about every scalar value.

**WP-52 ECMAScript over UTF-16, in steps.** *engines, L.* **Built
2026-12-21.** `GRX_OPT_UTF16`, `run.h` and the engine of
[design.md](design.md) §3.7, for a caller whose strings are UTF-16 and who has
to be able to stop a match and go on with it. `make check-oracle-units`
compares it with V8, JavaScriptCore and SpiderMonkey, and
`tests/conformance/test_units.cpp` runs every ECMAScript vector through it.
A compile that can be polled ([design.md](design.md) §3.8) came after it, for
the same caller. Not part of either, and not built: a linear tier for the
regular subset.

## 2. What "done" means for a dialect

A dialect is claimed in `README.md`'s status table only when all of these
hold:

1. Its profile row in [dialects.md](dialects.md) §5 has no `probe` cell,
   and every value cites either the reference document or the probe report.
2. Its hooks are implemented and every rule in its
   [dialects.md](dialects.md) section has a test that states the rule.
3. Its conformance vectors, generated from the pinned oracle, pass at a
   published rate, with **every** failure listed in
   [dialects.md](dialects.md) §6 as a deviation with a reason. The target is
   100% of the definitional cases and at least 99.5% of the oracle's own
   corpus; the number is published either way.
4. The pattern fuzzer has run eight hours clean with the dialect selected.
5. `grx_options_parse()` accepts its alphabet and its replacement template
   grammar is implemented.
6. `examples/` has one example in the dialect. Eleven of them:
   `regex_info` and the two JSON Schema programs are ECMAScript's,
   `posix_stream` is a grep and a sed across the four POSIX and GNU rows,
   `perl_extract` is PCRE2's and Perl's - the same pattern under both,
   because the place they part is the template rather than the pattern -
   `vim_substitute` is a `:s` over a string, where the grammar is
   chosen inside the pattern and the replacement changes case,
   `python_split` is `re.split` and `re.sub`, because Python's splitting rule
   is a third one rather than a variant of the other two, `iregexp_jsonpath`
   is `match()` and `search()` over one compiled pattern, and
   `linear_guarantee` is `re2` and `rust` together - the same pattern under
   both for the same reason `perl_extract` pairs its two, since these part on
   the template and the split rule and agree on every row of the matching
   battery; `java_named` checks Java's `U` option, named captures,
   `${name}` replacement and signed split limit; and `dotnet_ecmascript` is
   .NET's, checking the `[a-z-[aeiou]]` subtraction, a repeated group name
   merging into one group, and the four option bits that are
   `RegexOptions.ECMAScript` - which is a constructor argument on .NET with
   no inline spelling, so a caller sets them and `grx_options_parse()` is not
   the way in. Every expected answer in it is a row measured against the
   pinned oracle and committed in `tests/data/probe/dotnet.json`, so the
   example cannot drift into scoring this library against itself.

### Java readiness evidence

Reference baseline: Temurin JDK **25.0.4.1+1** at digest
`sha256:8c052273471ca5128e67f18ffe9e9c32abf1b104bb0090fa10175eda51004145`.
Temurin **27+35** at
`sha256:b7b0b087469d150264d36ef6d50bb56840e7e50e3cbc691df0702167bd2c66e6`
is a forward comparison, not a second baseline. The primary auditable
records are the committed cases and expected answers in
`tests/data/probe/java25.json`, `java27.json` and the 136 records in
`tests/data/vectors/java/`, the exact image pins in
`tools/oracle/containers/IMAGES`, and the result counts below. From a
checkout with installed dependencies and required oracle images, replay the
offline corpus with `make test PREFIX=$PREFIX`, and replay both pinned JDK
records and generated comparisons with
`GHOTI_ORACLE_REQUIRED=1 make check-oracle-java PREFIX=$PREFIX`.

| §2 condition | Java verdict and evidence |
| --- | --- |
| 1. Profile values sourced, no `probe` cell | **Met for the profile table; the sets around it are still examples.** Audited field by field on 2026-10-20: `GRX_Profile` has 41 fields, Java's entry assigns 19, and each of the 22 defaulted ones was given a case whose answer *changes* if the value were different, asked of JDK 25. 28 of 29 confirmed the default and one did not - `(?U)\p{Graph}` matches U+E000 there and this library said no, because `posix_graph_takes_private_use` had been left at the value for a dialect with no reference on this machine. Fixed. All 36 rows are pinned in `java_probe.py`'s `profile` area on both pins, so the table's values are now a gate rather than a reading. What this does *not* certify: the Unicode sets behind `\p{...}`, every flag interaction, lookbehind bounds and split limits are still measured by examples, not swept - `check-wide-classes` covers the fifteen POSIX names a code point at a time, and nothing covers the property names that way. |
| 2. Hooks and rule tests | **Met for the profile, by mutation, with six fields named as unreachable.** Every field was set to a different legal value in turn and the offline suite re-run: 22 of 40 failed something, and the 18 that did not were split by whether a Java pattern can observe the value at all. Twelve were observable and now have offline rows in `JavaProfile.EveryObservableProfileValueHasAnOfflineRowThatPinsIt`, each expectation a measured JDK answer; re-running the sweep catches all twelve, so **34 of 40** fields now have a test that fails when the value is wrong. The remaining six cannot be observed in Java, and the comment above that test names each one with its reason: `ascii_classes_fold_ascii`, `subject_is_text`, `submatch` and `word_boundary` are unreachable structurally - nothing in Java's grammar reaches the code that reads them (`word_boundary`, for instance, is read only when lowering `\<` and `\>`, which Java does not have; `\<a` there is the literal `<a`) - while `caseless_leaves_boundary_narrow` and `posix_case_classes_collapse_wide` are unobservable only while a sibling field holds its current value, which is a landmine rather than a gap and is written beside the test somebody changing the sibling will run. The frontend hooks, the template grammar and the split rule are outside this sweep and keep their own tests. |
| 3. Oracle vectors and rate | **The reference's own corpus now passes at the published target.** Offline `make test` passes **136/136** committed Java vectors within 87,848 total. Beyond that bounded corpus, `make check-java-jdk-corpus` reads the JDK's own three test-case files (`openjdk/jdk25u` `jdk-25.0.4+1`, 860 cases) live and compares this library against the pinned oracle: **860/860 = 100.00%, with nothing excluded**. It was 756/759 of a corpus trimmed to what the transport could carry. The 101 cases holding an unpaired UTF-16 surrogate used to be unaskable - the JDK treats one as an ordinary `char` and answers, 62 matching and 39 not - and `GRX_OPT_WTF8` represents them, so all 860 are asked and this library reproduces that split; the last 3, the `{^InGreek}` rows, were the brace deviation and the parser gained Java's counted-closure rule on 2026-10-20. `EXCLUDED` in `tools/corpus/import_jdk_tests.py` is now empty, and its stale check - which reports a key this library agrees on as "AGREES NOW" rather than counting it away - is what emptied it. Those files are GPL-2.0-only with no Classpath exception, so the gate reads them where they lie and commits nothing. Live JDK 25 generated checks pass syntax **9/9**, match **106/106 auto**, search **52/52 auto**, replacement **55** comparable cases, and split **57** plus **8** invalid-limit rejections. Match excludes 3 `LITERAL`/`CANON_EQ` cases; search excludes 5 region/bounds and 1 split-pair case; replacement and split exclude 1 split-pair case each. None counts as a pass. What the JDK corpus found on its first run is in §6: twelve of Java's POSIX class names refused outright and three more compiling but matching wrongly. |
| 4. Eight-hour selected pattern fuzz | **Met, on the second attempt.** The first run, in a capped private job on a larger build host, exited after 278,453 inputs with an ASan stack overflow: `evaluate_class_set()` in `src/ir/lower.c` took one stack frame per link of a left-associated `GRX_NODE_CLASS_OP` chain that `java_class_join()` built for an ordinary flat Java class. ECMAScript's `v` mode already appended operands to one flat node; the Java parser had reintroduced the chain. Fixed in `src/syntax/perl.c`, so a flat class of N atoms is N+1 nodes rather than 2N-1, and the three tests in `tests/unit/test_java.cpp` assert that count - they report 1023, 511 and 7 nodes against the unfixed parser. The qualifying run then ran clean on the fixed revision: `GRX_FUZZ_SYNTAX=java make fuzz-run-pattern FUZZ_TIME=28800` under an 8 GB cap in a private prefix, 2026-10-19T16:16:21Z to 2026-10-20T00:16:33Z, **28,801 seconds and 5,541,088 inputs, exit 0**, 29,967 new corpus units, slowest unit under a second, peak RSS 884 MB. No crash, slow-unit, OOM or timeout artifact, and no sanitizer or leak diagnostic anywhere in its 4 MB log. The revision fuzzed was the committed one with a clean tree, which is what makes it a run on the final implementation rather than near it. |
| 5. Option alphabet and replacement grammar | **Met for the documented scope.** `grx_options_parse()` handles Java `idmsuxU`; the JDK 25 replacement differential passed its 55 comparable cases and focused invalid-template probes. The match differential separately excludes the JDK `Pattern.LITERAL` and `Pattern.CANON_EQ` modes as explained in `dialects.md` §6. |
| 6. Runnable example | **Met.** `make examples PREFIX=$PREFIX` under capped GCC 16 built `examples/java_named.c`, and its checked run exited 0, printing Unicode text in a named capture with byte spans, a `${name}` replacement and a negative-limit Java split. Reproduce with the command in `README.md` §Examples; `tools/check_programs.sh` also runs it under sanitizers. |

The Story 8 safety evidence used GCC 16.2.0 under a 16 GB capped job:
ASan+UBSan, engine equivalence, moving allocator (351,212 relocations), OOM,
symbols and layering passed. Unfiltered Valgrind ran 775 tests: Java, vectors,
allocator and OOM suites had zero Memcheck errors and leaks, while three
pre-existing wall-time assertions exceeded their 0.5 s or 1.0 s thresholds
under Memcheck. Excluding only those timing assertions, the two affected
executables passed 22/22 and 17/17 with zero memory errors and leaks. The
final Story 8 `make test` rerun passed. This readiness change has its own
full-suite run: `make test` on 2026-10-19 with the fix, the three shape tests
and these documentation edits in place, against Debian GCC 14.2.0 on the
host with every Java oracle reachable - 87,351 vectors passed with 0 failed (87,848 since the surrogate vectors landed)
and 0 skipped, 13 dialects built, and all five JDK 25 differentials ran. The
host is not the compiler that decides: the suite names GCC 16.2.0 in its
build image, and that run is the one recorded here - from a clean build,
exit 0, the same vector count and every gate green. A host build on top of
objects the container compiled does *not* relink: the flag stamps do not
notice a compiler change, and `rxt.o` from a GCC 16 build failed a GCC 14
link with `relocation R_X86_64_32 ... can not be used when making a PIE
object`. `make clean` between the two is not optional. The first
attempt at this run failed `Documents.TheReadmeExampleDoesWhatItSays`,
because the Java example's `sh` block had been added ahead of the README's C
example and that gate reads the first fenced block after the heading; the
example prose now sits with the other example programs.

The job logs those runs left behind are not published and are not needed:
every claim above is replayable from this checkout with the two commands at
the top of this section. A reader who wants the raw logs is better served by
re-running them than by a path into somebody's scratch directory.

JDK 27 is reported only as a forward check: the 364/364 probe replay passed
against its separately committed answers. Its `javaLowerCase` answer differs
from JDK 25 at U+0295; the whole-property comparison counted 28 set
differences, one on the common-assigned domain. This is not a JDK 25 failure.

**Java is still not claimed done.** Condition 4 is met and conditions 5 and
6 were already; what remains is the breadth of conditions 1, 2 and 3 - the
full semantic profile, a rule-by-rule audit, and a corpus wider than the
committed 136 vectors. Those three are the gate now, and the eight-hour
dialect soak is unrelated to the first stable release's separate 24-hour
three-fuzzer soak in §3, which is still outstanding on its own terms.

### .NET readiness evidence

Reference baseline: `mcr.microsoft.com/dotnet/sdk:10.0` at digest
`sha256:3a48280a9a7c6276c3eeaba1efa6a08820f18c84fb9e6274c187719ecfaf9fbc`,
reporting **.NET 10.0.13, SDK 10.0.402** - read from `dotnet --list-runtimes`
and `dotnet --version` inside the container rather than off the tag, because
a floating `10.0` tag is a moving reference and the digest is what pins it.
The primary auditable records are the 694 cases and expected answers in
`tests/data/probe/dotnet.json`, the 523 records in
`tests/data/vectors/dotnet/`, the image pin in
`tools/oracle/containers/IMAGES`, and the counts below. From a checkout with
installed dependencies, replay the offline corpus with
`make test PREFIX=$PREFIX`, and the pinned and generated comparisons with
`GHOTI_ORACLE_REQUIRED=1 make check-oracle-dotnet PREFIX=$PREFIX`.

| §2 condition | .NET verdict and evidence |
| --- | --- |
| 1. Profile values sourced, no `probe` cell | **Met for the profile table; the sets around it are still examples.** `GRX_Profile` has 41 fields and .NET's entry assigns 15. Nine were already pinned by the probe (`profile` and `flags` areas); a `profile-audit` area covers the rest, each a case whose answer *changes* if the value were different, asked of .NET 10.0.13. Two of them were wrong. `search_start` had been left at `ATTEMPT` with a comment saying no case divided it from `PREVIOUS_END` - true of the case the probe held, since `\G.` over "abc" gives three adjacent matches under both, and false of any case where a *failure* forces the loop to advance: `\Ga*` over "baac" is one match on .NET where this library reported four. `property_caret_is_error` was clear, so `\p{^L}`, `\P{^L}` and `[\p{^L}]` compiled where .NET refuses them. Both fixed, both pinned. Nine fields are measured *unreachable* rather than defaulted: .NET has no POSIX class at all - `[[:alpha:]]` declines "a" and takes "a]", so the bracket is the literal set `[[:alph` - which leaves the eight `posix_*` fields nothing to compare, and `word_boundary` is read only when lowering `\<` and `\>`, which on .NET are identity escapes (`\<a` matches "<a"). What this does *not* certify: the Unicode sets behind `\p{...}`, the `Is` block namespace, lookbehind bounds and split limits are measured by examples rather than swept. |
| 2. Hooks and rule tests | **Not met: 21 of 40 fields have a test that fails when the value is wrong, and two fields are the whole of what is left to do.** Every field was set in turn to **every other legal value** - 82 mutations over the 40 fields `GRX_Profile` has that the sweep can mutate (`template_spec` is a struct and excluded; its ten features are covered by the replacement differential) - the tree rebuilt and `testDotnet` plus seven differentials re-run each time. `tools/oracle/dotnet_profile_sweep.py` is that harness and its restored-tree control came back CLEAN. **Re-measured after the escape-alphabet and quantified-anchor fixes changed the parser, and the figure did not move**: same 21, same 19, same field list, which is worth more than the number - a count that survives two changes to the code under it is measuring the tests rather than the weather. **Trying every value rather than one is part of the measurement**: an earlier version mutated `lookbehind` from `UNBOUNDED` to `NONE` and `lower.c` maps both to `GRX_NPOS`, so the mutation compiled, linked, changed nothing, and "nothing failed" read as "no test covers this field". Three fields are caught by some alternatives and not all, which the report states because it is weaker coverage than a bare count suggests: `empty_loop` 3 of 4, `lookbehind` 3 of 5, `property_match` 2 of 3. **The nineteen uncaught fields, in five classes that sum to nineteen.** *Nine have no construct to compare*: the eight `posix_*` fields, because .NET has no POSIX class at all - `[[:alpha:]]` declines "a", takes "a]" and declines "x]", so the bracket is the literal set `[[:alph` - and `word_boundary`, read only when lowering `\<` and `\>`, which on .NET are identity escapes. *Three are unreachable by construction*: `parse.c` ORs each dialect's `default_options` into the caller's and .NET's is `GRX_OPT_UTF`, so no .NET pattern can have it clear, which makes `(low.options & GRX_OPT_UTF) || low.profile.subject_is_text` always true on its left and `low->fold = utf ? fold_utf : fold` always take its first arm - **`subject_is_text`** and **`fold`** are never read; and **`empty_subject_is_a_boundary`** is reached only through `grx_exec_break_at`, which only the segmentation assertions call, which only `\b{...}` spells, and `read_bound_type()` returns early for every flavour that is not Perl or Java. *One is shadowed by a sibling*: `caseless_leaves_boundary_narrow` is read only inside `&& low->profile.caseless_widens_shorthands`, which is 0 here. *Four are reachable only under an option .NET has no spelling for*, so the reference cannot be asked and a row would be this library scored against itself: `shorthands_wide` needs `GRX_OPT_UCP` and `ascii_classes_fold_ascii` needs `GRX_OPT_ASCII_CLASSES`, and .NET's alphabet is `imnsx` with `RegexOptions.ECMAScript` being four other bits; `newline_lf_option` exists to narrow the terminator set *to* LF and .NET's `newlines` is already `GRX_NEWLINES_LF`; `fold_wide_option` chooses which option swaps `fold` for `fold_utf`, and on .NET both are `GRX_FOLD_SIMPLE`. The last two are landmines rather than gaps - they become observable the moment a sibling changes. *And one is genuinely open*: **`submatch`**, whose explanation is that POSIX leftmost-longest submatch may need an engine that can produce that division at all, and that explanation is untested. **`caseless_widens_shorthands`** has left this class: the code-point sweep that defined `GRX_WORD_LETTER_MARK_DIGIT` answers it, since .NET's `\w` is a union of whole categories and nothing outside `L`, `Mn`, `Nd`, `Pc` folds into them. That is why this condition is open on one field rather than four. The frontend hooks, the template grammar and the split rule are outside this sweep and keep their own tests. |
| 3. Oracle vectors and rate | **Published, and below the target.** Offline `make test` answers **518 of 523** committed .NET vectors, **99.04%**. The 5 it does not answer stay in the denominator and fall under named causes in `tests/data/vectors/known-gaps.txt`, each of which must match a record or the suite fails: two explicit-group-number spellings (`(?<5>a)(b)`, `(a)(?<1>b)`) where .NET's numbering is sparse or merged and a partition cannot be either; and the balancing groups, which are a separate deferred package. The `Is`-prefixed named blocks were gaps here until they were built. `\w` against U+24B6 was an eleventh cause until the word set was measured by category - 29 categories, none mixed - and `GRX_WORD_LETTER_MARK_DIGIT` added; retiring it also freed the one row `known-gaps.txt`'s options-blind key had collided with. Against the live oracle, eleven gates pass: the driver's own 25 controls with every malformed request refused; the 694-case probe replay, **694 agree, 0 differ**; syntax **228 asked, 225 agree, 3 excluded and named**; spans **214 cases** (auto 214, pike 186, backtrack 214, bitstate 179, dfa 2) with 10 comparisons excluded; replacement **45/45**; split **38/38** with 1 unaskable through this API; flags **84 asked, 65 of them ECMAScript, 84 agree**; searches **30 asked, 114 comparisons agree**; naming **13 asked, 10 agree**; WTF-8 **9 asked, 8 agree**; and coverage over all **694 rows with 0 asked by nothing**. Every one reports 0 stale exclusion and 0 disagreement. **What is missing is the second half of the target**: there is no upstream .NET corpus. `dotnet/runtime`'s regex tests are xunit C# source rather than data files, so the "at least 99.5% of the oracle's own corpus" clause has nothing to measure yet, and the 99.04% above is a rate over a corpus this project generated. That is the weakest of the three legs and it is phase 6's. |
| 4. Eight-hour selected pattern fuzz | **Run, and clean of every failure this condition names - with one performance finding it does not.** `GRX_FUZZ_SYNTAX=dotnet make fuzz-run-pattern FUZZ_TIME=28800` on the committed revision with a clean tree, in a capped private job on a larger build host: **5,740,884 inputs in 28,802 seconds, exit 0**, 28,865 new corpus units, peak RSS 900 MB against a 4 GB cap. No crash, out-of-memory, timeout or leak artifact, and no sanitizer or leak diagnostic anywhere in its 3.9 MB log. `GRX_SYNTAX_DOTNET` is in the harness's own `kBuiltSyntaxes`, so `GRX_FUZZ_SYNTAX=?` lists it and a run cannot silently fuzz the wrong front end. The job ships only what git tracks and `tests/fuzz/corpus/.gitignore` tracks four seed files, so it began from four seeds rather than a grown corpus and ended with 3,747. **The finding: one 45-second slow unit.** Java's qualifying run reported its slowest unit under a second, so this is not the same result and it is reported rather than rounded off. Every harness caps `max_steps`, so a single execution spending 45 seconds is most likely spending it where the step cap does not reach - compilation and lowering rather than matching, which is the shape of the quadratic an earlier soak found in a full-fold literal run. It is down from the run against the revision before the escape-alphabet fix, which on the same harness produced slow units of 81 and 455 seconds; that is consistent with the worst of them having been reachable only through constructs .NET never had - `\X`, `\R`, `\h`, `\V` and `\x{...}` all expand to classes or sets and all now refuse at parse time - but two runs with different corpora are not a comparison and this is not offered as one. **The artifact is lost, and that is a defect in the harness rather than a fact about the library.** The job copied `crash-*`, `timeout-*`, `oom-*` and `leak-*` into its fetched results; `slow-unit-*` was not on that hand-written list, and no verb reaches a finished job's working directory, so the log names the artifact and never prints its bytes. A list of artifact shapes is open at the end the same way a list of the letters a reference refuses is open at the end. The next run dumps every artifact it finds to stdout, the one channel that always comes back; until a slow unit is recaptured, the cause above is a reading of where the time can go and not a measurement of where it went. |
| 5. Option alphabet and replacement grammar | **Met for the documented scope.** `grx_options_parse()` accepts .NET's `imnsx` - exactly the five `RegexOptions` that also have an inline spelling, since `(?imnsx-imnsx:...)` takes those and no others. `x` is `GRX_OPT_EXTENDED` alone and not Java's `EXTENDED | EXTENDED_MORE`, measured: `[a b]` under `x` matches a space on .NET 10.0.13, so whitespace inside a class is kept. The five `RegexOptions` with no inline spelling - ECMAScript, CultureInvariant, RightToLeft, Compiled, NonBacktracking - are deliberately absent from the alphabet, because a letter the reference does not take is the opposite of what the table is for; the oracle driver gives them capitals of its own so a differential can still reach them. The replacement grammar is implemented in full and every feature of it is a measured answer: `$n`, `${n}`, `${name}`, `$&`, `$0`, `` $` ``, `$'`, `$_`, `$+` and `$$`, with a missing group staying *literal* - `$9` in a pattern with no group 9 is the two characters `$9` on .NET where the JDK raises, which is the one place the two differ on a whole rule rather than a spelling. The differential passes 45 of 45 comparable cases. Of the flag differential's exclusions, `R` (RightToLeft) is unsupported and named, `C` (CultureInvariant) is dropped because there is no locale here and folding is always invariant, and six are the named caseless pairs of WP-50. |
| 6. Runnable example | **Met.** `examples/dotnet_ecmascript.c` checks the `[a-z-[aeiou]]` subtraction, a repeated group name merging into one group rather than two slots sharing a name, the ASCII narrowing of `\d`, and the prefix-backreference rule where `\1(a)` is the octal literal U+0001 because no group is open yet. The last two are `RegexOptions.ECMAScript`, which is a constructor argument with no inline spelling, so the program sets the four option bits directly - `grx_options_parse()` cannot reach them and the file says so. Every expected answer in it is a row measured against the pinned oracle and committed in `tests/data/probe/dotnet.json`, named in its header, so it cannot drift into scoring this library against itself; all four passed on the first run. `tools/check_programs.sh` runs it under ASan+UBSan+LSan with the other programs - 67 cases clean, 0 skipped, 25 programs covered - and that script takes its denominator from the Makefile's example list, so an example with no case is a failure rather than a silent omission. |

**.NET is not claimed done.** Conditions 5 and 6 are met, condition 1 is met
for the profile table and explicitly not for the Unicode sets around it, and
condition 4 has run. Three remain open, each for its own reason.

Condition 2 is down to two fields. The sweep was re-run after the
escape-alphabet and quantified-anchor fixes and returned the same 21 of 40
over the same field list, so the figure describes the current tree. Of the
nineteen it does not catch, seventeen are now accounted for by construction
rather than by argument - `read_bound_type()` gating `\b{...}` to Perl and
Java is what makes `empty_subject_is_a_boundary` unreachable here, and that
was checked at the call site rather than inferred. One of the two that remained,
`caseless_widens_shorthands`, is answered by the word-set sweep that the
`\w`/U+24B6 gap needed: .NET's `\w` is `L` u `Mn` u `Nd` u `Pc` and nothing
outside those folds into them. **`submatch` is the last one**, and its
explanation - that POSIX leftmost-longest submatch may need an engine able
to produce that division at all - is still untested.

Condition 3 needs a corpus wider than the 523 vectors this project generated
and has no upstream one yet. Phase 6 is now scoped rather than hoped for:
five of `dotnet/runtime`'s xunit files are ported third-party suites written
one case per line, so the extraction is a line regex rather than a C# parse.

Condition 4 is clean of every failure it names and left one 45-second slow
unit whose artifact the harness did not keep, so the cause of that time is
still a reading rather than a measurement.

The 99.04% is published either way, which is the point of publishing it.

The audit that produced conditions 1 and 2 found two live defects in the
profile (`search_start`, `property_caret_is_error`) and a third class of
problem worth naming here rather than in a note: a coverage gate over the
rows that *exist* says nothing about the rows that should exist.
`tools/oracle/dotnet_coverage.py` fails unless every pinned row is claimed by
some gate, and its first run found 107 of 445 rows asked by nothing while
five gates reported clean scores. But the inventory had no WTF-8 row at all
until one was added, so `subject_is_text` and `subject_is_utf16` were
*unasked* rather than unobservable, and no coverage figure over the existing
rows could have said so.

That sentence was written as a caution and is now a count. Asking which
`GRX_Profile` field `empty_subject_is_a_boundary` was reached through led to
`\X`, which sits in a `case 'K': case 'R': case 'X':` arm of `read_escape`
with no flavour guard - and .NET answers "Unrecognized escape sequence \X".
Sweeping the whole grammar rather than the one letter found **fourteen
disagreements, thirteen of them this library accepting what .NET refuses**:
`\h`, `\H`, `\V`, `\K`, `\R`, `\X`, `\N`, `\N{U+0041}`, `(a)\g1`,
`\o{101}`, `\x{41}`, `[\h]` and `(*FAIL)`. The fourteenth was the
`\p{IsGreek}` gap (named blocks, since built), and the sweep reproducing a known gap is what says it
reads both sides correctly. So the axis list was itself incomplete: it is
`GRX_Profile`'s fields, the driver's modes **and the grammar**.

And then the same error one level down, which is the part worth keeping. The
grammar sweep asked accept-or-reject, so it could not see a letter both sides
accept and read differently - `\v` compiled in both and was the Perl
family's five-code-point vertical-space shorthand here against .NET's single
vertical tab. The sweep reported agreement on it; the offline test, written
from .NET's documented meaning rather than from the sweep, is what caught it.
A sweep is a population with a shape of its own, and "I swept it" is not the
same claim as "I swept the axis that mattered". The inventory now carries
122 alphabet rows and 64 semantics rows for exactly that reason, which is
what moved the syntax gate from 86 asked to 208 and the span gate from 143 to
207.

## 3. What "done" means for the first stable release

- M4: every implemented dialect done by §2.
- Every invariant in [design.md](design.md) §9 has a named test or check.
- Limits measured (WP-14) and their measurements published.
- The three fuzzers soaked 24 hours before the tag.
- `README.md`'s status table updated, along with the suite's own library row
  and the list of known departures the suite publishes.
- The public headers reviewed one last time against the suite's API
  conventions - C17 under `src/`, the namespace token, the `GRX_` prefix and
  the result-code contract this library's own headers document - because the
  namespace token moves with the major version and a review after that is a
  review too late.

The version *number* is deliberately not named here. The ghoti.io libraries
are versioned together rather than one at a time, so this library being ready
is a necessary condition for a release and not a sufficient one, and a number
written into this page would be a commitment made by the wrong document.
When the number changes, Corey says so.

