# Conformance

The tests compare each syntax with the program it comes from. This page says
how many of those comparisons agree, per syntax. `make test` checks the table
against the vectors it runs, so a figure here that has gone stale fails the
build. [Conformance and testing](testing.md) says how the vectors are made and
what the oracles are.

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
