#!/usr/bin/env python3
"""Compare what a caseless backreference relates, pair by pair.

`(.)\\1` under a case-insensitive flag is asked of every ordered pair of
characters that any case mapping relates, in the reference and in this
library. A backreference has its own comparison in several engines, so a
library whose literals and classes agree can still disagree here: CPython
compares lowercase mappings, Perl compares full folds, and ECMAScript without
`u` compares by toUpperCase.

The pairs come from this Python's own case mappings. That decides only which
questions are put, never what either side answers.

Copyright 2026 by Corey Pennycuff
"""

import argparse
import json
import os
import subprocess
import sys

import oracle_env
import pcre2_runner
import posix_runner
import python_match

ROOT = oracle_env.ROOT

# Sequences no single-character pair can ask about: full folding only.
RUNS = [
    ("(ss)", "ssß"), ("(ß)", "ßss"), ("(.)", "ßSS"),
    ("(..)", "ssß"), ("(ff)", "ffﬀ"), ("(.)", "ﬀFF"),
    ("(s)", "sß"), ("(s)", "ß"), ("(ffi)", "ffiﬃ"),
    ("([ﬀ-ﬂ])", "ﬀff"), ("(ΐ)", "ΐΐ"),
]


def pairs():
    """Every ordered pair of distinct characters one case mapping links."""
    parent = {}

    def find(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    for code in range(0x110000):
        if 0xD800 <= code < 0xE000:
            continue
        for mapped in (chr(code).lower(), chr(code).upper(),
                       chr(code).title(), chr(code).casefold()):
            if len(mapped) == 1 and mapped != chr(code):
                parent[find(code)] = find(ord(mapped))
    classes = {}
    for code in list(parent):
        classes.setdefault(find(code), []).append(code)
    return sorted((a, b) for members in classes.values()
                  for a in members for b in members if a != b)


def lines(flags, cases, encoding):
    out = []
    for pattern, subject in cases:
        out.append("%s\t%s\t%s\n" % (flags, pattern.encode(encoding).hex(),
                                     subject.encode(encoding).hex()))
    return "".join(out)


def ask(command, text):
    """One `match`/`nomatch` boolean per line, from a hex-protocol driver."""
    finished = subprocess.run(command, input=text, capture_output=True,
                              text=True, check=True)
    answers = []
    for line in finished.stdout.splitlines():
        word = line.split(" ", 1)[0]
        if word not in ("match", "nomatch"):
            sys.exit("unexpected answer %r from %r" % (line, command[-1]))
        answers.append(word == "match")
    return answers


def ask_node(flags, cases):
    program = (
        "var t = JSON.parse(require('fs').readFileSync(0, 'utf8'));"
        "var r = new Map();"
        "console.log(JSON.stringify(t[1].map(function (c) {"
        "  var x = r.get(c[0]);"
        "  if (!x) r.set(c[0], x = new RegExp(c[0], t[0]));"
        "  return x.test(c[1]); })));")
    finished = subprocess.run(
        oracle_env.command("node",
                           ["node", "--regexp-interpret-all", "-e", program]),
        input=json.dumps([flags, cases]), capture_output=True, text=True,
        check=True)
    return json.loads(finished.stdout)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--driver", required=True, help="grx_match")
    options = parser.parse_args()

    every = pairs()
    text = [chr(a) + chr(b) for a, b in every]
    narrow = [s for s in text if max(map(ord, s)) < 256]
    bmp = [s for s in text if max(map(ord, s)) < 0x10000]
    single = [("^(.)\\1$", s) for s in text]
    runs = [("^%s\\1$" % g, s) for g, s in RUNS]

    perl = oracle_env.command(
        "perl", ["perl", os.path.join(ROOT, "tools", "corpus",
                                      "perl_match.pl")])
    # name, syntax, flags for the reference and for this library, the cases,
    # their encoding, and how to ask the reference. None of `cases` holds a
    # character the reference would read differently from this library for a
    # reason other than folding: without `u` ECMAScript reads UTF-16 units,
    # so the astral pairs are left to the run with it.
    table = [
        ("ecmascript /i", "ecmascript", "i", "i",
         [("^(.)\\1$", s) for s in bmp], "utf-8",
         lambda c, e: ask_node("i", c)),
        ("ecmascript /iu", "ecmascript", "iu", "iu", single, "utf-8",
         lambda c, e: ask_node("iu", c)),
        ("perl /i", "perl", "i", "i", single + runs, "utf-8",
         lambda c, e: ask(perl, lines("i", c, e))),
        ("perl /aai", "perl", "i", "i",
         [("(?aa)" + p, s) for p, s in single + runs], "utf-8",
         lambda c, e: ask(perl, lines("i", c, e))),
        ("python i", "python", "i", "i", single, "utf-8",
         lambda c, e: ask(python_match.command(), lines("i", c, e))),
        ("python ia", "python", "ia", "ia", single, "utf-8",
         lambda c, e: ask(python_match.command(), lines("ia", c, e))),
        ("pcre i", "pcre", "i", "i", [("^(.)\\1$", s) for s in narrow],
         "latin-1",
         lambda c, e: ask(pcre2_runner.command(), lines("i", c, e))),
        ("pcre iu", "pcre", "iu", "iu", single, "utf-8",
         lambda c, e: ask(pcre2_runner.command(), lines("iu", c, e))),
        ("pcre iuP", "pcre", "iuP", "iuP", single, "utf-8",
         lambda c, e: ask(pcre2_runner.command(), lines("iuP", c, e))),
        ("gnu-bre i", "gnu-bre", "ib", "ib",
         [("^\\(.\\)\\1$", s) for s in narrow], "latin-1",
         lambda c, e: ask(posix_runner.command("posix_match"), lines("ib", c, e))),
    ]

    failures = 0
    for name in ("node", "perl", "python", "pcre2", "glibc"):
        print("%s: %s" % (name, oracle_env.check_pin(name)))
    for name, syntax, _, flags, cases, encoding, reference in table:
        theirs = reference(cases, encoding)
        ours = ask([options.driver, syntax], lines(flags, cases, encoding))
        if len(theirs) != len(cases) or len(ours) != len(cases):
            sys.exit("%s: %d cases, %d and %d answers"
                     % (name, len(cases), len(theirs), len(ours)))
        wrong = [(case, t) for case, t, o in zip(cases, theirs, ours)
                 if t != o]
        failures += len(wrong)
        print("%-16s %5d cases, %5d related, %d disagreements"
              % (name, len(cases), sum(theirs), len(wrong)))
        for (pattern, subject), t in wrong[:12]:
            print("    /%s/ on %s: reference %s"
                  % (pattern, " ".join("U+%04X" % ord(c) for c in subject),
                     "matches" if t else "does not match"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
