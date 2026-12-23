# Dialects

**Status:** design. This page is the authority the parser and the engines
are written against, per [design.md](design.md) §4. Two kinds of cell appear
in its tables: a value with a citation, which is settled; and **probe**,
which means the reference document does not say or says something the
implementation is known not to do, and the value will be filled in by
running the real implementation ([testing.md](testing.md) §5, work package
WP-03 in [work-packages.md](work-packages.md)). No code is written against a
**probe** cell. The feature rows in remain
[`src/syntax/syntax.c`](../src/syntax/syntax.c) provisional until §3 below them.
replaces

## 1. What is implemented

Eighteen dialects are named in `GRX_Syntax`, so the enum does not move when
one of them is added. Twelve have completed conformance; Java has an
implemented parser and operations, with its completion evidence tracked in
[work-packages.md](work-packages.md#java-readiness-evidence).

| Dialects | Status |
| --- | --- |
| **ECMAScript**, **PCRE2**, **Perl**, **Python**, **Vim**, **POSIX BRE/ERE**, **GNU BRE/ERE** | Implemented. Each has an oracle on this machine. |
| **RE2**, **Rust** | Implemented, WP-34 and WP-35. Each has a pinned oracle: Go 1.25.14's `regexp` and the `regex` crate 1.13.1. They are the two dialects where a *refusal* is the guarantee - no backreference, no lookaround, so a pattern accepted here is one `GRX_ENGINE_PIKE` will run. |
| **I-Regexp** (RFC 9485) | Implemented. The only one whose references are not implementations *of it*: an ABNF is the authority, and two programs answer its two halves (§10). |
| **Java** | JDK 25.0.4.1+1 syntax, matching, iteration, replacement and split are implemented. The committed 413-vector corpus passes; this is a bounded result, not complete Java conformance. JDK 27+35 observations are separate. |
| **.NET** | Syntax, class subtraction, matching, the replacement grammar and splitting implemented against the pinned .NET 10.0.13 (WP-32), each cell measured through `tools/oracle/dotnet_probe.py`. Balancing groups are refused and deferred; astral subjects carry the §6 deviations. Not complete .NET conformance: the committed evidence is the probe's pinned answers, the unit tests, the generated differentials and 523 vectors, of which 518 pass. |
| Ruby, Tcl, Emacs, RE/flex | Not implemented. Selecting one is `GRX_ERR_UNSUPPORTED` with `GRX_DIAG_DIALECT_NOT_IMPLEMENTED`, never a silent fallback to another dialect. |

A pattern accepted under `GRX_SYNTAX_RE2` is one
the linear engine is guaranteed to run. RE2 and Rust are deliberate subsets
of the dialects above; **RE/flex** is the same guarantee arrived at from the
other side, a lexer generator's DFA that never had a backtracker to give up
(§3, and the row's own comment in `src/syntax/syntax.c`). Java, .NET and Ruby are the Perl family with their
own profiles. Tcl and Emacs are lexically furthest from the others.

## 2. References and oracles

Each dialect is pinned to one version of the implementation it names. The
version is the one that generates its conformance vectors, and the reference
document is the one for that version. "Available" is what is on the machine
this design was written on; a CI job installs the rest
([testing.md](testing.md) §2).

| Dialect | Name | Pinned to | Reference | Oracle |
| --- | --- | --- | --- | --- |
| POSIX BRE | `posix-bre` | IEEE Std 1003.1-2024 | XBD chapter 9.3 | glibc 2.41 `regcomp()` without `REG_EXTENDED` (pinned); Spencer's test suite |
| POSIX ERE | `posix-ere` | IEEE Std 1003.1-2024 | XBD chapter 9.4 | glibc `regcomp(REG_EXTENDED)` (pinned) |
| GNU BRE | `gnu-bre` | GNU grep 3.11 / sed 4.9 | GNU grep manual, "Regular Expressions"; glibc manual, "GNU Regular Expression Compiling" | `grep -G`, `sed` (pinned) |
| GNU ERE | `gnu-ere` | GNU grep 3.11 / sed 4.9 | same | `grep -E`, `sed -E` (pinned) |
| Perl | `perl` | Perl 5.44.0 | `perlre`, `perlrebackslash`, `perlrecharclass` for 5.44 | `perl` (pinned, `tools/oracle/containers/IMAGES`); `t/re/re_tests` |
| PCRE2 | `pcre` | PCRE2 10.46 | `pcre2pattern(3)`, `pcre2syntax(3)` for 10.46 | `pcre2test` 10.46 (pinned); `testdata/testinput1`, `testinput2` |
| ECMAScript | `ecmascript` | ECMA-262 16th and 17th editions (ES2025, ES2026) | clause 22.2 *RegExp (Regular Expression) Objects*; Annex B.1.2 *Regular Expressions Patterns* | Node 24.21 / V8 13.6, Unicode 17.0 (pinned); test262 |
| Python | `python` | CPython 3.14.7 | `re` module documentation, 3.14 | `python3` (pinned, `tools/oracle/containers/IMAGES`); no corpus to import, a generated one - see below |
| Java | `java` | JDK 25 baseline; JDK 27 forward check | `java.util.regex.Pattern` javadoc, 25 and 27 | Digest-pinned Temurin images in `tools/oracle/containers/IMAGES`; measured probe answers are in `tests/data/probe/java25.json` and `java27.json` |
| .NET | `dotnet` | .NET 10.0.13 (the LTS channel, active to 2028-11-14) | "Regular Expression Language - Quick Reference"; "Regular expression options" | Digest-pinned Microsoft SDK image in `tools/oracle/containers/IMAGES`, through `tools/oracle/dotnet_runner.py`. The driver is compiled inside it by Roslyn rather than run as a file-based app, because that runs an implicit NuGet restore and the container has no network |
| Ruby | `ruby` | Ruby 3.3 / Onigmo 6.2 | Onigmo `doc/RE`; Ruby `Regexp` documentation | `ruby` (install) |
| RE2 | `re2` | Go 1.25.14 `regexp` | Go `regexp/syntax` documentation, which states that it is RE2's syntax; the RE2 "Syntax" wiki | `go` (pinned, stock image by digest). **The pin names Go and not RE2**: what answers here is Go's implementation of RE2's syntax, not the C++ library, and the two are not identical - `\C` is RE2's and Go has not got it. A second reference would be the way to tell them apart and there is not one here. Carries Unicode 15.0.0, two releases behind this library's; see `containers/IMAGES` |
| Rust | `rust` | `regex` 1.13.1 | the crate's own syntax documentation | the crate (pinned, **built here**: it is not in any image, and `=1.13.1` fixes one crate of five, so `containers/rust/Cargo.lock` is committed and `--locked` refuses to resolve anything else). Carries UCD 16.0.0 |
| Tcl | `tcl` | Tcl 8.6 | `re_syntax(n)` | `tclsh` (install) |
| Vim backtracking | `vim-backtrack` | Vim 9.2, patches 1-1129 | `:help pattern` | Forced `regexpengine=1`, string matching, generated corpus |
| Vim NFA | `vim-nfa` | Vim 9.2, patches 1-1129 | `:help pattern` | Forced `regexpengine=2`, string matching, generated corpus |
| Emacs | `emacs` | GNU Emacs 29 | Elisp Reference Manual, "Regular Expressions" | `emacs --batch` (install) |
| I-Regexp | `i-regexp` | RFC 9485 (October 2023), with its two errata | Figure 1's ABNF; §3 for what it removes from XSD; §4 for the semantics it borrows | **two, neither an implementation of I-Regexp:** iregexp-check 0.1.4 (pinned) reads Figure 1 a second time; libxml2 2.14.6 through lxml 6.1.3 (pinned) runs XSD's semantics, which §5.2 makes the identity mapping. §10.4 |
| RE/flex | `reflex` | RE/flex 6.5.0 | the RE/flex manual's pattern sections; `ugrep --help regex`, whose `(-P)` marker is the line between RE/flex's own matcher and PCRE2 | **none yet, and this row is the one to read before trusting the others.** See below |

**RE/flex has no oracle here, and what looks like one is not.** `ugrep` is
RE/flex's main consumer and would be the obvious thing to ask, but the only
`ugrep` reachable when this row was written was a copy bundled inside a
developer tool rather than an installed or pinned build, reached through a
shell function that rewrites `grep`. It answers `--version` with
"ugrep 7.8.4" and `--help regex` with what reads as ugrep's own help, and
the probes recorded in §3 and in `src/syntax/syntax.c` were taken from it.
That is worth exactly what it is: evidence from a binary this project does
not install, does not pin, cannot version against upstream, and whose
presence is an accident of how one session happened to be run. It is not
one of the pinned oracles in the table above and must not be promoted into
one by being cited often enough.

Three consequences, all of them WP-48's to fix:

- **The row is provisional in the same way Java's and Ruby's are**, read off
  a reference document, with the probes as corroboration rather than as the
  source.
- **A real oracle means installing RE/flex itself**, not ugrep - the pin
  names the library, and the two are not the same dialect. ugrep gates
  capturing groups and lookaround behind `-P` (PCRE2); the RE/flex library's
  own matcher makes its own choices, and a row built from ugrep's help would
  be a row about ugrep. `tools/oracle/containers/` is where that belongs.
- **One disagreement is already visible** between the two: see §3.

### 2.1 Python's oracle is the only one that is not a subprocess

**`re` used to run in the differential's own process**, and this section
used to defend that on speed: a row cost a function call rather than a fork,
and 600,000 rows ran in under four seconds where the subprocess differentials
managed tens of thousands. Both halves of that were true and neither
survived being looked at.

The shape is the one reference that cannot be pinned at all: "the reference"
was whichever CPython happened to run the tool, which on this machine is
Debian's and is not the one named above. And the speed argument never
applied - what makes a differential slow is a process per *case*, not a
process. `tools/oracle/python_match.py` puts `re` behind the same batch
protocol every other oracle here speaks, paying one fork per run. Measured
over 120,000 cases: 1.16s in-process, 0.97s as a host subprocess, 1.89s in
the container, all three agreeing on all 120,000 answers.

What the in-process era did establish still stands, and it was not about
speed: every defect WP-30 found after the first build came out of scaling
the run up, and two of them were in code this dialect does not own - the
prescan lost its group count after a class containing an escape, and
`GRX_LOOKBEHIND_FIXED` was in the profile and read by nothing. Both had been
reachable by the Perl-family differentials for as long as they had existed.

**There is no Python corpus to import.** The plan named
`Lib/test/re_tests.py`, which CPython removed. So the generator is the whole
of what *can* be asked for this dialect, which is the arrangement
`posix_diff.py`'s note recommends anyway.

**That sentence used to end "the generator is therefore the whole of the gate",
and the "therefore" was doing work it could not do.** Having no upstream
corpus to import says nothing about having a committed one: ECMAScript has
both, and `tests/data/vectors/ecmascript/generated.rxt` is node's answers to
patterns nobody wrote. What actually followed from it was that Python - and
Vim, for the same reason - had **nothing committed at all**, so their only
gate needed a container to run, and on a machine without one they had unit
tests and nothing else. `tools/oracle/make_python_vectors.py` and
`make_vim_vectors.py` close that: `make vectors-python` and `make vectors-vim`
write the reference's answers into `tests/data/vectors/`, and `make test`
reads them with no oracle present.

Vim's corpus is the weaker of the two and says so in its own header, because
**vim has no API that gives a submatch a position**: `matchstrpos()` answers
for the whole match and `matchlist()` answers in strings. So a vim record
pins the whole match exactly and each group by its text - the `groups:` field
in [testing.md](testing.md) §3. Generated postfix assertions and atomic groups
are retained with their forced engine's answers. Exact outstanding vector
failures are listed in `known-gaps.txt`; a listed input that starts passing
fails the stale-entry check. Named syntax and composing omissions remain
explicit coverage limits.

## 3. Features: which constructs exist

`GRX_Feature` says whether a dialect *has* a construct. The scaffold's 25
bits are extended to cover the implemented dialects and the Perl-family
dialects that are not. The values below for the implemented dialects are
from the reference documents, with the dialect's own spelling where it is
not the common one. Rows for dialects that are not implemented are corrected
where the scaffold's provisional table is known to be wrong and otherwise
stay provisional until that dialect is implemented.

New bits, in addition to the scaffold's:

| Bit | Construct |
| --- | --- |
| `BRANCH_RESET` | `(?\|...)` |
| `KEEP` | `\K` |
| `STRING_CLASS` | class items that are strings: `\q{...}` and properties of strings |
| `DUPLICATE_NAMES` | the same group name in more than one alternative |
| `ANCHOR_G` | `\G` |
| `NEWLINE_R` | `\R` (any Unicode newline sequence) |
| `GRAPHEME_X` | `\X` |
| `NOT_NEWLINE_N` | `\N` as "not a newline" |
| `HV_SPACE` | `\h`, `\H`, `\v`, `\V` |
| `UNICODE_ESCAPE` | `\u{...}` or `\uHHHH` |
| `NAMED_CHAR` | `\N{name}` |
| `SCOPED_FLAGS` | `(?i:...)` scoped, as distinct from bare `(?i)` |
| `EMPTY_CLASS` | `[]` is an empty class rather than the start of a class containing `]` |
| `NEGATED_EMPTY_CLASS` | `[^]` matches any code point |

**The implemented dialects, from the references:**

| Feature | POSIX BRE | POSIX ERE | GNU BRE | GNU ERE | Perl 5.44 | PCRE2 10.46 | ECMAScript 2025 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ALTERNATION | - | `\|` | `\\|` | `\|` | `\|` | `\|` | `\|` |
| BOUNDED_REPEAT | `\{m,n\}` | `{m,n}` | `\{m,n\}` | `{m,n}` | yes, and `{,n}` | yes, and `{,n}` | yes; `{,n}` is literal (legacy) or error (`u`) |
| NON_GREEDY | - | - | - | - | yes | yes | yes |
| POSSESSIVE | - | - | - | - | yes | yes | - |
| NON_CAPTURING | - | - | - | - | yes | yes | yes |
| NAMED_CAPTURE | - | - | - | - | `(?<n>)` ``(?'n')`` `(?P<n>)` | same three | `(?<n>)` |
| BACKREFERENCE | `\1`-`\9` | - (undefined; glibc accepts) | `\1`-`\9` | `\1`-`\9` (GNU extension) | yes, and `\g{-1}` relative | yes | yes |
| LOOKAHEAD | - | - | - | - | yes | yes | yes |
| NON_ATOMIC_LOOKAROUND | - | - | - | - | **-** (probed: perl 5.44.0 answers "Unknown '(*...)' construct 'napla'", and "Sequence (?*...) not recognized") | `(*napla:`, `(*naplb:`, `(?*`, `(?<*` | - |
| LOOKBEHIND | - | - | - | - | yes (§5.4) | yes | yes |
| ATOMIC_GROUP | - | - | - | - | yes | yes | - |
| CONDITIONAL | - | - | - | - | yes | yes | - |
| RECURSION / SUBROUTINE | - | - | - | - | `(?R)`, `(?1)`, `(?&name)`, `(?P>name)` | same, and `\g<1>`, ``\g'name'`` (probed: perl answers "Unterminated \g... pattern" for those two) | - |
| INLINE_FLAGS / SCOPED_FLAGS | - | - | - | - | both | both | scoped only (ES2025): `(?i:...)`, `(?-s:...)`, `(?im-s:...)` for `i`, `m`, `s`. A bare `(?i)` is "Invalid group" in V8 13.6 and a syntax error here |
| COMMENT_GROUP | - | - | - | - | yes | yes | - |
| POSIX_CLASS | yes | yes | yes | yes | yes (in brackets) | yes | - |
| UNICODE_PROPERTY | - | - | - | - | yes | yes | `u`/`v` only |
| CLASS_SET_OPS | - | - | - | - | `(?[ ])` extended classes | same, less what each ignores | `v` only |
| WORD_BOUNDARY | - | - | `\b \B \< \>` | same | `\b \B`, `\b{wb}` | `\b \B` | `\b \B` |
| ANCHOR_ESCAPES | - | - | `` \` `` ``\'`` | same | `\A \z \Z` | `\A \z \Z` | - |
| ANCHOR_G | - | - | - | - | yes | yes | - |
| QUOTING | - | - | - | - | `\Q..\E` | `\Q..\E` | - |
| HEX_ESCAPE | - | - | - | - | `\xHH \x{...}` | same | `\xHH`; `\u{...}` under `u` |
| OCTAL_ESCAPE | - | - | - | - | `\0oo \o{...}` | `\0oo \o{...}` | legacy only (Annex B) |
| CONTROL_ESCAPE | - | - | - | - | `\cX` | `\cX` | `\cX` |
| BACKTRACK_CONTROL | - | - | - | - | `(*PRUNE)` etc. | yes | - |
| BRANCH_RESET | - | - | - | - | yes | yes | - |
| KEEP | - | - | - | - | yes | yes | - |
| DUPLICATE_NAMES | - | - | - | - | yes, with no pragma and no warning (probed: perl 5.44.0) | `(?J)` | ES2025: only where no single match could fill both, so across the alternatives of one disjunction and nowhere else |
| NEWLINE_R, GRAPHEME_X, NOT_NEWLINE_N, HV_SPACE | - | - | - | - | all | all | - |
| NAMED_CHAR | - | - | - | - | `\N{U+..}`, `\N{name}` | `\N{U+..}` only | - |
| EMPTY_CLASS / NEGATED_EMPTY_CLASS | - | - | - | - | - | - | both |

Corrections to the scaffold's provisional rows for dialects that are not implemented, from the
references and worth recording now so nobody builds on the wrong row:

- **Emacs** has no `\d`; digits are `[[:digit:]]` or `[0-9]`. It has no
  lookahead or lookbehind at all.
- **Python** 3.11 added possessive quantifiers and atomic groups; the
  scaffold row is right for 3.14.
- **Python** has no POSIX classes and no `\p{}`; `[[:alpha:]]` is a class
  containing `[`, `:`, `a`, `l`, `p`, `h` and a stray `]`, with a
  `FutureWarning`.
- **Java** has no `[[:alpha:]]`; it spells the same thing `\p{Alpha}`.
- **.NET** class subtraction is `[a-z-[aeiou]]`, its own syntax, not
  `&&` or `--`.
- **Ruby**'s `m` flag is dot-all, and `^`/`$` are always line anchors.
- **RE2** and **Go** accept `(?P<n>)` and, since Go 1.22, `(?<n>)`.
- **Rust** has `&&`, `--`, `~~` and nested classes; it has no lookaround
  and no backreferences, like RE2.
- **RE/flex** is a DFA and has no backreference and no lookaround: `ugrep
  --help regex` marks `\1`, `\g{10}`, `\g{X}`, `(?=...)`, `(?!...)`,
  `(?<=...)` and `(?<!...)` all `(-P)`, meaning PCRE2 answers them and its
  own matcher does not, and a probe answered "error at position 8" for
  `(a)\1`. What it kept from the Perl side is the lazy quantifier - `a*?`,
  `a+?`, `a??`, `a{3}?`, `a{3,}?`, `a{3,7}?`, all listed unmarked - and
  `(?#...)` comments. It has no possessive quantifier; `a++` is an error.
  Its escapes are `\xhh`, `\x{hhhh}`, `\u{hhhh}`, `\0ddd`, `\cZ` and
  `\Q...\E`; its boundaries are `\b`, `\B`, `\<`, `\>`; its anchors are
  `\A` and `\Z` with **no `\z`**, and they are documented as beginning and
  end *of file* rather than of subject, which is a §5.3 question this row
  does not answer. Four spellings collide with the Perl family and mean
  something else: `\X` is "any character and `\n`" and not a grapheme
  cluster, `\v` is a vertical tab and not the vertical-space class, `\s`
  is "a whitespace except `\n`", and a negated class `[^abc]` excludes the
  newline too. It has `\i`, `\j` and `\k` indent, nodent and dedent
  anchors, which no other dialect here has and which have no meaning
  outside a lexer's line-oriented input.
- **RE/flex: the reference and a probe disagree about `(?:...)`**, and it is
  recorded rather than resolved. `ugrep --help regex` lists `(...)` twice -
  "non-capturing group" plain and "capturing group (-P)" - and lists
  `(?:...)` as `(-P)`, from which a group in the bare dialect groups and
  captures nothing and the explicit non-capturing spelling is PCRE2's. But
  ``ugrep -E -o '(?:ab)'`` against "aaab" answered "ab" with no `-P`. One of
  the two is wrong and this project has no standing to say which: the row in
  `src/syntax/syntax.c` leaves `NON_CAPTURING` clear, which is the
  reference's answer, and WP-48 asks a RE/flex that can be pinned. The same
  caution applies to `(?i)` and `(?i:...)`, which both answered in the probe
  and appear in neither the overview - it says it "excludes some advanced
  patterns" - nor in a part of the manual that could be quoted here.
- **Vim** has lookaround as `\@=`, `\@!`, `\@<=`, `\@<!`, atomic as `\@>`,
  and non-greedy as `\{-}`; none is spelled the Perl way, and all five of
  the first group are *postfix* - `\(foo\)\@=` asserts over the group
  written before it. It has eleven named classes of its own (`\a`, `\h`,
  `\i`, `\k`, `\f`, `\p`, `\l`, `\u`, `\x`, `\o` and `\d`), each
  with an uppercase complement, and a `\_` prefix that adds the line break
  to any of them; its word boundaries are `\<` and `\>`, which are defined
  from neither `\w` nor a word set at all but from its nine character
  classes - section 5.19.

## 4. What an absent construct does

Three answers, and the parser must give the one the dialect gives:

1. **A literal**, when the dialect assigns the characters no other meaning.
   `+` at the start of a POSIX BRE, `{` in ECMAScript without `u` where
   it does not begin a valid quantifier, `\p` in ECMAScript without `u`
   (an identity escape for `p`).
2. **`GRX_ERR_SYNTAX`**, when the dialect rejects it. `(?>` in ECMAScript,
   `\z` in ECMAScript under `u`, `(?i)` bare in ECMAScript, `\1` in RE2.
3. **`GRX_ERR_UNSUPPORTED`**, only when the dialect has it and this library
   does not yet. Every such case is listed in §6 with the diagnostic it
   returns, so that "unsupported" is a finite, published list and not a
   catch-all.

The rule for deciding between 1 and 2 when a reference is silent: what the
oracle does. The probe suite runs every ambiguous spelling through the
oracle and records which of the three it is.

## 5. The semantic profile: what the constructs mean

Each subsection is one axis of `GRX_SyntaxSpec`. The engines implement the
*values*; the profile says which value each dialect takes. Cells marked
**probe** are filled by WP-03 before code depends on them.

**Java reference (JDK 25.0.4.1+1 baseline, JDK 27+35 forward check):** The exact
measured cases and separate outputs are in `tests/data/probe/java25.json` and
`java27.json`. Regenerate them deliberately with
`tools/oracle/java_probe.py --pin java25 --record` (and `java27`), then check
both with `make check-oracle-java`. The
Java cells in §§5.5, 5.6, 5.8, 5.9, 5.12, 5.13, 5.19, 5.21 and 5.23 have
specific measured examples there. The generated live differentials add
syntax, match, search, replacement and split combinations, while the
committed conformance denominator is 413. A result for one character,
flag combination or subject does not settle a whole Unicode set or all
split limits. [§6](#6-deviations) names the known support limits.

### 5.1 Match preference

| Value | Meaning |
| --- | --- |
| `LEFTMOST_FIRST` | the first match in backtracking priority order: alternatives left to right, greedy quantifiers longest first, lazy ones shortest first |
| `LEFTMOST_LONGEST` | among matches starting at the leftmost position, the longest |
| `TCL_ARE` | Tcl's rule: leftmost, then the whole RE is greedy or non-greedy according to its first quantifier, and length is preferred accordingly (`re_syntax(n)`, "Matching") |

POSIX BRE/ERE, GNU BRE/ERE: `LEFTMOST_LONGEST`. Tcl: `TCL_ARE`. Every
other dialect: `LEFTMOST_FIRST`.

**What each engine does with it** (work-packages.md's WP-24). The Pike VM runs
*every
thread to the end instead of cutting the lower-priority ones at the first
match, and keeps the match with the leftmost start and the greatest end -
still linear, because the thread list is still bounded by the program. The
backtracker cannot do that: it has no thread list, so it *searches past*
each match, reporting failure from `MATCH` on purpose so that the search it
would have stopped carries on. That is exhaustive and exponential, and it is
bounded by `max_steps` like everything else here, with one short-circuit
that matters more than it looks - a match reaching the end of the subject
ends the search, because nothing can be longer than everything.

Only a program that needs backtracking takes the second path, which under
these dialects means one with a backreference; everything else is regular
and goes to the Pike VM. The bit-state engine cannot do it at all - its
bitmap records that a state failed, and this mode reports failure from a
match - so naming `GRX_ENGINE_BITSTATE` for one of these dialects is
`GRX_ERR_UNSUPPORTED` rather than a quiet answer from the wrong rule.
`GRX_ENGINE_AUTO` never selects it there.

**Which spans the *groups* get** is a second question, and the preference
above does not answer it. POSIX specifies not only the longest overall match
but, among the ways of matching that same extent, how the subexpressions
divide it. POSIX.1 §9.4.8 requires each subpattern, taken from left to
right, to match the longest string it can while the whole match stays the
longest one at the leftmost start. `(|a)(a|)` against "a" is the
smallest case - either group can have the `a` and the match ends at 1 either
way.

The four leftmost-longest dialects do **not** agree about this, so it is an
axis of its own:

| Value | Meaning |
| --- | --- |
| `FIRST_PATH` | whichever division the engine reached first, which is its own alternation order |
| `POSIX` | the division POSIX's rule asks for, compared rather than stumbled upon |

POSIX BRE/ERE: `POSIX`. GNU BRE/ERE: `FIRST_PATH`, because §2 makes glibc
their definition and glibc does not implement the standard's rule here.
Every leftmost-first dialect is `FIRST_PATH` by construction: there the
first path *is* the answer, so there is no second candidate to compare.

**What `POSIX` compares.** Each group's *end*, in group-number order -
which is POSIX's own order, since groups are numbered by their opening
parenthesis, so an enclosing group comes before the groups inside it and a
left one before a right one. The first group where two candidates differ
decides, and the later end wins.

Ends only, and that is a correction rather than a shortcut. Preferring an
earlier *start* looks like preferring a longer group and is really
preferring a shorter something to its left - and that something may have no
group around it, and so nothing here to be compared. `[ab]a*(a|)` against
"aab" is the case: `a*` is the leftmost subexpression and takes the second
"a", so group 1 gets the empty match at 2, and comparing starts would hand
it 1-2 instead by shortening an `a*` that has no tag to defend itself with.
A group's start belongs to whatever precedes it, which the engines settle by
their own order; the length is what this decides. A group only one candidate
entered is skipped rather than preferred either way, or an iteration that
lost reports its spans: `a(b+|((c)*))+d` against "abd" leaves group 2 unset.

**What `FIRST_PATH` does instead**, and it is not simply "whatever
happens": lowering makes an empty alternative yield to the branch written
beside it, which is the one part of POSIX's rule glibc does follow. One
position, not a sort - `(|b|a)` behaves as `(b||a)` - and it is about what a
branch generates rather than what it can match, so `(a{0}|a)` counts and
`(b*|a)` and `(()|a)` do not. Read off glibc and musl over 7,360 generated
rows, where it reproduced glibc exactly and never contradicted a case musl
agreed with.

**A third machine runs here, and the reason it may is that it never
chooses.** The one-pass capture table ([design.md](design.md) section 3.5.5)
fills in groups over a span the lazy DFA has already settled, for programs
where each byte leads to at most one instruction that can accept it. Such a
program has exactly one path for a given start and extent, so the division of
the match is forced rather than selected - and where there is one candidate,
`POSIX` and `FIRST_PATH` are asking which of one is better. That is not an
exception to the paragraph above but the only way past it: the bit-state
engine is refused because its answer *is* a priority order, and this one is
allowed because it has no order to be. A program where the two rules could
differ is a program with two paths, which is exactly what the table refuses
to build for.

**Both engines implement `POSIX`**, which is what keeps them
interchangeable: the Pike VM compares two arrivals at one program counter
and keeps the better, walking on from it again so the improvement reaches
everything downstream; the backtracker compares two finished candidates of
the same extent. The one place the backtracker does not is a program only it
can run - a backreference - where the comparison costs the short-circuit
that stops `\(a*\)*\1` walking an exponential tree, and no reference can
decide the answer anyway because musl refuses a basic RE with a
backreference outright. §6 carries that as a deviation.

### 5.2 Newlines and `.`

| Dialect | Newline set for `.`, `^`, `$` | `.` excludes | Dot-all spelling |
| --- | --- | --- | --- |
| POSIX, GNU | `\n` only with `REG_NEWLINE`; otherwise none, and `.` matches `\n` | `\n` under `REG_NEWLINE` | n/a |
| Perl, PCRE2 | `\n` (PCRE2: build default; `(*CR)`, `(*CRLF)`, `(*ANYCRLF)`, `(*ANY)` and `(*NUL)` change it per pattern, and all six are built - see below) | the newline set | `s` |
| ECMAScript | LF, CR, U+2028, U+2029 | all four | `s` |
| Python | `\n` | `\n` | `s` (`DOTALL`) |
| Java | `\n`, `\r`, `\r\n`, U+0085, U+2028, U+2029; `\n` alone under `UNIX_LINES` | all | `s` |
| .NET | `\n` | `\n` | `s` |
| Ruby | `\n` | `\n` | **`m`** |
| RE2, Rust | `\n` | `\n` | `s` |
| Tcl | `\n` | `\n` under `(?n)`/`(?p)` only | default is dot-all; `(?n)` turns it off |
| Vim | **none, over a string**: the break is an ordinary character - `a.b` matches "a\nb" and `[^x]` matches the break. The `\_` forms still differ from their plain spellings (`\s` refuses a break, `\_s` accepts one) | n/a: `^` and `$` hold at the two ends only | `.` already does; `\_.` is the same set |
| Emacs | `\n` | `\n` | none (`[^z-a]` idiom) |

**PCRE2's newline conventions**, measured against pcre2test 10.46 and
checked by `make check-oracle-newlines` over 360,360 rows:

| Convention | `.` and `\N` refuse | Line terminator |
| --- | --- | --- |
| `(*CR)` | CR | CR |
| `(*LF)` | LF - the default, here and there | LF |
| `(*CRLF)` | **nothing** | the two-character CR LF |
| `(*ANYCRLF)` | CR, LF | CR, LF, or the pair |
| `(*ANY)` | LF VT FF CR NEL LS PS | those, and the pair |
| `(*NUL)` | NUL | NUL |

`(*CRLF)`'s empty column is the case that shapes the implementation: a
convention whose terminator is two characters long cannot be a set of code
points, so the pair travels as a flag beside the set. Four consequences,
each measured rather than derived:

- **`^` does not hold between the CR and the LF, and `$` does.** pcre2test
  is asymmetric here and is followed as measured: `(*ANY)^\n` does not
  match "a\r\n" while `(*ANY)\r$` does, because under `(*ANY)` a lone LF
  ends a line and so `$` has a reason that does not involve the pair.
- **`.` refuses the place a terminator *begins*.** Under `(*CRLF)` that is
  the CR of a pair and not the LF: `a..b` refuses "a\r\nb" and `\r.b`
  accepts "\r\nb". Dot-all lifts it; a negated class never had it.
- **`$` and `\Z` outside multiline** take the pair as the final terminator:
  `(*CRLF)abc$` matches "abc\r\n" and not "abc\n".
- **An unanchored search does not begin between the two.** pcre2api states
  it and calls it a compromise: an attempt that failed at a CR LF resumes
  after the LF, *unless the pattern contains an explicit match for CR or
  LF*. Its own example is `.+A`, which does not match "\r\nA" where
  `[\r\n]A` does. "Explicit" is narrower than "can match" and the
  difference is only in the spelling - `[\x0a-\x0f]` names LF and
  `[\x09-\x0f]` does not, and `\s` contains both CR and LF and names
  neither.

**`\R` is atomic in two of the three dialects that have it**, which is the
`linebreak_is_atomic` axis. perlrebackslash spells perl's as
`(?>\x0D\x0A|\v)`, and the atomic group is the substance rather than the
notation: once `\R` has taken a CR LF it will not hand the LF back to let the
rest of the pattern match, so `^(\R)(\R)b` cannot match "\r\nb". pcre2test
10.46 agrees. **The JDK does not**, and its javadoc gives the reason without
meaning to - it defines the construct as
`\u000D\u000A|[\u000A\u000B\u000C\u000D\u0085  ]`, a plain
alternation, and a plain alternation backtracks. Measured on both pins:
`^(\R)(\R)b` against "\r\nb" captures 0-1 and 1-2 in JDK 25 and 27, the first
`\R` having taken the CR alone. Both readings are followed, and a dialect
that gains `\R` without anybody measuring it gets the backtracking one, which
is what a bare alternation would give. `tools/oracle/java_probe.py`'s
`escape-semantics` rows carry the Java half and `tests/unit/test_perl.cpp`
the other, because one unconditional atomic node used to serve all three and
the Java reading was the wrong one of the two.

### 5.3 `^` and `$`

| Dialect | `$` without multiline | `^`/`$` multiline by default | `\Z`, `\z` |
| --- | --- | --- | --- |
| POSIX, GNU | end of string only | no (`REG_NEWLINE` makes them line anchors) | GNU: `` \` `` ``\'`` for buffer edges |
| Perl, PCRE2, Python, Java, .NET | end, **or before a final newline** | no | `\Z` before final newline, `\z` end only (Python: `\Z` is end only) |
| ECMAScript | end only | no | none |
| Ruby | **always** a line anchor | **yes** | `\Z`, `\z` as Perl |
| RE2, Rust | end only | no | `\z` (Rust: `\z`; Go: `\z`) |
| Tcl | end only | `(?n)`/`(?w)` | `\Z` |
| Vim | **end of the subject only**, measured over a string; `\%^` and `\%$` are the two edges | no | `\%^`, `\%$` |
| Emacs | end of line (the subject is a line) | n/a | Emacs `` \` `` ``\'`` |

### 5.4 Lookbehind constraint

| Value | Meaning | Dialects |
| --- | --- | --- |
| `NONE` | no lookbehind | POSIX, GNU, RE2, Rust, Emacs |
| `FIXED` | every alternative the same fixed length | Python |
| `FIXED_PER_ALTERNATIVE` | each alternative fixed, alternatives may differ | Perl before 5.30; Ruby; Tcl (**probe**) |
| `BOUNDED` | finite maximum length | Perl 5.30+ (experimental, 255), PCRE2 10.43+ (`max_varlookbehind`, default 255) |
| `UNBOUNDED` | any length; matched right to left | ECMAScript, .NET |
| `JAVA` | unbounded length; forward matching from candidate starts, nearest first | Java |
| `FORWARD_NEAREST` | unbounded length; forward matching from candidate starts, nearest first | Vim backtracking |
| `FORWARD_FURTHEST` | unbounded length; forward matching from candidate starts, furthest permitted first | Vim NFA |

This axis does two things, and the second was added when the first turned out
not to be enough. It is still the *parse-time* restriction that makes the
library reject what the reference would reject — `max_lookbehind_length` caps
the bounded forms on top of it — and it now also chooses **which of the two
lookbehind models** runs the body ([design.md](design.md) §3.5.2):

- `UNBOUNDED` runs the body backwards from the current position, which costs
  what the body costs however far back it reaches. ECMAScript, .NET.
- `BOUNDED` matches the body forwards from each start its length allows,
  furthest back first, and requires it to arrive exactly where the assertion
  stands. Perl, PCRE2. Affordable *because* the dialect bounds the variation:
  the candidate starts number `max - min + 1`, which that bound caps at 256.
- `JAVA` and `FORWARD_NEAREST` run the body forwards, try the nearest
  candidate first and accept unbounded length. `FORWARD_FURTHEST` instead
  tries the furthest permitted candidate first. The normal execution step
  limit bounds each scan.

The two are not interchangeable. Which candidate wins, what a capture inside
a variable-length body holds, and whether `(*ACCEPT)` has anywhere to stop
all follow from the model, and Perl and PCRE2 answer each of them the way
their model does — seven records of the corpus turn on it. `FIXED` and
`FIXED_PER_ALTERNATIVE` are not distinguished here because a body of one
length has one candidate start: both models run the same body between the
same two positions, so there is nothing for the axis to choose between. A
non-atomic lookbehind keeps the reverse model in every dialect, because it is
inlined rather than run as a sub-match — that is what makes it non-atomic —
and a candidate-start loop has nowhere to put the backtrack points it has to
leave live.

**Both Vim profiles bound a lookbehind one assertion at a time.**
`\@123<=` supplies a byte threshold; zero or an absent number means no
explicit bound. Both run the body forwards, including unbounded bodies.
Backtracking tries the nearest successful start; NFA tries the furthest
permitted successful start. A UTF-8 scalar crossing the lower threshold is
admitted by the NFA reference but refused by the backtracking reference:
`\(é\)\@1<=x` on `éx` matches only in NFA, while bound 2 matches in
both. Consequently a byte-bound analysis must respect the profile's crossing
policy instead of pruning solely from a body's minimum byte length. Candidate
scans retain the ordinary execution resource limits.

### Vim compatibility profiles

`GRX_SYNTAX_VIM_BACKTRACK` (`vim-backtrack`) targets forced
`regexpengine=1`; `GRX_SYNTAX_VIM_NFA` (`vim-nfa`) targets forced
`regexpengine=2`. Grammar and behavior follow the selected engine, including
grouped optional-sequence members accepted only by NFA. The reference is Vim 9.2,
patches 1–1129, matching strings through independent fresh `matchstrpos()`
and `matchlist()` operations,
with UTF-8, magic enabled and `iskeyword=@,48-57,_,192-255`. The invocation
keeps Vi-compatible `cpoptions`. Buffer matching, automatic engine selection,
and other option settings are outside these contracts. A pattern-local
`\%#=N` selects a reference engine in Vim. Both named profiles refuse
pattern-local engine selectors with `GRX_ERR_UNSUPPORTED`; compatibility is
selected by the caller's syntax identity, and automatic selection is not
modeled.

Two spellings that earlier read as "unsupported" or as errors follow the
reference on both engines and at every magic level. A pattern that ends in a
lone backslash matches that backslash (`a\`, `\(a\)\`, `a*\`). A `\%` that
vim does not accept (`\%`, `\%0`, `\%c`, a column number with no `l`, `c` or
`v`) is a syntax error, and a backslash before the character after `\%` changes
nothing (`\%\(a\)` is `\%(a\)`). Only what vim accepts but a string cannot
supply, a mark (`\%'m`) or the cursor (`\%.l`), stay
`GRX_ERR_UNSUPPORTED`. A repeat cannot open `\%[...]`.

`\%C` skips the composing characters at the position: zero or more, greedily,
and zero-width where none follows, so `\%Cb` matches `b` after a lone leading
mark (`GRX_NODE_COMPOSING_SKIP`). Its other effect is on the atom before it,
which is the one place the engines differ. A literal refuses the composing
characters that follow it in the subject (section 5.20), and a `\%C` after it
waives that: `a\%C` matches `a` U+0301 as 0:3, where `a` alone does not. The
backtracking reference waives only by adjacency, a `\%C` written right after
the literal and either bare or followed by `\+`; a repeat that can be zero
(`*`, `\=`), a counted one (`\{1,}`, `\{1}`) and a group around it are not
adjacent, and neither is one inside a lookahead. The NFA reference waives
wherever a `\%C` can be reached from the literal, so `a\%C*`, `a\(\%C\)` and
`a\%C\{0,1}` all match the marks, and only a repeat count of zero does not.
Under the backtracking reference a counted repeat of `\%C` whose minimum is two
or more (`\{2}`, `\{3}`, `\{2,3}`, `\{-2}`, bare or grouped) never matches, on
any subject; the NFA reference repeats it like any atom that can match empty.
Both behaviours are measured and carried by the profile axes
`composing_skip_count_never` and the literal guard, not by the engines.

The marks that follow a line break an underscore class took belong to the next
consumer (section 5.20), and `\%C` is one on the NFA profile, with one
exception that the reference makes: a bare `\%C` repeated with a minimum of
zero (`*`, `\=`, `\?`, `\{0,}`, `\{0,1}`, `\{-}`, `\{0}`) leaves them alone. On `a`,
LF, U+0301, `b`, `\_s\%C` is 1:4 and `\_s\%C*` is 1:2, while `\_s\%C*b` still
reaches the `b` past the marks (1:5); `\_s\%C\+`, a count of one or more and a
grouped `\_s\(\%C\)*` take the marks. Profile axis
`optional_composing_skip_defers`. One group-text difference remains: for
`\_s\(\%C\)*` the reference captures the marks in group 1 and this library
reports it empty, with the whole-match span agreeing (1:4); `\=`, `\{0,1}`, `\+`
and a bare `\%C` agree. Probed in 530 rows over the underscore
classes, `\n`, `\_.` and every repeat spelling, all agreeing on both profiles.

The independently measured profile axes are:

| Behavior | `vim-backtrack` | `vim-nfa` |
| --- | --- | --- |
| Positive variable lookbehind | Forward body, nearest successful candidate start | Forward body, furthest permitted successful candidate start |
| Lookbehind byte threshold | Candidate must fit within the byte bound | A character crossing the lower byte threshold can be admitted; the bound is not a count of characters |
| Negative lookahead fails because its body matched | Its captures survive into alternatives and subsequent backreferences | Its captures are rolled back |
| Negative lookahead body fails partway | Roll back captures | Roll back captures |
| Successful positive assertion abandoned by later failure | Captures can survive rollback at the same search start | Rollback and inherited BODY/continuation contexts follow the independently measured owner order |
| Zero-minimum repeat after consuming iterations | Discard the trailing empty iteration (`BREAK_IF_UNMOVED`) | Keep the trailing empty iteration (`BREAK_ON_EMPTY`) |
| Nonzero-minimum repeat after consuming iterations | Keep the trailing empty iteration (`BREAK_ON_EMPTY`) | Keep the trailing empty iteration (`BREAK_ON_EMPTY`) |
| Match markers in atomic groups | Honor `\zs` and `\ze` | Suppress direct marker writes; a completed BODY end context can remain visible through a later atomic continuation |
| Added newline in the final atom of an optional sequence | Retain the newline member | Drop the added newline member in the measured final-atom cases |

Optional sequences (`\%[...]`) prefer the longest available prefix of their
members. Both profiles refuse direct alternation/intersection members and
postfix operators on direct members. The NFA profile accepts capturing and
noncapturing grouped members, including their ordinary inner alternation,
repetition, directives and nested optional sequences; backtracking refuses
these grouped/nested members. Direct `\c`, `\C`, `\Z` and magic-mode markers
inside optional brackets remain literal member letters. Inside a grouped
member they resume their ordinary directive meaning.

Numeric references normally require a previously closed capture. Both profiles
also accept a forward, open or nonexistent reference when a later raw source
substring `@<=` or `@<!` follows that individual reference. This is lexical:
text in a collection or literal context qualifies, but decoded numeric escapes,
earlier behind text and numeric bounds such as `@1<=` do not. References to
finally nonexistent groups match empty without adding public captures. References
to actual groups retain their capture identity; the read policy for an open
group follows the selected Vim profile.

Unknown POSIX class names use ordinary collection fallback. `[[:foo:]]` is a
collection of literal `[`, `:`, `f`, `o`, followed by a literal `]`; over the
literal subject `[[:foo:]]`, it matches `:]` at bytes 6:8. Known class names
retain their profile-specific character membership.

Star grammar retains the spelling and active magic mode. `^*` means an
anchored literal star. `\_^*` repeats the assertion in default magic, while
`\v\_^*` requires an anchored literal star. Default-magic `\%(*\)` is a
syntax error even though capturing `\(*\)` accepts a literal star; very-magic
`\v%(*)` and nomagic forms accept it. Positional-assertion repetition also
retains initial-atom and magic-mode context. Standalone `\%23l*` remains
unsatisfiable over a string, while `a\%23l*` matches `a` and `\v%23l*`
matches empty. On `a`, `\va%23l*` matches in the backtracking profile and
fails in the NFA profile; grouping the preceding atom as `\v(a)%23l*`
allows both profiles to match. These lexical distinctions also determine
whether another postfix operator is misplaced.

A Vim `matchstrpos(subject, pattern, start)` start argument changes the subject
context: caret and columns begin there, and lookbehind cannot read its prefix.
To reproduce it, pass the UTF-8 suffix beginning at `start` as the subject to
`grx_regex_search`, with search start zero; add `start` to returned participating
spans to recover original-buffer offsets. `GRX_SearchOptions.begin` instead
preserves the original subject origin and preceding lookbehind visibility,
as its public contract states. These are different operations even in a Vim
profile.

Complex counted repeats also retain count and loop-progress history under the
backtracking profile. For `\%(aa\|a\)\{2}aab` on `aaab`, it reports 0:4;
NFA reports no match. Reentering `\%(a\)\{1,2}` inside an outer counted
repeat preserves its last BODY-end position within that search origin, whereas
the direct scalar form `a\{1,2}` uses width backtracking. These policies apply
to ordinary repetition, including patterns with no assertions. Programs carrying
this history require BACKTRACK; AUTO selects it and explicitly requested Pike,
bit-state and DFA engines return UNSUPPORTED. The NFA profile retains ordinary
repeat lowering and its existing engine eligibility.

A braced repeat (`\{n,m}`) of a body that can match empty follows rules
measured on the backtracking reference, and the quantifiers written `*`, `\+`
and `\=` do not: the reference runs them as a different loop, and they keep the
plainer rule that an empty iteration ends the loop with whatever it set.
For the braced form:

- An iteration that ends where it began is judged the first time its body
  completes, and only then. A body that is made to give up its text and
  complete again, by backtracking into it, is not judged again and may finish
  the loop.
- While nothing has consumed, the first empty iteration is let through and the
  loop tries one more; a second empty completion in a row is refused. So
  `\(\|a\)\{3}` finds no match over `a` and matches `aa` over `aa`, and
  `\(a*\)\{2}` finds no match over the empty subject.
- After a consuming iteration an empty one is refused unless the minimum is
  still owed, when it counts toward it. The loop then leaves by the exit its
  previous iteration left behind, so the groups read as the last consuming
  iteration set them, and `\zs` from the refused iteration is not kept:
  `\(a*\)\{2}` over `aa` reads group 1 as `a`, not `aa`, and
  `\%(a\|\zs\)\{1,}` over `aa` starts at 0 where `\%(a\|\zs\)\+` starts at 2.
- The position where an iteration ended is remembered and is not undone by
  backtracking. This is why `\%(\%(a\)\{1,2}\)\{2}` finds no match over `aa`,
  which the reference does not either.

Two shapes the rules do not yet reproduce, both with a back reference after the
repeat: a minimum of three over a body that can be empty
(`\(a*\)\{3}\1b`, `\(\%(a\)\=\)\{3}\1b`), where the reference finds no
match over `aab` and this library does; and a bare `*` over a parenthesised
atom inside a braced repeat (`\(\%(a\)*\)\{2}\1b`), where the reference
matches `aab` and this library does not. Without the back reference the same
patterns agree. They are the known edge of the rules above.

The NFA profile has no such rules for repeats. `\(a*\)\{2,}\(\1\)` is stopped by the
backtracking reference with E363 on every subject and is not among the
vectors. The rules were fitted on probes and then checked on others; the
counted-repeat block of `make_vim_vectors.py` asks every pattern of subjects
that most of them were not fitted on.

### The NFA profile runs Vim's thread list

Vim's second engine does not backtrack. It advances a list of threads over the
subject one position at a time, and the order of that list decides which of
several matches it reports. Three rules make the order what it is:

- A state is kept once per list. A second thread that reaches it is dropped
  unless it started its groups somewhere else or carries a different
  postponed assertion. A group's open marker is a state of its own, and a
  marker that is dropped takes everything behind it. `\%(` is such a marker
  too, which is why a non-capturing group is kept in the IR for this profile.
- An assertion that passes puts what follows it *ahead of* the threads still
  waiting in the same list. So an assertion in an early arm of an alternation
  reorders the arms behind it.
- Whether an assertion is postponed is decided when the pattern is compiled,
  from an estimate of how likely the text after it is to fail against how
  likely its own body is to. A postponed assertion travels with its thread and
  is tested where a match could end, from the position it was met at; a thread
  carries at most one, and a second is tested at once.

The consequences are not functions of a repeat count. In
`^\(a\%(\)\@=\|aa\)*b$` the last iteration is `a`, `a`, `a`, `aa`, `a`,
`aa`, ... over one more `a` each time; a third arm, or a second assertion,
moves the period; an assertion in front of the character, or in the last arm,
gives the ordinary answer. A loop followed by `\(a*\)` can end only at some
positions, for the same reason. Fitting rules to these made each pattern shape
a new rule, and the rules failed on the next shape, so this profile runs the
automaton instead (`src/exec/exec_vimnfa.c`, built by `src/compile/vimnfa.c`).

What the automaton models today: literals, classes, `.`, groups, alternation,
`*`, `\+`, `\=`, counted repeats (copied as Vim copies them), back-references,
`^`, `$`, positive and negative look-ahead, look-behind (with an explicit
width, or a body of literal characters), atomic groups, `\zs` and `\ze`; on
subjects, whatever they hold, and a search from any start. A subject with
composing characters is stepped as Vim steps it: the character and its marks are
one step, a class or `.` takes all of them, a literal takes the character alone
and leaves its marks to the next step, a line break is taken alone, and a match
is refused in front of a mark. A subject with a mark after a line break, or a
look-behind over marks, stays with the backtracker. An atomic group is a state
of its own that runs its body as a separate match and then skips the characters
it consumed, one position at a time, and it is not tried when the state after
it, or its own skip, is already waiting in the list - which is where the rule
that an atomic group is refused at a position another one has just ended comes
from. Anything else - a look-behind whose width depends on a class or a
collection, `\%[`, `\%C`, a lazy repeat, a loop whose body can match nothing
and holds no marker, a non-ASCII subject, a back-reference to a group that
encloses it - keeps the backtracking engine and its fitted rules.

A match found by a thread that started after the first position starts from
the scratch the earlier assertions left behind, so what an assertion captured
can appear in the groups of a later, unrelated alternative.

A back-reference to a group that encloses it, as in `\(a\1\)\@=`, reads
storage Vim never initialised when the group is opened again, so what it holds
depends on what its thread storage held before; that shape stays with the
fitted rules for that reason.

On the NFA profile an atomic group `\%(..\)\@>`
is refused at a position where another atomic group of the same pattern has
just ended (`a*\%(a\)\@>b` finds no match over `aab`), unless the next thing
in the pattern is a repeat that may match nothing (`x*`, `\=`, `\{0,}`, the
same around a group) or an underscore class or `\_.`, in which case it is not
(`a*\%(a\)\@>x*b` matches `aab`). A repeat inside an extra group, an
alternation with an empty branch, an empty group or any other item first
leaves the refusal in place.

Assertion and atomic capture ownership is context-sensitive. An atomic BODY can
read an incoming capture while a following lookbehind reads a later closed
context. A numbered BODY write can publish a complete result that clears an
unrelated incoming field; a capture-free assertion does not imply that write.
Candidate discovery completes pending assertions owned by the BODY before an
accepting exit may suppress another caller. Successful caller ownership remains
independent of shared BODY-read input, including across search origins.

NFA atomic end contexts can survive a following marker-free atomic BODY. For
`\(a\)\?\%(a\ze\)\@>\%(a\)\@>b` on `aaaab`, backtracking reports
1:3 and NFA reports 1:1, with group 1 `a` in both. This does not make atomic
markers ordinary direct writes. A later explicit end marker still commits its
own reporting context. Each public search starts fresh even when the caller
reuses the compiled regex and Match object.

The original independent regressions make the target observable in both span
and captures. `\(a\)\@!\|a\%[\_s]` on `a` LF `b` reports 0:2 and group
`a` under backtracking, and 0:1 with an empty group result under NFA.
`[^ab]\(\w\+\)\@2<=\(a\zsb\)\@>` on `abcabc` reports 4:5 with
`c`,`ab` under backtracking, and 2:5 with `bc`,`ab` under NFA. All offsets
are half-open byte offsets. Vim's empty group strings do not distinguish
unset captures from participating empty captures.

In the measured assertion cases, NFA ignores `\zs` and a `\ze` from
positive lookahead or lookbehind can be provisional. Plain, unquantified
literal, class and dot controls can replace that provisional end; the measured
zero-width assertion and backreference controls preserve it. These controls
do not establish a general rule for every consuming construct. Atomic-group
bodies ignore their own markers in the measured cases. For example,
`\(a\)\(ab\zec\)\@=\1` on `aabc` reports 0:3 in both forced engines;
replacing the final backreference with literal `a` reports 0:2 in NFA and
0:3 in backtracking. An explicit outer `\ze` supersedes the provisional end:
`\(a\zeb\)\@=\zeab` on `ab` reports 0:0 in both engines. Remaining
marker and postfix-capture limitations are listed in section 6.

Each fresh subject search start resets captures in both profiles. Capture
retention during rollback at one search start does not create a cache across
starts: `\(a\)\@=x\|b` on `ab` reports 1:2 with an empty group result in
both references. Candidate attempts inside a single lookbehind can still
have observable capture side effects, so width analysis must not prune those
attempts merely because their bodies cannot finish at the assertion endpoint.

These are measured compatibility targets, not a claim that every reference
artifact is modeled. Section 6 records the remaining narrow limitations.
Composing-character behavior and interacting marker writes require particular
care: the reference engines themselves produce different answers, and an
engine disagreement alone is never a reason to exclude a differential row.
Each run compares one complete result with the corresponding forced engine;
matching and replacement have no Vim result exclusions. Every difference,
including nested positive-lookbehind capture loss, fails the live gate. A
filtered pass never establishes full compatibility.

### 5.5 Empty iterations and captures in loops

The two rules that make `(a*)*` against `b` report different things:

| Axis | Value | Dialects |
| --- | --- | --- |
| Empty iteration | `FAIL_IF_EMPTY_AFTER_MIN`: an iteration that consumes nothing, once `min` is satisfied, fails (22.2.2.3.1 RepeatMatcher step 2.b) | ECMAScript |
| | `BREAK_ON_EMPTY`: the iteration succeeds and the loop stops | Perl, PCRE2, Python, Java (JDK 25 probe cases 0–3), .NET (.NET 10 probe cases 35–37), Ruby (**probe**), Vim NFA; Vim backtracking when the repeat minimum is nonzero |
| | `BREAK_IF_UNMOVED`: the iteration succeeds and the loop stops, but only while the *repeat* has consumed nothing; once it has, the empty iteration does not run at all | POSIX, GNU; Vim backtracking when the repeat minimum is zero |
| | `ALREADY_THERE`: there is no iteration rule, because the loop is not a loop the engine can enter twice at one position; it ends where the simulation has already been | RE2, Rust |
| | `LONGEST`: irrelevant; the match is the longest, and an empty iteration adds nothing | Tcl |
| Capture reset | `RESET_EACH_ITERATION`: captures inside the group are cleared at the **start** of every iteration (RepeatMatcher step 4) | ECMAScript |
| | `RESET_AFTER_EACH_ITERATION`: an iteration clears, on the way **out**, the ones it did not itself set | **Perl** (probed) |
| | `KEEP_LAST_SET`: a capture set in an earlier iteration survives if a later one does not set it | PCRE2, Python, Java (JDK 25 probe cases 2–3, 55), .NET (.NET 10 probe case 38), Ruby (**probe**), RE2, Rust |

`BREAK_IF_UNMOVED` is neither of the two above it, and it took both
references to see that. `(a*)*` against `"b"` reports group 1 as 0-0 in glibc
and in musl, so an empty iteration *does* run when nothing else has - the
subexpression takes part rather than going unset, which `FAIL_IF_EMPTY` would
give. And `(a|)*` against `"aaaa"` reports group 1 as 3-4 in both.
Plain `BREAK_ON_EMPTY` gives **4-4** there - the trailing empty iteration
runs, writes its captures, and *then* the loop stops - so 3-4 says that once
an iteration has consumed, the empty one does not run at all. Both halves are
the same rule seen from two sides, and the thing that divides them is where
the repeat began.

**`(a|)*` is the only case here that divides those two**, and saying so is
the point of this paragraph: `(a*)*` against `"b"` is 0-0 under
`BREAK_ON_EMPTY` and under `BREAK_IF_UNMOVED` alike, so it rules out
`FAIL_IF_EMPTY_AFTER_MIN` and nothing else. The four numbers, each from a
pinned reference: glibc 2.41 and musl v1.2.6 answer 3-4, and the JDK 25 and
.NET 10 oracles answer 4-4.

**Vim is here too, and it took `\zs` to see it.** The cell had never been
probed, so it read ECMAScript's - and an empty iteration's *writes* are what
show the difference, which no group span in `matchlist()` can: it returns
the text of a group and "" for one that did not take part. `a\%(\zs\)*b`
against "ab" is 1-2 in both of vim's engines and would be 0-2 under
`FAIL_IF_EMPTY_AFTER_MIN`, so the empty first iteration runs and its mark
sticks. The trailing case is where vim's two engines part - `\%(a\|\zs\)*`
against "aa" is 2-2 under `re=2` and 0-2 under `re=1`. This split applies
to the zero-minimum repeat. A mandatory repeat keeps the trailing empty
iteration in both: `\%(a\|\zs\)\+` against "aa" reports 2-2 in
both engines. Each named profile follows these measured choices.

The RE2 and Rust capture-reset cells were `probe` until they were asked, and
the answer is the zero they already held: `((a)|b)+` over "ab" reports group 2
as 0-1 in both references and in this library, so an iteration that does not
write a group does not clear it either. Recorded because a cell that is right
by default and a cell that has been measured are not the same cell, and only
one of them stays right when something nearby moves.

**RE2 and the crate are the fourth row, and getting there cost three wrong
answers to the same question.** The cell read `BREAK_ON_EMPTY` from their
documentation, then `BREAK_IF_UNMOVED` once `(a*)*` over `"b"` and `(a|)*`
over `"aaaa"` were measured - and both of those measurements are still
correct. What they are not is the question. `(a*)+b` under `U` - that is
`(a*?)+?b` - reports group 1 as 0-2 over `"aab"` in `regexp` and in the
crate, where every backtracking engine including this library's own says
1-2. No rule about what an empty iteration *does* produces 0-2, because
under it the fresh iteration never runs: it begins where the continuing one
already stands, arrives at a state the walk has already reached, and is
dropped there.

So for these two the rule is the shape of the program rather than a mode on
an instruction. A loop whose body can match empty is emitted as `(e+)?` -
one copy of the body with the split at its foot - and carries no progress
register at all, which is both halves of it: where the split sits decides
whether an empty iteration's captures survive (`(a*)*` over `"b"` is 0-0
with the split at the foot and unset with it at the top), and the absent
register is what lets two threads at one program counter be the same thread.

Enumerating that shape rather than sampling it is the difference between
seeing this and not. A 105,000-row differential reached one row of it; the
cross-product of twelve bodies, seven quantifiers, three tails and ten
subjects reached 62 of 5,040, and both references agree on every one.
`tools/oracle/linear_diff.py` now runs that cross-product alongside its
random pass, for the reason that it is 22 patterns wide and a gate that
samples a region that small reports a fraction of a defect.

One consequence reaches the engines. The rule is "a state the walk has
already reached is not reached again", which a Pike VM gets from its thread
list and a backtracker gets only from a visited bitmap - the path the
simulation drops is a path a backtracker *completes*. So a program with such
a loop carries `GRX_PROGRAM_SIMULATED_LOOP` and runs with the bitmap armed
from the first step on either backtracking engine, rather than after a
threshold as an optimisation. Without that, `GRX_ENGINE_BACKTRACK` answered
347 of the 5,040 differently from the other two.

"The repeat", not "its optional tail", is the whole of the distinction.
`(b+|(c)*)+` against `"b"` has one mandatory copy, which consumes the `b`; if
the tail counted as the loop then its first iteration would be the loop's
first and would take the empty alternative, reporting group 1 as 1-1 where
both references say 0-1. So the position is taken before the mandatory copies
run.

This is what the ten `known-gaps.txt` rows filed under "POSIX subexpression
disambiguation" actually were. They were read as needing WP-26's
tagged-transition machinery - Okui-Suzuki or Laurikari - and they needed an
empty-iteration rule instead. Every one of them passes now, and they passed
before WP-26 was built - which is the content of the observation, and stays
true now that it has been.

The first two report the same spans. After the last iteration, a capture it
did not set is gone either way, which is why one value stood for both until
something asked the other question: what the *next* iteration can see.
`((?(2)x|y)(a))+` against `yaxa` matches the whole subject in perl and in
pcre2test, and it can only do that if the second iteration's conditional
still sees what the first captured — clearing early hides group 2, takes the
`y` branch, and stops after `ya`. The clearing is real all the same:
`((a)|b)+(?(2)x|y)` against `abx` does not match in perl, because by the time
the conditional outside the loop runs, the iteration that took `b` has taken
group 2 away.

Only a conditional or a backreference can tell the two apart, so codegen
emits the late form only for a pattern that has one — which is also why it is
free: anything that reads a capture back already keeps a program off the
memoising engines ([design.md](design.md) §3.5.3).

Consequences the tests state:

- `(a*)*` on `b`: ECMAScript group 1 unset; Perl group 1 = `""`. This is the
  **empty-iteration** axis: ECMAScript fails the iteration that consumed
  nothing, so there are none, so nothing was captured. Perl's iteration
  succeeds and the loop stops.
- `((a)\|b)+` on `ab`: ECMAScript group 2 unset; **Perl group 2 unset**;
  PCRE2 and Python group 2 = `"a"`. This is the **capture-reset** axis, and
  it is a different axis: Perl resets and PCRE2 does not.
- `(a*)+` on `b`: group 1 = `""` in both (min = 1 forces the one empty
  iteration).

**Corrected by WP-03's probe.** An earlier version of this page put Perl in
the `KEEP_LAST_SET` row and gave `((a)|b)+` as the example that shows it,
with Perl reporting group 2 as `"a"`. Perl 5.44 reports it as **unset**, and
so does `(?:(a)|b){2}` against `"ab"`. PCRE2 10.46 and Python 3.14.7 report
`"a"`. The page had attributed the `(a*)*` difference - which is the
empty-iteration axis - to the capture-reset axis as well, and the two are
independent. `tests/data/probe/report.md` has the transcript.

**Perl's rule is not RESET_EACH either.** The row above says Perl resets, on
the strength of `((a)|b)+`. Four more patterns, asked of Perl 5.44, say that
whatever Perl does, "captures inside the atom are cleared at the start of
each iteration" is not it:

| Pattern | Subject | Perl | ECMAScript |
| --- | --- | --- | --- |
| `^(a\1?){4}$` | `aaaaaa` | match, `$1` = `aa` | no match |
| `^(\2?(a)){2}$` | `aaa` | match, `$1` = `aa` | no match |
| `^((a)\|b\2?){2}$` | `aba` | **no match** | no match |
| `^(b\2?\|(a)){2}$` | `aba` | match, `$1` = `ba` | no match |

Row one needs the repeated group's own capture to survive into the next
iteration; row two needs a group *inside* it to survive as well. Row three
needs it not to - and rows three and four differ in nothing but the order of
the alternatives, so what cleared the capture in row three was the branch
that was *entered and failed*. The unrolled form disagrees too:
`(?:(a)\|b)(?:(a)\|b)` against `ab` keeps `$1` = `"a"`, so whatever this is,
it is not simply "a failed attempt clears what it touched".

No single rule this page could write covers all four, and a rule nobody can
state is a rule this library will not implement. The two records in
`tests/data/vectors/known-gaps.txt` that turn on it are categorised there as
`reference-defect` rather than as gaps, and the minimal pair is why: perl
answers `((a){2})+` and `((aa){2})+` differently, so its answer is a fact
about which repeat opcode its compiler picked and not a rule a second engine
could follow.

### 5.6 Backreferences to unset groups; forward and nested references

| Axis | Value | Dialects |
| --- | --- | --- |
| Unset group | `MATCH_EMPTY` | ECMAScript; PCRE2 with `PCRE2_MATCH_UNSET_BACKREF` (exposed as `GRX_OPT_MATCH_UNSET_BACKREF`); Vim (`\(a\)\?\1` matches the empty string against "b") |
| | `FAIL` | Perl, PCRE2, Python, Java, .NET (.NET 10 probe case 50: `(a)?b\1` over "b" is no match), Ruby, GNU, Tcl (**probe**), Emacs (**probe**) |
| Forward reference `\2(a)(b)` | allowed, behaves as unset | ECMAScript, Perl, PCRE2 |
| | syntax error | Python ("invalid group reference"), RE2/Rust (no backreferences) |
| | compiles, then fails to match when not yet set | Java (JDK 25 probe cases 5–6, 56–59) |
| Reference to the group it is inside, `(a\1)` | allowed; reads the span the group last **closed** with | Perl, PCRE2, ECMAScript |
| | syntax error | Python |

"Unset on first entry" is the first half of that last row and was for a long
time the only half written down. The second half is what a *later* entry
reads: while a group is between its two SAVEs its slots hold a start from
this iteration and an end from the one before, which is not a span anything
wrote, and both references read the last completed one instead. `^(a\1?){4}$`
against `aaaaaa` matches in perl and in pcre2test — the second iteration's
`\1` is the "a" the first took — and reading the live slots gives the empty
string and no match at all.

The remembered span is not a second life for a capture the dialect has taken
away: a `RESET` clears it with the live one, so `((a)|b)+\2c` against `abac`
does not match in perl and does not here. It only exists for the window
between a group opening and closing, which is why nothing a reference could
already see changed. See `GRX_PROGRAM_SHADOW_CAPTURES`.

**A backreference may not cross an alternative in the GNU rows.**
`(a)|(b)\1` is "Invalid back reference" in glibc and so is
`\(a\)\|\(b\)\1`, while `(a)\1|(b)` - the reference and its group in
the same branch - compiles, and so does `((a)|(b))\3`, where the reference
stands outside the alternation that holds the group. The crossing is the
rule, not the alternation. It belongs to the two GNU rows alone: the POSIX
rows are decided by glibc and musl agreeing, and musl compiles every one of
those and matches, so the standard's "undefined" is left undefined rather
than settled from one side.

**A conditional may name a group the pattern has not got in Perl, and may
not in PCRE2 or Python.** `(?(99)a|b)` matches "b" in perl - the condition
is simply false - and is "reference to non-existent subpattern" in
pcre2test and "invalid group reference" in CPython; the same split applies
to `(?(R99)...)`. `(?(0)...)` is an error in all three, and so is a *name*
no group has, so the leniency is the numeric forms alone.
`GRX_SyntaxSpec::condition_group_may_be_absent` is the axis.

**A name belonging to several groups names all of them**, and what a
construct reading it means is whichever of them is *set* when it runs -
`(?J)` in PCRE2, and no switch at all in perl. Two constructs read a name
that way and both follow the rule: a backreference, and a conditional
asking whether the group participated. `(?J)(?<n>x)?(?<n>b)(?(<n>)c|d)`
against "bc" is 0-2 in perl and in pcre2test, because the second group of
that name is set; reading the first group alone - the one that may never
run - answers the question backwards, which is what this library did until
a differential put a duplicate name and a conditional in one pattern.

**What a caseless backreference compares.** `(.)\1` under `i` accepts the
pairs the dialect's literals accept (§5.8), with two exceptions that are each
reference's own, and `make check-oracle-backref-folds` asks Node, Perl,
CPython, PCRE2 and glibc about every pair:

| Dialect | Comparison |
| --- | --- |
| ECMAScript | Canonicalize without `u` (so `K` does not match U+212A), simple case folding with it |
| Perl | full case folding, so `(ss)\1` matches "ssß"; under `/aa`, no fold that crosses U+0080 |
| Python | equality of the simple *lowercase mapping*, though its literals fold: `(?i)s` matches U+017F and `(?i)(.)\1` does not match "s" U+017F. Under `(?a)`, ASCII |
| PCRE2 | simple folding with UTF, ASCII without |
| POSIX, GNU, Java without `UNICODE_CASE` | ASCII |
| Java with `UNICODE_CASE` | the run comparison of §5.8 |
| .NET | the lowercase mapping of §5.8 |
| Vim | simple folding |

### 5.7 Backreference versus octal, and the numeric escapes

| Dialect | `\1`..`\9` | `\10` and up | `\0` | Octal | `\x` |
| --- | --- | --- | --- | --- | --- |
| POSIX, GNU | backreference | `\1` then `0` | literal `0` (probed: glibc 2.41 and musl 1.2.6 both match `\0` against "0" and neither against a NUL) | none | none |
| Perl, PCRE2 | backreference | backreference if that many groups exist, else octal if the digits are octal, else literal | `\0` then up to two octal digits | `\0oo`, `\o{...}` | `\xHH` (0-2 digits), `\x{...}` |
| ECMAScript legacy | backreference if the pattern has that many groups, else legacy octal (up to `\377`), else identity (`\8`, `\9`) | same rule on the whole number, then the prefix | NUL, or legacy octal if followed by a digit | legacy only | `\xHH`; `\x` alone is identity |
| ECMAScript `u`/`v` | backreference; error if no such group | same | NUL; error if followed by a digit | error | `\xHH` (exactly 2) or error; `\u{...}` |
| Python | backreference | backreference if the group exists, else error | NUL | exactly three digits `\0oo` or `\ooo` starting `0`; `\1oo` as octal only with three digits | `\xHH` exactly |
| Java | backreference; longest prefix that is a valid group number | same | `\0` + 1-3 octal digits | `\0` prefix only | `\xHH`, `\x{...}` |
| .NET | backreference | backreference if group exists, else octal, else error; under `ECMAScript` the **longest prefix** that names an *open* group, Java's rule, and a character rather than an error when none does - so `(a)\10` is U+0008 by default and group one with a literal zero under the option, `\1` is an error by default and U+0001 under it, `\8` is an error by default and the letter 8 under it, and `\1(a)` loses its forward reference because the ceiling becomes the groups opened so far. Not ECMAScript's rule, which reads the whole number against the total count - the default's answer | octal | `\0oo`, and `\1oo` when no such group | `\xHH` exactly |
| Ruby | backreference | backreference if group exists, else octal | NUL | `\ooo` | `\xHH`, `\x{...}` |
| RE2, Rust | error | error | NUL (RE2: `\0` is octal `\000`) | `\123` RE2 yes; Rust no | `\xHH`, `\x{...}` |

### 5.8 Case folding

| Value | Meaning | Dialects |
| --- | --- | --- |
| `SIMPLE_FOLD` | Unicode simple case folding; a caseless literal is its fold orbit ([unicode.md](unicode.md) §5) | PCRE2, RE2, Rust, Tcl, Ruby (**probe**: Onigmo can do multi-char folds), ECMAScript `u`/`v`, Vim `\c` (`\cÉ` matches "é"; this row said ASCII-only until it was asked) |
| `FULL_FOLD` | full folding, including length-changing (`ß` ~ `ss`) | Perl. Built; [design.md](design.md) §5.2 |
| `ES_LEGACY` | ECMA-262 Canonicalize without `u`: simple uppercase mapping, rejected if it is multi-unit or maps non-ASCII to ASCII | ECMAScript without `u` |
| `ASCII_ONLY` | A-Z only | Java without `UNICODE_CASE`; PCRE2 without UTF; POSIX and GNU (deviation: the locale is treated as C); Python under `(?a)`; Emacs (**probe**) |
| `PYTHON` | simple folding, with `i`, `I`, U+0130 and U+0131 one | Python |
| `JAVA` | the JDK's comparisons under `UNICODE_CASE`, below | Java with `UNICODE_CASE` |
| `DOTNET` | equality of the invariant simple *lowercase mapping*, over UTF-16 units | .NET |

**Python joins four letters.** `re` documents that `[a-z]` under `IGNORECASE`
also matches U+0130, U+0131, U+017F and U+212A. Simple folding gives the last
two and not the first two, and `(?i)i` matches both of them. `bytes` patterns,
which fold ASCII only, are not modelled (§6): this dialect is always in UTF
mode, so it never folds a byte above 0x7F as Latin-1.

**Java has three comparisons, not one.** With `u = toUpperCase(c)` and
`f = toLowerCase(u)`, both simple mappings:

| Where the character is written | It matches `d` when |
| --- | --- |
| in a run of literals, or compared by a backreference | `f(d) = f(c)` |
| alone, as a literal or a member of a class | `u(c) != f(c)` and `f(d) = f(c)`; otherwise only `d = c` |
| as part of a range `lo-hi` in a class | `d`, `u(d)` or `f(d)` is inside the range |

So `(?iu)ß` does not match U+1E9E and `(?iu)1ß` does match "1ẞ"; `(?iu)[K]`
matches U+212A and `(?iu)[K-K]` does not. No two of U+0390 and U+1FD3, U+03B0
and U+1FE3, or U+FB05 and U+FB06 fold together at all.

**.NET's `IgnoreCase` is a mapping, not a folding, and `CultureInvariant`
does not change that.** Two characters match when their invariant simple
lowercase mappings are equal, with U+0130 left alone as invariant casing
leaves it, so U+017F does not match "s" and U+0345 does not match U+03B9. The
matcher compares UTF-16 units and a surrogate has no case, so **nothing above
U+FFFF folds**: `(?i)\x{10400}` matches that character and not U+10428.

`make check-oracle-literal-folds` compares each dialect's whole relation with
its reference: every cased character against every other, as a literal, a
literal in a run, a class, a range, a negated class and a backreference.
Shorthands under a caseless mode are not part of it, and properties have a
gate of their own.

**A property is not a literal, and neither Java nor .NET folds it like one.**
`make check-oracle-caseless-properties` asks both references for the whole set
of every property they can name, with and without the caseless flag:

| | Java, `(?i)`, with or without `UNICODE_CASE` | .NET, `IgnoreCase` |
| --- | --- | --- |
| `Lu`, `Ll`, `Lt`, under any spelling | all three together | all three together, in the basic plane |
| `\p{javaLowerCase}`, `\p{IsUppercase}` and the like, and `\p{Lower}` and `\p{Upper}` under `(?U)` | `Lowercase`, `Uppercase` and titlecase together | (no such names) |
| every other property | not folded at all: `\p{InBasicLatin}` does not take U+212A | closed under the lowercase mapping: `\p{Mn}` does not take U+03B9, which simple folding joins to U+0345 |

The widening is part of the item, so `\P{Lu}` and `[^\p{Lu}]` are its
complement. .NET then closes the item as negated, so where a set is not closed
`\P{X}` and `[^\p{X}]` can differ. .NET reads UTF-16 units and
this library reads code points, so a character above U+FFFF matches its own
category and is not widened, as a literal there is not folded.

**Full folding is a property of a run, not of a character.** `ß` folds to
"ss" and the `ﬀ` ligature folds to "ff", so under Perl's `/i` one pattern
character can match two subject characters and two pattern characters can
match one. The two meet in the middle, which is why the run is what is
folded: `sß` and `ßs` both fold to "sss", and Perl matches either against
the other.

It stops at two boundaries. **`/aa` drops a full fold exactly when a code
point of the fold is ASCII** - a fold that crosses the ASCII line is what
that flag exists to prevent, and the same cut it makes in an orbit, where
`s` stops matching `ſ`. So `ß` stops matching "ss" and the `ﬀ` ligature
stops matching "ff", while `U+0390` goes on matching `U+03B9 U+0308 U+0301`
and `U+1FB3` matching `U+03B1 U+03B9`, because neither of those touches
ASCII. That is **87 of the 104**, so it is the majority that survives rather
than the exception.

This page and the code both used to say `/aa` dropped full folding whole, on
the ground that "every code point with a full fold is outside ASCII and every
one of those folds is at least partly inside it". The first half is true and
the second is false; the two were written as one sentence and read as one
fact. It held in both directions - `(?aa)ff` was not matched by the ligature
either - and was found by `tools/corpus/make_fold_vectors.py` on the day it
was written.

And PCRE2 does not have full folding at all, which is one of the reasons
`GRX_SYNTAX_PERL` and `GRX_SYNTAX_PCRE` are separate dialects.

**A character class is not the third boundary, though this page said it was.**
It claimed a class folds simply "and Perl agrees". Perl does not agree:
`"ss" =~ /^(?:[ß])$/iu` matches there. Measured over the 104 `F` lines of
`CaseFolding.txt` - every code point whose full fold is longer than one code
point - bare and in a class, both directions, this library agreed 104 of 104
bare and **0 of 104** in a class. Both are 104 of 104 now, on all three
engines, and `tests/data/vectors/perl/folding.rxt` holds it.

The rule Perl actually has is narrower than "a class folds fully", and every
row below was measured rather than argued:

| In a class | Full-folds | Why |
| --- | --- | --- |
| `[ß]`, `[\x{df}]`, `[\N{U+00DF}]` | **yes** | one code point, written out |
| `[ß-ß]` | **yes** | a degenerate range is a single member |
| `[ßq]`, `[qß]` | **yes** | position among the other members is irrelevant |
| `[^ß]` | no | a negated class does not, in Perl either |
| `[a-ÿ]` | no | a real range does not |
| `[\w]`, `[[:alpha:]]`, `[\p{L}]` | no | nor a shorthand, a POSIX class or a property |

It is **one-directional**, which is what keeps a class a class: `[s]` does not
match `ß` in Perl, though the literal `ss` does. A class stands for one
character, so there is nothing for the second half of a two-character fold to
come from. And it composes like any other branch - `[ß]{2}` matches "ssss".

What it lowers to is an alternation: the class as it already was, or one
branch per distinct multi-code-point fold its single-code-point members have,
each branch a concatenation whose code points match by their simple orbit -
which is why `[ß]` matches "SS" and "sſ" as well as "ss". Two members with one
fold, `ß` and `ẞ`, produce one branch. The bound is a property of Unicode
rather than of the pattern: 104 `F` lines, 73 distinct sequences, and
`GRX_CLASS_FULL_FOLD_MAX` is 128 so that it cannot be reached.

No imported vector reaches any of this, which is why `re_tests` read 2,592 of
2,592 throughout. `tools/corpus/make_fold_vectors.py` is what asks the
question; it generates 1,300 rows from Perl, and found a second defect on the
day it was written, which §6 records.

**Perl's subject is text.** There is no byte mode in Perl: a Perl string is a
sequence of characters, and `/u`, `/a` and `/l` say which *rules* apply to
them rather than whether to decode them. This library's Perl dialect
therefore reads its subject as UTF-8 whatever the flags say, where PCRE2's
reads bytes until `PCRE2_UTF` says otherwise.

### 5.9 `\w`, `\d`, `\s`, `\b`, POSIX classes, property names

| Dialect | `\w` | `\d` | `\s` | Property names |
| --- | --- | --- | --- | --- |
| POSIX, GNU | GNU: `[[:alnum:]_]`, ASCII here | none (GNU: none; `[[:digit:]]`) | GNU: `[[:space:]]` | none |
| Perl | Unicode: `\p{Word}` = `L`, `M`, `N`, `Pc`, join controls | `\p{Nd}` | `\p{White_Space}` | loose (UAX #44), many synonyms, and **the loosest reading of the Block property** (Java and .NET have blocks too, under their own spellings): `\p{blk=Greek_And_Coptic}`, `\p{Block=Greek}`, a bare `\p{GreekExtended}`, and the `In`/`Is` prefixes - which differ from each other, see below |
| PCRE2 | ASCII; Unicode under `UCP` | ASCII; `Nd` under `UCP` | ASCII `[ \t\n\v\f\r]`; `White_Space` under `UCP` | loose; plus `Xan Xps Xsp Xwd Xuc`; **no Block property and no `In`/`Is` prefix** - pcre2test 10.46 answers error 147 to every spelling of both |
| ECMAScript | `[A-Za-z0-9_]`; plus U+017F, U+212A under `iu` (22.2.2.9.3 WordCharacters) | `[0-9]` | WhiteSpace ∪ LineTerminator: `\t \v \f \r \n`, U+0020, U+00A0, U+1680, U+2000-200A, U+2028, U+2029, U+202F, U+205F, U+3000, U+FEFF (`\p{Zs}` plus the named ones) | strict, case-sensitive, canonical names and aliases only; `gc`, `sc`, `scx` and the listed binaries |
| Python | Unicode (`str` patterns): alphanumeric per `str.isalnum()` plus `_`; ASCII under `re.ASCII` | Unicode `Nd`; ASCII under `re.ASCII` | Unicode whitespace per `str.isspace()`; ASCII `[ \t\n\r\f\v]` under `re.ASCII` | none |
| Java | ASCII; Unicode under `UNICODE_CHARACTER_CLASS` | ASCII; `Nd` under the flag | `[ \t\n\x0B\f\r]`; `White_Space` under the flag | loose-ish: `\p{IsAlphabetic}`, `\p{Lu}`, `\p{IsGreek}`, `\p{InGreek}` blocks, `\p{IsTitlecase}` and `\p{javaTitleCase}` (Lt; Titlecase only with `Is`, in any case), a `java` predicate with or without `Is`, `\p{javaLowerCase}` (JDK 25 `Character.isLowerCase`, including U+0295; JDK 27 omits U+0295) |
| .NET | Unicode: `L`, `Mn`, `Nd`, `Pc`; ASCII under `ECMAScript` option | `Nd`; `[0-9]` under `ECMAScript` | Unicode; `[ \f\n\r\t\v\x85\p{Z}]`; `[ \t\n\v\f\r]` under `ECMAScript` - **ASCII's set and not ECMAScript's**, which admits U+00A0, U+2028 and U+FEFF and .NET declines all three | **Short General_Category names and the named blocks, spelled exactly.** `\p{Lu}`, `\p{Nd}`, `\p{L}`, `\p{IsBasicLatin}` and `\p{IsGreek}` compile; `\p{Letter}` (the long name), `\p{lu}`, `\p{Alphabetic}` (a binary property), `\p{Script=Greek}`, `\p{Greek}`, `\p{InGreek}` (Perl's prefix) and `\p{IsL}` (`Is` before a category) are each refused. `Is` is part of a block's name and not a prefix that applies to anything. The list is the one .NET documents under "Supported named blocks" (Unicode 4.0 and Perl 5.6): 108 spellings, three blocks having two, case-sensitive, none above U+FFFF and none added since. 10.0.13 accepts exactly those among the current UCD block names and their variants, and each has the range of a UCD block |
| Ruby | ASCII `[a-zA-Z0-9_]` | ASCII | ASCII `[ \t\r\n\f\v]` | `\p{Word}`, `\p{Alpha}`, scripts, categories; loose case |
| RE2 | ASCII | ASCII | `[\t\n\f\r ]` | `\pL`, `\p{Greek}`: categories and scripts, exact case |
| Rust | Unicode (UTS #18); ASCII under `(?-u)` | `Nd` | `White_Space` | loose (UAX #44) |
| Tcl | Unicode `[[:alnum:]_]` | Unicode `[[:digit:]]` | Unicode `[[:space:]]` | none |
| Vim | `[0-9A-Za-z_]` - and `\<`/`\>` are not defined from it, nor from any set: section 5.19 | `[0-9]` | `[ \t]` - space and tab alone | none |
| Emacs | syntax table: word constituents (**deviation:** treated as `[[:word:]]` = Unicode letters and digits) | none | `\s-` (syntax class), not `\s` | none |

**`UCP` widens the shorthands and `UTF` widens the folding**, and they are
two different questions. `(*UTF)\w` does not match "é" in pcre2test and
`(*UTF)(*UCP)\w` does, while `(*UTF)(?i)é` matches "É" with no `UCP`
anywhere. This library read one bit for both until 2026-09-22 - the row
above has said "Unicode under `UCP`" since it was written, and the field
the code read was called `shorthands_utf`, which is the whole of how a
correct page and wrong code coexisted. `\b` moves with `\w`, being defined
from it. Perl is neither case: its subject is a Unicode string and its
shorthands are Unicode with no flag, so `/a` is the interesting direction
there.

**`\h` and `\v` are not in that family**, though they sat in the same
lowering switch until 2026-09-24. Only Perl and PCRE2 have the letters, and
neither narrows them for anything: pcre2test 10.46 matches U+00A0 with `\h`
and U+2028 with `\v` under `utf` alone, under `utf,ucp`, and under `(?a)`
with either, and in 8-bit mode with no UTF it matches the bytes 0xA0 and
0x85. perl agrees on all of it - with the subject upgraded, since a perl
string below U+0100 is answered by ASCII rules whatever the pattern says.
pcre2pattern lists both sets in full for that reason: they are written-out
constants and not a property that a mode selects. The switch that lowered
them asked "are this dialect's shorthands Unicode", which made `(?a)\h`
refuse U+00A0 in both dialects and plain `\h` refuse it under UTF without
UCP in PCRE2. A non-UTF subject needs no narrower set: it is bytes, the
members above 0xFF match nothing there, and that is the same truncation
pcre2 does for an 8-bit pattern.

**All fourteen POSIX class names were swept against both references a code
point at a time on 2026-09-24**, over all 1,112,064. Three rules here were
wrong, and none of the three could be seen from the conformance corpus:

| Name | Was | Is, in both references |
| --- | --- | --- |
| `punct` | `\p{P}` plus the whole of `\p{S}` | `\p{P}` plus the nine ASCII symbols `` $ + < = > ^ ` \| ~ ``, and no other symbol - 7,766 code points neither reference has |
| `graph`, `print` | everything but `C` and `Z` | the format characters stay: the excluded set is `Cc`, `Cn`, `Cs`, `Co` and `Z`, which is 164 code points both references keep |
| `word`, and `\w` and `\b` with it | `L` ∪ `M` ∪ `Nd` ∪ `Pc` ∪ join controls | UTS #18 Annex C spells the first term `\p{alpha}`, which is `Alphabetic` and carries `Nl`: 236 code points, the Roman numerals among them |

**The classes are per-dialect, not one shared set.** The sweep above was
repeated on 2026-09-24 with each dialect compared against *its own*
reference rather than against both, which is a different question and had a
different answer: six more names were wrong for PCRE2, and the reason is one
sentence - **PCRE2 spells its wide classes with general categories where
perl uses the derived properties UTS #18 names**. Four profile axes carry
it, and with them all 28 dialect/name pairs and all 16 dialect/shorthand
pairs agree:

| Axis | PCRE2 | Perl |
| --- | --- | --- |
| `alpha`, `alnum`, `lower`, `upper` | `L`, `L`∪`N`, `Ll`, `Lu` | `Alphabetic`, `Alphabetic`∪`Nd`, `Lowercase`, `Uppercase` - 1,731, 2,410, 312 and 120 code points apart |
| `\w`, `[[:word:]]`, `\b` | `L`∪`N`∪`Mn`∪`Pc` | Annex C's `alpha`∪`M`∪`Nd`∪`Pc`∪join controls - 1,528 apart, and neither set contains the other |
| `graph`, `print` | no private use, and six `Cf` dropped by name | private use counts, and all six `Cf` stay - 137,474 code points apart for `graph` and 137,473 for `print`, the private-use block being almost all of it |
| `\h`, `\s`, `blank`, `space` | U+180E is a space, as it was before Unicode 6.3 | it is not |

Python's `re` is a third word set and not a variant of either: `isalnum`
plus `_`, which takes `No` with PCRE2 and refuses every mark and every
connector but the underscore. It was Annex C's set here until 2026-09-24,
wrong by 3,506 code points.

**.NET is a fourth**, measured 2026-10-21: `L` ∪ `Mn` ∪ `Nd` ∪ `Pc`. Asked
by general category rather than sampled - 29 categories, one or two code
points each, and not one came back mixed, so the set is a union of whole
categories. Against Annex C it drops Alphabetic-but-not-`L` (U+24B6), all of
`Mc` and `Me`, and the two join controls; against PCRE2's it keeps only `Nd`
of `N`, so U+00B2 and U+16EE leave; against Python's it adds `Mn` and the
whole of `Pc`. No two of the four stand in a subset relation, which is why
`GRX_WordSet` is an enum of sets rather than a set with narrowing bits. This
was Annex C's set here by omission until the measurement, which is what made
`\w` take U+24B6 where .NET declines it.

One caution, because the measurement is confounded without it: .NET's `\w`
also declines U+1D400, which is `Lu`. That is not the word set - `\w` there
matches one UTF-16 code unit and an astral letter is a surrogate pair, the
same rule section 6 records for `\p{...}`. The word set is defined over the
whole code space and the restriction belongs to the code-unit deviation; a
non-BMP row that agreed because the set stopped at U+FFFF would agree for
the wrong reason.

The comparisons are restricted to the code points perl, pcre2test 10.46 and
UCD 17.0.0 all call assigned, and that restriction is what makes the figures
mean anything: unrestricted, a sweep measures the Unicode release rather than
the rule. **`make check-wide-classes` is the instrument**, and every figure on
this page comes from it rather than from a script somebody ran once: fifteen
classes over all 1,112,064 code points in perl, in pcre2test under `utf,ucp`
and here, restricted to the **292,531** each of the three calls assigned. The
figures used to be a hand sweep against perl 5.40.1 over an intersection of
286,719, and this paragraph used to say "re-take the figures before quoting
them", which is what a number with no instrument has to say about itself.

Each dialect is held to *its own* reference there, which is the assertion a
shared figure cannot make: `perl` answers perl's set exactly and `pcre`
answers pcre2's, over every one of those 292,531 code points and all fifteen
classes. **One code point is excused and the gate names it**: U+0295 is `Ll`
in pcre2 10.46 and `Lo` in UCD 17.0.0, so `[[:lower:]]` here refuses a code
point pcre2 accepts. That is allowed only because the two references and this
library are asked for the code point's *General_Category* and the answers
differ - a second measurement rather than a rule - and node, whose Unicode is
also 17.0, sides with this library.

**`[[:xdigit:]]` widens under UCP too**, which is easy to miss because the
widening is not a property. It is 44 code points: the 22 ASCII hexadecimal
digits and their fullwidth forms, U+FF10-U+FF19, U+FF21-U+FF26 and
U+FF41-U+FF46. Swept a code point at a time over all 1,112,064 of them in
pcre2test 10.46 under `utf,ucp` and in perl with the subject upgraded - the
same 44 in both. This library answered the ASCII 22 under UCP until
2026-09-24: the table for the name has no property beside it, so the narrow
ranges fell through with nothing to widen them and a plausible answer came
out. Nothing refused, nothing logged.

**A caseless mode widens the shorthands in ECMAScript and in no other
dialect here.** ECMA-262 22.2.2.9.3 defines WordCharacters(rer) as the basic
word characters *plus* every character that canonicalises to one, so `\w`
under `iu` gains U+017F and U+212A and `\b` reads them as word characters -
which is the "plus U+017F, U+212A" in the ECMAScript row above. That is one
specification's rule and this library applied it to every dialect, which
made three references wrong at once. Measured with `\w` narrowed to ASCII,
so that the question is the folding and not the width:

| | `\w` over U+017F | `x\b` over "x" U+212A |
| --- | --- | --- |
| node, `iu` | match | no match - U+212A is a word character, so no boundary |
| pcre2test, `(?i)` | no match | 0-1 |
| perl, `/ai` | no match | 0-1 |
| CPython, `(?ai)` | no match | 0-1 |

The written-out forms are a different question and fold in all four:
`(?i)s` and `(?i)[a-z]` both match U+017F in pcre2test, and so does
`(?i)\p{Lu}`. So it is a set *named* by a shorthand that is not widened,
which is `GRX_Profile::caseless_widens_shorthands` and is why the choice is
made per class item rather than once for the class - a bare `\w` is a class
of one item, and gating the class-level closure alone left it folded.

`\b`'s word set is derived from the same two things - the shorthand width
and the fold - and the lowering interns it once for the whole pattern. An
inline modifier moves them, so that cache is dropped whenever either
changes: `(?:\b|)(?a)\bx` over U+0100 "x" is 1-2 in perl and was no match
here, the second assertion reading the Unicode word set the first one had
left behind.

POSIX bracket classes (`[:alpha:]` and the other eleven) are ASCII in POSIX
and GNU (C locale), Unicode in Perl, PCRE2 under `UCP`, Ruby, Tcl and Rust;
RE2 is ASCII. **The Vim profiles differ**: `[[:lower:]]` matches "é" and
`[[:upper:]]` matches "É" while `[[:alpha:]]`, `[[:alnum:]]`, `[[:punct:]]`,
`[[:graph:]]` and `[[:word:]]` refuse them, because vim answers the case
classes from its own Unicode tables and the rest from the C library's ASCII
predicates. NFA Vim uses case-counterpart predicates, described below.
Backtracking Vim instead has exactly 59 lower members (`a-z`, U+00B5,
U+00DF–U+00F6, U+00F8–U+00FF) and 56 upper members (`A-Z`, U+00C0–U+00D6,
U+00D8–U+00DE). These sets were enumerated independently under forced
`regexpengine=1` over every non-NUL scalar; they are explicit measured sets,
not a host locale or Unicode category. Both Vim profiles enable
`GRX_Profile::posix_case_classes_wide`; NFA's counterpart predicates are
selected by `GRX_Profile::posix_case_classes_case_mapped`, while
backtracking uses `GRX_Profile::posix_case_classes_latin1`.

**The NFA wide pair is a case *counterpart*, not a property** - a second
flag, GRX_Profile::posix_case_classes_case_mapped, because "wide" does not
say which wide set. `[[:upper:]]` is exactly the domain of the simple
lowercase map there and `[[:lower:]]` exactly that of the simple uppercase
map plus U+00DF, whose full uppercase is "SS" and which therefore has no
simple one. So the three answers these two names have here are
`\p{Lowercase}` (perl), `\p{Ll}` (PCRE2) and this, at 2,595, 2,233 and 1,478
code points - none of them a rounding of another. A modifier letter and a
small Roman numeral are Other_Lowercase with nothing to map to and a
titlecase letter maps both ways, so NFA Vim calls `ǅ` both upper and lower
and `ʰ` neither. Backtracking Vim calls both characters neither.

The NFA set was `\p{Lowercase}` and `\p{Uppercase}` until 2026-09-24, wrong by
1,125 and 608 code points. The paragraph above is why: `[[:lower:]]` matches
"é" and `[[:upper:]]` matches "É" is true of all three readings, so the two
examples that established the flag could not choose between them.

**A caseless mode makes `[:lower:]` and `[:upper:]` name one set**, and
moves no other class named by a name. The collapse is the union of the two
*at the current width* rather than a fold closure of either, and one
subject settles which: U+05D0, alphabetic and uncased, is refused by
`(?i)[[:lower:]]` in perl and in pcre2test although `[[:alpha:]]` takes it,
so the caseless class is not "the letters". At the ASCII width the union is
`[A-Za-z]` - `(?i)[[:lower:]]` matches "A" and refuses U+017F and U+212A in
both references, and glibc and musl answer the same under `REG_ICASE`.

**The Unicode width is where the two part**, and each dialect follows its
own reference: perl collapses them there as well, so `/i` takes "A",
U+017F, U+212A and U+00C9; pcre2 stops, and `(*UCP)(?i)[[:lower:]]`
refuses "A" while still matching U+017F, which is `Ll` on its own account.
That is GRX_Profile::posix_case_classes_collapse_wide. Vim NFA makes no
collapse at either width: `\c[a-z]` matches "A" while `\c[[:lower:]]`
does not. Vim backtracking folds the named case class too:
`\c[[:lower:]]` matches "A" and "É", and `\c[[:upper:]]` matches "a"
and "é". The two sets fold separately: under `\c`, the lower class
accepts ß and ẞ while the upper class rejects both. This is another
independently measured profile distinction.
Measure perl for this with the subject upgraded:
below U+0100 an unupgraded string gets ASCII semantics, which is perl's
documented Unicode bug, and it read U+00C9 as "no match" here until the
strings were upgraded - a measurement that nearly became a wrong rule. Measured; this paragraph listed Vim
among the Unicode dialects until it was. Vim also has **seven bracket
classes the standard has not** - `[:ident:]`, `[:keyword:]`, `[:fname:]`,
`[:print:]` (whose members are its 'isident', 'iskeyword', 'isfname' and
'isprint' options, and are the same sets as `\i`, `\k`, `\f` and `\p`
code point for code point), and `[:tab:]`, `[:return:]`, `[:escape:]` and
`[:backspace:]`, which are one character each. Its `[:print:]` is neither
ASCII nor a Unicode property - U+00A0 is printable there and U+200B is not
- so it is written out as a measured range table beside the other four.
`[:word:]` is the one name in this list vim has *not* got, though every
other dialect here does. `\b` is defined from `\w` in every dialect; Perl's
`\b{wb}` and its relatives are built. Perl accepts exactly five spellings -
`\b{gcb}`, `\b{g}` (an alias for it), `\b{wb}`, `\b{sb}` and `\b{lb}`, each
with a `\B{...}` negation and optional blanks inside the braces - and they
are **four algorithms across two standards**: the first three are UAX #29,
and `lb` is UAX #14. `\X` is the fifth construct built on the same tables:
one extended grapheme cluster, defined as one character plus every character
that does not begin a new one, so it and `\b{gcb}` are one algorithm.

Three things about them are worth knowing.

**The ends of the subject.** UAX #29 breaks at the start and the end of text;
UAX #14 never breaks at the start (LB2) and always does at the end (LB3). An
*empty* subject has no boundary of any kind, which is neither standard's
wording and is what Perl does - there are no characters, so there is nothing
for a boundary to fall between.

**They are assertions.** Zero width, no capture state, so a program holding
one is still regular and the lockstep engine still runs it. `\X` consumes,
but it lowers to ordinary nodes - one `ANY`, then a greedy loop of
"not-a-boundary and another `ANY`", wrapped atomically because a cluster does
not come apart.

**PCRE2 has none of it.** pcre2test reads `\b{wb}` as a word boundary
followed by four ordinary characters, which is a wrong answer wearing a right
one's clothes, and is why these are Perl's alone here.

**`\p{nv=...}` is Perl's alone too**, for a plainer reason: pcre2test 10.46
and V8 both answer it with "unknown property". Its values are numbers rather
than names and match by arithmetic, so `\p{nv=2/4}` and `\p{nv=0.5}` are
`\p{nv=1/2}`, while `\p{nv=-1/2}` is a different single code point - the
hyphen is a sign, and is the one piece of punctuation loose matching must not
drop. [unicode.md](unicode.md) §6.1 has the rule and where the values come
from.

**`\B` on an empty subject was Python's alone, and CPython 3.14 ended it.**
Position 0 of "" has no word character on either side, so it is not a word
boundary and `\B` holds there - which is what perl and Node have always
answered. `re.search(r"\B", "")` was `None` through 3.13 and is a match from
3.14, and every other position already agreed: over "a", "ab", " ", "  ",
"-", "a b" and "--" the three named the same ones, so the empty subject was
the whole of the difference and is now none of it.

This library followed 3.13 until 2026-09-25 and follows 3.14 now, so every
dialect here answers the same thing and there is no axis left. The profile
field that carried it (`GRX_Profile::empty_subject_has_no_interior`), the IR
and instruction bits it was spent into, and the guard both engines read are
all deleted: one dialect's exception is not worth a bit in every compiled
program once the dialect stops making it.

The row was in the code and not on this page until 2026-09-24, which is how
the axis beside it - whether a subroutine call is atomic (§5.21) - came to
be wrong for two pinned versions without anything saying so.

#**The Block property, and why `In` and `Is` are not a pair.** Perl's alone
here, measured against perl 5.44.0 and pcre2test 10.46 with a minimal pair:
U+0374 GREEK NUMERAL SIGN is in the Greek and Coptic *block* and its Script
is Common, and U+1F00 is Script=Greek in the Greek Extended block. No single
code point separates the readings - U+03B1 is all of them - which is why
this cell went unwritten for as long as it did.

| Spelling | Resolves to | U+0374 | U+1F00 |
| --- | --- | --- | --- |
| `\p{blk=X}`, `\p{Block=X}` | the block | yes | no |
| `\p{InX}` | the block, and nothing else is tried | yes | no |
| `\p{IsX}` | the ordinary chain first, then a block | yes | yes |
| bare `\p{X}` | binary, category, **script extensions**, then a block | yes | yes |

So `\p{InGreek}` is the block and `\p{IsGreek}` is not: `Is` re-runs the
unprefixed reading, and only a name no other kind claims -
`\p{IsGreekAndCoptic}` - reaches a block through it. A bare block name does
resolve (`\p{GreekExtended}` matches U+1F00) but last, so a name that is
both a script and a block is the script.

**A lone script name is `Script_Extensions`, not `Script`**, in Perl and in
PCRE2 both - since perl 5.26 and PCRE2 10.43. `\p{Greek}` matches U+0374
and `\p{Script=Greek}` does not; `\p{Katakana}` matches U+30FC, whose
Script is Common and whose extensions are Hiragana and Katakana, and
`\p{Script=Katakana}` does not. This library read it as `Script` until the
pair above was put to both references, and 75,919 conformance vectors
passed throughout, because none of them put a code point where the two sets
differ against a lone script name. ECMAScript is unaffected: a lone script
name is a syntax error there, and `sc=` and `scx=` must be written out.

**The short block aliases are where the value is, and they are the half
`Blocks.txt` does not carry.** That file spells the long name with spaces -
`0370..03FF; Greek and Coptic` - and `PropertyValueAliases.txt` spells it
with underscores beside the short one, `blk; Greek ; Greek_And_Coptic`. 143
of the 347 blocks have a short alias that differs, `ASCII` for `Basic_Latin`
among them. This library reads the alias file and joins the two loosely;
ghoti.io-unicode joins them exactly and so resolves none of the 143, which
is a defect in that library rather than in this one.

## 5.10 Iteration after an empty match

| Value | Rule | Dialects |
| --- | --- | --- |
| `RETRY_NONEMPTY_THEN_ADVANCE` | at the same position, retry refusing an empty match; if that fails, advance one character | Perl, PCRE2 (its documented `NOTEMPTY_ATSTART` loop), Python 3.7+ |
| `ADVANCE_ONE` | after an empty match, advance and search again; an empty match immediately after a non-empty one is reported | ECMAScript uses `AdvanceStringIndex`: one code unit without `u`/`v`, one code point with either flag. Java's `Matcher.find()` advances one UTF-16 code unit (JDK 25 probe cases 60–62 cover scalar subjects); this API advances over a valid UTF-8 scalar and cannot represent a boundary between surrogate halves. .NET is `ADVANCE_ONE` over UTF-16 code units, measured - but **not by the two rows this cell used to cite**. The empty pattern over "ab" and `a*` over "ba" answer the same under `ADVANCE_ONE` and under `RETRY_THEN_ADVANCE`: after the empty match at 0 a retry forbidding it still cannot match, so both rules step to 1, and the condition-2 sweep found no row in the whole inventory that divided them. What divides them is a pattern that can match non-empty where it just matched empty: `a*?`, `a??` and `(?:|a)` over "aa" are each 0-0, 1-1, 2-2 on .NET 10.0.13 and 0-0, 0-1, 1-1, 1-2, 2-2 under the other rule. Those three rows are the citation now, and mutating the field fails `dotnet_search_diff.py` on twelve comparisons across four engines. Over an astral character the advance is one *unit*, which is §6's .NET row rather than this one: the empty pattern's second position there is inside the character and this API has no offset for it. Ruby remains **probe**. |
| `ADVANCE_ONE_SKIP_ABUTTING` | as above, but an empty match abutting the previous match is not reported | Go (`regexp` documentation: "empty matches abutting a preceding match are ignored", and now measured: `tools/oracle/iterate_diff.py --dialect re2`); Rust (measured, 4,200 rows - the cell held Go's value copied across with nothing asking the crate) |
| `ADVANCE_ONE_STOP_AT_END` | a match reaching the end of the subject ends the loop, and the search goes on from the previous match's end - where that finds the span just reported, it advances one character rather than reporting it twice | Vim |

**Vim's row is its own and both halves are measured.** `substitute("ab",
"b*", "<>", "g")` is `"<>a<>"` there and `"<>a<><>"` in node, perl and `re`
alike: every other reference reports the empty match at the end that follows
a non-empty one reaching it.

The second half is about what the *next attempt finds*, not about what this
one did, and `\zs` is what makes the difference visible. Two patterns
report the same thing and vim treats them differently:

| | reported | the attempt from that end finds | vim reports it? |
| --- | --- | --- | --- |
| `a\zs` over "aab" | 1-1 | 2-2, a different span | yes - "aXaXb" |
| `a\?\zs` over "ab" | 1-1 | 1-1 again, the optional `a` matching nothing | no - "aXbX" |

So the rule is **the same span twice is not two matches**: search from the
previous end, and where the answer is the span just reported, move on a
character and search again. Both rows above fall out of it, and so do
``substitute("aab", '\|a', "<>", "g")`` = `"<>a<>a<>b<>"` and
``substitute("xaby", '\zea', "X", "g")`` = `"xXaby"`.

A rule written as "advance when the match stood still" cannot do both rows,
whichever span it measures standing still by: the two attempts are
identical and only their answers differ. This library carried one - the
walked start against the reported end - and it answered the first row and
not the second. The engine's own "no empty match where the search began"
cannot do it either: `\zea` reports an empty span at 0 having walked a
character, so the engine sees a non-empty match there and would hand back
the same one forever.

The cell had never been probed and read Perl's
`RETRY_NONEMPTY_THEN_ADVANCE` until it was: under that rule
``substitute("aab", '\|a', "<>", "g")`` would be `"<><><><><>b<>"` where vim
answers `"<>a<>a<>b<>"`.

**What `\G` asserts is a second axis**, independent of the rule above, and
Perl and PCRE2 share the first row and differ on this one:

| Value | Rule | Dialects |
| --- | --- | --- |
| `SEARCH_START_ATTEMPT` | where the current attempt began | PCRE2 |
| `SEARCH_START_PREVIOUS_END` | where the previous match ended - `pos()`, which a failed attempt does not move | Perl, .NET |

It shows only after a *failure* forces the loop to advance. `\Ga*` against
`"baac"`: both find the empty match at 0, both fail to find a non-empty one
there, and both step to 1. PCRE2's `\G` follows the step and "aa" matches;
perl's does not, and the loop is over. pcre2test 10.46 reports four matches
and `while ("baac" =~ /\Ga*/g)` reports one.

Neither is a quirk of its implementation. PCRE2 does not provide the loop -
its caller writes it and bumps the start offset - so `\G` can only mean the
attempt. Perl does provide it, and `pos()` is a property of the string.

.NET is perl's side, measured on 10.0.13: `\Ga*` over `"baac"` is one match
and `\Gb*` is two, where ATTEMPT gives four and five. `Regex.Matches`
provides the loop, like perl's `/g`, which is the same reason. **This field
was left unset until 2026-10-21**, on the ground that no case divided the two
values - and `\G.` over `"abc"`, the case the probe held, does not, because
nothing in it fails. That was recorded as a property of the dialect when it
was a gap in the inventory, and `tools/oracle/dotnet_search_diff.py` is the
gate that now asks: the whole of iteration - 24 `all`, `all-from` and
`find-from` rows - had been compared by nothing.
`grx_regex_search_next()` provides it too, which is why this library has to
choose per dialect rather than inherit one answer. Found by
`tools/oracle/iterate_diff.py`, the first thing here to ask either reference
for *every* match rather than for the first; 58,254 cases of `perl_diff.py`
could not reach it, because every one of them asks for one match and stops.

### 5.11 Replacement templates

The template is parsed by a per-dialect grammar into a small sequence
(literal, group by number, group by name, whole match, prefix, suffix,
subject, case operator), then applied; a template is validated at
`grx_regex_replace()` time against the regex's group count and names, with
the dialect's rule for a reference to a group that does not exist.

Two things are settled later than that, and have to be. A *name* may belong
to several groups, and the reference then means the first of them that is
set - so it is resolved when the substitution happens, exactly as a
backreference is (section 5.17). And PCRE2's rule for a group that exists and
did not participate is an error, which is not knowable until there is a match
to ask: `(a)?b` with `$1` substitutes against "ab" and fails against "b".

**And the Python row was wrong in six places until the same generator was
pointed at it** (WP-30). Its twelve hand-written tests all passed while the
generator found that `\u`, `\U`, `\N{...}` and `\x` are *pattern* escapes in
Python and errors in a template - one dialect with two closed alphabets, the
template's being the smaller; that a backslash before a non-alphanumeric
keeps both characters, where sed's rule drops the backslash and Perl's drops
it too; that three octal digits outrank a group reference, so `\101` is "A"
and `\1234` is "S4" while `\12` is group 12; and that `\12` against a
two-group pattern is an error rather than group 1 followed by a literal "2",
because Python does not fall back to a shorter reading the way ECMAScript
does. The row said "other C escapes processed", which was true and was not
the question.

**The PCRE2 row above was wrong in four places until a generator was pointed
at it** (`tools/oracle/replace_diff.py`, testing.md section 8). It said PCRE2
had no whole-match or context forms and it has six; it did not have
`$<name>`; and it did not say that the numbered form takes every digit rather
than falling back to a shorter prefix the way ECMAScript's does. Each of
those was a defect in `src/syntax/syntax.c`'s row as well, because the row
was written from this table. The corpora could not have found them:
`testinput1` and `testinput2` carry patterns and subjects, and no templates
at all.

| Dialect | Group | Named | Whole / prefix / suffix | Escape | Missing group | Unset group | Case ops |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ECMAScript (`String.prototype.replace`) | `$n`, `$nn` (1-99) | `$<name>` (only if the regex has named groups) | `$&`, `` $` ``, ``$'`` | `$$` | literal `$n` | empty | none |
| PCRE2 (`pcre2_substitute`) | `$n`, `${n}` - every digit, no fallback | `$name`, `${name}`, `$<name>` | `$&`, `$0`, `${0}`, `` $` ``, ``$'``, `$_` (the whole subject) | `$$` | error | error, or empty with `SUBSTITUTE_UNSET_EMPTY` (exposed as an option) | extended mode: `\U \L \E \u \l`, and `${n:+a:b}`, `${n:-d}` |
| Perl (interpolation subset) | `$n`, `${n}`, `\n` (deprecated) | `$+{name}` | `$&`, `` $` ``, ``$'`` | `\$`, `\\` | empty (undef) | empty | `\U \L \F \E \u \l \Q` - **built**, with four rules that are not Vim's; see below |
| Python (`re.sub`) | `\n`, `\nn` (1-99, no fallback) | `\g<name>`, `\g<n>` | `\g<0>` only | `\\`, `\a \b \f \n \r \t \v`, octal; `\` before a non-alphanumeric keeps **both**; every other letter is an error | error | empty | none |
| Java (`appendReplacement`) | `$n` (longest valid prefix) | `${name}` | `$0` for the whole match; no prefix or suffix form | `\` quotes the next character | error | empty | none |

The Java template row is implemented against pinned JDK 25 and checked
separately against JDK 27. A malformed template is left unread when the
pattern has no match, as with `Matcher.replaceAll` and `replaceFirst`.
`GRX_REPLACE_LITERAL` supplies Java's `Matcher.quoteReplacement` behavior.
Template error offsets in this API are UTF-8 byte offsets; Java replacement
exceptions expose no comparable source index. A lone UTF-16 surrogate reaches
the byte-oriented subject interface as WTF-8 under `GRX_OPT_WTF8`, and is
`GRX_ERR_INVALID` without it.
| .NET | `$n`, `${n}` | `${name}` | `$&`, `` $` ``, ``$'``, `$+`, `$_` | `$$` | literal | empty | none |
| Ruby (`sub`) | `\n` | `\k<name>` | `\0`, `\&`, `` \` ``, ``\'`` | `\\` | empty | empty | none |
| Go (RE2) | `$n`, `${n}` - **one word run, classified after it is read**, so `$1x` is the name `1x` and substitutes nothing rather than being group 1 and an "x"; a run with a leading zero is a name, so `$01` is missing | `$name`, `${name}`; `${...}` must close on a word run or the spelling is text | `$0`, `${0}`; **not** `$&`, `` $` ``, ``$'`` or `$_`, each of which is literal | `$$` | empty | empty | none |
| Rust | as Go, less the leading-zero rule: `$01` is group 1 and `${00}` is the whole match. `${}` is a reference to the empty name and substitutes nothing, where Go leaves it as text | as Go, and `${...}` takes whatever precedes the `}` | `$0`, `${0}`; the same four are literal | `$$` | empty | empty | none |
| POSIX BRE/ERE | `\1`-`\9`, one digit | none | `&` | `\&`, `\\`, and `\c` for any other `c` | error | empty | none |
| GNU BRE/ERE | as POSIX, plus `\0` for the whole match | none | `&`, `\0` | as POSIX | error | empty | none - see below |
| Vim (`substitute()`) | `\1`-`\9`, one digit | none | `&`, `\0` | `\&`, `\~`, `\\`, and `\c` for any other `c`; `\n`, `\r`, `\t` and `\b` decode | empty | empty | `\u \U \l \L \e \E` - built; the only case-changing row here that is not Perl's |
| Tcl (`regsub`) | `\n` | none | `&`, `\0` | `\\`, `\&` | empty | empty | none |
| Emacs (`replace-match`) | `\n` | none | `\&` | `\\` | error | empty | none |

**The Go and Rust rows were one row and wrong in three cells until
`tools/oracle/replace_diff.py` was pointed at them.** It said the two had no
whole-match form, and `$0` and `${0}` are one in both. It said the name was
"parsed greedily, so `$1x` is the group named `1x`", which is the right
observation and the wrong consequence: nothing is named `1x`, and what these
two do then is substitute *nothing* rather than falling back to group 1 and a
literal "x" the way PCRE2 does. That is `GRX_TMPL_BARE_RUN_ONLY`, and it is
the cell that separates this grammar from PCRE2's, whose sigil and reference
forms it otherwise shares.

And the two are not one row. Four spellings mean different things:

| | Go | Rust |
| --- | --- | --- |
| `$01` | nothing - the name "01" | group 1 |
| `$00`, `${00}` | nothing | the whole match |
| `${&}` | the four characters `${&}` | nothing - the name "&" |
| `${}` | the four characters `${}` | nothing - the empty name |

The first two are one rule seen twice: Go's reader computes a digit run's
value and then discards it when the run has a leading zero and more than one
digit. The last two are the other: Go's `${...}` has to close on a word run
and leaves the spelling as text when it does not, where the crate reads
whatever is there, including nothing at all. Both dialects agree on all 5,040
rows of the *matching* battery (§5.5) and part company here, which is why
they carry a template row each.

**Perl's case operators in a replacement are built, and four of their rules
are not Vim's** - which share the spelling, the ops and the applier. Each was
measured against the pinned perl through `tools/corpus/perl_subst.pl` rather
than inherited:

| | Perl | Vim |
| --- | --- | --- |
| Letters | seven: `\U \L \F \u \l \E \Q`, `\F` being a case **fold** that no other row here has | seven, a different seven: `\e` is `\E` too and there is no `\F` or `\Q` |
| Mapping | **full**: `\U` over U+00DF is "SS" | simple: U+00DF stands |
| A one-shot inside a run | ignored: `\Uab\lcd` is "ABCD" | suspends it: "ABcD" |
| Two one-shots | the **first** wins: `\u\lab` is "Ab" | the last does |
| `\E` | pops **one**: `\Uab\Qc.d\Ee.f` is `ABC\.DE.F` | clears everything |

The nesting is the part a summary gets wrong. A case run *replaces* a case run
and a `\Q` *stacks*, which is what decides which entry an `\E` ends:
`\Q\U$1$2\U$1\E$2` is "ABAbABAb" - the second `\U` deepened nothing, so the
`\E` left only the `\Q` - while `\Q$1\Q$1\E.x` keeps quoting afterwards.
Eight templates settled that and all eight agree.

`\Q` escapes every ASCII character that is not `[A-Za-z0-9_]`, and composes
with a case run in either order: `\Q\U$1` and `\U\Q$1` both give `AB\.C`
over "ab.c". Above U+007F perl's `quotemeta` is neither that rule nor `\w` -
U+2028 is escaped and U+00B2 is not, though neither is a word character, and
U+200D is escaped though it is one - so this library applies the ASCII rule and
`tools/oracle/replace_diff.py` counts the rows where perl adds a backslash
above U+007F rather than approximating them.

**The alphabet was enumerated rather than read**, one escape at a time over
every printable character, which is how `\F` was found: section 5.11 had
listed six operators for years and there are seven. The same sweep says what
is left.

**What is still not read is the rest of the double-quotish alphabet.** `\t`,
`\n`, `\e`, `\x41` and `\x{42}` are a tab, a newline, U+001B and two "A"s
in perl, where `GRX_TMPL_BACKSLASH_ESCAPE` reads each as the bare letter:
`\Uab\ecd` is "AB" U+001B "CD" there and "ABECD" here. A gap rather than a
deviation - there is no argument for not having it - and it is in the
replacement differential's vocabulary so the count is printed rather than the
shape being absent. WP-22 records the same absence for
`PCRE2_SUBSTITUTE_EXTENDED`, where the reason is different: that is an option
`pcre2_substitute()` reads only when asked and this library does not expose it,
so `\U` in a PCRE2 template is the two characters as written.

**The POSIX and GNU rows are sed's**, because POSIX's regular expressions say
nothing about substitution and sed's `s` command is what defines one. That
makes sed the oracle here for the same reason glibc is the oracle for the
front end, and with the same division: `posix-bre` and `posix-ere` take only
what POSIX's sed states - `&`, `\&`, `\\` and `\1` to `\9` - and the two GNU
rows add `\0`. `tools/oracle/sed_diff.py` puts both sets to sed on every
`make check-oracles`.

Three details are worth stating because none of them is what a reader coming
from the `$` dialects would guess. A **bare** `&` is the whole match and
`\&` is the literal one, which is the reverse of ECMAScript's `$&`. A group
number is **one digit and never two**, so `\10` is group 1 followed by a `0`
even in a pattern with ten groups - sed answers that way and it is what the
`s` command has always meant. And the escape is **total** rather than a list:
`\q` is a `q`, so a backslash before anything the grammar does not claim is
that character, where ECMAScript's `$q` stays two characters.

**Case operators are not implemented for any dialect.** GNU sed has
`\U \L \l \u \E` and so does PCRE2 under `PCRE2_SUBSTITUTE_EXTENDED`, and
this library implements neither; they are one feature and it is a single
omission rather than two. A template using one gets the letter as a literal
under the GNU rows, because the escape is total.

A template ending in a **trailing backslash** is this library's own decision
rather than an oracle's: sed cannot be asked, since the closing delimiter of
its `s` command is exactly what such a backslash escapes, so the template
never reaches it. Here the backslash is dropped.

### 5.12 Character-class syntax

| Rule | POSIX/GNU | Perl/PCRE2 | ECMAScript | Python | Java | Ruby | RE2/Rust |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `]` first is a literal | yes | yes | no: `[]` is empty, `[^]` is everything | yes | yes (JDK 25 probe cases 15, 47) | yes, with a warning | yes |
| Backslash inside brackets | literal | escape | escape | escape | escape | escape | escape |
| `-` literal at the ends | yes | yes | yes (legacy); `u`: yes; `v`: must be escaped | yes | yes | yes | yes |
| Class escape as a range endpoint, `[\d-z]` | n/a | PCRE2: error; Perl: `-` literal, with a warning | legacy: union; `u`: error | error (probed: Python 3.14.7 raises) | error | **probe** | error |
| `[[:alpha:]]` | yes | yes | no | no | no | yes | yes |
| Set operations | no | `(?[ ])`: `\|` `+` `&` `-` `^` `!`, nesting to 15 - Perl and PCRE2 alike, differing only in what they ignore (§6) | `v`: `&&`, `--`, nesting, `\q{}` | no | `&&`, nesting | `&&`, nesting | Rust: `&&`, `--`, `~~`, nesting; RE2: no |
| Reserved double punctuators | - | - | `v`: `&&`, `!!`, `##`, ... must be escaped | - | - | - | - |

### 5.13 Quantifier syntax

| Rule | POSIX/GNU | Perl/PCRE2 | ECMAScript | Python | Java | Ruby | RE2/Rust |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `{,n}` | BRE: literal; ERE: undefined (glibc: literal) | `{0,n}` (Perl 5.34+, PCRE2 10.43+) | legacy: literal; `u`: error | `{0,n}` | error | `{0,n}` | RE2: literal (`a{,3}` matches the five characters); Rust: **error** (measured - the crate refuses the pattern, so the two part here) |
| `{` not starting a valid quantifier | literal | literal | legacy: literal; `u`: error | literal | error | literal | literal (RE2); error (Rust) |
| `a**`, `a+*` | GNU: allowed | error | error | error | `a**` error (JDK 25 probe case 18); `a+*` unmeasured | allowed with warning | error |
| Quantifier on an assertion | ERE: error, for every anchor; BRE: a `*` after one is a literal asterisk (§5.18) | error (`(?=a)*`) | legacy: lookahead is quantifiable; `u`: error | error | `(?=a)*` accepted (JDK 25 probe case 19); other assertions unmeasured | error | n/a |
| Possessive spelling | - | `*+ ++ ?+ {m,n}+` | - | same (3.11+) | same | same | - |
| Lazy spelling | - | `*? +? ?? {m,n}?` | same | same | same | same | same |
| Nothing to repeat: `*a`, `(*a)` | BRE: literal `*` at start; ERE: undefined (glibc: error) | error | error | error | error | error | error |

### 5.14 Group and reference spellings

| Spelling | Perl/PCRE2 | ECMAScript | Python | Java | .NET | Ruby | RE2/Rust |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `(?<n>...)` | yes | yes | 3.14: no (`(?P<n>)`) | yes | yes | yes | RE2: Go 1.22+; Rust: yes |
| `(?P<n>...)` | yes | no | yes | no | no | no | yes |
| ``(?'n'...)`` | yes | no | no | no | yes | yes | no |
| `\k<n>` | yes | yes | no | yes | yes | yes | no |
| `(?P=n)` | yes | no | yes | no | no | no | no |
| `\g{n}`, `\g{-1}` | yes | no | no | no | no | no | no |
| Subroutine `(?&n)`, `(?1)`, `\g<n>` | yes | no | no | no | no | `\g<n>` | no |
| Name syntax | `[A-Za-z_][A-Za-z0-9_]*`, 32 chars (PCRE2) | IdentifierName, Unicode | identifier | `[a-zA-Z][a-zA-Z0-9]*` | identifier | identifier | `[A-Za-z0-9_]+` |

**A subroutine call names a definition, not a number.** `(?|...)` renumbers
each branch from the same start, so one number can have a definition in every
branch - and those are different programs. In
`((?|(?<a>a)(?-1)|(?<b>b)(?-1)|(?<c>c)(?-1)))` all three calls resolve to
group 2, and Perl runs each against the group beside it, so the pattern
matches `aa`, `bb` and `cc`. `(?&b)` in `(?|(?<a>a)|(?<b>b))` is the same
question asked by name.

So a call carries where its target was written, and not only which number it
is. `(?R)`, a call by number, and a forward `(?+1)` have no definition to
point at and take the first, which is what those spellings mean.

A *conditional* asks a different question - whether the group participated -
and that one this library cannot answer per definition. `(?(<a>)x|y)` after
`(?|(?<a>a)|(?<b>b))` is false in Perl when the `b` branch matched, but the
branches have one capture slot between them, and a slot records that the
number participated rather than which definition set it. The two records that
turn on it are listed in `tests/data/vectors/known-gaps.txt` with that
sentence beside them.

### 5.15 Flags and default options

`grx_options_parse(syntax, string)` reads the dialect's own alphabet;
search-mode letters (`g`, `y`) are rejected with a diagnostic naming the
API call that expresses them.

**Built** for ECMAScript, PCRE2, Perl and Python; the rest arrive with their
dialects. Four answers, kept apart because a caller deciding what to tell a
user needs them apart: a letter the alphabet lacks is `GRX_DIAG_UNKNOWN_FLAG`,
the same letter twice is `GRX_DIAG_DUPLICATE_FLAG`, a search mode is
`GRX_DIAG_SEARCH_FLAG_IN_PATTERN`, and a letter the dialect has and this
library does not implement is `GRX_ERR_UNSUPPORTED`. Two letters that exclude
each other - `u` and `v` - are `GRX_DIAG_CONFLICTING_FLAGS` in either order,
which needed an exclusion *group* rather than a mask of forbidden option bits:
`v` implies `u`, so a mask catches `vu` and misses `uv`.

A fifth answer applies to an option setting inside a pattern rather than to a
flag string: **a pattern that stops before the setting closes has run out of
pattern, not run into a letter the dialect lacks**, and it is
`GRX_DIAG_UNMATCHED_OPEN_PAREN` - the same answer `(?i:a` has always given.
All three references keep those two apart, and keep them apart on the same
test, which is whether the *letter* was one the dialect has rather than how
near the end was: pcre2test answers error 114 "missing closing parenthesis"
for `(?n` and error 111 "unrecognized character" for `(?u`, because `n` is one
of its letters and `u` is not; perl says "Sequence (?... not terminated"
against "Sequence (?z...) not recognized"; `re` says "missing -, : or )"
against "unknown extension ?z". So `(?i`, `(?-i`, `(?^i`, `(?a` and `(?aD` are
unmatched parentheses and `(?z` is an unknown flag, at the end of a pattern as
anywhere else.

Perl's four charset modifiers - `a`, `d`, `l`, `u` - are one such group, with
one wrinkle no other letter has: `a` may be written twice, and the two need
not be adjacent, so `(?aia:s)` is `/aa`. What each chooses:

| Letter | Meaning here |
| --- | --- |
| `u`, `d` | the dialect's own semantics, which for Perl is Unicode |
| `a` | `\w`, `\d`, `\s`, `\b` and the POSIX classes are ASCII |
| `aa` | the same, and no fold orbit crosses U+0080: `/ai` lets `s` match U+017F and `/aai` does not, while U+00C0 still matches U+00E0 under both |
| `l` | the locale's semantics, which is the C locale's here - see section 6 |

**PCRE2's `a` is finer than Perl's, and is the whole reason this library has
five ASCII bits rather than one.** Perl's `/a` narrows the family; PCRE2
narrows one thing at a time, written as one letter after the `a`. Built
2026-09-24 (WP-46), against pcre2test 10.46 under `utf,ucp`:

| Spelling | Narrows | Option |
| --- | --- | --- |
| `(?aD)` | `\d`, `\D` | `GRX_OPT_ASCII_DIGIT` |
| `(?aS)` | `\s`, `\S` | `GRX_OPT_ASCII_SPACE` |
| `(?aW)` | `\w`, `\W`, and `\b` with them | `GRX_OPT_ASCII_WORD` |
| `(?aP)` | every POSIX class | `GRX_OPT_ASCII_POSIX` |
| `(?aT)` | `[[:digit:]]` and `[[:xdigit:]]` alone | `GRX_OPT_ASCII_POSIX_DIGIT` |
| `(?a)` | all five | all five, which is `GRX_OPT_ASCII_CLASSES` |

Exactly one letter may follow: `(?aDS)` and `(?aTP)` are error 111 there and
an unknown flag here, and two letters are written `(?aD)(?aS)`. The hyphen
belongs in front of the `a` - `(?-aD)` turns `D` back on, `(?a-D)` is error
111 - and `P` carries `T` in both directions: `(?aP)(?-aT)[[:digit:]]` still
refuses U+0661, while `(?aT)(?-aP)[[:digit:]]` takes it. They scope like any
other modifier: `(?aD:\d)` narrows only the group and `(?:(?aD))\d` narrows
nothing outside it.

`\b` moves with `W` because `\b` is defined from `\w`: `(?aW)\bx` matches
"é x" at the "x" where plain `\bx` finds no boundary there. `\h` and `\v`
move with nothing (section 5.9).

**`(?aa)` is not Perl's `/aa`.** It is `a` applied twice - and so is
`(?aaa)` - and it still folds "k" with U+212A. What PCRE2 spells for the
fold half is `(?r)`, in the alphabet table below. The two letters coincide
in spelling and not in meaning, so this could not be reached by way of the
built `/aa`.

The four letters PCRE2 has *not* got - `(?u)`, `(?d)`, `(?l)` and `(?p)` -
are error 111 there and an unknown flag here, which is the same answer.

| Dialect | Alphabet | Notes |
| --- | --- | --- |
| POSIX, GNU | none (API flags `REG_ICASE`, `REG_NEWLINE`) | `GRX_OPT_CASELESS`, `GRX_OPT_MULTILINE` |
| Perl | `msixxnpadlu` | `xx` is extended-more; `n` is no-capture; `a`, `d`, `l`, `u` are the charset modifiers and exclude each other, and `a` twice is `/aa` |
| PCRE2 | `imsxnUJr` and the `(*...)` leading directives | `U` ungreedy, `J` dupnames, `r` caseless-restrict - where PCRE2 keeps what Perl spells `/aa`, and the *fold* half of it alone: `(?r)\d` still takes U+0661 where `/aa` narrows the classes too, because `/aa` is `a` twice and brings `a`'s meaning with it. `(?r)(?i)k` does not match U+212A, still matches "K", and still folds U+00C0 with U+00E0 |
| ECMAScript | `dgimsuvy` | `u` and `v` exclusive; `g`/`y` rejected here |
| Python | `aimsux` | `a` and `u` are one choice written two ways and share an exclusion group; `a` narrows the shorthands *and* the folding (§5.9, §5.8), which perl's `/a` does not; `L` (locale) rejected as unsupported; **no `n`**, and an unscoped `(?i)` may stand only in a run at the very start of the pattern |
| Java | `idmsuxU` (embedded) | `U` is `UNICODE_CHARACTER_CLASS` |
| .NET | `imnsx` | `n` explicit capture. **`RegexOptions.ECMAScript` has no letter**: it is a constructor argument with no `(?E)` spelling, so a caller asks for it here as `GRX_OPT_ASCII_DIGIT | GRX_OPT_ASCII_SPACE | GRX_OPT_ASCII_WORD | GRX_OPT_PREFIX_BACKREFERENCE` - the three shorthands and `\b` narrowing to ASCII, and a numeric escape becoming the longest digit prefix that names an open group. It narrows nothing else: `\p{...}`, the `[a-z-[aeiou]]` subtraction, `\k<n>` and the group *numbering* all answer the same with it and without. .NET's own constructor refuses the option beside `Singleline`, `IgnorePatternWhitespace`, `ExplicitCapture` and `RightToLeft`; this library does not, because .NET accepts the same combinations written inline - `(?s).` matches a newline under the option there - so the refusal is an argument check and not a rule of the language |
| Ruby | `imx` | `m` is dot-all |
| RE2, Rust | `imsU` (Rust adds `u`, `x`, `R`) | `U` ungreedy |
| Tcl | `bceimnpqstwx` | `b` (BRE) and `e` (ERE) switch dialect: rejected here, since the dialect is the caller's choice |
| Vim | none: `\c`, `\C`, `\v`, `\m`, `\M` and `\V` are pattern syntax | `\c` and `\C` decide the *whole* pattern's caseless matching from wherever they stand and are read before parsing; the magic level is a per-position hook answer |
| Emacs | none | `case-fold-search` is `GRX_OPT_CASELESS` |

Default options per dialect: Ruby `MULTILINE`; Rust and Perl and Python
`UTF` (their subjects are Unicode strings); ECMAScript none (the caller adds
`UTF` for `u`); everything else none.

Python's `(?a)` is spelled as `GRX_OPT_ASCII_CLASSES` - a *narrowing* flag -
rather than as the absence of a widening one, and that is not a matter of
taste. Written the other way round, with `UCP` and `UTF` on by default and
`(?a)` clearing them, the shorthands narrowed correctly and `(?a).` stopped
matching a character whole while `(?a)\N{BULLET}` stopped compiling: both of
those key on `UTF`, and `re`'s ASCII mode touches neither. The profile's
`ascii_classes_fold_ascii` carries the other half, which is where Python and
perl's `/a` part company.

### 5.16 Splitting

`grx_regex_split()` divides a subject at every match, and **how it divides is
a per-dialect axis** - `GRX_SplitRule` in the profile, the way §5.5's
capture-reset cell is. Perl splits the way perl does; ECMAScript the way
ECMA-262 does; Python the way `re.split` does. PCRE2, POSIX and GNU define no
split at all, so they take ECMAScript's, which is the library's default
rather than a claim about them.

**Six values, not two.** Python's was the third and Go's and the crate's are
the fourth and fifth - and those two are each other's closest neighbour and
still differ, which is the finding worth stating first. Both drop what the
groups captured, as Java does too; Go and Rust both read `limit` as a count of
*pieces* with the last being the unsplit remainder and zero meaning none,
which is ECMAScript's spelling with perl's remainder and is a fourth reading
again. Where they part is an empty match at either end of the subject: Go
drops the piece and the crate keeps it, so `a*` over "baac" is `["b", "c"]`
there and `["", "b", "c", ""]` here. Six of fifteen probes move.

Go's empty-subject cell is the strangest thing on this page. `Regexp.Split`
answers it from `len(re.expr) > 0` - the length of the pattern's own *source
text* - so `(?:)` over "" is one empty piece and the empty pattern over "" is
none, though the two compile to the same program and no property of that
program can tell them apart. `GRX_Regex::pattern_length` exists for this cell
and for nothing else.

Python's is a genuine third rule and not a blend
either of the others can be bent into: its empty-subject and trailing-field
behaviour is ECMAScript's, its `maxsplit` is perl's - counting splits, not
pieces, and leaving the unsplit remainder as the last field, with zero
meaning no limit rather than no pieces - and *every match separates*, which
neither of the others does. `split("x*", "")` is the shortest question the
function has and the three references answer it three ways:

| | `split("x*", "")` | `split(",", "a,b,c", 1)` | `split("x*", "abc")` |
| --- | --- | --- | --- |
| ECMAScript | `[]` | `["a"]` | `["", "a", "b", "c", ""]` |
| perl | `()` | `("a,b,c")` | `("", "a", "b", "c")` |
| Python | ``['', '']`` | ``['a', 'b,c']`` | ``['', 'a', 'b', 'c', '']`` |
| .NET | ``["", ""]`` | ``["a,b,c"]`` | ``["", "a", "b", "c", ""]`` |

Six hand-written cases agreed with `re` on all of this while 1,848 generated
rows did not; `tools/oracle/split_diff.py --dialect python` is the gate.

Unlike every other axis on this page this one is a fact about a *library
function* rather than about a grammar, which is why the languages below
disagree so widely: nothing in a regular expression says what a split should
do with a trailing empty field.

| Rule | ECMAScript | Perl | Python | Java | .NET | Go | Rust |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Capturing groups appear in the output | yes | yes | yes (`re.split` since 3.7) | no | yes | no | no |
| An empty match where a piece begins | not a separator | not a separator | a separator | a separator except at the subject start | a separator | a separator | a separator |
| A zero-width match at the **start** of the subject | not a separator | not a separator | a separator | not a separator | a separator | **not a separator** | a separator |
| A zero-width match at the end of the subject | not a separator | **a separator** | a separator | a separator | a separator | **not a separator** | a separator |
| An empty subject | one empty piece, or none if the pattern matches empty | none, whatever the pattern | one empty piece, or two if the pattern matches empty | one empty piece | one empty piece, or two if the pattern matches empty | one empty piece, or **none if the pattern's text is empty** | one empty piece, or two if the pattern matches empty |
| Trailing empties | kept | dropped unless a limit was given, and *elements* rather than fields - an unset capture goes too | kept | dropped at zero limit; retained at positive or negative limits | kept | kept | kept |
| `limit` counts | pieces, captures included; 0 yields none | fields, captures not counted; the last is the unsplit remainder; 0 means no limit | splits, not fields; 0 means no limit | fields | pieces, captures included; the last is the unsplit remainder; 0 means no limit | pieces, the last the unsplit remainder, and the *matches* as well; 0 yields none | pieces, the last the unsplit remainder; 0 yields none |

Java's rule is implemented by `grx_regex_split_java()` with a signed
`int32_t` limit. A positive limit caps fields and keeps the unsplit remainder;
zero splits without a cap and removes trailing empty fields; any negative
limit splits without a cap and retains them. Captures never enter the output.
A zero-width match at the beginning does not make a leading empty field, but
one at the end can make a trailing empty field. An empty subject yields one
empty field. `grx_regex_split()` retains its `size_t` ABI: for Java, zero and
`GRX_NPOS` map to the signed zero case, values 1 through `INT32_MAX` are
accepted, and other values return `GRX_ERR_INVALID`.

Split results are spans into UTF-8 input, so their offsets count bytes.
Java's `Pattern.split(String, int)` operates on UTF-16 strings: a Java subject
with a lone surrogate is carried as WTF-8 under `GRX_OPT_WTF8` and refused
without it, and splitting *inside* a surrogate pair may still produce Java
fields with no byte offset at all, because WTF-8 spells a pair as one
four-byte scalar and that scalar has no interior position. The pinned split
comparison counts those cases as interface exclusions.

Two of Perl's cells came from `tools/oracle/split_diff.py` and not from
perlfunc, after the twenty-four probe cases below had agreed with perl
exactly. Both are invisible to a small corpus for the same reason: they show
only when the *other* rules are held out of the way.

- **A zero-width match at the very end is a separator in perl.**
  `split /$/m, "aab", 2` is `("aab", "")` there and `["aab"]` in node, whose
  loop runs while `q < size` and never looks at the end. With no limit perl's
  own trailing-empty drop removes the field again, so the difference is
  visible only with a positive limit.
- **The trailing drop removes elements, not fields.** `split /(,)/, "a,b,,"`
  keeps its final `","`, which reads as "a trailing capture stands" and is
  not the rule - that capture is simply not empty. `split /(a)|(b)/, "xa"`
  settles it: perl answers `"x", "a"`, having dropped the empty field *and*
  the unset capture behind it, where a negative limit gives
  `"x", "a", undef, ""`.

The ECMAScript rule in full, because the second row above is the one that
surprises people: the walk keeps a `piece_start`, and a match whose *end*
equals `piece_start` is skipped rather than ending a piece. That is what
makes `x*` split `"abc"` into three pieces rather than seven, and it is a
rule about the piece boundary rather than about the match - `a*` splitting
`"baac"` yields `b` and `c`, with the `aa` consumed as a separator and the
empty matches at either end of it ignored.

Perl's and Python's cells were **probe** and are now measured, by
`tools/oracle/split_probe.py` against perl 5.44.0 and CPython 3.14.7; the
twenty-four cases and their answers are in
`tests/data/probe/split.md`. Two things came
out of it that reading the documentation would not have given:

- **Perl and ECMAScript agree on the hard row exactly**, not approximately.
  perlfunc states the rule as one about a zero-width match at the *start of
  the string*, which reads like the weaker rule; it is the same rule.
  `(?=b)` on `"abc"`, `(?=,)` on `",a,"`, `,|` on `"a,b"` and `/^/m` on
  `"a\nb\n"` are the same in both. Ask perl for a *negative* limit, which
  turns off its trailing-empty drop, and every case in the report agrees with
  ECMAScript except the empty subject. Two rules, not five.
- **What looked like a third disagreement was the trailing-empty rule wearing
  the empty-match rule's clothes.** `split /b*/, "abb"` yields `a` in perl
  and `a`, `""` in ECMAScript, which reads as a difference about where the
  walk stops; with `-1` perl yields `a`, `""` too. A table built from that
  one example would have recorded the wrong axis, which is exactly what
  section 5.5's capture-reset cell did before it was probed.

Two smaller things the report settles: perl's trailing-empty drop removes
trailing *fields* and leaves a trailing capture standing, so
`split /(,)/, "a,b,,"` keeps its final `","`; and perl's `LIMIT` of 0 means
*no limit* where ECMAScript's `limit` of 0 means no pieces at all - two
functions whose zero means opposite things.

Java's split cells are measured separately against the digest-pinned JDK 25
image in `tests/data/probe/java25.json` and the generated split differential.
The older Perl/Python report did not measure Java. Go's cells in that report
also remain separate from the later pinned Go differential.

Splitting is reachable from every dialect that compiles - ECMAScript, Perl,
PCRE2, and the POSIX and GNU rows - and an earlier version of this section
said it was not, which was true when only ECMAScript had a front end.

**`split /^/` is `split /^/m`.** perlfunc says so, and which patterns it
covers is not what that sentence suggests, so perl was asked rather than
read. Against `"a\nb\nc"`:

| pattern | perl | pattern | perl |
| --- | --- | --- | --- |
| `^` | 3 pieces | `(^)` | 1 piece |
| `(?:^)` | 3 pieces | `^\|x` | 1 piece |
| `(?:(?:^))` | 3 pieces | `\A` | 1 piece |
| `(?i)^` | 3 pieces | `^a` | 2 pieces |

The rule is not about the source text - `(?:^)` and `(?i)^` are different
text and get it, `(^)` is barely different and does not. It is "the pattern
is **nothing but** a `^`", which is a property of what the pattern compiled
to: one line-anchor assertion, group 0's two saves, and the match. A
capturing group adds saves, an alternation adds a split, a literal adds a
char. `\A` is the same *kind* of assertion and is not a line anchor, which
is the distinction `GRX_INST_LINE_ANCHOR` exists for (§5.3). All eight
spellings above agree with perl.

### 5.17 Captures a failed negative lookaround made

| Value | Meaning | Dialects |
| --- | --- | --- |
| `CLEAR` | the writes the body made before failing are discarded | ECMAScript (22.2.2.4), PCRE2, both Vim profiles |
| `KEEP` | they stand | Perl |

A negative lookaround succeeds by having its body fail, and the body may have
captured something on its way to failing. `a(?!(b)c)` against `abd` is the
whole of it: the body matches the `b`, fails on the `c`, and perl 5.44
reports group 1 as `"b"` where pcre2test 10.46 and Node report it unset.
Probed three ways rather than read from one.

**Failure of the negative assertion is a separate question.** If its body
succeeds, the assertion fails, and backtracking Vim preserves the body's
captures into later alternatives while NFA Vim rolls them back. For example,
`\(a\)\@!\|a\1` on `aa` reports 0:2 with group `a` under
`vim-backtrack`, and 0:1 with an empty group result under `vim-nfa`.
This policy must not be inferred from the failed-*body* `CLEAR`/`KEEP` axis
above. Failed negative lookbehind controls do not show this capture leak.

A *positive* lookaround needs no axis. One that succeeded keeps what its body
captured in every dialect, and one that failed takes the whole construct with
it, so there is nothing left to disagree about.

**A conditional's assertion is the same axis reached from the other side**,
and it is the one place a *positive* assertion has the question: `(?(?=A)X|Y)`
does not fail when A fails - it takes the else-branch - so A's writes survive
the construct and the value decides what they are worth. `^(?(?=(a)b)x|a)`
against "ay" reports group 1 as `"a"` in perl 5.44.0 and unset in pcre2test,
which is the same split as `a(?!(b)c)` with the sign moved. So the rule is
stated on the *body*: when a lookaround's body fails, this value says whether
what it wrote stands. This library read it off the sign until 2026-09-22 and
answered the conditional case wrongly for Perl in consequence - the old
lowering carried the rule on a second, inverted copy of the assertion, and
the flag that sets it is keyed on the spelling.

Under `KEEP` the writes still become undo frames, so backtracking past the
whole assertion puts them back; what the value changes is whether the
assertion itself does. What it does *not* settle is what the last write was
when the body's failing part is a loop — see
`tests/data/vectors/known-gaps.txt`, where four records turn on where Perl's
own engine happens to restore an offset rather than on any rule, and are
categorised there as `reference-defect` for that reason. The minimal pair is
`(?!(a){2}$)` and `(?!(aa){2}$)` against "aaa": perl discards the write for
the first and keeps it for the second, which is the width of the repeated
body selecting between repeat opcodes and not a rule a second engine can
follow.

**What `KEEP` keeps here is the last value an iteration *finished* writing.**
The question only arises when the body fails part way through an iteration of
a repeat. A repeat clears its group at the top of every iteration (§5.5), so
at that moment the group holds the clear and no replacement yet, and an
implementation that reports the raw slots answers by where in the iteration
the failure happened - which is a fact about its own lowering, not a rule.
So against "aaa" `(?!(a){2}$)` reports group 1 as 1-2, both iterations having
finished, and `(?!(aa){2}$)` reports 0-2, the first having finished and the
second having died inside its body. Perl answers those two the other way
round, unset and 0-2, and so states no rule; this library answers both by the
one above. Where no repeat is involved the two agree, which is the case §5.17
is really about: `a(?!(b)c)` against "abd" reports group 1 as 1-2 in both.

### 5.18 The POSIX and GNU grammars

Four dialects out of one reader, because what separates them is what they
*have* rather than how anything is spelled. Two axes carry all of it: whether
the grouping operators are written with a backslash (`escaped_specials`), and
which feature bits are set.

|  | `posix-bre` | `posix-ere` | `gnu-bre` | `gnu-ere` |
| --- | --- | --- | --- | --- |
| Group | `\(`…`\)` | `(`…`)` | `\(`…`\)` | `(`…`)` |
| Interval | `\{m,n\}` | `{m,n}` | `\{m,n\}` | `{m,n}` |
| Alternation | none | `|` | `\|` | `|` |
| Backreference | `\1` | none | `\1` | `\1` |
| `\w`, `\b`, `\<`, `` \` `` | none | none | yes | yes |

**glibc's `regcomp` is the GNU pair, not the POSIX pair.** It accepts `\|`,
`\+`, `\?`, `\w`, `\b` and `\<` in a basic RE and `\w` and `\b` in an
extended one. POSIX leaves a backslash before an ordinary character undefined
and GNU defines it, so that is a conforming extension rather than a
disagreement - but it is why the vectors imported from glibc say `gnu-bre`
and `gnu-ere`. The two POSIX rows have a second reference now, and only a
partial one: musl's regex, which shares no code with glibc's, agrees with it
on 420 of Spencer's 463 cases, and those agreements are the `posix-*`
vectors. musl is not strict POSIX either - its basic RE takes the same GNU
operators, and it refuses the collating and equivalence classes POSIX
requires - so what actually *defines* these two rows, refusing `\|` and `\+`
in a basic RE and `\1` in an extended one, is still built from the standard
alone.

Six rules are worth stating, because none of them is what a reader coming
from Perl would guess, and each was asked of glibc rather than reasoned out:

**`.` matches a newline.** POSIX has no dot-all option because dot-all is
what it does; `.` against `"\n"` matches with no flags at all. The spec rows
carry `GRX_OPT_DOTALL` as a default option for exactly this.

**`REG_NEWLINE` is more than one rule.** It makes `^` and `$` line anchors,
*and* takes the newline out of `.` and out of a negated bracket expression.
Only the first is modelled here, as `GRX_OPT_MULTILINE`; the other half is
listed in section 6. The empty run after a final newline **is** a line here -
glibc matches `^$` against `"abc\n"` at offset 4 - where PCRE2 and Perl say
it is not, which is the `caret_after_final_newline` axis.

**There are no escapes inside a bracket expression.** `[\]]` is the class
holding a backslash, followed by a literal `]`; it matches the two characters
`\]` and neither one alone. A `]` that is to be a member is written first
instead, `[]a]`, and a `-` first or last is itself.

**An `*` with nothing to repeat is an asterisk**, in a basic RE: first in the
RE or in a subexpression, after an initial `^` if there is one. `^*a` matches
`"*a"`. An *extended* RE refuses the same three characters outright, which is
the one place the two grammars disagree about what `^*` even is.

**No anchor is a quantifier's target**, and the rule above is about anchors
rather than about `^`. In a basic RE an `*` after any of them is an ordinary
character too: `\>*` against `"a*"` matches 1-2 and `\>**` against `"a**"`
matches 1-3, which is a literal asterisk and then a quantifier over it. An
extended RE refuses a quantifier on any anchor, `\<*` and `\b*` exactly as
`^*`, and an interval is refused in both grammars because an interval is
never made ordinary. A *group* holding an anchor is an ordinary target and
stays one, so `\(\<\)*` is fine. The one place this departs from glibc is
the basic RE's `\<\?` and `\>\+`, which it compiles into a pattern that
can never match; section 6 says why that is not followed.

**A quantifier may be quantified**, and the two grammars differ about which.
An extended RE stacks them freely - `a**` is `(a*)*`, `a{2}{3}` is thirty-six
characters' worth of `a`, and `a*?` is `(a*)?` rather than a lazy repeat,
there being no lazy repeat in POSIX. A basic RE accepts only `\+` and `\?`
as the second: `a*\?` and `a*\+` match, while `a**`, `a\+*`, `a*\{1\}`
and `a\{1\}\{1\}` are all refused.

And one that is neither grammar's fault. **An unmatched `)` is an ordinary
character.** Spencer's own corpus calls it out - *"gag me with a right
parenthesis -- 1003.2 goofed here"* - and glibc matches `"a)"` with `a)` in
both. A basic RE's `\)` is still an operator, so an unmatched one is still
an error; the two questions are about two spellings.

### 5.19 What `\<` and `\>` compare

| Dialect | Rule |
| --- | --- |
| GNU, POSIX | the word set's two halves: a word character on one side of the position and not on the other |
| Vim | the *character class* changes across the position, and the class on the word side is a keyword class |

GNU's two assertions are `\b` split in half, and this library carried them
that way for every dialect that has them. Vim's are not. It sorts every code
point into one of **nine** classes - blank, punctuation, keyword, emoji, and
one each for Braille, Hiragana, Katakana, the CJK ideographs and the Hangul
syllables - and `\<` and `\>` hold where the class *changes*. So `\>` holds
between U+65E5 and "x" there, though both are 'iskeyword' characters and no
word set can see a boundary between them at all.

The two rules agree wherever a word meets something that is not a word,
which is why this survived a differential of a million rows: the union of
the classes from the keyword class up is exactly the keyword set - both
enumerated against vim 9.2, independently, and both 1,108,570 code points.
What the class rule moves is only a boundary *between* two word characters.

The table is `src/unicode/vim_class.c`, measured with `charclass()` over all
1,114,112 code points, and it is vim's data rather than Unicode's in the
same way `src/unicode/display.c` is: 356 ranges of exception to a default of
"keyword character". A unit test puts every code point to `\k` and to the
table and requires the two to agree, because the boundary is only as right
as the two measurements of one option are consistent - and on the vim 9.2
raise it earned that, failing on the 48 code points whose class had moved
while `\k` had not.

### 5.20 What a composing character is

The Vim profiles use Vim's composing set: the zero-cell column of
`src/unicode/display.c`, 2,033 code points, independently measured with
`strchars(s, 1)` over every code point. Other dialects match one code point
at a time and can begin or end between a base and a mark.

The measured Vim engines have different atom policies:

| Atom on `a` U+0301 | Backtracking reference | NFA reference |
| --- | --- | --- |
| Plain literal `a` alone | No match | No match |
| Collection `[ab]`, range `[a-z]`, POSIX `[[:alpha:]]` | Base only, 0:1 | Whole cluster, 0:3 |
| Ordinary named class `\w`, dot `.` | Whole cluster, 0:3 | Whole cluster, 0:3 |
| Literal under `\Z`, such as `\Za` | Base only, 0:1 | Whole cluster, 0:3 |

The backtracking literal rejects an unmatched composing suffix even when a
later atom could consume it: `a.` on `a` U+0301 `b` fails there, while the
NFA reference reports 0:3. A backtracking collection steps over the base and
can leave its marks for the next atom: `[ab].` reports 0:3, while NFA reports
0:4. These are independent of lookbehind candidate selection.

For underscore classes, the supplied LF path retains its lexical origin.
On LF U+0301, `\_d` reports 0:3 in backtracking and 0:1 in NFA. With a following
`b`, both consume through the mark and `b`, but the NFA class capture remains
LF. Added collection LF paths have separate physical and reporting boundaries;
for example `\(\_[^x]\).` can capture LF plus its mark while the continuation
starts at the mark. Explicit LF collections, ordinary named classes and added
LF branches keep their independently measured policies.

Marks may begin an atom or appear inside a collection. Backtracking marked
literals require the written order and duplicate marks; NFA marked literals
require presence and absorb the cluster. Collection policies depend on the
first marked member and its lexical origin. Standalone marks and marks after
a dot differ from marks fused with a literal; quantifying a mark can change
which lexical atom owns it. These distinctions survive parsing and lowering.

Concurrent NFA scalar literal frontiers affect competing cluster consumers,
including later continuations and search origins. On `a` U+0301 `b`, `[ab]`
alone reports 0:3, `a\|[ab]` reports 3:4, and `b\|[ab]` reports 0:3. Physical
consumption and capture reporting can differ according to path priority.
Assertions isolate this interaction within their BODY. Forward lookbehind
discovers candidate frontiers across the invocation; atomic entries retain
frontiers within their owning attempt. Queries retain actual capture and
pending-assertion read context and use the ordinary execution limits.
Collection member kind remains lexical: a range followed by literal composing
marks keeps its range predicate and ignores those marks as members; numeric
mark escapes remain scalar members. Marks following named/POSIX predicates
also remain scalar members. Thus `[a-ź]` and `[[:alpha:]́]` accept both plain
and marked letters: the backtracking profile reports the base scalar, while
NFA includes the full subject cluster. A leading standalone mark is admitted
by the named-plus-mark collection, but not by the range-plus-literal-mark
collection. Degenerate ranges retain their range spelling policy, and named
predicates expanded to scalar/range items retain their named origin.

Programs requiring these prefix queries advertise backtracking eligibility;
explicit linear engines refuse them.

Backtracking `\Z` first commits an exact lexical literal run when it matches.
If that run itself fails, its fallback ignores written marks and carries
subject marks between its bases. Failure of a later group or anchor cannot
retry an already successful exact run. Numeric escapes, groups and markers
split lexical runs. `\Z` sets `GRX_OPT_IGNORE_COMBINING` for the whole pattern;
like `\c`, it is a directive rather than a quantifiable atom.

Case folding preserves the lexical atom/run distinctions. In the backtracking
profile, a caseless exact run must finish its last composing cluster. Its
`\Z` fallback consumes the final cluster and compares later bases casefully;
a one-base fallback compares that base casefully too. In the NFA profile,
an explicitly marked base is caseful even under `\c`, including when `\Z`
ignores the written marks. Unmarked bases retain the effective case policy.

The backtracking optional-mark candidate check selects its required lexical
run using original UTF-8 lengths, later ties and numeric/group barriers.
Standalone composing atoms do not start these required runs. Caseless exact
feasibility tests the first written cluster; if it fails under `\Z`, the
mark-ignoring fallback compares bases within the selected run's original byte
bound, counting complete target clusters. Caseful exact feasibility tests the
whole run. Both scalar comparisons and scans
are charged to the ordinary step budget. A raw byte comparison is used only
when neither policy changes character equality.

Simple backtracking named-class repeats test a composing cluster's final
scalar and consume the cluster once. Simple explicit-LF collection repeats
consume scalar LF; grouping the atom preserves the ordinary atom policy.
Marks written on collection members are ignored by simple counted/star
collection repeats; shorthand optional and grouped repeats preserve their
ordinary atom ownership. Numeric standalone marks under `\Z` consume the
remaining composing suffix. These choices are parser and IR policy, without runtime dialect
identity checks.

### 5.21 What a subroutine call gives back

A call - `(?R)`, `(?1)`, `(?-1)`, `(?&name)`, and the recursion conditions
that go with them - is **not atomic** in either reference, so backtracking
goes back into it and tries another way through.

This was a profile axis once, on the strength of pcre2pattern's "a
recursive call is treated as an atomic group". pcre2test 10.46 does not
behave that way, and neither does perl 5.44.0:

| Pattern | Subject | perl | pcre2test | Here |
| --- | --- | --- | --- | --- |
| `^(a\|ab)(?1)b$` | "aabb" | 0-4 | 0-4 | 0-4 |
| `^(a\|ab)(?-1)b$` | "aabb" | 0-4 | 0-4 | 0-4 |
| `^((a\|ab)(?2)b)$` | "aabb" | 0-4 | 0-4 | 0-4 |
| `aa$\|a(?R)a\|a` | "aaa" | 0-3 | 0-3 | 0-3 |

Each of those needs the call's *second* alternative after its first led
nowhere, which an atomic call cannot give. The axis was removed rather than
set to zero: a value no dialect takes is a path no test can reach. Found by
seed 905 of `make check-oracle-soak`, where `(a\|ab)*(a\|b(?1))a` over
"ababaaa" was 0-6 here and 0-5 in both references.

What a call *does* keep is its captures: pcre2pattern's rule that the
values a call set are restored to what they were before it, so
`^(a|b)(?1)$` over "ab" reports group one as "a" and not "b".

**A call carries its own direction, not its definition's.** A subroutine
block's instructions step the way the group they were generated from does,
and a group written inside a reverse lookbehind has a backwards definition.
`(*naplb:(a))(?1)` over "aa" is 1-2 in pcre2test, and was 1-1 here until
2026-09-24 - the call matching nothing and leaving group one holding a span
outside the match - because the one block it had ran backwards. It is now a
block per (group, definition, direction), the same subtree laid out twice,
and the cost is the copy.

The copy is an exclusive-or applied on the way down rather than a rewrite of
the direction flags, and that is the part the flags alone cannot express: a
lookaround written *inside* the called group sets its body's direction
absolutely and must keep it while everything around it turns over.
`(x(?=y))(*naplb:(?1))` over "xy" is 0-1 in pcre2test, and the `(?=y)` there
is inside a block laid out backwards and still looks ahead. Lookarounds are
the only construct that sets a direction absolutely, so they are the only
place the flip is cleared.

One group may be called both ways in one pattern - `(*naplb:(a)(?1))(?1)`,
2-3 in pcre2test, where the inner call runs backwards and the outer one
forwards - which is why the direction is part of the key and not a property
of the group.

## 6. Deviations

Every place this library knowingly differs from the implementation a
dialect names. A deviation has a reason and, where it is a restriction, a
diagnostic. This list is the one that §4's answer 3 refers to; it is meant
to be complete for every implemented dialect.

**Three rows record something that is not a difference**, and they are kept
because each is a question a reader of this page will ask: `(*BSR_ANYCRLF)`
and its pair say "built", because they were unbuilt once; what an extended
class ignores says "and is followed", because the two references differ
from *each other* and each is followed exactly; and PCRE2's `(?{ })` says
what that spelling does in the dialect that has no such construct, beside
the row for the dialect that does. A row is a deviation unless its reason
says otherwise. `~` used to be a fourth and was simply wrong: vim answers
"E33" in the only state a library is ever in, so refusing it is vim's own
answer.

| Dialect | Deviation | Reason | Reported as |
| --- | --- | --- | --- |
| all | Offsets are byte offsets; byte-mode inputs need not be UTF-8 | [design.md](design.md) §2 | - |
| Java | JDK `Pattern.LITERAL` and `Pattern.CANON_EQ` cases are excluded from the Java match differential, not counted as passes | The Java differential has no checked C flag mapping for these modes. The generic `GRX_OPT_LITERAL` exists, but has not been established as a complete JDK `Pattern.LITERAL` equivalent; there is no `CANON_EQ` option | Excluded from the published comparison |
| Java | Five `Matcher.region()` `region-first` rows with anchoring or transparent bounds are excluded from the search differential, not counted as passes | This API's `begin` only restricts where a match starts; it does not rebase `^` or hide prior text from lookbehind. Its `end` is the effective subject end and cannot model every Java anchoring/transparent-bounds combination. The excluded `^a`, `(?<=b)a` and `a$` identities are pinned in `tools/oracle/java_search_diff.py` | Excluded from the published comparison |
| Java | An unpaired UTF-16 surrogate needs `GRX_OPT_WTF8`; without it a subject is `GRX_ERR_INVALID` and a pattern `GRX_DIAG_INVALID_UTF8_IN_PATTERN` | **The JDK answers these rather than refusing them**: a lone surrogate is an ordinary `char` to `Matcher`, and of the 101 cases in the JDK's own corpus that carry one, 62 match there and 39 do not, none an error. With the option this library agrees on every pinned answer - `.` takes one as a single position of three bytes and a pair as one of four, `\p{Cs}` matches, `\p{Cn}`, `\w` and `\p{L}` do not, and `[^a]`, `\W`, `[\uD800]` and a range spanning the block do. **WTF-8 and not CESU-8**: a pair must be the four-byte scalar, and a high surrogate immediately followed by a low one is refused, because taking it would make `.` match half a character. Off by default, so nothing changes for a caller who does not ask; `GRX_ERR_UNSUPPORTED` for a dialect whose reference has no unpaired surrogates, which is every one outside the UTF-16 family | `GRX_OPT_WTF8`; refused by default, and the split-pair oracle cases stay excluded |
| Java | ~~A `{` that follows an atom and does not open a valid quantifier is a literal brace here and a syntax error in the JDK; a leading `{3}` is refused here~~ **Built 2026-10-20** | It read as two halves of one rule the parser did not have, and it is one rule: **an unescaped `{` outside a class always begins a counted closure in the JDK**, and a closure with no atom to its left is accepted and dropped. Measured on JDK 25 over 61 pinned cases: `a{^InGreek}`, `a{foo}`, `a{`, `a{}`, `a{,3}`, `a{ 1}` - no space inside a closure, where perl allows it - `a{-1}`, `a{1`, `a{1,` and `a{1,2,3}` are each a PatternSyntaxException, as are `{foo}`, `{`, `{}` and `{,3}`; while `{3}` matches the empty string, `{3}a` matches just the "a", `a{3}{4}` matches **three** rather than twelve and `x{2}{3}` two rather than six, so the second closure is dropped and not nested. `a{3}*` is still "Dangling meta character" and `a{3}+`/`a{3}?` are the possessive and lazy suffixes. `\b{3}` is a closure on the boundary where perl answers "'3' is an unknown bound type"; `\b{g}` is the grapheme bound in both. The brace is a literal only where it cannot be an operator: `[{3}]`, `\{3}` and `\Q{3}\E`. Implemented as a repeat of an empty node rather than as a rule imitating the reference, and `GRX_SyntaxSpec::brace_quantifier_after_quantifier_ignored` carries the one case where nesting would be observable | implemented; the JDK corpus is **860/860** with no case excluded |
| Java | `\b{g}` matches an empty subject; `\B{g}` is refused | Both measured on JDK 25 against perl 5.44, and the two split only on the empty subject. UAX #29 breaks at the start of text and at the end of text and does not say which applies when they are the same offset: `\b{g}` against "" is 0-0 in the JDK and no match in perl, so `grx_unicode_break_at()` keeps perl's answer as its published contract and `GRX_PROGRAM_EMPTY_IS_BOUNDARY` overrides it for this dialect at one call site. Everywhere else the two agree, CRLF as one cluster included. The refusal of `\B{g}` is the JDK's too, and its *message* is what says so - "Illegal repetition" rather than an unknown bound type, so `\B` is the plain non-boundary and the `{g}` after it went to the counted-closure reader; `\B{3}` compiles there, which is the other half. Java's bound-type alphabet is the one name `g`, so `\b{gcb}`, `\b{wb}` and the rest are refused as well | implemented; 19 pinned cases in the `grapheme-bound` area |
| Java | Java's POSIX classes are US-ASCII without `U` and their Unicode equivalents with it | `\p{Digit}` is `[0-9]`, not `\p{Nd}`, until UNICODE_CHARACTER_CLASS. They resolve to the same sets as `[[:digit:]]` and widen by the same rule. Until 2026-10-20 twelve of the fifteen were refused outright and three - `Digit`, `Punct`, `Cntrl` - resolved as Unicode properties, so they compiled and matched U+0660, U+2010 and U+0085 where the JDK matches none; `tools/corpus/import_jdk_tests.py` is what found it | implemented; no deviation remains |
| all | `{m,n}` bounds above `max_repeat_count`, the lower as much as the upper, and expansions above `max_program_size`, are refused. A count of 2^32-1 or more is refused even where the limit is zero, except under `GRX_OPT_UTF16` | bounded compile time; a count is never cut to its low bits or reread as literal text | `GRX_ERR_LIMIT`, or the dialect's own `GRX_ERR_SYNTAX` where its reference has a cap |
| all | No locale; POSIX classes and case folding are C-locale ASCII or Unicode, never `LC_CTYPE` | [unicode.md](unicode.md) §7 | - |
| .NET | `System.Text.RegularExpressions` matches over UTF-16 code units with **no code-point mode**, so three things will differ for a subject holding a character above U+FFFF: a match boundary can fall inside one, `Split` and `Replace` can lose or duplicate one, and `\p{...}` cannot match one at all | Measured on the pinned .NET 10.0.13 through `tools/oracle/dotnet_probe.py`, whose `unit` area is the 23 rows this cell summarises and `tests/data/probe/dotnet.json` the pinned answers. **Boundaries:** `.`, `[\s\S]`, `[^x]`, `(?=.)`, `(?<=.)`, the empty-match advance and anything with a `*` each report a position inside a surrogate pair; `\B` does and **`\b` does not**, its positions over `"0"` + an astral character + `"B"` being 0, 1, 5 and 6; two units taken together (`..`, `.{2}`, `^..$`) give a clean `[0,4]`, so the rule is one unit at a time rather than anything about the pair. **Data:** `Split` on `.` over an astral character returns three empty pieces, the halves gone with no error, and `Replace` of `.` with `"X"` gives `"XX"`, the character replaced twice - so this is not only an offset nobody reads. **Properties:** `\p{So}` matches U+2600 and not U+1F600, and `\p{L}` and `\p{Lu}` both decline U+10400, DESERET CAPITAL LETTER LONG I, an unambiguous `Lu`; `\p{Cs}\p{Cs}` matches the pair. The engine never sees the code point, and a surrogate's category is `Cs`. Java answers the same three questions with a match, which is what says this is .NET's rule and not the UTF-16 family's. **The first two are WP-49's**: a caller-set option letting a boundary fall inside a character, which Java's `find()` advance, ECMAScript's `\B` position and PCRE2's `\C` need as well. **The third is not**, and no work package has it: making `\p{L}` fail on U+10400 means the class machinery reading code units, which is [design.md](design.md) §2's "UTF-16 or UTF-32 subjects" non-goal itself | `GRX_ERR_UNSUPPORTED` for the dialect today; when it is built, exact on BMP subjects and these three differences above U+FFFF, with the astral `\p{...}` rows excluded from the published comparison and counted |
| ECMAScript | An unpaired UTF-16 surrogate needs `GRX_OPT_WTF8`; without it a subject is `GRX_ERR_INVALID` | A JavaScript string is UTF-16 and V8 matches over one as ordinary text, so this is the same deviation as Java's above and the same option answers it. Measured on the pinned node 24.21.0 / V8 13.6 through `tools/oracle/node_runner.py`, in UTF-16 code units converted to bytes: under `u`, `.` is one character of three bytes against a lone surrogate and one of four against a pair, `\p{Cs}`, `\p{C}`, `\p{Any}`, `\W`, `[^a]`, `[\uD800]` and `[\uD7FF-\uE000]` match it, `\w` and `\p{L}` do not, and `^..$` against a pair is no match because a pair is one code point - the same table the JDK gives, which is the argument for one option across the UTF-16 dialects rather than one per dialect. Under `u` only: without it ECMA-262 counts code units and `/./` matches half a pair, which is §6.1's deviation and not something an encoding can reconcile, and `GRX_OPT_WTF8` requires `GRX_OPT_UTF` | `GRX_OPT_WTF8`; refused by default |
| ECMAScript | V8's regexp interpreter and its compiled code disagree, and this library is the interpreter's | `/(?:(?=a)a)*\B../u` over "\nabc" from offset 1 is 1-4 on the first execution in a fresh Node process and **no match** on every execution after it, so the answer depends on how many times the pattern has run. `--regexp-interpret-all` gives 1-4 always and `--no-regexp-tier-up` gives no match always, which places the disagreement in V8's optimizing compiler. 1-4 is right: pcre2test 10.46 and perl 5.40.1 both give it, and it is what ordered alternation requires - the same pattern's first alternative alone matches 1-4 there too. Found at seed 4009 of the replacement soak; the oracle now runs with the interpreter, because a reference whose answer moves with the execution count cannot settle anything. Fixed in a later V8 and not in this one: the same reproducer run 200 times in Chrome 153.0.8010.36 is 1-4 every time. Present in V8 12.4.254.21, which is what Node 22 carried; **gone in V8 13.6.233.17, which is the pin since 2026-09-25** - the same reproducer is 1-4 forty times out of forty there without the flag, and on V8 14.1 too, so the boundary is now measured from both sides. No public report matching it was found, so which change fixed it is still unknown. The flag stays: `check-oracle-determinism` asserts the answer is 1-4 rather than merely stable, so it remains a live assertion about whichever V8 is pinned. `tools/corpus/VERSIONS` and `tools/oracle/node_runner.py` | - |
| ECMAScript | ~~RegExp Modifiers are not built~~ **Built 2026-09-26** | Stage 4, shipped in V8 12.5, and this library reported `GRX_DIAG_INVALID_GROUP_SYNTAX` until the node pin moved to V8 13.6 and made the gap visible - the gate had been green over a construct neither side had. The 122 rows are compared now, and `syntax_diff.py`'s "construct this library has not built" bucket, which held them and the 12 duplicate-name rows, is gone: what took its place counts the one family V8 accepts and this library refuses, above. Section 8.5 states the rules | - |
| ECMAScript | V8 13.6 accepted a duplicate group name that one match then filled twice; V8 14.6 refuses it, as this library does | The rule ES2025 states is that a name may be reused only where "it's impossible for a single match to actually use the same name multiple times". `(?<n>a)(?:b|(?<n>c))` was accepted by V8 13.6 and over "ac" it filled both - group 1 `"a"`, group 2 `"c"`, `groups.n` `"c"` - which is a single match using the name twice; V8 14.6 refuses it, as this library does. It is positional rather than a rule: `(?:b|(?<n>c))(?<n>a)`, the same pattern with its halves swapped, is refused there, and so is `(?<n>a)(?:(?<n>b))`, which differs only in that the second occurrence stands in the *first* alternative. This library implements the stated rule, so it refuses the family and answers `GRX_ERR_SYNTAX` with `GRX_DIAG_DUPLICATE_GROUP_NAME`. `tools/oracle/syntax_diff.py` re-asks node every run whether the defect is still there and counts the rows in a bucket of its own; if a later V8 fixes it the bucket must be empty and the gate says so. 32 rows of `check-oracle-syntax` | `GRX_ERR_SYNTAX` |
| ECMAScript | Repeat counts are limited (the grammar admits 2^53 - 1) | as above. Not under `GRX_OPT_UTF16`, where any count compiles when `max_repeat_count` is zero ([design.md](design.md) section 5) | `GRX_ERR_LIMIT`; none with `GRX_OPT_UTF16` and no limit |
| ECMAScript | **The subject is code points, not UTF-16 code units, in *both* modes** | see below | none with `GRX_OPT_UTF16`, for which this row is not true |
| ECMAScript | A match cannot begin or end between the halves of a surrogate pair, with or without `GRX_OPT_WTF8` | as above, and the option does not reach it: WTF-8 spells a pair as one four-byte scalar, so there is no byte offset between its halves to report. CESU-8, which would give one, is refused - taking it would let `.` match half a character | - |
| ECMAScript | **The pattern source is code points too**, so a literal astral character written in it is one atom without `u` and not two | ECMA-262's source is UTF-16 code units, so without `u` or `v` a fish written into the pattern is a high surrogate followed by a low one and every postfix operator takes the low half alone. In Node 22.23 `/\u{1F41F}+/` over two fish is 0-2, `/[\u{1F41F}]/` is a class of *two* code units and matches one of them, and `/\u{1F41F}{2}/` is no match; here each is the whole character, 0-8, 0-4 and 0-8. It shows in the accept-or-reject half as a class range: `[\uDC1F-\u{1F41F}]` is DC1F to D83D there, descending, and "Range out of order in character class", where here it is DC1F to 1F41F and ascending. The escaped spelling `[\uDC1F-\uD83D\uDC1F]` is two units on both sides and both refuse it, which is what says this is the source and not the range rule. `v` mode reads the source as code points in both, so it is `u`-less patterns only. `tools/oracle/syntax_diff.py` counts these rows, and asks rather than assumes: it puts a BMP character where the astral one stood and keeps the row only if Node then accepts it | none with `GRX_OPT_UTF16`, for which this row is not true |
| Perl | `(?{ })`, `(??{ })` | code execution | `GRX_ERR_UNSUPPORTED` |
| Perl | A replacement's double-quotish escapes other than the case operators are the bare letter | perl's replacement is an interpolated string, so `\t` is a tab, `\e` is U+001B and `\x41` is "A" there; `GRX_TMPL_BACKSLASH_ESCAPE` reads each as the letter, which is what gives `\$` and `\\` their meaning. `\Uab\ecd` is "AB" U+001B "CD" in perl and "ABECD" here - the `\e` became an "e" that the `\U` run then upper-cased. A **gap** rather than a deviation: there is no argument for not having it, and the six case operators were built first because they are what §5.11 had listed as absent. In `replace_diff.py`'s perl vocabulary and counted there, so the number is printed rather than the shape being missing | - |
| PCRE2 | `\C`, one *code unit* | The only construct in this dialect that pcre2test accepts and this library refuses, and it was in no generator and on no page until 2026-09-26 - so the gap was invisible rather than counted. What it costs to build is the reason: under `u` over "é" pcre2test matches **0:1**, half a character, and this library's spans are byte offsets into UTF-8 where a match may not end inside a character ([design.md](design.md) §2). perl agrees with the refusal for its own reason - `\C` is "no longer supported in regex" there since 5.24 - so the construct is PCRE2's alone. `tools/oracle/perl_diff.py` carries `\C`, `a\Cb` and `\C+` and counts the rows: 5,760 of one seed, in the "this library does not implement" column rather than as disagreements | `GRX_ERR_UNSUPPORTED` |
| Perl | An escape perl does not recognise is refused here, where perl passes the letter through with a warning | Measured against perl 5.44 over the whole alphabet in both contexts: of 129 spellings it accepts 75 silently, refuses 5, and **warns on 49** - "Unrecognized escape \\i passed through in regex". Eleven bare letters are in that set (`\\i`, `\\j`, `\\m`, `\\q`, `\\y`, `\\I`, `\\J`, `\\M`, `\\O`, `\\T`, `\\Y`) and twenty-five are the in-class forms of letters that are constructs outside one, such as `[\\A]` and `[\\K]`. perl's own diagnostic calls them unrecognised, so this is not a construct it has and this library lacks - it is a deprecation this library declines to inherit, and refusing is the direction that cannot silently change what a pattern means. The thirteen remaining warned spellings are the case operators and `\\Q...\\E`, which the row below explains: perl warns about those only because a pattern arriving as *text* never went through its tokeniser. **Not swept before 2026-10-21**, and nothing here accepts a spelling perl refuses. | `GRX_ERR_SYNTAX` |
| Perl | `\x` with no digit is NUL, as perl reads it; PCRE2 and Python refuse it | perl reads every degenerate spelling as U+0000 - `\x`, `a\x`, `\xg`, `\x{}` and `\x{_}` - the last two with a warning this library has no channel for, where pcre2test 10.46 answers "digits missing after \x" to all of them and `re` says "incomplete escape". **This library refused all five everywhere until 2026-09-26**, which was pcre2's answer applied to perl as well, and it contradicted `read_hex()`'s own docstring. Measured a spelling at a time against perl 5.44.0. Not a deviation in either direction now: each dialect answers its own reference | - |
| Perl | ~~`\N{name}` resolves against UCD 17.0.0, so a name Perl's UCD 15.0.0 does not carry works here and not there~~ **Retired 2026-09-25**: the pin moved to perl 5.44.0, which carries UCD 17.0.0 exactly | The skew was real and is gone rather than resolved: over a 2,531-name differential the two had agreed everywhere they shared a Unicode version, with 196 of 204 disagreements naming characters perl had not been told about, 8 `NameAliases.txt` corrections newer than its tables, and **none** a name perl resolved and this library did not. `tools/corpus/make_name_vectors.py` reports `0 skipped as UCD version skew` now, where it skipped before | - |
| PCRE2 | `(?{ })` is not a construct it has at all | pcre2test: "unrecognized character after (? or (?-" | `GRX_ERR_SYNTAX` |
| Perl | `(?[ ])` accepts one unmatched `)` after a complete operand; this does not | `(?[ [a]) ])` compiles in perl 5.44.0 and is an error in pcre2test. Perl refuses two of them, a leading one, and an unmatched `(` - so it is one stray close parenthesis and no more, which is an off-by-one in its accounting rather than a rule to follow. Everything else about the two grammars is the same, which is not what this row used to say: it claimed Perl's "nests and takes different operands", and perl refuses a textual `(?[ (?[ [a] ]) ])` - what it nests is an *interpolated* `qr//`, which a pattern arriving as text cannot be. Compared over 13,440 generated rows | `GRX_ERR_SYNTAX` |
| Perl, PCRE2 | What an extended class **ignores** differs, and is followed | Perl skips all of `Pattern_White_Space` - all eleven code points probed - and takes `#` comments to the next **line feed**, which CR, VT and U+2028 do not end; pcre2test refuses a literal newline inside `(?[ ])` with error 216 and refuses `#` outright. U+00A0 is ignored by neither, which is the case that says the rule is the property and not a notion of "space" | - |
| Perl | Where a failed negative lookaround's body stopped *part way through an iteration*, the group reports the last value an iteration **finished** | §5.17 is followed as written - Perl keeps, ECMAScript and PCRE2 discard - but "what the body last wrote" is only well defined if the body failed between iterations, and Perl states no rule for the rest: it decides on the width of the repeated body, answering `(?!(a){2}$)` and `(?!(aa){2}$)` against "aaa" as unset and 0-2. The rule here answers them 1-2 and 0-2, so the two agree wherever Perl is self-consistent and differ on the narrow case where it is not | - |
| Perl | A match may not begin before the start of the window, so a `\G` written anywhere but first cannot reach behind it | `\G` holds where the previous match ended, and perl leaves the *start of the scan* alone when the assertion is not the first thing in the pattern: with `pos()` at 2, `a{0,2}?\G(?\|(a)\|(b))\1` over \"aaaa\" is 0-4 there - the `a{0,2}?` consuming the two characters the previous iteration already returned - and `ab\Gc` over \"abc\" is 0-3. PCRE2 answers the first 2-4 under `,global` and the same with an explicit `offset=2`, because a match may not begin before the offset it was given, and this library is PCRE2's: `grx_regex_search_ex` is told where the search begins and a span before it is outside what was asked for. The assertion itself is the same in all three - a pattern whose `\G` leads it answers alike - so what differs is where a match is allowed to start. It costs perl matches this library never reports, not merely earlier starts, and the effect compounds: each match perl reaches back for leaves `pos()` somewhere this library's scan never stood, so the next reach-back begins from there. `\w\Ga|b` over "ababaaa" is 1-2 and 3-4 here and in pcre2test under `,global`, and perl reports 1-2, 1-3, 3-4, 3-5, 4-6, 5-7. `tools/oracle/iterate_diff.py` counts these rows | - |
| Perl | `\Q...\E` quotes, as it does in PCRE2; in perl it is interpolation and a pattern arriving as text has an unknown escape there | perl does the quoting when the *source* is tokenised, so a pattern that reaches the engine in a variable never went through it and `\Q` is an unrecognized escape - passed through as the letter, with a warning. `\Qa.b\E` in a variable matches \"QaXbE\" there and not \"a.b\"; `[\Qa-z\E]` is `[Qa-zE]`, matching \"Q\" and \"b\" and not \"-\"; and `[a-\Qz\E]` is the reversed range a-Q, which perl calls \"Invalid [] range\". pcre2test, which reads its pattern as source, quotes it and matches \"a.b\" alone. A C API has only the text, so following perl would make `\Q` mean the letter Q and silently change every pattern that uses the construct; the feature table's QUOTING row has said Perl has it since it was written. `tools/oracle/perl_diff.py` generates these rows and checks each one against perl's *own* reading - this library's answer to the pattern with `\Q` and `\E` replaced by their letters - rather than excluding them by spelling, so a defect inside a quoted run is still reported. 615 rows of one seed | - |
| PCRE2 | A script run may mix Han with **two** of Hiragana/Katakana, Hangul and Bopomofo | pcre2 10.46 accepts the mixture its own manual denies. pcre2unicode says a run may hold "a mixture of Hiragana, Katakana, and Han, or a mixture of Hangul and Han, or a mixture of Bopomofo and Han, but not, for example, a mixture of Hangul and Bopomofo and Han", and pcre2test matches that last one. All twenty two- and three-way combinations of U+6F22, U+304B, U+30AB, U+D55C and U+3105 were put to both references: they agree on fourteen - including `Hiragana+Hangul`, which both refuse, so it is not that Han lets anything through - and differ on exactly the six that mix two families. perl 5.44.0 refuses all six, which is UTS #39 section 5.1, and so does this library | - |
| Perl | An unassigned code point may not join a script run; perl admits it | perl gives U+E0000 `\p{Cn}` and `\p{Script_Extensions=Unknown}`, and `^(*sr:.+)$` still matches "0" followed by it - and "0" followed by U+0378, so it is every unassigned code point and not one block. Both references match an unassigned code point *alone*, a run of one being trivially a run; the deviation is letting it join anything. UTS #39 section 5.1 reads the run's Script_Extensions and `Unknown` shares nothing with `Common`, which is why pcre2test 10.46 refuses all of them and so does this library. Six rows of `check-oracle-script-runs`, which carries the shape and fails on a row that sides with pcre2 and is not it. **Found by giving that bucket a shape**: while perl carried UCD 15.0.0 the bucket held 719 rows of genuine version skew and one sentence covered all of them, and the raise to 5.44.0 left these six behind it | - |
| PCRE2, Perl | `\C`, one code unit | the subject here is code points, and a construct that can land inside a character has no honest approximation | `GRX_ERR_UNSUPPORTED` |
| PCRE2 | `(*BSR_ANYCRLF)`, `(*BSR_UNICODE)` | built: `\R` is an alternation the parser writes and a directive may only lead the pattern, so the flag is set before the `\R` it governs. `(*BSR_ANYCRLF)\R` refuses a vertical tab and plain `\R` takes one, in pcre2test and here | - |
| PCRE2 | `(*LIMIT_MATCH=n)` and kin are applied in this library's units, not PCRE2's | the directive is honoured - §7.1 below - but `(*LIMIT_MATCH=n)` lands on `max_steps` and PCRE2's match limit counts calls to its internal match function, so the same `n` buys a different amount of work in each. A pattern that asks for a limit gets one, and the *number* is not portable | `GRX_ERR_LIMIT` |
| PCRE2 | A limit directive whose number does not fit a `size_t` is refused | pcre2test answers error 160, "(*VERB) not recognized or malformed", for `(*LIMIT_MATCH=4294967294)`, because its counter is 32 bits wide. This library's ceiling is its own and far higher, so the two disagree only between 2^32 and 2^64; what they share is refusing an unrepresentable request rather than turning it into another number | `GRX_ERR_SYNTAX` |
| PCRE2 | `(?(VERSION>=n.n))` is answered against 10.46 | this library emulates that version rather than being it. PCRE2's alone: perl answers "Unknown switch condition (?(...))" for every spelling, asking about its own version with `$]` outside the pattern | - |
| POSIX, GNU | Without `REG_NEWLINE`, `^` is the start of the subject and `$` its end, wherever in the pattern they stand | glibc answers the same question two ways. `^b` against "a\nb" is **nomatch** there, so `^` is not a line anchor for a search - but `.*^b` against the same subject **matches 0-3**, and `.^` matches 1-2, so a `^` reached after something consumed the newline *does* succeed. `a*^b`, `()^b`, `(^)b` and `(a\|)^b` are all nomatch again, which is the same position reached without consuming. Five of 7,033 differential cases turn on it and no imported vector does; the rule here is the consistent reading of the two | - |
| POSIX BRE, POSIX ERE | Measured only where two references agree, and not at all where the dialects differ from both | glibc's `regcomp` defines what POSIX leaves undefined and so answers as GNU; musl's regex, from Laurikari's TRE, shares no code with it but is not strict POSIX either - its basic RE takes `\|`, `\+` and `\?`, and it refuses the `[[.x.]]` POSIX requires. Neither decides alone. The 380 `posix-*` vectors are Spencer's rows the two answer *identically*; 41 they answer differently are left out as open questions and 8 use a construct these dialects do not have. What defines these rows - refusing the GNU operators - has no reference on this machine and is still built from the standard alone | - |
| GNU ERE | glibc keeps an empty final iteration under **stacked quantifiers** and not otherwise, and this library never does | `(a|)?+` over "aaaa" is 0-4 in glibc with group one at 4-4, the empty span at the end. An extended RE stacks quantifiers freely and `a?+` *is* `(a?)+`, and glibc answers the written-out form `((a|)?)+` with group one at 3-4 - and answers `(a|)+` that way too. Two spellings of one pattern, two answers; this library gives every spelling the same one, which is the one glibc gives for all but these. All eighteen pairs of `*`, `+`, `?` and a bound were put to it as `(a|)XY` over "a" and "aaa", and the rule its answers describe is that the *outer* quantifier can run more than once and at least one of the two asks for an iteration: `?+`, `*+`, `++`, `{1,2}+`, `{0,2}+`, `+*`, `{1,2}*`, `?{1,2}`, `*{1,2}`, `+{1,2}`, `+{0,2}` and `{1,2}{1,2}` keep it, while `?*`, `**`, `+?`, `*?`, `??` and `{1,2}?` do not. The row said "a stacked `+`" until seed 1015 of the soak spelled `(a|)+*`. `tools/oracle/posix_diff.py` counts these rows | - |
| GNU BRE, GNU ERE | glibc loses a group where a **repeat precedes a backreference**, and this library does not | `()+(a)\1` against "aaaa" is 0-1 in glibc with group two *unset*, though the match is one character long and group two is the only thing in the pattern that consumes one. Taking the repeat off (`()(a)\1`) or the backreference off (`()+(a)`) gives group two as 0-1 there, so it is the two together; `(){2}(a)\1` is worse - glibc reports no match at all where its own answer to `()(a)\1` is a match. A **stacked quantifier** does it with no group repeated at all: `a?+(a)\1` over "aab" is 0-2 there with group one unset, where `a?(a)\1` and `a*(a)\1` both report it as 0-1 and `a?+(a)` reports 1-2 - the row this said "a repeated group" until seed 1015. An answer that contradicts the same implementation's answer to the neighbouring pattern is not a rule to follow. `tools/oracle/posix_diff.py` counts these rows and prints the count | - |
| GNU BRE | `\<\?` and `\>\+`: a quantifier on an anchor is refused rather than compiled | glibc compiles it and then cannot match with it - `\<\?` against "" is **nomatch** there, and an optional assertion that declines to match the empty string is an artifact rather than a rule. musl compiles the same pattern and matches, so the two references disagree and there is nothing to reproduce. An `*` after an anchor is a different question and is followed exactly: it is an ordinary character, as it is after `^`, which is why `\>*` against "a*" matches 1-2 | `GRX_ERR_SYNTAX` |
| Perl | `\p{nv=1/1}` and its kin resolve; perl refuses a fraction that reduces to an integer | UAX #44 §5.9.2 says numeric values match by "numeric equivalencies", and `1/1` is `1`. Perl keys its table by the *spelling* instead, so `1/1`, `2/2` and `0/3` are errors there while `2/4` and `9/12` resolve. Following the stated rule accepts a spelling perl rejects and never changes a match set | - |
| Perl | `/l` asks for the locale's semantics and gets the C locale's | there is no other locale here (section 6), and the C locale's word characters are the ASCII ones | - |
| POSIX | `[[.ch.]]`: a collating element of more than one character | no collation, and none is needed for the rest. `[[.a.]]` and `[[=e=]]` are *built* and answer as glibc 2.41 does in the C locale - each names the one character inside it, so `[[=a=]]` does not match "A" - which is the only locale this library has (§7 of [unicode.md](unicode.md)). What is refused is a name glibc also refuses there: `[[.ch.]]` and `[[.hyphen.]]` are errors in both. Row corrected 2026-09-22 after probing; it had said `[[=e=]]` was refused, and had named the wrong result code | `GRX_ERR_SYNTAX`, as glibc; **`GRX_ERR_SYNTAX`** in Perl and PCRE2 too, which do not have the construct at all — pcre2test raises error 113 and perl calls the syntax "reserved for future extensions", so a pattern using one there is not valid rather than not built |
| POSIX BRE, POSIX ERE | **Group spans follow POSIX where glibc and musl agree with each other and are both wrong** | §5.1's `POSIX` submatch rule is implemented, and these two rows are held to the standard rather than to an implementation. `(a\|ab)(c\|bcd)(d*)` against "abcd" is Fowler's case: group 1 can be "ab" with the whole match still reaching 4, so POSIX requires "ab", and both references give it the single "a". This library answers `0-4 0-2 2-3 3-4`. Six patterns, 6 of 15,246 generated `posix-ere` rows, each carried by name in `tools/oracle/submatch_diff.py` with the answer it must give - an exempt row whose *answer* is still checked, so a defect inside the class still fails the gate | - |
| GNU BRE, GNU ERE | Group spans follow glibc, which is not POSIX | §2 makes glibc the definition of these two rows, and it answers `(a\|aa)(a\|)` against "aa" with group 1 taking the shorter branch where POSIX's rule takes the longer. Following the standard here would mean leaving the reference these rows are named for, so the axis is per-dialect: `FIRST_PATH` for these two and `POSIX` for the other two. The two answers differ on 470 of the 15,246 generated `posix-ere` rows | - |
| POSIX BRE | A pattern with a backreference keeps the first-path division, not POSIX's | the comparison costs the short-circuit that ends the search when a match reaches the end of the window, and without it `\(a*\)*\1` against twenty characters runs out of steps where it used to answer at once. There is also nothing to be exact against: musl refuses a basic RE with a backreference outright, so no two references can decide such a row. The rule therefore applies to a program the Pike VM could also run - every POSIX ERE, and every basic RE without a backreference - which is also what keeps the two engines answering alike | - |
| POSIX, GNU | `(\<)*` reports the group as having matched empty where glibc reports it unset | the references disagree, so there is no rule to follow: glibc says a zero-width iteration did not happen, musl says it did, and this library says it did. Left where musl is, because the alternative is to special-case an iteration that consumed nothing *and* wrote nothing, which neither reference describes and only glibc does | - |
| Python | `\N{NAME}` resolves against UCD 17.0.0 rather than against CPython's own table | this library has one Unicode version and names come from it ([unicode.md](unicode.md) §2). A name added or renamed between CPython's table and UCD 17.0.0 would resolve differently; no such case has been found, and the differential would report one as a disagreement | - |
| Python | `bytes` patterns are not modelled: a `str` pattern is the whole of this dialect | `re` has two subjects, `str` and `bytes`, selected by the *type of the pattern object* rather than by a flag - a distinction a C API taking a byte string cannot make. The `str` half is the one with rules of its own; the `bytes` half is a narrower ASCII mode of it. `(?L)` is refused for the same reason it is refused in `re` for a `str` pattern | `GRX_ERR_UNSUPPORTED` for `L` |
| .NET | An **explicit group number** - `(?<5>a)`, and `(?<1>b)` beside an unnamed group - is refused | .NET's numbering is a partition everywhere else and these two spellings leave it: measured on 10.0.13, `(?<5>a)(b)` reports numbers 0, 1 and 5 while `Groups.Count` is 3, so the numbering is **sparse**; and `(a)(?<1>b)` **merges** the two into one group 1 holding "b". A sparse or merged numbering is not a partition, and approximating either would move text into a slot the reference never puts it in, so both are refused and both rows stay in the probe so the refusal is visible. `tools/oracle/dotnet_names_diff.py` excludes exactly these two and fails if either ever compiles. **A repeated *name* is not in this row**: that one merges too, and is implemented - it was refused until the naming differential asked what .NET does with it | `GRX_DIAG_INVALID_GROUP_NAME` |
| .NET | Balancing groups deferred | [design.md](design.md) §2 | `GRX_ERR_UNSUPPORTED` for balancing groups |
| Vim | A caseless literal folds simply in every pattern shape | **Vim contradicts itself.** Its help says `\c` ignores the case of normal letters and defines no folding, and the pinned Vim 9.2 answers by the shape of the pattern and by the regexp engine. A class folds simply in both engines, and so does a literal that starts an unanchored match; `\c^K$` does not match U+212A in the backtracking engine, where `\cK` and the NFA engine do, and some sixty pairs behave so (U+017F with `s` among them). `\cÃ` does not match "Ã" at all, and `\c[^\x{345}]` matches U+0345 in the NFA engine. This library gives every shape the simple folding. `make check-oracle-literal-folds` names each self-contradiction it meets and fails when one stops happening. No work package: there is no single answer to match | - |
| Emacs | Syntax classes (`\s-`, `\w`) use fixed Unicode definitions, not a syntax table | no syntax table | - |
| Vim | The subject is a string, not a buffer | vim's help describes matching against a *buffer*, where `.` refuses the line break. `matchstrpos()` over a string is what this library can be, and what its differential asks: there `a.b` matches "a\nb", `[^x]` matches the break, and `^`, `$`, `\_^` and `\_$` hold at the two ends only. The `\_` forms are still distinct, because `\s` refuses a break and `\_s` accepts one | - |
| Vim | `\i`, `\k`, `\f` and `\p` are vim's *defaults* | those four are the options 'isident', 'iskeyword', 'isfname' and 'isprint', and a user who has changed one has a dialect this library does not read. Measured at the defaults, and measured by enumeration: every one of the 1,114,112 code points put to vim for each of the 52 class spellings, which is what a set whose members are decided one at a time needs. They had been *sampled* instead, and three of the four were wrong - `\i` and `\k` both missed U+00B5, and `\k` took in 5,463 code points vim excludes. **That correction went two code points too far**, fixed 2026-09-24: U+00D7 and U+00F7 are the only members of 192-255 that vim's `@` does not cover, so the explicit range is the whole reason they are keyword characters, and vim matches both with `\k`. The enumeration ran `vim -u NONE`, which leaves vim *Vi-compatible*, and 'iskeyword' is one of exactly two regex-visible options whose default differs between the two modes - `@,48-57,_` there against the `@,48-57,_,192-255` vim's help calls the Vim default. 'isident' does not differ, which is why `\i` had `{0xC0, 0xFF}` whole while `\k` had a hole in the same range: one numeric range, measured twice, under two different defaults. `tools/oracle/vim_diff.py` pins the option now, beside the encoding pin, rather than the mode - the mode would also flip 'cpoptions', which is the other difference and not the one in question | - |

### 6.1 ECMAScript and the unit of a subject

This section is about `exec.h` and `subst.h`, whose subjects are UTF-8. A regex
compiled with `GRX_OPT_UTF16` is run by `run.h` over UTF-16 or Latin-1, and has
none of these differences: its characters and its offsets are ECMA-262's.
[design.md](design.md) §3.7 describes it.

ECMA-262 defines matching over UTF-16 code units, and the `u` flag changes
the *grammar* and the folding rather than what a subject is made of. Without
`u`, `.` against an emoji matches one surrogate half and `RegExp.prototype.exec`
can report an index between the two.

This library's subject is UTF-8 bytes, and the ECMAScript profile decodes it
as text in both modes. That is a deviation, and the alternative was worse:
reading the bytes as units instead would make `.` match one third of a
character, `[^x]` match a continuation byte, and `\s` fail against U+FEFF. The
profile records the choice as `subject_is_text`, so a dialect whose subject
genuinely is a byte string - PCRE2 without `PCRE2_UTF` - is not affected by it.

Two consequences, both only observable with astral characters:

- `.` matches one character where ECMA-262 without `u` matches one code unit,
  so a subject containing an emoji gives a different count.
A third consequence had been that a subject holding an *unpaired* surrogate
could not be passed at all. `GRX_OPT_WTF8` answers that one: the subject is
read as WTF-8, where an unpaired surrogate is its own three bytes and a pair
is the four-byte scalar, and the dialect then gives node's own answers. It is
off by default and requires `GRX_OPT_UTF`, so it is reachable only where
ECMAScript itself counts code points. The deviation that remains is the
*interior* of a pair, below, which no encoding this library will accept has a
position for. [ecmascript-audit.md](ecmascript-audit.md) lists
every difference a JavaScript engine would see.

- V8 and JavaScriptCore let a zero-width assertion match *between* the halves
  of a surrogate pair even under `u`: `/\B/u` against `"0"` + an emoji + `"B"`
  reports index 2. Under `u` ECMA-262's input is code points, so the text has
  no such position, and SpiderMonkey and this library report none. The conformance harness skips these rather than
  counting them, and says how many it skipped. In a global *replace* the
  difference is a replacement this library does not write, and the witness
  for it can disappear: `tools/oracle/replace_diff.py` recognises the
  deviation by the unpaired surrogates node's answer is left holding, and a
  template that reinserts the text around the match - ``$'ab$``$&` - joins
  the two halves back together across the join, so the answer encodes as
  UTF-8 like any other. Such a row is asked a second time with a template
  that cannot heal, one character with no `$` and no surrogate in it, and
  the marker taken back out from between the halves it split has to leave
  the two sides equal.

## 7. Limits

`grx_limits_default()`'s values are measured, not guessed, from two corpora
that pull in opposite directions: patterns that must keep working, and pairs
that must be refused. `tools/limits/measure.py` produces the whole report;
what follows is its output, and `tests/unit/test_limits.cpp` and
`tests/conformance/test_redos.cpp` are the parts of it that keep being
checked.

### 7.1 The limits a pattern may ask for

PCRE2 lets a pattern set three of them from inside itself, and this library
honours all three:

| Directive | `GRX_Limits` field | Units |
| --- | --- | --- |
| `(*LIMIT_MATCH=n)` | `max_steps` | engine steps, not PCRE2's match count |
| `(*LIMIT_DEPTH=n)` | `max_backtrack` | backtrack stack entries |
| `(*LIMIT_HEAP=n)` | `max_match_memory` | *kibibytes*, scaled to bytes |

Three rules, each read off pcre2test 10.46 rather than argued from the
manual:

- **A pattern may lower a limit and may never raise one.** A caller's cap
  is a policy and a pattern that arrived from outside must not lift it, so
  the two are resolved by taking the smaller. Since `GRX_Limits` reads 0 as
  "no limit", a request always narrows a caller who set none.
- **The last directive wins, not the smallest.** `(*LIMIT_MATCH=1)`
  followed by `(*LIMIT_MATCH=1000000)` matches "abc" in pcre2test and the
  other order does not. The "may only lower" rule is about the caller's
  limit, not about an earlier directive.
- **Zero is a request, not an absence.** `(*LIMIT_MATCH=0)abc` fails every
  match in pcre2test with "match limit exceeded". That is the one value
  where the two encodings disagree and they disagree *backwards* - a
  `GRX_Limits` field of 0 means no limit at all - so a requested zero is
  answered as `GRX_ERR_LIMIT` at the top of the search rather than stored.

What is not portable is the number. `max_steps` counts steps this library
takes and PCRE2's match limit counts calls into its own matcher, so the
same `n` buys a different amount of work in each. A pattern that asks to be
bounded is bounded; a pattern tuned against PCRE2's counter is not tuned
against this one.

### What real patterns cost

264 distinct patterns: every `.rxt` vector this repository holds, plus
`tools/limits/real_world.txt` - the patterns that appear in JSON Schemas,
configuration files and validation code, collected for their *upper* end.
For each, the smallest value of each limit at which the pattern still
compiles, found by asking the limit itself rather than by adding a counter
to every phase.

| Limit | median | p99 | max | default | headroom | what needs the most |
| --- | --- | --- | --- | --- | --- | --- |
| `max_pattern_length` | 19 | 426 | 14005 | 65536 | 5× | a 2,000-branch alternation |
| `max_nesting_depth` | 1 | 10 | 10 | 128 | 13× | the RFC 822 address regex |
| `max_nodes` | 11 | 710 | 14005 | 100000 | 7× | the same alternation |
| `max_captures` | 1 | 7 | 10 | 1000 | 100× | `^((((((((((a))))))))))$` |
| `max_repeat_count` | 1 | 253 | 1000 | 65536 | 66× | `^.{0,1000}$` |
| `max_class_ranges` | 5 | 702 | 1463 | 10000 | 7× | `\p{L}` |
| `max_program_size` | 25 | 3074 | 33445 | 200000 | 6× | `^\p{RGI_Emoji}+$` |

The corpus grew a long tail after this table was first written, and the
`max_pattern_length` row is why it had to. Its longest entry had been 179
bytes - shorter than the RFC 5322 address regex most people have met - so a
366× headroom was being reported against a corpus with nothing long in it.
With the published RFC 5322 and RFC 822 address regexes and a generated
alternation added, the same default has 5× headroom and a p99 five times
higher. Nothing about the library changed; the measurement stopped
flattering it.

Nothing in the corpus is refused by a default. The tightest is now
`max_pattern_length` at five times, bound by the generated alternation added
when the corpus grew its long tail; `max_program_size` and `max_nodes`
follow at six and seven, and both are bound by the same pattern:
`\p{RGI_Emoji}` is the largest thing ECMAScript can name, and it lowers to an
alternation of 3,953 sequences.

Where the ceiling actually is depends on how that atom is spelled, which is
worth knowing before a caller meets it. `^\p{RGI_Emoji}{n}$` is one node
whatever `n` is and adds 16,719 instructions a repetition: `{11}` compiles
to 183,914 and matches, and `{12}` is refused by `max_program_size`. Writing
the atom out `n` times instead adds 13,958 *nodes* each time, and is refused
by `max_nodes` at eight copies with the program still at 133,757. Both
refusals name their field, which is the right answer rather than a gap - but
the field they name is not the same one.

### `max_backtrack` bounds the subject, not just the pattern

The limit that reads as a defence against a hostile pattern is also a
ceiling on how long a subject the two backtracking engines will scan, and
that was not known until `long.rxt` was written. A greedy loop over the
subject pushes one backtrack entry per position, so at the default 100,000
entries `/^a+$/u` is answered at 65,536 bytes and refused at 131,072 - on an
ordinary anchored scan, with the work itself nowhere near any other limit.
Raising `max_backtrack` to a million makes the same 1 MB subject match in
3,145,733 steps, comfortably inside `max_steps`.

The Pike VM has no such stack and answers at any length, which is why
`GRX_ENGINE_AUTO` picks it and why a caller who does not name an engine
never meets this. It matters to a caller who *does* name one:
`GRX_ENGINE_BACKTRACK` and `GRX_ENGINE_BITSTATE` are for patterns the Pike
VM cannot run - backreferences, lookaround, recursion - and on a long
subject those callers need `max_backtrack` raised to match.
`tests/data/vectors/ecmascript/long_limits.rxt` pins all of this, so the
ceiling moves deliberately rather than silently.

### Every limit is tunable, and zero means none

`core.h` has said "zero means no limit for every field" since the structure
existed. Checking that sentence found it was not quite true:
`max_lookbehind_length` and `max_recursion_depth` were in the structure and
in the documentation while nothing read either, so setting one to 1 was
exactly as unbounded as setting it to 0. A limit a caller can set and cannot
feel is worse than no limit, because it is a defence they believe they have.

Twelve of the thirteen are now enforced and each refuses with its own
diagnostic, so a caller who has to raise one is told which. The matrix is a
test rather than a paragraph:
`tests/unit/test_limits.cpp:EveryEnforcedLimitRefusesWhenTightAndCapsNothingAtZero`
sets each field tight, checks the refusal names that field, sets it to zero
and checks the same input goes through.

`grx_limits_unlimited()` fills in the all-zero structure, which is the shape
you want when measuring what a pattern costs rather than defending against
it. It is a loaded foot-gun: with `max_steps` and `max_backtrack` at zero
there is nothing between the backtracker and an unbounded run.

`max_recursion_depth` is the thirteenth, and is reserved rather than
enforced: no dialect here has recursion or subroutine calls, which arrive
with Perl and PCRE2 in WP-18. A test pins that, so the first dialect to
compile `(?R)` fails until the limit is wired up with it.

### `max_lookbehind_length`, and what a caller's policy means

`max_lookbehind_length`'s default is now 0 rather than 255. The field had a number while nothing enforced it; enforcing
it meant deciding what the default should *do*, and 255 would have started
refusing `(?<=a+)x` - valid ECMAScript, and in the corpus. ECMAScript's
lookbehind is unbounded (§5.4) and the profile says so, so a bound here is
the caller's own policy on top of the dialect rather than a property of it.
The default is to have no policy. A dialect that bounds its own lookbehind
enforces that through its profile, which is a different check with a
different diagnostic.

Enforcing it also fixed the fact it reads. `GRX_Facts::max_lookbehind` used
to report **0** for `(?<=a+)x` - the same answer as a pattern with no
lookbehind at all - because the analysis skipped a body whose length it
could not bound. That is backwards: the body it cannot bound is the one that
may read the whole subject. It is `GRX_NPOS` now, which is what
`GRX_Facts::max_length` has always meant by unbounded, and which exceeds
every finite cap.

`max_lookbehind_length` is measured now and was not when this table was
written - it was inert then, and "measuring an inert field against an
ECMAScript corpus would produce a number that meant nothing" was the reason
given. Enforcing it made the number mean something: the corpus's longest
lookbehind body is **4 bytes** (`(?<=\{\{)` in a template pattern), p99 is
2, and the default is `none`. There is no headroom column for it because
there is no cap to have headroom against, which is the point.

### The C stack, which is what `max_nesting_depth` is really about

Measured on the 256 KB stack the fuzzers run under: a pattern nested 480
deep parses and one nested 496 deep overflows, which is about 525 bytes of
stack per level. The default of 128 is therefore a factor of about four
inside the smallest stack this library claims to work on, and thirty inside
the usual 8 MB one. This is the one limit design.md §6.2 says a caller
should not lift casually, and that is the number the warning is about.

### What a match costs, and what refusing one costs

`max_steps` has to sit above what a legitimate match costs and below what a
hostile one does, and the two are measured separately.

Above: on whichever engine `GRX_ENGINE_AUTO` picks, a scanning pattern costs
between 0.0 and 10.0 steps per subject byte - the high end being an
unanchored `[a-z]+@[a-z]+`, which restarts at every position. At
`max_steps = 10,000,000` the costliest of those scans about 1.0 MB before
the limit binds.

That high end was 3.0 steps per byte, and the ceiling 3.3 MB, until the Pike
VM began charging its closure walk to `max_steps` ([design.md](design.md)
§3.5.1). The work a pattern does did not change; what changed is that the
part of it this engine actually spends its time on is now counted. The old
figure was measuring the dispatch loop and calling it the cost of a match.
A caller who set `max_steps` from the old arithmetic is scanning about a
third of what they budgeted for and should divide by ten rather than by
three.

This paragraph said 2.0 and 5 MB until the driver behind it was checked
rather than trusted. `measure.py` asks for a 100,000-byte subject;
`grx_limits` held 65,536 and quietly scanned those, and the report divided
the steps by the length it had asked for. Every rate here was 1.53 times too
low. The tool now refuses a record it cannot hold, which is the only way a
number like this stays honest: a measurement that silently measures
something smaller than it claims is worse than one that fails.

Below: 15 of the 17 pairs in the ReDoS corpus are no longer refused at all.
The backtracker arms the bit-state memo once a run has cost more than a
memoised one could ([design.md](design.md) §3.5.2), and those fifteen come
back with an answer in one to eight thousand steps - under a millisecond.

The two that remain are `(a|a?)+$` and `(a*)*$`, whose bodies can match
empty: the loop carries a progress register, the register is state the memo's
key does not include, and so the memo is never armed. They are refused in 120
to 134 milliseconds on an idle machine, and in 140 to 231 on the same machine
with six other cores busy - against work-packages.md WP-08's bound of one Both
second. ranges are recorded because the second is the one that matters: a bound
is worth having only if it holds when the machine is under load, which is when
an attack would be happening. Both are *answered* by the Pike VM in under a
millisecond at the same limits, which is the point: a limit is a defence only
because there is another engine that does not need it.

**The POSIX and GNU rows reach the ceiling from a shorter pattern**, and it
is worth knowing before one of them is pointed at an untrusted pattern -
which, being the grep-shaped dialects, is what they are for. Those two
grammars stack quantifiers, so `a*+*+*+*+` is legal there and nothing else
here accepts it; ECMAScript answers `GRX_DIAG_NOTHING_TO_REPEAT` at the
second one. Nine characters against a three-byte subject then spend the whole
step budget - about 2.2 seconds on an idle machine - before `GRX_ERR_LIMIT`
comes back. Nothing is unbounded and nothing is wrong: the limit is doing
exactly what it is for, and the observation is only that these dialects can
get there from a pattern a reader would not look twice at. A caller taking
patterns from outside should say so with `max_steps` rather than with the
default, and the same advice applies to `a*+*+*+` under any dialect that
would take it.

That shape is *not* the nested one. `((((a*)*)*)*)*` answers in four
milliseconds here and in two under ECMAScript, because the Pike VM's thread
list is keyed on the instruction and a nested loop revisits instructions
rather than multiplying them. It is the stacked spelling that costs, and only
where the grammar allows it.

### Large subjects and large patterns, measured

The limits above are defaults for patterns of unknown origin. A caller
scanning large text it trusts raises `max_steps`, and what follows is what
that costs, from a stress run over subjects of 1 to 256 MB and patterns of up
to a million bytes, each case in its own process under a memory cap.

**Memory follows the subject and nothing else.** Resident size was the
subject plus under 40 MB for every search, at every size and for every
dialect, with the Pike VM, the backtracker and the lazy DFA alike; no search
over a 256 MB subject held more than the subject and that overhead. (Replace
and split also hold their output.)

**Time is linear in the subject once the limit is lifted.** A search-all loop
over 64 MB of prose with ten million matches takes about 6 seconds under any
Perl-family dialect (0.6 microseconds a match), and 0.7 seconds on the DFA
for a leftmost-longest dialect. `grx_regex_replace()` and `grx_regex_split()`
over the same subject take 6 seconds for ten million replacements or pieces
and 0.1 second for a literal that occurs once. Splitting on a pattern that
matches empty at every byte of 64 MB produces 65 million pieces, 1 GB of
spans, in 27 seconds.

**With the default limit, a scan stops being possible at about the size
the table above says.** `[a-z]+ing\b`, `.*needle` and `(\w+) (\w+)$` hit
`GRX_ERR_LIMIT` somewhere between 1 and 16 MB, and a pattern that restarts at
every position (`a*$` over a subject of `a`) at about 1.4 MB. A literal, a
required literal, a first-byte set and a set of word prefixes (below) are
answered before an engine starts and cost nothing against the limit.

**An alternation of many words is searched for its prefixes.** A pattern
whose matches begin with one of many different strings has no single
literal prefix, and the byte set it falls back on passes nearly every
position of ordinary text. The strings are kept as an Aho-Corasick
automaton, and a search skips to the next position at which one of them
occurs. Over a megabyte of prose with no match, a thousand words cost 65 ms
(16 seconds before), ten thousand 160 ms (more than a minute before), and a
hundred thousand under a second. It applies to caseless lists as well, where
ASCII letters are folded and a class of up to eight members is expanded.

**Large patterns are refused before they are expensive.** At the default
limits a pattern of 1,000 words compiles in 5 ms and one of 10,000 is refused
(`max_nodes`), a counted repeat above 65,536 is refused, 1,000 groups
compile and 10,000 are refused, and nesting above 128 is refused. With the
limits lifted, compile time and memory stay linear in the pattern for
alternations, literals, groups and repeated groups: two million bytes of
literal compile in 2.3 seconds and 360 MB, a hundred thousand words in half a
second and 200 MB. A class written as a long list of characters was
quadratic until the union of a small set into a large one stopped rewriting
the large one: 100,000 ranges in ascending order compile in 18 ms.

**Two things stay a caller's to size.** Nesting beyond about sixteen thousand
levels overflows an 8 MB stack when `max_nesting_depth` is lifted (roughly
525 bytes a level), and 10,000 capture groups with the memory cap lifted use
1.5 GB, because every thread carries its own capture slots.

`max_steps` stays at 10,000,000, and the numbers above are why rather than a
preference. Lowering it to a million would refuse a still-pathological pair
in about 15 ms instead of 130 - but would also cap a legitimate scan at 333 KB,
and a caller scanning documents that large is not the one being attacked. A
caller who *is* - one compiling patterns from a file it did not write -
should lower it, and now has the arithmetic to choose by: divide it by ten
to get the bytes it will scan, and multiply it by 15 nanoseconds to get the
time it will spend refusing on an idle core.

## 8. ECMAScript in full

The first dialect, specified to the level the parser and lowering are
written against. Clause numbers are ECMA-262 16th edition.

### 8.1 Three modes

| Mode | Selected by | Grammar |
| --- | --- | --- |
| **Legacy** | neither `u` nor `v` | 22.2.1 *as modified by Annex B.1.2*. This is what every browser and Node run for a pattern without `u`, so it is the mode, not a compatibility option. |
| **Unicode** | `GRX_OPT_UTF` (the `u` flag) | 22.2.1 with the `[+UnicodeMode]` productions; Annex B does not apply |
| **UnicodeSets** | `GRX_OPT_UNICODE_SETS` (the `v` flag; implies Unicode mode) | 22.2.1 with `[+UnicodeSetsMode]`: class set operations, string disjunctions, properties of strings |

JSON Schema's profile is Unicode mode ([design.md](design.md) §1.1).

### 8.2 Legacy mode: what Annex B.1.2 changes

Each of these is a hook rule in `src/syntax/ecmascript.c`, and each has a
test that states it:

- **Identity escapes**: `\` followed by any character that is not `c`, and
  not a syntax character with a defined escape, is that character. So `\p`
  is `p`, `\-` is `-`, `\k` is `k` *unless the pattern contains a named
  group*, in which case `\k` must be a named reference.
- **Legacy octal**: `\0` followed by octal digits, and `\1`-`\377` when the
  number exceeds the group count, are octal escapes; `\8` and `\9` are
  identity escapes. A backreference `\N` where N > group count is
  reinterpreted as the longest octal prefix.
- **`\c`**: `\c` not followed by a letter is a literal backslash followed
  by `c`; inside a class, `\c` may also be followed by a digit or `_`.
- **`\x`, `\u` malformed**: `\x` not followed by two hex digits is `x`;
  `\u` not followed by four is `u`. Surrogate pairs written as `😀`
  are two code units and cannot be matched (UTF-8; deviation §6).
- **Braces and brackets**: `{`, `}` and `]` are literals where they do not
  form a valid quantifier or close a class. `a{` , `a{1`, `a{,3}` are
  literal sequences.
- **Quantified assertions**: a lookahead may be quantified, `(?=a)*`;
  lookbehind may not.
- **Class ranges with class escapes**: `[\d-z]` is the union of `\d`, `-`
  and `z`.
- **`\p{...}`** is an identity escape; property escapes do not exist.
- **Case-insensitivity** uses `ES_LEGACY` folding (§5.8).
- **`.`** matches any code unit except the four line terminators.

### 8.3 Unicode mode

- Every Annex B relaxation above is a syntax error.
- `\u{H...}` up to 10FFFF; `\uHHHH\uHHHH` as a surrogate pair is one code
  point.
- `\p{...}` and `\P{...}` per 22.2.2.9.7 and table 68: `General_Category`
  (`gc`), `Script` (`sc`), `Script_Extensions` (`scx`), and the binary
  properties of table 69, with strict name matching ([unicode.md](unicode.md)
  §6). A property of strings is a syntax error in `u` mode.
- `.` matches a code point; the line terminator set is unchanged.
- Case-insensitivity uses simple case folding; `\w` gains U+017F and U+212A.
- `{` , `}` and `]` must be escaped when literal; `\-` is valid only in a
  class.

### 8.4 UnicodeSets mode

- Nested classes `[[a-z]--[aeiou]]`, intersection `&&`, subtraction `--`,
  each operand a class or a single item; an operator may not be mixed with
  union in the same class without nesting.
- `\q{abc|de|}` string disjunctions; a class containing strings is matched
  longest-string-first.
- Properties of strings (`\p{RGI_Emoji}` and the six others in
  [unicode.md](unicode.md) §3) are allowed in a positive class, forbidden
  under negation.
- The double-punctuator characters and `( ) [ ] { } / - \ |` must be
  escaped inside a class.
- `i` with `v` uses the same folding as `u`, and a negated class is
  complemented *after* folding (the `MaybeSimpleCaseFolding` rule), which
  differs from `u` for `[^\P{Lu}]`-shaped patterns and has a test.

**Built.** The last rule was worth the note it was given: writing it found
that `u` mode had been applying it too. Under `u`, `\P{X}` is the complement
of X itself and the folding is the matcher's, so `[^\P{Lu}]` matches nothing
under `iu` - the complement of Lu folds up to everything - where under `iv`
it matches every cased letter. A *shorthand* is the exception and does fold
before its complement, because ECMA-262 22.2.2.9.3 builds the widening into
`WordCharacters` rather than into the negation, which is why `\W` under `iu`
excludes U+017F. Two rules, not one.

A class whose members are all one code point long lowers to exactly the
instruction it would have without `v`. One with strings in it lowers to an
alternation ordered longest first, then the single characters, then the empty
string - which is what makes `[\q{abc|ab|a}]` report `abc` against "abc"
rather than the `a` that leftmost-first would otherwise prefer.

### 8.5 Semantics that lowering and the engines implement

- `LEFTMOST_FIRST`; `FAIL_IF_EMPTY_AFTER_MIN`; `RESET_EACH_ITERATION`;
  unset backreference `MATCH_EMPTY`; lookbehind `UNBOUNDED`, evaluated right
  to left with its captures set in reverse order (22.2.2.4, direction -1);
  `ADVANCE_ONE` iteration; `$` end-only; `\b` from the `\w` of §5.9.
- Named groups: `(?<name>...)`, `\k<name>`; a name is an IdentifierName
  with `\u` escapes allowed in it. Duplicate names only across
  alternatives (ES2025); `grx_match_group_named()` returns the one that
  participated.
- Backreference comparison under `i` compares canonicalised code points:
  Canonicalize without `u`, simple case folding with it, the same relation a
  literal has.
- `{n,m}` with n > m is a syntax error whatever the size of the numbers; the
  counts are decimal without limit in the grammar and limited here (§6).
- Flags `d`, `g`, `y` have no compile-time meaning: `d` is always
  satisfied, `g` is `grx_regex_search_next()`, `y` is `grx_regex_match()`.
- Modifiers `(?i:...)`, `(?-i:...)`, `(?i-m:...)` for `i`, `m`, `s` only
  (ES2025), **built 2026-09-26**. A letter may not be both set and cleared
  (`(?i-i:a)` is "Repeated flag in flag group") nor repeated within one list;
  the empty list is refused only when it is the sole list, so `(?i-:a)`
  compiles and `(?-:a)` does not; and the `:` is not optional, a bare `(?i)`
  being a syntax error. That last is why this is a construct of its own
  rather than the Perl family's inline flags with a shorter alphabet: reading
  it with the Perl reader would have accepted four spellings ECMAScript has
  not got. Node 22 rejected all of them and so did this library until the pin
  moved to node 24 / V8 13.6.
- Duplicate named groups across alternatives (ES2025), **built 2026-09-26**.
  The rule is the proposal's own statement of it - a name may be reused only
  where "it's impossible for a single match to actually use the same name
  multiple times" - so the check asks whether one match could fill both, which
  is a question about the alternation nesting and nothing else. It runs over
  the tree in `es_validate()` rather than at the `(?<`, because at that point
  the parser has not yet seen the `|` that would make the pair legal.
  `GRX_OPT_DUPLICATE_NAMES` turns it off, which is what that option
  documents itself as doing; ECMAScript has no `(?J)` to set it with.
  **V8 13.6 accepted a family this refuses, and V8 14.6 refuses it too** - see section 6.

### 8.6 What the oracle corrected

Three rules were implemented from the specification, checked against Node 22,
and found wrong. Each is now a test that says so:

1. **A lone script value.** [unicode.md](unicode.md) §6 said
   `\p{Greek}` was allowed. It is a `SyntaxError`: only a General_Category
   value or a binary property name may stand alone.
2. **Quantified assertions.** Annex B lets a *lookahead* be quantified, so
   `(?=a)*` is valid without `u`. A lookbehind never is, and neither is
   under `u`. The first draft allowed all four combinations.
3. **`\k` inside a class.** Annex B's
   `SourceCharacterIdentityEscape[+N]` excludes `k` when the pattern names a
   group *anywhere*, and the exclusion reaches inside a character class,
   where a named reference cannot appear at all. So `[\k]` is a literal `k`
   on its own and a `SyntaxError` in `[\k](?<n>x)`. This one was found by
   differential fuzzing, not by reading: the rule hangs off a production
   parameter rather than off the class.

The sweep that found the third is `tools/oracle/syntax_diff.py`, run by
`make check-oracle-syntax`. It compares accept and reject over an exhaustive
corpus of short patterns and a random corpus of long ones, and currently
finds no disagreement over 720,000 cases per seed.

Five more were found the day test262 was imported, and they are the argument
for importing a corpus somebody else wrote rather than only generating one.
Every differential gate here was green at the time; all five had been green
for as long as the code existed.

4. **The binary property list is closed.** `\p{Other_Alphabetic}` is a real
   UCD property and a `SyntaxError` in JavaScript: ECMA-262 names the binary
   properties a pattern may spell, and that list does not include the
   `Other_*` family, `Grapheme_Link`, `Hyphen` or
   `Prepended_Concatenation_Mark`. The generator had the list, under a
   comment saying what it was for, and nothing read it - so every binary
   property in the UCD was reachable. Eleven names, accepted where the
   specification requires refusal.
5. **`Script=Unknown` exists.** `Scripts.txt` lists what is assigned;
   everything else is `Unknown` (`Zzzz`), a value ECMA-262 accepts and the
   file does not carry, so it had to be synthesised and was not.
6. **`Changes_When_NFKC_Casefolded` was missing.** It is in ECMA-262's list
   and lives in `DerivedNormalizationProps.txt`, which was fetched and never
   read.
7. **A group name always uses the Unicode escape grammar.**
   `RegExpIdentifierStart` is `\ RegExpUnicodeEscapeSequence[+UnicodeMode]`
   with the parameter set unconditionally, so `(?<\u{1d5b0}x>y)` is a valid
   name in a pattern with no flags. The parser passed it the `u` flag
   instead, and rejected fifty-five of test262's named-group cases.
8. **A backreference inside a lookbehind ran forwards.** A lookbehind body
   carries `GRX_INST_REVERSE` and steps backwards; `GRX_OP_BACKREF` compared
   forward from the position and advanced forward inside it. The visible
   result was captures whose end preceded their start - `(.)(?<=(\1\1))`
   against `"aaa"` reported group 2 as `3-1` - and lookbehinds that matched
   when they must not.

A ninth was not a rule but an engine: `(a?b??)*` against `"abc"` answered
`0-1` on the Pike VM where every other engine and ECMA-262 answer `0-2`. See
[design.md](design.md) §3.5.2 for what was wrong and why a corpus of
hand-written patterns was what found it.

### 8.6.1 Where the oracle is wrong

One `v`-mode rule goes the other way: the oracle is wrong and this library
does not follow it. **It used to be four rows and V8 13.6 fixed three of
them**, which is recorded here rather than quietly deleted, because the
exclusion those three justified had been keeping them out of the match corpus
and went on doing it after the pin moved.

Under `iv`, Node 26 / V8 14.6 does not apply case folding to a class-set operand that is a
one-character `\q{}`: a regression between V8 11.3 and 11.8, still present in Chromium
156 and fixed in Chrome 157 (https://issues.chromium.org/issues/587130867). Until V8 13.6 the same was true of an operand that was
a bare character:

| Pattern | Subject | Node 22.23 | Node 26 / V8 14.6 | Here, and ECMA-262 |
| --- | --- | --- | --- | --- |
| `[abc]` | `A` | matches | matches | matches |
| `[[a]&&a]` | `A` | matches | matches | matches |
| `[a&&[a]]` | `A` | **no match** | matches | matches |
| `[a&&a]` | `A` | **no match** | matches | matches |
| `[a--b]` | `A` | **no match** | matches | matches |
| `[\q{a}]` | `A` | **no match** | **no match** | matches |
| `[\q{ss}]` | `SS` | matches | matches | matches |

The third and fourth rows are what settled it. `[[a]&&a]` matches and
`[a&&[a]]` does not, and those two are the same intersection written in the
opposite order. Set intersection is commutative; no reading of 22.2.1 makes
one of them fold and the other not. It is an implementation defect, and
following it would mean disagreeing with the specification *and* with every
other engine in order to agree with this one.

So this is the one place where §4's "the reference implementation is the
authority" does not apply. The rule it yields to instead is the one §8.6
already implies: the oracle is the authority on what a *dialect* means, not
on what a program does when it contradicts itself. The rows above are a test
in `tests/unit/test_unicodesets.cpp` that asserts this library's answer and
records Node's beside it, and `tools/oracle/match_diff.py` keeps these shapes
out of its `v` corpus with the same reason written where it does so. When a
Node whose answers are symmetric is pinned, the test and the corpus change
together and this section goes away.

### 8.7 Conformance sources

- test262: `test/built-ins/RegExp/` (including `named-groups/`,
  `lookBehind/`, `dotall/`, `unicodeSets/`, `match-indices/`,
  `regexp-modifiers/`, `duplicate-named-groups/`), `test/annexB/built-ins/RegExp/`,
  `test/language/literals/regexp/`, and
  `test/built-ins/RegExp/property-escapes/generated/`, whose per-property
  files are the most thorough check of the Unicode tables available
  anywhere. [testing.md](testing.md) §7 describes the import.
- Vectors generated from Node for the probe suite and the random-pattern
  generator.

### 8.8 The JSON Schema profile

Not a dialect and not an option: a documented way of using this one.
`GRX_SYNTAX_ECMASCRIPT | GRX_OPT_UTF`, `grx_regex_search()` (never
`grx_regex_match()`), and `matched` is the only output consulted. The
recommended subset in JSON Schema core §6.4 is exactly the regular subset,
so a schema that follows the recommendation runs on the Pike VM with the
linear-time guarantee; `grx_regex_facts()` tells the validator whether it
did, and `grx_pattern_lint()` reports which construct took a pattern outside
the subset and where it was written.

The two answer different questions and a validator wants both. `is_regular`
is about *this* library and says whether the linear-time engine can run the
pattern. The lint is about *every other* validator and says whether the
pattern means the same thing to them - which `\d` does not, being ASCII in
ECMAScript and Unicode-aware in Python and .NET, and which `.` does not,
over line terminators and over whether an astral character is one thing or
two. `\d+` is regular and outside the subset; both answers are correct and
neither implies the other.

Section 6.4's list is short enough to quote and the lint reports anything
not on it: individual Unicode characters; `[abc]` and `[a-z]`; `[^abc]` and
`[^a-z]`; `+`, `*`, `?` and their lazy forms; `{x}`, `{x,y}`, `{x,}` and
theirs; `^` and `$`; and `(...)` with `|`. That leaves `.`, the shorthand
classes and `(?:...)` outside it. The first two are the portability hazards
above. The third is harmless in practice and is reported anyway, because the
alternative is to start deciding which bullets were meant loosely, and a
lint that does that is a lint nobody can rely on.

## 9. Notes for the rest of the implemented dialects

Facts that shape the front end and are easy to get wrong; each becomes a
test.

**Perl 5.44.0: an unrecognized alphabetic escape is the letter, and there
are sixteen of them.** Measured across all 52 letters on 2026-09-26, against
perl, pcre2test and this library at once:

| Escape | perl | PCRE2 10.46 | here |
| --- | --- | --- | --- |
| `\i \j \l \m \q \u \y \F \I \J \L \M \O \T \U \Y` | the letter, with "Unrecognized escape … passed through in regex" | refused - error 137 naming `\F \L \l \N{name} \U \u`, error 103 for the rest | refused, as PCRE2 |
| `\C` | refused | **one data unit** | refused - a PCRE2 construct this library does not have, and the only cell in the sweep where it refuses something pcre2 accepts |
| `\x` with no digits | NUL | error 178 | refused |

Two things follow, and the second is the one that matters.

**This library follows PCRE2 here, and that is the same choice it makes for
`\Q`.** A pattern is *text* to this library and there is no interpolation
step, so the reading it implements is the one a perl author's *source* gets:
`\Qa.b\E` quotes, because that is what a perl author writing it in a regex
literal gets. perl's engine-side "pass the letter through" is what happens
when a pattern arrives from a variable and the double-quote pass has already
run - and perl *warns* when it does it, which is a reference saying it does
not know what the construct means rather than defining it.

**By the same rule, `\l \u \L \U \F` are implemented, in the `perl`
dialect and in no other** (GRX_FEATURE_CASE_TRANSFORM, on Perl's row alone).
In perl source they are operators of the pattern text: `qr/[\lAB]c/` is
`(?^:[aB]c)` and `qr/[\LA]B\Ec/` is `(?^:[a]bc)` - a case transform that
crosses a bracket expression, which is what perl's own re_tests calls "\l
works in []" and "Straddling [ \L ] \E works". `\E` ends every pending
operator and not only the innermost: `\Ua\Lb\Ec\E` is `Abc` and not `AbC`,
and perl warns "Useless use of \E" about the second `\E`, which is how one
can see that the first ended everything.

Two rules of it were measured rather than derived, because a summary of the
construct gets both wrong. `\E` cancels a pending `\u` where another
operator does not: `\u\Lab` matches "Ab" and `\u\Eab` does not. And `\u`
transforms the next *character*, not the next atom, so `\u[ab]` is `[ab]`
and not `[Ab]` - "a" matches there and "A" does not, because upper-casing a
`[` changes nothing. This library keys the one-character operators on the
offset they apply to, which gives that answer without a rule about which
characters are operators.

Where perl's answer is a fact about a textual pass rather than about the
language, this library refuses rather than copy it or quietly differ, with
`GRX_ERR_UNSUPPORTED` and `GRX_DIAG_CONSTRUCT_NOT_IMPLEMENTED`. Four such
places, each measured:

| Under `\U`, this | perl 5.44.0 | here |
| --- | --- | --- |
| an escape: `\U\d\E`, `\U\p{L}\E` | `\D`, `\P{L}` - the escape's own letter is upper-cased | refused |
| `\U\x{e9}\E` | the syntax error "Unescaped left brace", perl having made it `\X{E9}` | refused |
| `\U[[:lower:]]\E` | `[[:LOWER:]]`, which compiles and matches nothing | refused |
| `\Uß` | "SS" - one character of pattern becomes two | refused; the simple mapping would leave `ß` alone, which is a different language |

And one where the order is reversed: a case operator *inside* a `\Q` run is
still live in perl - `\Q\Ua\E\E` matches "A" there - where here the run's
characters are already literals by the time the `\U` is reached, so the run
is refused. The other order needs nothing: `\U\Qa.b\E` is "A\.B" in both,
because a quoted character is a literal and goes through the same transform
every other literal does.

§6's five known-gap rows are gone with this, and `perl` reads 100.00%.

**PCRE2 10.46.** What follows was written from pcre2pattern and corrected by
pcre2test, which is the only reason several of these lines are right. Five of
them the documentation did not settle: `\x` with no digits is an error in
10.46 where older PCRE2 read it as NUL; a quantifier on a lookaround
*compiles* (`/(?=a)*/` is fine, where ECMAScript's `u` mode calls it a syntax
error) but one on `(*FAIL)` does not, because `(*FAIL)` is `(?!)` written
short; `(*ACCEPT:X)` takes an argument that perlre describes as
argument-less; `xx` ignores space inside a bracket expression and `x` does
not; and `(?^-i)` is "invalid hyphen in option setting" because `^` has
already cleared everything.

Script runs `(*script_run:`, `(*sr:`, `(*atomic_script_run:`, `(*asr:`,
each checking that the text its body matched could have been written in one
script - UTS #39 section 5.1's rule, with the augmented script sets applied
in the generated table so that Han's three combinations fall out of an
ordinary intersection. `(*asr:...)` is `(*sr:(?>...))`, the atomic group
*inside*. A conditional's condition may not be one: pcre2test answers
"atomic assertion expected after `(?(`" for `(?(*script_run:x)y)` and so
does this, which is a statement about conditions and not about script runs.

Verbs `(*ACCEPT)`, `(*FAIL)`, `(*COMMIT)`, `(*PRUNE)`,
`(*SKIP)`, `(*THEN)`, with and without names; leading directives
`(*UTF)`, `(*UCP)`, `(*CRLF)`, `(*LF)`, `(*ANYCRLF)`, `(*ANY)`, `(*NUL)`,
`(*NO_AUTO_POSSESS)`, `(*LIMIT_MATCH=d)` and kin (the limit directives map
onto `GRX_Limits` and may only lower a limit); `\K` disallowed in lookaround
by default; `(?|` branch reset; `(?J)` duplicate names; recursion `(?R)`,
`(?1)`, `(?-1)`, `(?+1)`, `(?&name)`, `(?P>name)`, `\g<1>` (that last
spelling PCRE2's alone); conditionals on
group number, name, `R`, `Rn`, `R&name`, `DEFINE`, `VERSION>=n`, and on an
assertion; `\Q...\E` including inside classes; `(?x)` and `(?xx)` extended
modes; `\h \H \v \V \R \N \X`; `\C` (single code unit: refused,
`GRX_ERR_UNSUPPORTED`); auto-possessification is an optimisation and has no
semantic effect, so it is not modelled.

**Perl 5.44.** As PCRE2 minus verbs-with-arguments differences, and minus
**every leading directive**: `(*UTF)`, `(*UCP)`, `(*CRLF)` and kin,
`(*NO_AUTO_POSSESS)` and kin, and `(*LIMIT_MATCH=d)` and kin are each
"Unknown verb pattern" in perl. All nineteen probed there rather than read
off perlre, because the list is one this front end shares between the two
dialects and a name added for PCRE2 is accepted by both unless something
says otherwise - and since none of them changes a match, the difference
would be silent.

Minus five more construct families, found the same way and each accepted
here until 2026-09-22: callouts `(?C...)` ("Sequence (?C...) not
recognized"); the subroutine-call spellings `\g<1>` and ``\g'name'``
("Unterminated \g... pattern" - perl's `\g` takes `\g1`, `\g-1` and
`\g{...}`, and its subroutine calls are `(?1)` and `(?&name)`);
`(?(VERSION>=n))` ("Unknown switch condition"); `(?J)` in every position
("Sequence (?J...) not recognized" - perl lets two groups share a name
inside `(?|...)`, which is a rule about branch reset rather than a flag);
and the non-atomic lookarounds in all four spellings, `(*napla:`,
`(*naplb:`, `(?*` and `(?<*`.

Plus:
`\b{wb}` and friends (later); `(?<name>)` with duplicate names via `(?|`;
`\N{U+263A}`; `(?^...)` caret to reset flags; `\g{-1}` relative
backreferences; `/n` no-capture; `/xx`. Perl's real difference from PCRE2 is
in §5.8 (full folding) and in how far `(?{})` is from anything this library
does.

**POSIX BRE and ERE.** BRE: `\(` `\)` `\{` `\}` are the operators; `*` at the
start of an RE or after `\(` or `^` is literal; `^` is an anchor only at
the start and `$` only at the end; `\+`, `\?`, `\|` are undefined in POSIX
and are the GNU extensions. ERE: `+`, `?`, `|`, `{`, `()` are operators
everywhere; `{` not starting a valid interval is undefined (glibc: literal,
probed and implemented as such - §5.18); backreferences are undefined
(glibc: accepted, and `GRX_SYNTAX_POSIX_ERE` refuses them since a
"portable" ERE must not use them; `GRX_SYNTAX_GNU_ERE` accepts). Bracket
expressions: no escapes inside; `]` first is literal; `[:class:]`,
`[=e=]`, `[.x.]`; a range endpoint may be a collating element. Anchors in
the middle of a BRE are literals. Matching is `LEFTMOST_LONGEST`
throughout, including inside groups by the POSIX subexpression rule.

**GNU BRE and ERE.** POSIX plus `\w \W \s \S \b \B \< \>`, `` \` `` and ``\'``,
`\|` `\+` `\?` in BRE, backreferences in ERE, `a**` accepted, `\{` in ERE
as a literal brace. `grep` and `sed` are line-oriented, so the vectors from
them are single-line subjects; glibc `regcomp()` is the oracle for
multi-line behaviour and `REG_NEWLINE`.

## 10. I-Regexp (RFC 9485)

I-Regexp is not a program's dialect. It is a *format*: a subset chosen so
that one pattern means the same thing to many libraries, defined as an XSD
regular expression less class subtraction, less the multi-character escapes,
and less Unicode blocks (RFC 9485 §3). JSONPath's `match()` and `search()`
functions are specified over it (RFC 9535 §2.4.6 and §2.4.7), which is what
this library is asked for.

**The name.** The RFC's title is *I-Regexp: An Interoperable Regular
Expression Format*; its §1.1 uses "I-Regexp" as a noun and "I-Regexps" as the
plural; its grammar's start production is `i-regexp`. It registers no media
type and no other identifier - §7 has no IANA actions - so there is no more
official spelling to adopt. `grx_syntax_name()` answers `i-regexp` and
`grx_syntax_from_name()` ignores case, so the document's own capitalisation
finds it.

### 10.1 A checking implementation, which is the point

RFC 9485 §3.1 distinguishes a *checking* implementation, which refuses
everything Figure 1 does not generate, from a non-checking one, which maps the
pattern onto another library and lets that library decide. It RECOMMENDS
checking. This front end is a checking one, and that is the only kind worth
adding to a library that already has ECMAScript: the mapping is three lines a
caller could have written, and what a caller cannot do for themselves is find
out that their pattern is not interoperable.

**The mapping in §5.3 is not a translation of the text.** It says to replace
unescaped dots outside classes with `[^\n\r]` and to envelope the result in
`^(?:` and `)$`. Applied to raw I-Regexp text, two of its assumptions fail:

| I-Regexp | means | wrapped as ECMAScript | means |
| --- | --- | --- | --- |
| `^a$` | the three characters `^`, `a`, `$` | `^(?:^a$)$` | the one character `a` |
| `\{` | a left brace | `^(?:\{)$` | the same - but a *bare* `{` is legal in neither, for opposite reasons |

`^` and `$` are NormalChars here (`%x00-27` covers `$`, and `%x5E-7A` begins
at `^`), and the grammar has no anchor at all. That is the single biggest
difference from every other dialect in this library.

### 10.2 What it refuses, with the production that refuses it

Everything in this table is legal ECMAScript. The middle column is the line of
Figure 1 that excludes it, which is what a failure should send a reader to.

| Pattern | Why | Diagnostic |
| --- | --- | --- |
| `\d` `\D` `\s` `\S` `\w` `\W` | not in `SingleCharEsc`; §3 removes the multi-character escapes because the dialects disagree - XSD's `\d` is `\p{Nd}` and almost everyone else's is `[0-9]` | `INVALID_ESCAPE` |
| `\i` `\I` `\c` `\C` | XSD's name escapes, absent for the same reason | `INVALID_ESCAPE` |
| `A` `\x41` `\0` `\cX` `\1` `\b` `\A` `\z` `\Q…\E` | not in `SingleCharEsc`. A non-ASCII character is written as itself; §1.1 makes a pattern a sequence of Unicode scalar values | `INVALID_ESCAPE` |
| `\$` | also not in `SingleCharEsc` - the character it would escape is not special | `INVALID_ESCAPE` |
| `\p{IsBasicLatin}` `\p{Letter}` `\p{gc=Lu}` `\p{Script=Latin}` `\p{lu}` | `charProp = IsCategory`, which is 36 case-sensitive names and nothing else. `\p{IsBasicLatin}` is the one §5.1 recommends and cannot spell - erratum 8505 | `UNKNOWN_PROPERTY` |
| `\p{Cs}` | `Others = %s"C" [ ( %s"c" / %s"f" / %s"n" / %s"o" ) ]` has no `s`, which matches NormalChar skipping the surrogate code points. `\p{Cn}` *is* legal | `UNKNOWN_PROPERTY` |
| `{` `}` `]` `a{,3}` | `NormalChar` skips `%x5B-5D` and `%x7B-7D`. Each must be written `\{`, `\}`, `\]` - and a `{` that begins no valid quantifier is not a literal brace either | `UNESCAPED_METACHARACTER` |
| `(?:a)` `(?=a)` `(?<=a)` `(?<n>a)` `(?i)a` `(?i:a)` `(?#c)` `(?>a)` `(?(1)a)` `(?R)` | `atom` has one group production, `( "(" i-regexp ")" )`. There is no flag anywhere in the grammar, so a caseless *pattern* cannot be written | `NOT_IN_DIALECT` |
| `a*?` `a+?` `a*+` `a**` `a{2}{3}` | `piece = atom [ quantifier ]`: one quantifier, and a quantifier is not an atom. So there is no lazy or possessive form to read a second one as | `DOUBLE_QUANTIFIER` |
| `[a-z-[aeiou]]` | class subtraction, the first thing §3 removes. It fails at the inner `[`, which is not a `CCchar` | `INVALID_CLASS_ITEM` |
| `[]` `[]a]` | `charClassExpr` requires an item, and `]` is not a `CCchar`. Neither ECMAScript's empty class nor POSIX's class-containing-`]` | `EMPTY_CLASS` |
| `[^]` | refused by the restriction stated in prose after Figure 1: by the grammar it would be a positive class whose one member is `^` | `NOT_IN_DIALECT` |
| `[--a]` `[a-b-c]` | a bare `-` is a member only where the production has one - right after `[` or `[^`, or right before `]` - and is never a range endpoint, `CCchar` skipping `%x2D`. `[\--a]` is that range | `INVALID_CLASS_ITEM` |
| `[\p{L}-z]` `[a-\p{L}]` | a range's endpoints are `CCchar`s and a `charClassEsc` is not one. Not a union of members either, which is what Perl makes of `[\d-z]` | `CLASS_ESCAPE_IN_RANGE` |

### 10.3 The anchoring is the operation, not the dialect

§4 gives I-Regexp XSD's Boolean semantics, where the whole string must match.
JSONPath wants that *and* a substring search from the same pattern. So the
front end anchors nothing, and a caller asks for what they want:

| JSONPath | here |
| --- | --- |
| `match(s, p)` | compile with `GRX_OPT_ANCHORED \| GRX_OPT_ANCHORED_END` |
| `search(s, p)` | compile with neither |

`GRX_OPT_ANCHORED_END` is honoured by lowering, as a `\z` assertion after the
whole pattern - the end of the subject and not the end of a line, so `abc`
does not match "abc\n" and `GRX_SEARCH_NOTEOL` does not reach it. That is
PCRE2's `PCRE2_ENDANCHORED`. `GRX_OPT_ANCHORED` is honoured by the search,
because what it says is "match only at the start offset" and a start offset is
not offset zero; an `\A` assertion would be a different rule wherever a search
begins past the start.

Both are new readers for old options. `GRX_OPT_ANCHORED` had been declared in
the public header since the scaffold and read by nothing at all, which a
dialect with no anchors of its own is what finally noticed.

Three cases worth stating, because a caller's own test table will hit them:

- The empty pattern matches only the empty string, so `match("", "")` is true
  and `match("a", "")` is false - while `search` of it is true for every
  subject, every string containing the empty substring.
- `match` is not "does the reported span reach the end". `a|ab` against "ab"
  reports 0-1 under leftmost-first, and the whole-string answer is still true,
  because the other branch reaches the end. The assertion is inside the
  program, so the engine finds that branch.
- A refused *pattern* and an exhausted *budget* are different answers.
  JSONPath turns an invalid regexp into `false`; a `GRX_ERR_LIMIT` decided
  nothing and must not become one.

### 10.4 Cost, the caller's options, and the two references

§8 names range quantifiers as the expense - `(a{2,4}){2,4}` and
`a{20,200000}` - and offers three mitigations: refuse nesting, refuse large
ranges, or detect the consumption. This library takes the third, so both of
those patterns are valid I-Regexp here and `GRX_Limits` is what refuses them:
`a{20,200000}` is `GRX_ERR_LIMIT` with `LIMIT_REPEAT_COUNT` at the default
`max_repeat_count`, and with that raised it is `LIMIT_PROGRAM_SIZE` instead. A
caller who wants it raises both. Nothing about the cost is ever
`GRX_ERR_SYNTAX`.

Every I-Regexp is regular - no backreferences and no lookaround - so
`grx_regex_facts()` reports `is_regular` and the Pike VM runs all of them,
which is what §8's "linear time and space" aspiration needs.

**What a caller's other options do here.** `grx_options_parse()` refuses every
letter, the dialect having no flag alphabet, but a caller may still set the
bits - which this library allows on purpose, a caller not being limited to what
the pattern text can say (§5.15). Two are worth stating because the answer is
not obvious:

- `GRX_OPT_CASELESS` folds simply. There is no caseless *pattern* in the
  grammar, and simple rather than full folding because a fold that makes one
  pattern character match two subject characters is not something XSD or RFC
  9485 contemplates: `ß` does not match "ss" here.
- `GRX_OPT_UNICODE_SETS` changes nothing. It selects ECMAScript's `v`-mode
  lowering for a class, and `v` differs only for a class with a *string* in
  it - which this grammar cannot write, having no `\q{...}` and no set
  operator. Measured, not assumed: the same program, instruction for
  instruction.

`GRX_OPT_EXTENDED` is inert, as it is for the POSIX and GNU rows: whitespace
stripping is a front end's `skip_ignorable` and those dialects have none. That
is a general gap rather than this dialect's - an option accepted and silently
not honoured - and it is the same shape as `GRX_OPT_ANCHORED`, which this work
found dead.

**There is no replacement grammar.** RFC 9485 defines a Boolean match and no
substitution, so the profile has no template sigil and `grx_regex_replace()`
refuses a template with `GRX_DIAG_NOT_IN_DIALECT` - distinct from the
`GRX_DIAG_DIALECT_NOT_IMPLEMENTED` a dialect whose template row is merely
unwritten gets. `GRX_REPLACE_LITERAL` needs no grammar and still works.

**The two references, and what each can answer.** No implementation of
I-Regexp answers for it, because it is a format rather than a program's
dialect. Two things do, and they answer different halves:

| Half | Reference | Why it can answer |
| --- | --- | --- |
| Is this an I-Regexp? | **iregexp-check 0.1.4**, a Rust parser with Python bindings | A checking implementation is defined by what it refuses (§3.1), so what can contradict this one is a second *reading of Figure 1*. Two readings that agree are evidence; one is an assertion. |
| Does this pattern match this string? | **libxml2 2.14.6**, through lxml's XSD pattern facet | §5.2: every I-Regexp *is* an XSD regexp and the mapping is the identity. A facet is anchored by definition, which is the whole-string Boolean §4 borrows from XSD. |

`make check-oracle-iregexp` runs both over 37,248 patterns and 13,200
pattern-and-subject rows; `make vectors-iregexp` writes the corpus the suite
commits. **JSONPath's `search()` has no reference at all** - a substring
question neither XSD nor RFC 9485 asks - so the unanchored path is stated in
`tests/unit/test_iregexp.cpp` rather than measured, and the corpus says so in
its own header.

### 10.5 What the oracle found, in both directions

**One defect of this library's, on the first run.** `a{3,1}` conforms to Figure
1 - `range-quantifier` puts no condition on the two numbers - and both
references accept it: iregexp-check parses it, libxml2 compiles it into a
pattern that matches nothing. This library refused it, because the shared
parser's default refuses an impossible repeat and nothing had asked whether
that default was right for this dialect. The row now sets
`allow_impossible_repeat`, and `[z-a]` is still refused, which is the same
question answered the other way: Figure 1 admits it, XSD does not, and §4 makes
XSD's semantics the dialect's - libxml2 refuses the pattern outright, so the
stricter reading has a reference behind it.

**Two defects of the references', each excluded by name and counted.**

| Reference | What it gets wrong | The pair that proves it |
| --- | --- | --- |
| iregexp-check 0.1.4 | A quantifier of **one digit only**: `a{9}` is accepted and `a{10}` refused, where Figure 1 says `QuantExact = 1*%x30-39` | The RFC's own §8 quotes `a{20,200000}` as an I-Regexp whose *cost* is a concern - a grammar that could not spell it could not have raised the concern. libxml2 accepts both |
| libxml2 2.14.6 | Its **general-category tables are older** than UCD 17.0: `\p{Cn}` is empty, so an unassigned code point is in no category at all while `\P{Cn}` matches it, and U+1F41F is in neither `So` nor `S` | `\p{Lu}` against U+10400 is true there, so it is not a plane limit; `\p{Cc}` against a tab is true, so it is not the construct. This library's tables are checked against V8's ICU by `check-oracle-properties` |
| libxml2 2.14.6 | A class range whose low end is **escaped** is read as a union: `[\--a]` matches `-` and `a` and not `0` | `[.-a]`, the same range with the low end unescaped, *is* a range there and matches `0`. XSD Appendix F is explicit that a `charRange` endpoint may be a `SingleCharEsc` |

The category skew is **measured rather than listed**: the differential asks both
references which of the 36 categories each subject belongs to, and excludes only
the rows where those answers differ. A list of code points would go stale the
moment either side's tables moved, and would go stale silently.


