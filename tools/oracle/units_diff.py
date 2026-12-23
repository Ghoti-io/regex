#!/usr/bin/env python3
"""Compare run.h with three JavaScript engines, in code units.

match_diff.py compares the UTF-8 engines with V8 and has to leave out what
UTF-8 cannot say: an astral character without `u`, a pattern with one in it, a
match that begins or ends between the halves of a pair, `lastIndex` inside
one. Those are what this generates most of. Surrogates of both kinds are in
the patterns and the subjects, alone and in pairs, and every search starts at
an index chosen without looking at what is there.

Two differences are known, and KNOWN holds the rows that show them. With `u`, a
search from between the halves of a pair is made at the character the pair is,
and ECMA-262 (22.2.7.2) then makes the match begin at `lastIndex`, where the
caller asked. V8, and SpiderMonkey whose matcher is V8's, report the start of
the character, one before; their answer is restated. And with `u` the matcher
is given a list of code points, so that there is no position between the
halves of a pair for a match to begin or end at. All three engines give one
now and then, always around an assertion; such an answer is set aside.

V8, JavaScriptCore and SpiderMonkey are asked every row. Where the answers
that are left agree, theirs must be this library's. Where they do not, it is
counted under the engine that stands alone, and this library must side with
one of them; the counts are printed, because a class of row the references
cannot settle is one the specification has to.

Usage:
    tools/oracle/units_diff.py [--driver PATH] [--seed N] [--rows N]

Copyright 2026 by Corey Pennycuff
"""

import argparse
import json
import os
import random
import subprocess
import sys

import match_diff
import oracle_env

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

ENGINES = (
    ("node", ["node", "--regexp-interpret-all"]),
    ("jsc", ["jsc"]),
    ("spidermonkey", ["js"]),
)

ENGINE_NAMES = tuple(name for name, _ in ENGINES)

PROGRAM = r"""
var rows = %s;
var out = rows.map(function (row) {
  var regex, extra = row[1] === "sticky" ? "dy" : "dg";
  try { regex = new RegExp(row[4], row[0] + extra); }
  catch (error) { return "syntax"; }
  function spans(m) {
    return Array.from(m.indices, function (p) { return p || null; });
  }
  if (row[1] === "all") {
    return Array.from(row[5].matchAll(regex), spans);
  }
  regex.lastIndex = row[2];
  var m = regex.exec(row[5]);
  return m ? [spans(m)] : [];
});
(typeof print === "function" ? print : console.log)(JSON.stringify(out));
"""

# The last four are past what a code-unit program lays out as copies, so
# they run the counted loop.
QUANTIFIERS = match_diff.QUANTIFIERS + ["{0,70}", "{0,70}?", "{1,65}", "{2,100}?"]

HIGH = "\ud83d"
LOW = "\ude00"
LOW_2 = "\udc1f"

# What match_diff.py's vocabulary leaves out, or could only ask with `u`. The
# literal halves are the ones that make `u` read a pattern differently: two of
# them side by side are one atom with it and two without.
UNIT_ATOMS = [
    HIGH, LOW, HIGH + LOW, HIGH + LOW_2, "\\ud83d", "\\ude00", "\\ud83d\\ude00",
    "[" + HIGH + LOW + "]", "[^" + HIGH + LOW + "]", "[\\ud83d\\ude00]",
    "[" + HIGH + "]", "[" + LOW + "-\udfff]", "[\\ud800-\\udbff]",
    "[\\udc00-\\udfff]", "[^\\udc00-\\udfff]", ".", ".", "[^]", "(.)", "(.)\\1",
    "(" + HIGH + ")", "(" + LOW + ")\\1", "(?=.)", "(?!" + LOW + ")",
    "(?<=.)", "(?<=" + HIGH + ")", "(?<!" + HIGH + ")", "(?<=(.)(.))",
    "(?<=\\1(.))", "(?<=" + LOW + "(?=.))", "(?<=^.)", "\\W", "\\S", "\\B",
    "(?:)", "(.*)", "(.+?)", "(?:(" + HIGH + ")|(" + LOW + "))+",
    "(?:(?<n>" + HIGH + ")|(?<n>a))\\k<n>", "(?<=\\k<n>(?<n>.))",
    "\u00e9", "\u212a", "[\u00e9\u20ac]", "\u20ac",
]
# Only with `u` or `v`; an error or a different thing without.
#
# `\\p{ASCII}` is asked under every flag set but `iv`: see KNOWN.
POINT_ATOMS = [
    "\\u{1F600}", "[\\u{1F600}-\\u{1F64F}]", "\\p{Cs}", "\\P{Cs}", "\\p{L}",
    "\\p{Emoji}",
    "\\p{ASCII}",
]
UNIT_PIECES = [HIGH, HIGH, LOW, LOW, LOW_2, HIGH + LOW, HIGH + LOW,
               HIGH + LOW_2, "a", "a", "b", "\u00e9", "\u20ac", "\u212a", "k",
               "\n", "\ud800", "\udfff"]
