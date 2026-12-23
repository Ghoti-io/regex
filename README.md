# Ghoti.io Regex

Search, capture, replace and split text with regular expressions, in the syntax
you already know. You name the kind of pattern you have, such as PCRE,
JavaScript, Python or POSIX, and Regex follows that language's rules, including
the small differences between them.

It is written in C17, works from C++, and is part of the
[Ghoti.io suite](https://github.com/Ghoti-io/suite).

**Contents:** [A first look](#a-first-look) · [Get it](#get-it) · [Which syntax?](#which-syntax) · [What's in the box](#whats-in-the-box) · [Examples](#examples) · [Good to know](#good-to-know) · [Engines](#engines) · [Learn more](#learn-more) · [Status](#status-and-platforms) · [Working on Regex](#working-on-regex)

## A first look

This program, `show.c`, prints every price in a string:

```c
#include <ghoti.io/regex/regex.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  const char * text = "tea $3.50, coffee $4.25, cake $6";

  GRX_Regex * regex = NULL;
  if (grx_regex_compile("\\$\\d+(\\.\\d\\d)?", GRX_SYNTAX_PCRE, GRX_OPT_NONE,
          &regex) != GRX_OK) {
    return 1;
  }
  GRX_Match * match = NULL;
  if (grx_match_create(regex, NULL, &match) != GRX_OK) {
    grx_regex_free(regex);
    return 1;
  }

  // Each call carries on from the match before it.
  GRX_Result result;
  int found = 0;
  while ((result = grx_regex_search_next(regex, text, strlen(text), NULL,
              match, &found)) == GRX_OK && found) {
    GRX_Capture price;
    if (grx_match_span(match, &price) == GRX_OK) {
      printf("%.*s\n", (int)(price.end - price.start), text + price.start);
    }
  }

  grx_match_destroy(match);
  grx_regex_free(regex);
  return result == GRX_OK ? 0 : 1;
}
```

It prints:

```
$3.50
$4.25
$6
```

## Get it

Regex comes with the Ghoti.io suite. Follow the
[suite's instructions](https://github.com/Ghoti-io/suite) to build and install
the libraries, then compile your program with:

```bash
cc -o show show.c $(pkg-config --cflags --libs ghoti.io-regex-0)
```

The suite's "Use a library in your program" section covers the setup this
command needs.

## Which syntax?

| My pattern comes from... | Use |
| --- | --- |
| Nowhere special | `GRX_SYNTAX_PCRE` |
| JavaScript, or a JSON Schema | `GRX_SYNTAX_ECMASCRIPT` |
| Perl | `GRX_SYNTAX_PERL` |
| Python | `GRX_SYNTAX_PYTHON` |
| Go, or anything else that uses RE2 | `GRX_SYNTAX_RE2` |
| Rust | `GRX_SYNTAX_RUST` |
| `grep` and `sed` on Linux | `GRX_SYNTAX_GNU_BRE`, or `GRX_SYNTAX_GNU_ERE` for `grep -E` |
| The POSIX standard | `GRX_SYNTAX_POSIX_BRE`, `GRX_SYNTAX_POSIX_ERE` |
| Vim | `GRX_SYNTAX_VIM_BACKTRACK`, `GRX_SYNTAX_VIM_NFA` (Vim has two engines) |
| JSONPath | `GRX_SYNTAX_IREGEXP` |
| Java | `GRX_SYNTAX_JAVA` |
| .NET | `GRX_SYNTAX_DOTNET`, except balancing groups |

Ruby, Tcl, Emacs and RE/flex have names in the API too, but they are not built
yet.

## What's in the box

[`regex.h`](include/ghoti.io/regex/regex.h) includes everything.

| I want to... | Header | Start with |
| --- | --- | --- |
| Prepare a pattern for use | [`compile.h`](include/ghoti.io/regex/compile.h) | `grx_regex_compile_with_allocator()` |
| Find a match | [`exec.h`](include/ghoti.io/regex/exec.h) | `grx_regex_search()` |
| Find every match | [`exec.h`](include/ghoti.io/regex/exec.h) | `grx_regex_search_next()` |
| Match only at one position | [`exec.h`](include/ghoti.io/regex/exec.h) | `grx_regex_match()` |
| Get a group by number or by name | [`exec.h`](include/ghoti.io/regex/exec.h) | `grx_match_group()`, `grx_match_group_named()` |
| Replace what matched | [`subst.h`](include/ghoti.io/regex/subst.h) | `grx_regex_replace()` |
| Split a string | [`subst.h`](include/ghoti.io/regex/subst.h) | `grx_regex_split()` |
| Check a pattern without running it | [`pattern.h`](include/ghoti.io/regex/pattern.h) | `grx_pattern_parse_with_allocator()` |
| Let a user name the syntax, or give flags such as `im` | [`syntax.h`](include/ghoti.io/regex/syntax.h) | `grx_syntax_from_name()`, `grx_options_parse()` |
| Search UTF-16 text, or search a little at a time (JavaScript syntax) | [`run.h`](include/ghoti.io/regex/run.h) | `grx_run_create()` |

## Examples

### Get one part of a match

```c
#include <ghoti.io/regex/regex.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  const char * pattern = "(\\w+)@(\\w+)";
  const char * text = "write to Corey@example";

  GRX_Error error;
  GRX_Regex * regex = NULL;
  if (grx_regex_compile_with_allocator(pattern, strlen(pattern),
          GRX_SYNTAX_ECMASCRIPT, GRX_OPT_CASELESS | GRX_OPT_UTF, NULL, NULL,
          &error, &regex) != GRX_OK) {
    fprintf(stderr, "%s at offset %zu\n", error.message, error.offset);
    return 1;
  }

  GRX_Match * match = NULL;
  int found = 0;
  GRX_Result result = grx_match_create(regex, NULL, &match);
  if (result == GRX_OK) {
    result = grx_regex_search(regex, text, strlen(text), 0, GRX_ENGINE_AUTO,
        NULL, match, &found);
  }

  GRX_Capture user;  // Group 0 is the whole match, so this is group 1.
  if (result == GRX_OK && found && grx_match_group(match, 1, &user) == GRX_OK) {
    printf("%.*s\n", (int)(user.end - user.start), text + user.start);
  }

  grx_match_destroy(match);
  grx_regex_free(regex);
  return result == GRX_OK ? 0 : 1;
}
```

It prints `Corey`.

### Replace

```c
#include <ghoti.io/regex/regex.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  const char * text = "Lovelace, Ada; Hopper, Grace";
  const char * swap = "$2 $1";

  GRX_Regex * regex = NULL;
  if (grx_regex_compile("(\\w+), (\\w+)", GRX_SYNTAX_PCRE, GRX_OPT_NONE,
          &regex) != GRX_OK) {
    return 1;
  }

  // Without GRX_REPLACE_GLOBAL, only the first match is replaced.
  GRX_Text out;
  GRX_Result result = grx_regex_replace(regex, text, strlen(text), swap,
      strlen(swap), GRX_REPLACE_GLOBAL, NULL, NULL, NULL, &out);
  if (result == GRX_OK) {
    printf("%.*s\n", (int)out.length, out.data);
    grx_text_free(&out);
  }

  grx_regex_free(regex);
  return result == GRX_OK ? 0 : 1;
}
```

It prints `Ada Lovelace; Grace Hopper`. Replacement text follows the pattern's
language as well: `$1` here is `\1` in Python.

There is a program for each family of syntax in [`examples/`](examples).

## Good to know

- **"No match" is not an error.** The return value says whether the search ran.
  Whether it found anything is in the last argument.
- **Say so if your text is UTF-8.** The PCRE, JavaScript, POSIX and GNU syntaxes
  match one byte at a time unless you pass `GRX_OPT_UTF`. The others always read
  UTF-8. Positions are byte offsets either way.
- **A group that took no part in the match** has `GRX_NPOS` as its start and
  end. Check for it before you print.
- **Share the regex, not the match.** Any number of threads can use one
  `GRX_Regex`. Give each its own `GRX_Match`.
- **A slow pattern stops instead of hanging.** Some patterns can take almost
  forever on the wrong text, so there are limits on the work, and going over one
  gives `GRX_ERR_LIMIT`. To change them, start from `grx_limits_default()`.
- **For patterns you don't trust,** also consider `GRX_SYNTAX_RE2` or
  `GRX_SYNTAX_RUST`. They leave out the features that make a search slow.
- **`NULL` works for the options, limits and allocator.** It means the default.

## Engines

Four engines run the result of compiling a pattern. `GRX_ENGINE_AUTO` picks one
for you, and is almost always what you want.

| Engine | What it means here |
| --- | --- |
| `GRX_ENGINE_AUTO` | The fastest engine that can run your pattern. |
| `GRX_ENGINE_DFA` | Fastest, and finds only where the match is, not its groups. Runs the fewest patterns. |
| `GRX_ENGINE_PIKE` | Time grows in step with the length of the text. No backreferences or lookaround. |
| `GRX_ENGINE_BITSTATE` | Backtracking that never repeats work. Uses more memory on long text. |
| `GRX_ENGINE_BACKTRACK` | Runs every pattern, and relies on the limits to stop slow ones. |

Naming an engine that cannot run your pattern gives `GRX_ERR_UNSUPPORTED`.

## Learn more

- [Dialects](documentation/dialects.md): what each syntax has, and where they
  disagree
- [ECMAScript](documentation/ecmascript-audit.md): notes for a JavaScript engine
- [Design](documentation/design.md): how the engines, limits and errors work
- [Unicode](documentation/unicode.md): where the character data comes from
- [Development](documentation/development.md): the source layout, and how to add
  a syntax
- [Testing](documentation/testing.md) and
  [work packages](documentation/work-packages.md): how the results are checked,
  and what is finished

For the full reference, run `make docs` and open `docs/html/index.html`.

## Status and platforms

Regex has not had its first release, so its API can still change.

Fifteen dialects have parsers. Java and .NET are the newest of them and the
least tested, and .NET refuses balancing groups and explicit group numbers. The
other four report `GRX_ERR_UNSUPPORTED`.

| Platform | State |
| --- | --- |
| Linux | The main platform, tested with every change |
| Windows | Has run on Windows 11, built with MinGW; tested less often than Linux |
| macOS | Has build support, but no confirmed test results |

The tests compare each syntax with the program it comes from. This is how many
of those comparisons agree. The table is checked by `make test`.

| Syntax | Cases | Agree |
| --- | ---: | ---: |
| `i-regexp` | 30,015 | 100.00% |
| `ecmascript` | 28,995 | 100.00% |
| `perl` | 11,705 | 100.00% |
| `vim-backtrack` | 15,701 | 100.00% |
| `vim-nfa` | 15,854 | 100.00% |
| `re2` | 2,958 | 100.00% |
| `rust` | 2,820 | 100.00% |
| `python` | 2,177 | 100.00% |
| `pcre` | 1,869 | 100.00% |
| `dotnet` | 523 | 99.04% |
| `java` | 413 | 100.00% |
| `gnu-ere` | 270 | 100.00% |
| `posix-ere` | 245 | 100.00% |
| `gnu-bre` | 159 | 100.00% |
| `posix-bre` | 135 | 100.00% |

## Working on Regex

Regex needs [CUtil](https://github.com/Ghoti-io/cutil), for its memory
allocator, and [Unicode](https://github.com/Ghoti-io/unicode), for character
properties and case folding. The suite installs them for you. The tests also
need [GoogleTest](https://github.com/google/googletest), and the fuzzers need
Clang. If [Text](https://github.com/Ghoti-io/text) is installed, two extra
programs that use its JSON Schema support are built.

From the directory that holds `suite/` and `libs/`, after a local install:

```bash
export PKG_CONFIG_PATH="$PWD/.local/share/pkgconfig"
make -C libs/regex test PREFIX="$PWD/.local"
```

| Command | What it does |
| --- | --- |
| `make test` | Runs the tests |
| `make test-asan` | Runs them with memory and undefined-behavior checks |
| `make examples` | Builds the programs in `examples/` |
| `make check-oracles` | Compares results with the original engines (needs containers) |
| `make bench` | Times it against the C library's regex functions |
| `make fuzz` | Builds and runs the fuzzers |
| `make help` | Lists everything else |

## License

LGPL-3.0-only. See [COPYING.LESSER](COPYING.LESSER) for the license, and
[COPYING](COPYING) for the GPL text it is written as additional permissions
on top of.

Contributions are not being accepted at this time; see
[CONTRIBUTING.md](CONTRIBUTING.md) for what is useful instead.
