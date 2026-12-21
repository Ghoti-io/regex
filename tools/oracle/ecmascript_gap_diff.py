#!/usr/bin/env python3
"""Ask three engines for the required answer of every ECMAScript gap row.

tests/data/ecmascript_gaps/gaps.tsv says, for each case this library's UTF-8
entry points get wrong, what ECMA-262 requires. That column was written from the specification,
and this is what checks it: V8, JavaScriptCore and SpiderMonkey are each asked
every row. An engine named in a row's last column is known to answer otherwise,
and it fails here if it stops doing so.

A "compile:limit" alternative is this library's own refusal and no engine
gives it, so such a row also names the answer an engine gives.

Copyright 2026 by Corey Pennycuff
"""

import json
import os
import re
import subprocess
import sys

import oracle_env

HERE = os.path.dirname(os.path.abspath(__file__))
ROWS = os.path.join(os.path.dirname(os.path.dirname(HERE)), "tests", "data",
                    "ecmascript_gaps", "gaps.tsv")

# The three shells differ only in how they read a line and print one.
PROGRAM = r"""
var rows = %s;
var out = rows.map(function (row) {
  var all = row[0] === "all", regex;
  try { regex = new RegExp(row[2], row[1] + "d" + (all ? "g" : "")); }
  catch (error) { return "syntax"; }
  var subject = row[3];
  if (all) {
    return Array.from(subject.matchAll(regex), function (m) {
      return Array.from(m.indices, function (p) { return p || null; });
    });
  }
  var m = regex.exec(subject);
  return m ? [Array.from(m.indices, function (p) { return p || null; })] : [];
});
(typeof print === "function" ? print : console.log)(JSON.stringify(out));
"""

ENGINES = (
    ("node", ["node", "--regexp-interpret-all"]),
    ("jsc", ["jsc"]),
    ("spidermonkey", ["js"]),
)


def decode(text):
    return re.sub(r"<U\+([0-9A-F]+)>", lambda m: chr(int(m.group(1), 16)), text)


def read_rows():
    rows = []
    with open(ROWS, encoding="utf-8") as handle:
        for line in handle:
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            fields = line.split("\t")
            if len(fields) != 10:
                sys.exit("gaps.tsv: not ten fields: %r" % line)
            rows.append(fields)
    return rows


def byte_offsets(subject):
    """UTF-16 index to WTF-8 byte offset; a pair's interior has none."""
    offsets = {}
    units = at = 0
    for character in subject:
        offsets[units] = at
        units += 2 if ord(character) > 0xFFFF else 1
        at += len(character.encode("utf-8", "surrogatepass"))
    offsets[units] = at
    return offsets


def joined(subject):
    """A JavaScript string has no way to hold the pair and not the character."""
    return subject.encode("utf-16-le", "surrogatepass").decode(
        "utf-16-le", "surrogatepass")


def render(answer, subject, unit):
    if answer == "syntax":
        return "compile:syntax"
    if not answer:
        return "nomatch"
    offsets = byte_offsets(subject)

    def offset(index):
        if unit == "units":
            return str(index)
        return str(offsets.get(index, "interior"))

    return ";".join(
        " ".join("-" if pair is None
                 else "%s-%s" % (offset(pair[0]), offset(pair[1]))
                 for pair in match)
        for match in answer)


def main():
    rows = read_rows()
    asked = []
    for row in rows:
        _, mode, _, flags, pattern, subject = row[:6]
        asked.append([mode, "" if flags == "-" else flags,
                      decode(pattern), joined(decode(subject))])
    program = PROGRAM % json.dumps(asked)

    failures = 0
    scratch = os.path.join(os.path.dirname(os.path.dirname(HERE)), "build",
                           "oracle-ecmascript-gaps")
    os.makedirs(scratch, exist_ok=True)
    script = os.path.join(scratch, "rows.js")
    with open(script, "w", encoding="utf-8") as handle:
        handle.write(program)

    for name, argv in ENGINES:
        print("%s: %s" % (name, oracle_env.check_pin(name)))
        finished = subprocess.run(
            oracle_env.command(name, argv + [script]),
            capture_output=True, text=True, check=True)
        for row, sent, answer in zip(rows, asked, json.loads(finished.stdout)):
            got = render(answer, sent[3], row[7])
            required = row[6].split(" | ")
            dissents = name in ([] if row[9] == "-" else row[9].split(","))
            if (got in required) == dissents:
                failures += 1
                print("%s %s /%s/%s on %r: %s answers %r, required %r%s"
                      % (row[0], row[1], row[4], row[3], row[5], name, got,
                         row[6], " (listed as dissenting)" if dissents else ""))
    print("ecmascript gaps: %d rows, %d engines, %d disagreements"
          % (len(rows), len(ENGINES), failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