MODES = ("search", "search", "sticky", "all")

# Rows the specification settles and at least one engine gets wrong: the row,
# the required answer, and who dissents. An engine that comes to agree fails
# here, so that what is set aside above is set aside for a reason that holds.
KNOWN = (
    # The match begins at lastIndex, and the group where the character does.
    (["u", "search", 1, 1, "(.)", HIGH + LOW], [[[1, 2], [0, 2]]],
     ("node", "jsc", "spidermonkey")),
    # No position between the halves with `u`.
    (["u", "search", 0, 1, "\\B", "a" + HIGH + LOW], [[[3, 3]]],
     ("node", "jsc")),
    (["u", "sticky", 2, 1, "\\B", "a" + HIGH + LOW], [],
     ("node", "jsc", "spidermonkey")),
    (["u", "search", 0, 1, "(?<=" + HIGH + ")", HIGH + LOW], [], ("jsc",)),
    # With `iv` a property's set is case-folded, and U+212A folds to "k",
    # which is ASCII. The same engines say so of `[a-z]`, and two of them of
    # this property with `iu`.
    (["iv", "search", 0, 1, "\\p{ASCII}", "\u212a"], [[[0, 1]]],
     ("node", "jsc", "spidermonkey")),
    (["iv", "search", 0, 1, "[a-z]", "\u212a"], [[[0, 1]]], ()),
    (["iu", "search", 0, 1, "\\p{ASCII}", "\u212a"], [[[0, 1]]], ("jsc",)),
)


def joined(text):
    """The string a JavaScript engine would hold, spelled one way."""
    return text.encode("utf-16-le", "surrogatepass").decode(
        "utf-16-le", "surrogatepass")


def units(text):
    data = text.encode("utf-16-be", "surrogatepass")
    return data.hex()


def make_row(rng):
    flags = rng.choice(match_diff.FLAG_SETS)
    points = "u" in flags or "v" in flags
    own = UNIT_ATOMS + (POINT_ATOMS if points else [])
    if flags == "iv":
        own.remove("\\p{ASCII}")
    parts = []
    named = False
    for _ in range(rng.randint(1, 5)):
        atom = rng.choice(own if rng.random() < 0.75 else match_diff.ATOMS)
        if "(?<n>" in atom:
            if named:
                continue
            named = True
        parts.append(rng.choice(match_diff.ANCHORS))
        # What cannot be repeated is not, or two rows in five are refused.
        fixed = (atom.startswith(("(?<=", "(?<!")) or atom == "\\B"
                 or points and atom.startswith(("(?=", "(?!")))
        parts.append(atom if fixed
                     else atom + rng.choice(QUANTIFIERS))
        parts.append(rng.choice(match_diff.JOINERS))
    # Half the subjects fit Latin-1, or the driver's comparison of the two
    # widths would have nearly nothing to compare.
    pieces = UNIT_PIECES if rng.random() < 0.7 else [
        "a", "a", "b", "k", "\u00e9", "\u00c9", "\n", "\u00b5", "_", "\u00ff"]
    subject = "".join(rng.choice(pieces) for _ in range(rng.randint(0, 9)))
    length = len(units(subject)) // 4
    return [flags, rng.choice(MODES), rng.randint(0, length + 1),
            rng.choice((1, 2, 3, 7, 20, 1000)), joined("".join(parts)),
            joined(subject)]


