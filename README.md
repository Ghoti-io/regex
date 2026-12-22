# Ghoti.io Regex

Regular expressions in C, across nineteen dialect profiles and one parser.
Four engines run the result: a Pike VM that is linear in the subject length, a
backtracking engine for the constructs no lockstep simulation can express, a
bit-state engine that is the backtracker with a memo and the linear bound
restored, and a lazy DFA that says where a match is without saying which path
found it.

## Dialects

This is what the library implements.

Thirteen dialect profiles compile and match: ECMAScript (legacy, `u` and `v`),
PCRE2, Perl, POSIX BRE and ERE, GNU BRE and ERE, Python, Vim backtracking and
NFA, I-Regexp (RFC 9485, the interoperable subset JSONPath is specified over),
RE2 and Rust.

Java has a JDK 25 syntax, match, iteration, replacement and split
implementation. Its bounded committed corpus passes, but the wider
differentials and eight-hour selected-dialect fuzz condition are separate
completion evidence; see [the Java readiness record](documentation/work-packages.md#java-readiness-evidence).
Ruby, Tcl, Emacs and RE/flex are named and report `GRX_ERR_UNSUPPORTED`.
.NET compiles, matches, replaces and splits; balancing groups are refused.

| Dialect | What it means here |
| --- | --- |
| ECMAScript, PCRE2, Perl, POSIX BRE, POSIX ERE, GNU BRE, GNU ERE, Python, Vim backtracking, Vim NFA, I-Regexp, RE2, Rust | Compiles and matches, on whichever engine can run the pattern. |
| Java | JDK 25.0.4.1+1 baseline: syntax and operations implemented; dialect completion awaits the six evidence conditions below. JDK 27+35 is a separate forward comparison. |
| .NET | .NET 10.0.13 baseline: syntax, class subtraction, matching, replacement templates and splitting implemented, each measured against the pinned reference. Balancing groups are refused and deferred. A bounded result rather than .NET conformance: no differential and no imported corpus yet. |
| Ruby, Tcl, Emacs, RE/flex | Named. A pattern reports `GRX_ERR_UNSUPPORTED`. |

The Vim profiles select grammar and behavior compatibility with forced Vim
engine 1 (`GRX_SYNTAX_VIM_BACKTRACK`, `vim-backtrack`) or engine 2
(`GRX_SYNTAX_VIM_NFA`, `vim-nfa`). These are compatibility choices, independent
of which library execution engine runs the compiled pattern. Matching uses
string subjects and the pinned options; see
[the compatibility contracts](documentation/dialects.md). Assertion bodies,
deferred continuations and atomic caller contexts retain their measured capture
and marker ownership, including when a later continuation fails.
Search-local inherited context resets on each public search call, including when
one compiled regex and Match object are reused at different start offsets.

RE2 and Rust are the two where a *refusal* is the point. Neither has
backreferences or lookaround, because neither can be run in linear time, so
a pattern this library accepts under `re2` or `rust` is one
`GRX_ENGINE_PIKE` is guaranteed to run - and asking for that engine by name
is how the tests check it rather than assert it.

## Before you call it

- Options that dialects spell differently (`/i`, `re.I`, `(?i)`) are one set of `GRX_Option` bits. They are accepted even for a dialect whose own syntax cannot write them, because the caller is not limited to the pattern text.
- Subjects are UTF-8 or bytes, and offsets are bytes. For ECMAScript there is also `run.h`: a regex compiled with `GRX_OPT_UTF16` matches UTF-16 and Latin-1 text by the rules of a JavaScript engine, with offsets in code units, and can be run a bounded amount of work at a time. A compile can be asked to report as it goes and be ended (`grx_regex_compile_polled()`).
- A `GRX_Regex` is immutable and holds no match state, so one may be used from several threads. The mutable part is `GRX_Match`.
- "No match" is an `int *` out parameter. The return value is reserved for things that went wrong. `0` is success. `GRX_ERR_SYNTAX` arrives with a byte offset into the pattern and a message, in a caller-supplied `GRX_Error`.
- `GRX_Limits` caps every unbounded quantity, and most fields have a non-zero default. `(a+)+$` against a long run of `a` is the case they exist for: `max_steps` and `max_backtrack` turn it into `GRX_ERR_LIMIT`. `0` means no limit. `grx_limits_unlimited()` is the all-zero structure.
- Every allocation goes through the `GRX_Allocator` the caller supplied, which is cutil's vtable. `NULL` is the default. A failing call allocates nothing the caller has to free.

| Engine | What it means here |
| --- | --- |
| `GRX_ENGINE_PIKE` | Linear in the subject length. Asking for it by name returns `GRX_ERR_UNSUPPORTED` when the program is not regular. |
| `GRX_ENGINE_BITSTATE` | The backtracker with a memo, for a program that memo can cover. |
| `GRX_ENGINE_BACKTRACK` | Everything else those two refuse, bounded by the limits. |
| `GRX_ENGINE_DFA` | Linear in the subject and independent of the program's size, over the regular subset, leftmost-longest, without UTF mode, on an unanchored search. A state is a *set* of program counters, so it reports the extent and never which path found it: a search that needs groups reads them off the span it found rather than off the subject. |
| `GRX_ENGINE_AUTO` | The lazy DFA wherever it applies, then the Pike VM when the program is regular. A backreference, a lookaround, an atomic group, a possessive quantifier, a script run, a recursion, a conditional or a backtracking control verb is not. Of those, a memoizable program runs on the bit-state engine; the rest run on the backtracker. |

## Examples

```c
#include <ghoti.io/regex/regex.h>
#include <stdio.h>

int main(void) {
  GRX_Error error;
  GRX_Regex * regex = NULL;

  if (grx_regex_compile_with_allocator("(\\w+)@(\\w+)", 11,
          GRX_SYNTAX_ECMASCRIPT, GRX_OPT_CASELESS | GRX_OPT_UTF, NULL, NULL,
          &error, &regex) != GRX_OK) {
    fprintf(stderr, "%s at offset %zu\n", error.message, error.offset);
    return 1;
  }

  GRX_Match * match = NULL;
  grx_match_create(regex, NULL, &match);

  const char * subject = "write to Corey@example";
  int matched = 0;
  grx_regex_search(regex, subject, 22, 0, GRX_ENGINE_AUTO, NULL, match,
      &matched);

  if (matched) {
    GRX_Capture user;
    grx_match_group(match, 1, &user);
    printf("%.*s\n", (int)(user.end - user.start), subject + user.start);
  }

  grx_match_destroy(match);
  grx_regex_free(regex);
  return 0;
}
```

```
Corey
```

`examples/regex_info.c` prints what a dialect has and tries a pattern in it.
`examples/posix_stream.c`, `perl_extract.c`, `vim_substitute.c`,
`python_split.c`, `iregexp_jsonpath.c` and `linear_guarantee.c` are one
program per family; the last is the two linear dialects, where a construct
being refused at compile time is what buys the linear-time bound.
`examples/json_schema_provider.c` is this engine behind `text`'s JSON Schema
`pattern` keyword. `examples/java_named.c` is Java's and
`examples/dotnet_ecmascript.c` is .NET's.

To build and run one, install `cutil` and `unicode` into a private prefix,
then from this directory:

```sh
make examples PREFIX=/path/to/private-prefix
build/linux/release/apps/examples/java_named
```

That one checks Java `U` flag parsing, Unicode text in named captures and
byte spans, `${name}` replacement, and a negative-limit `Pattern.split`
result. A failed operation or an unexpected value exits nonzero, so it is a
check rather than a demonstration; `tools/check_programs.sh` runs it under
the sanitizers for the same reason.

`dotnet_ecmascript` is the same shape for .NET: it checks the class
subtraction `[a-z-[aeiou]]`, a repeated group name merging into one group,
and the four option bits that are `RegexOptions.ECMAScript` - which has no
inline spelling on .NET, so a caller sets them and `grx_options_parse()`
cannot reach them. Each expected answer in it is a row measured against the
pinned .NET oracle and committed in `tests/data/probe/dotnet.json`.

## Compile and link

Once the library is installed, pkg-config carries the include path, the
library, and its dependencies:

```bash
cc -o show show.c $(pkg-config --cflags --libs ghoti.io-regex-0)
```

The module name ends in the major version, `-0` for this release, so two
majors can be installed side by side. A build made with `make BRANCH=-dev`
installs `ghoti.io-regex-dev` instead.

## Building the library

[cutil](https://github.com/Ghoti-io/cutil) and
[unicode](https://github.com/Ghoti-io/unicode) must already be installed
where pkg-config can see them. Case folding, segmentation, `\N{NAME}` and
script runs read the Unicode library. A dependency it cannot find is a hard
error naming the fix.

`text` is optional. The two JSON Schema programs link it when pkg-config
finds it, and are skipped when it does not.

```bash
make
make test
sudo make install
```

From the parent of a suite checkout:

```bash
./suite/install.sh
export PKG_CONFIG_PATH="$PWD/.local/share/pkgconfig"
make -C libs/regex test PREFIX="$PWD/.local"
```

`make test` is the suite. `make help` lists the rest, including
`make test-asan` and `make test-valgrind`. The oracle images are named in
`tools/oracle/containers/IMAGES`.

| Target | What it does |
| --- | --- |
| `make examples` | The programs under `examples/` |
| `make check-oracles` | Differentials against pinned reference engines, in containers |
| `make oracle-version` | Print which reference would answer |
| `make fuzz` | Pattern, subject, cross-engine, and stepped-search harnesses |
| `make docs` | The Doxygen manual, into `./docs` |

## The API

Everything is prefixed `grx_` / `GRX_`, under `<ghoti.io/regex/...>`.

**Dialects.** `GRX_Syntax` names one syntax. `grx_syntax_spec()` returns it
as data: a set of feature bits, so a construct is accepted or rejected in
one place. `grx_syntax_from_name()` maps a spelling (`"pcre"`,
`"posix-ere"`) to the enum.

**Compiling.** `grx_pattern_parse()` produces a syntax tree with the dialect
differences resolved. `grx_regex_compile()` goes straight to a `GRX_Regex`
when the tree is not wanted. "This is not valid PCRE" is a statement about
the text, and a caller that is linting wants it without a program.

**Matching.** `grx_regex_search()` finds the first match at or after an
offset. `grx_regex_match()` requires the match to begin there.
`grx_regex_replace()` and `grx_regex_split()` cover the template grammars of
the dialects that have them.

[Dialects](#dialects) is what is implemented.
[Before you call it](#before-you-call-it) is what that changes about a call.

## Dependencies

Found through pkg-config, and the installed `.pc` file names them, so a
program that links `ghoti.io-regex-0` links these too.

- [ghoti.io-cutil](https://github.com/Ghoti-io/cutil) — the allocator.
- [ghoti.io-unicode](https://github.com/Ghoti-io/unicode) — the Unicode Character Database: every `\p{...}` set, case folding, segmentation, `\N{NAME}` and script runs.

`text` is optional, and the dependency points the other way: `text` does
not depend on `regex`. This library fills in the provider `text` uses for
JSON Schema `pattern` and `patternProperties`.

## Documentation

| Page | What it settles |
| --- | --- |
| [documentation/design.md](documentation/design.md) | The pipeline, the four engines, memory, limits, errors |
| [documentation/development.md](documentation/development.md) | Where the code is, the three representations, and how to add a dialect, an engine or a construct |
| [documentation/dialects.md](documentation/dialects.md) | Which constructs each syntax has, and where implementations disagree |
| [documentation/ecmascript-audit.md](documentation/ecmascript-audit.md) | What a JavaScript engine would find missing or different |
| [documentation/unicode.md](documentation/unicode.md) | Which Unicode data this library still owns, and which it reads from `unicode` |
| [documentation/testing.md](documentation/testing.md) | Oracles, the vector format, fuzzing |
| [documentation/work-packages.md](documentation/work-packages.md) | What each work package produced, and what "done" means for a dialect and for a release |

`make docs` builds the manual.

## Status

Fifteen dialects have parsers. The thirteen profiles above compile
and match on whichever of the four engines can run the pattern. Java and
.NET are in progress. The other four report `GRX_ERR_UNSUPPORTED`.

### Conformance

`make test` runs the checked-in conformance vectors and prints this table.
Every expectation in them is a reference implementation's, taken from the
pinned oracle in `tools/oracle/containers/IMAGES`; none is this library's own
output. The corpora are committed, so the run needs no oracle, no container
engine and no network.

| Dialect | Vectors | Pass | Notes |
| --- | ---: | ---: | --- |
| `i-regexp` | 30,015 | 100.00% | generated from two references, RFC 9485 naming none: iregexp-check 0.1.4 for the syntax, libxml2 2.14.6 for XSD's semantics |
| `ecmascript` | 28,995 | 100.00% | test262, plus generated from node 26.13; 436 of them hold an unpaired UTF-16 surrogate and carry `options: wtf8` |
| `perl` | 11,705 | 100.00% | perl 5.44's `re_tests`, plus generated: full folds, `\N{}` names, boundaries, and property names with more than one reading; 8 excluded |
| `vim-backtrack` | 15,701 | 100.00% | forced Vim 9.2.1129 engine 1 |
| `vim-nfa` | 15,854 | 100.00% | forced Vim 9.2.1129 engine 2 |
| `re2` | 2,958 | 100.00% | generated from Go 1.25.14's `regexp`, which carries Unicode 15.0.0 |
| `rust` | 2,820 | 100.00% | generated from the `regex` crate 1.13.1, which carries UCD 16.0.0; 1 excluded |
| `python` | 2,177 | 100.00% | generated from CPython 3.14.7 |
| `pcre` | 1,869 | 100.00% | PCRE2 10.46's `testinput` |
| `dotnet` | 523 | 99.04% | generated from .NET 10.0.13; 8 of them hold an unpaired UTF-16 surrogate and carry `options: wtf8`, 186 are the escape alphabet swept letter by letter in both contexts after seven of them turned out to be read here and refused there, and 27 are the quantified zero-width assertions .NET accepts and this library refused. **The 5 known gaps are in this denominator and counted as failures**, which is why the rate is not 100%: the balancing-group spellings and the explicit group numbers are refused. `\w` used to be here too and is not: its word set was measured by category and is now `GRX_WORD_LETTER_MARK_DIGIT`. Each is named in `known-gaps.txt` and excluded by its own gate |
| `java` | 413 | 100.00% | bounded committed syntax and match vectors from Temurin 25.0.4.1+1; live differential cases and excluded cases are outside this denominator. The escape alphabet and what its letters *mean* are in this corpus rather than only in the differential, which is what took it from 136: an escape a fresh clone cannot ask about is an escape with no offline gate, and the semantics half is where the JDK's backtracking `\R` was found |
| `gnu-ere` | 270 | 100.00% | Spencer's cases, answered by glibc 2.41 |
| `posix-ere` | 245 | 100.00% | Spencer's cases, where glibc and musl agree |
| `gnu-bre` | 159 | 100.00% | as `gnu-ere` |
| `posix-bre` | 135 | 100.00% | as `posix-ere` |

Vim assertion captures, marker ownership and repeat activation are covered by
public profile regressions, allocation-failure tests and explicit execution
budget controls. Combining atoms, collection marks, newline paths, lookbehind boundaries and
competing scalar frontiers have paired reference-authored vectors, including
all 380 formerly skipped composing rows per profile. Run `make test tools` to reproduce the conformance
and public regression checks.

Read the denominators with the rates: they differ by two orders of magnitude,
and 100% of 135 vectors is a smaller claim than 100% of 28,995.

The earlier `rust` gap is closed. It turned out not to be one row: `(a*)+b`
under `U` reported group 1 as 1-2
where both references report 0-2, and enumerating the shape rather than
sampling it found 62 such rows in 5,040 - a whole cell rather than an
oddity. Neither reference backtracks, so a loop over a body that can match
empty ends for them where the simulation has already been, which is not any
of the three empty-iteration rules a backtracking dialect can hold. The
library now has a fourth, and the Pike VM, the backtracker and the
bit-state engine all compute it.

Before that there were five, and where those were
there is now `\U`, `\L`,
`\F`, `\u` and `\l` - Perl's case transforms over the pattern source, the
operators its own `re_tests` calls "\l works in []". The nine excluded rows
are ones where the reference's own answer is demonstrably wrong; each carries
the reproduction in `tests/data/vectors/known-gaps.txt`, and the count is
printed beside the rate wherever the rate appears, because a rate that rose
because rows left the denominator has to say so. A gap that is closed is
removed from that file in the commit that closes it, and the runner fails on
an entry whose record has started passing, so the file cannot drift into a
list of what once was.

A rate is not the whole of "done" for a dialect:
[documentation/work-packages.md](documentation/work-packages.md) §2 lists six
conditions and this is one of them.

## License

LGPL-3.0-only. See [COPYING.LESSER](COPYING.LESSER) for the license, and
[COPYING](COPYING) for the GPL text it is written as additional permissions
on top of.

Contributions are not being accepted at this time; see
[CONTRIBUTING.md](CONTRIBUTING.md) for what is useful instead.