def ask_engine(name, argv, rows, scratch):
    script = os.path.join(scratch, "rows.js")
    with open(script, "w", encoding="utf-8") as handle:
        handle.write(PROGRAM % json.dumps(rows))
    finished = subprocess.run(oracle_env.command(name, argv + [script]),
                              capture_output=True, text=True, check=True)
    return json.loads(finished.stdout)


def ask_library(driver, rows):
    lines = "".join("%s\t%s\t%d\t%d\t%s\t%s\n" % (
        flags, mode, index, step, units(pattern), units(subject))
        for flags, mode, index, step, pattern, subject in rows)
    finished = subprocess.run([driver], input=lines, capture_output=True,
                              text=True, check=True)
    return [json.loads(line) for line in finished.stdout.splitlines()]


def inside_pair(row):
    """Whether a search starts between the halves of a pair."""
    subject = units(row[5])
    at = row[2] * 4
    return (row[1] != "all" and 0 < at < len(subject)
            and subject[at - 4:at] >= "d800" and subject[at - 4:at] < "dc00"
            and subject[at:at + 4] >= "dc00" and subject[at:at + 4] < "e000")


def from_the_index(row, answer):
    """A match reported from before `lastIndex`, as ECMA-262 has it begin."""
    if not (isinstance(answer, list) and answer and inside_pair(row)):
        return answer
    start, end = answer[0][0]
    return [[[max(start, row[2]), max(end, row[2])]] + answer[0][1:]]


def between_halves(row, answer):
    """Whether an answer has an end inside a pair, but for the one asked for."""
    if not isinstance(answer, list) or not answer:
        return False
    if inside_pair(row):
        whole = [end for end in answer[0][0] if end != row[2]]
        answer = [[[end, end] for end in whole] + answer[0][1:]]
    return splits_pair(row, answer)


def boundary_at_the_index(row, answer):
    """An empty match at a `lastIndex` inside a pair, where `\\B` was tested.

    The specification tests it before the pair, and between the halves it is
    always true. The answer has the shape a right one has, so only a pattern
    with a `\\B` in it is doubted.
    """
    return (inside_pair(row) and "\\B" in row[4] and isinstance(answer, list)
            and bool(answer) and answer[0][0] == [row[2], row[2]])


def splits_pair(row, answer):
    """Whether an answer has an end between the halves of a pair."""
    subject = row[5].encode("utf-16-be", "surrogatepass").decode(
        "utf-16-be", "surrogatepass")
    interior = set()
    at = 0
    for character in subject:
        if ord(character) > 0xFFFF:
            interior.add(at + 1)
            at += 1
        at += 1
    return any(end in interior for match in answer for pair in match if pair
               for end in pair)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", default=None)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--rows", type=int, default=20000)
    parser.add_argument("--examples", type=int, default=10)
    args = parser.parse_args()

    driver = args.driver or next((path for path in (
        os.path.join(ROOT, "build", platform, build, "apps", "tools",
                     "grx_units")
        for platform in ("linux", "mac", "win64", "win32")
        for build in ("release", "debug")) if os.path.exists(path)), None)
    if not driver:
        sys.exit("the grx_units tool was not found; run `make tools` first")

    rng = random.Random(args.seed)
    rows = [row for row, _, _ in KNOWN]
    rows += [make_row(rng) for _ in range(args.rows)]
    scratch = os.path.join(ROOT, "build", "oracle-units")
    os.makedirs(scratch, exist_ok=True)

    answers = {}
    for name, argv in ENGINES:
        answers[name] = ask_engine(name, argv, rows, scratch)
    ours = ask_library(driver, rows)
    if any(len(a) != len(rows) for a in list(answers.values()) + [ours]):
        sys.exit("units_diff: a side did not answer every row")

    names = [name for name, _ in ENGINES]
    stale = 0
    for number, (row, required, dissenters) in enumerate(KNOWN):
        said = {name: answers[name][number] for name in names}
        if ours[number] != required or any(
                (said[name] == required) == (name in dissenters)
                for name in names):
            stale += 1
            print("known row %s, required %s: ours %s, %s" % (
                json.dumps(row), json.dumps(required),
                json.dumps(ours[number]), json.dumps(said)))
    count = dict.fromkeys(("matched", "refused", "inside a pair",
                           "split a pair", "Latin-1", "limit",
                           "with no reference left", "undecided"), 0)
    alone = {}
    wrong = []
    for number, row in list(enumerate(rows))[len(KNOWN):]:
        mine = ours[number]
        said = {name: answers[name][number] if name == "jsc"
                else from_the_index(row, answers[name][number])
                for name in ENGINE_NAMES}
        if "u" in row[0] or "v" in row[0]:
            if between_halves(row, mine):
                wrong.append((row, mine, said))
            said = {name: one for name, one in said.items()
                    if not between_halves(row, one)}
        names, theirs = list(said), list(said.values())
        if not theirs:
            count["with no reference left"] += 1
            continue
        if mine not in theirs and any(
                boundary_at_the_index(row, one) for one in theirs):
            count["undecided"] += 1
            continue
        if mine == "Limit exceeded":
            count["limit"] += 1
            continue
        if all(one == theirs[0] for one in theirs):
            if mine != theirs[0]:
                wrong.append((row, mine, said))
        else:
            odd = [n for n, one in zip(names, theirs)
                   if sum(one == other for other in theirs) == 1]
            odd = odd if len(theirs) == 3 else []
            pair = "inside a pair" if inside_pair(row) else "elsewhere"
            key = ("%s alone" % odd[0] if len(odd) == 1 else "no two agree",
                   pair, "with it" if len(odd) == 1
                   and mine == theirs[names.index(odd[0])] else "with the others")
            alone.setdefault(key, []).append((row, mine, said))
            if mine not in theirs:
                wrong.append((row, mine, said))
        if mine == "syntax":
            count["refused"] += 1
        elif mine and isinstance(mine, list):
            count["matched"] += 1
            count["inside a pair"] += inside_pair(row)
            count["split a pair"] += splits_pair(row, mine)
            count["Latin-1"] += all(ord(c) < 0x100 for c in row[5])

    for row, mine, said in wrong[:args.examples]:
        print("%s\n  ours %s" % (json.dumps(row), json.dumps(mine)))
        for name, one in said.items():
            print("  %-12s %s" % (name, json.dumps(one)))
    for key, cases in sorted(alone.items()):
        row, mine, said = min(cases, key=lambda c: len(c[0][4] + c[0][5]))
        print("references differ: %s, starting %s, this library %s: %d rows"
              % (key + (len(cases),)))
        print("  e.g. %s ours %s, %s" % (
            json.dumps(row), json.dumps(mine), ", ".join(
                "%s %s" % (n, json.dumps(o)) for n, o in said.items())))
    print("units: seed %d, %d rows, %d disagreements; %s" % (
        args.seed, len(rows) - len(KNOWN), len(wrong),
        ", ".join("%d %s" % (value, key) for key, value in count.items())))
    # A population that stopped reaching what this is for would agree about
    # nothing in particular.
    floors = {"matched": 4, "inside a pair": 60, "split a pair": 40,
              "Latin-1": 10}
    for key, share in floors.items():
        if count[key] < len(rows) // share:
            print("units: only %d rows %s" % (count[key], key))
            return 1
    for key in ("with no reference left", "undecided", "limit"):
        if count[key] > len(rows) // 1000 + 1:
            print("units: %d rows %s, which is too many to set aside"
                  % (count[key], key))
            return 1
    return 1 if wrong or stale else 0


if __name__ == "__main__":
    sys.exit(main())
