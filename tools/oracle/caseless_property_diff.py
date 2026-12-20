#!/usr/bin/env python3
"""Compare `\\p{...}` under the caseless modes of Java and .NET with them.

Neither reference closes a property under its case folding the way it closes a
literal, so no table of folds answers this and the sets are asked for whole.
Every property either dialect can name is put to the reference and to this
library, without the caseless flag and with it, over every scalar value.

The verdict is on what the flag *changes*. A code point on which the two
already differ without the flag belongs to the property gates (Unicode version
skew, and .NET reading UTF-16 units where this library reads code points), so
it is left out of the caseless comparison and counted. So are the code points
on which they differ about the cased sets themselves, in every row, and for a
later JDK than the targeted one, what that JDK changed.

Names a side refuses are counted, not compared; the names in REQUIRED must be
compared, so that a refusal cannot empty the gate.

Copyright 2026 by Corey Pennycuff
"""

import argparse
import json
import os
import subprocess
import sys

import dotnet_runner
import oracle_env

ROOT = oracle_env.ROOT
BLOCKS = os.path.join(ROOT, "third_party", "ucd")

CATEGORIES = ("Lu Ll Lt Lm Lo L Mn Mc Me M Nd Nl No N Pc Pd Ps Pe Pi Pf Po P "
              "Sm Sc Sk So S Zs Zl Zp Z Cc Cf Cs Co Cn C").split()

JAVA_NAMES = CATEGORIES + (
    "LC LD L1 all Lower Upper Alpha Alnum Digit Punct Graph Print Blank Cntrl "
    "XDigit Space ASCII javaLowerCase javaUpperCase javaTitleCase javaLetter "
    "javaLetterOrDigit javaAlphabetic javaIdeographic javaDefined javaDigit "
    "javaSpaceChar javaWhitespace javaMirrored javaISOControl "
    "javaIdentifierIgnorable javaJavaIdentifierStart javaJavaIdentifierPart "
    "javaUnicodeIdentifierStart javaUnicodeIdentifierPart IsLu IsLl IsLt IsL "
    "IsLC IsAlphabetic IsLowercase IsUppercase IsTitlecase IsLetter "
    "IsIdeographic IsDigit IsPunctuation IsAssigned IsHex_Digit "
    "IsJoin_Control IsWhite_Space IsControl IsNoncharacter_Code_Point IsLatin "
    "IsGreek IsCyrillic IsCommon IsInherited gc=Lu general_category=Ll "
    "gc=Lt sc=Latin script=Greek blk=BasicLatin").split()

# The shapes a property can sit in: negated twice over, in a union, in the
# set operations each dialect has, and beside a literal that folds itself.
JAVA_SHAPES = (
    "\\P{%s}", "[^\\p{%s}]", "[^\\P{%s}]", "[\\p{%s}0]",
    "[\\p{%s}&&[^a]]", "[\\x{2126}\\p{%s}]", "[\\x{212A}-\\x{212B}\\P{%s}]")
DOTNET_SHAPES = (
    "\\P{%s}", "[^\\p{%s}]", "[^\\P{%s}]", "[\\p{%s}0]", "[\\p{%s}-[a]]",
    "[\\p{%s}-[\\p{Lu}]]", "[\\u2126\\p{%s}]", "[\\u212A-\\u212B\\P{%s}]")

JAVA_SHAPED = ("Lu", "Ll", "Lt", "L", "Lower", "javaLowerCase", "IsTitlecase",
               "InBasicLatin")
DOTNET_SHAPED = ("Lu", "Ll", "Lt", "L", "Mn", "IsBasicLatin", "IsGreek")

REQUIRED = {
    "java": tuple(n for n in JAVA_SHAPED if n != "IsTitlecase")
    + ("Upper", "javaUpperCase", "IsLowercase", "IsUppercase", "IsLu",
       "gc=Lt"),
    "dotnet": ("Lu", "Ll", "Lt", "L", "Mn"),
}

# (flags without the caseless one, flags with it)
MODES = {"java": (("", "i"), ("", "iu"), ("U", "iU")), "dotnet": (("", "i"),)}


def block_names():
    """Block names as the UCD spells them, with the spaces taken out."""
    for where, _, files in os.walk(BLOCKS):
        if "Blocks.txt" in files:
            with open(os.path.join(where, "Blocks.txt"), encoding="utf-8") as f:
                return [line.split(";")[1].strip().replace(" ", "")
                        for line in f
                        if ";" in line and not line.startswith("#")]
    sys.exit("no Blocks.txt under %s: run tools/unicode/fetch.sh" % BLOCKS)


def patterns(dialect):
    blocks = block_names()
    if dialect == "java":
        names = JAVA_NAMES + ["In" + name for name in blocks]
        shaped, shapes = JAVA_SHAPED, JAVA_SHAPES
    else:
        names = CATEGORIES + ["Is" + name for name in blocks]
        shaped, shapes = DOTNET_SHAPED, DOTNET_SHAPES
    rows = [(name, "\\p{%s}" % name) for name in names]
    rows += [(name, shape % name) for name in shaped for shape in shapes]
    return rows


_sets = {}


def points(spans):
    """A set of scalar values as the bits of one integer.

    There are thousands of answers and many are alike, so each distinct one is
    held once; as sets of integers they did not fit in memory.
    """
    key = tuple((low, high) for low, high in spans)
    if key not in _sets:
        bits = bytearray(0x110000 // 8)
        for low, high in key:
            first, last = low // 8, high // 8
            if first == last:
                bits[first] |= (0xFF << (low % 8)) & (0xFF >> (7 - high % 8))
                continue
            bits[first] |= (0xFF << (low % 8)) & 0xFF
            bits[first + 1:last] = b"\xff" * (last - first - 1)
            bits[last] |= 0xFF >> (7 - high % 8)
        _sets[key] = int.from_bytes(bits, "little")
    return _sets[key]


def members(bits):
    """The scalar values in such an integer, ascending."""
    digits = bin(bits)[:1:-1]
    found = digits.find("1")
    while found >= 0:
        yield found
        found = digits.find("1", found + 1)


def reference(pin, rows):
    command = (dotnet_runner.command() if pin == "dotnet"
               else oracle_env.command(
                   pin, ["java", "tools/oracle/JavaOracle.java"]))
    text = "".join("ranges\t%s\t%s\t\t\n" % (pattern.encode().hex(),
                                             flags.encode().hex())
                   for flags, pattern in rows)
    done = subprocess.run(command, input=text, capture_output=True, text=True,
                          timeout=3600, cwd=ROOT)
    if done.returncode:
        sys.exit("%s exited %d: %s" % (pin, done.returncode,
                                       done.stderr[-2000:]))
    answers = []
    for line in done.stdout.splitlines():
        state, payload = line.split("\t", 1)
        answer = json.loads(bytes.fromhex(payload))
        if state == "ok" and answer.get("kind") == "ranges":
            answers.append(points(answer["ranges"]))
        elif answer.get("kind") == "syntax":
            answers.append(None)
        else:
            sys.exit("%s: unexpected answer %r" % (pin, answer))
    if len(answers) != len(rows):
        sys.exit("%s: %d answers for %d rows" % (pin, len(answers), len(rows)))
    return dict(zip(rows, answers))


def library(driver, dialect, rows):
    done = subprocess.run(
        [driver, "--matching", dialect],
        input="".join("%s\t%s\n" % row for row in rows),
        capture_output=True, text=True, timeout=3600)
    if done.returncode:
        sys.exit("%s exited %d: %s" % (driver, done.returncode,
                                       done.stderr[-2000:]))
    answers = {}
    for line in done.stdout.splitlines():
        flags, pattern, value = line.split("\t")
        answers[(flags, pattern)] = None if value == "refused" else points(
            [[int(x, 16) for x in span.split("-")] for span in value.split()])
    if set(answers) != set(rows):
        sys.exit("%s answered %d of %d rows" % (driver, len(answers),
                                                len(set(rows))))
    return answers


# The sets a widening is made of. Where the two sides already differ on one of
# them, the difference shows in every name widened from it.
SKEW = ("Cn", "Lu", "Ll", "Lt")
JAVA_SKEW = SKEW + ("javaLowerCase", "javaUpperCase")


def shared_skew(dialect, theirs, ours):
    skew = 0
    for name in JAVA_SKEW if dialect == "java" else SKEW:
        key = ("", "\\p{%s}" % name)
        skew |= theirs[key] ^ ours[key]
    if dialect == "dotnet":
        # Above U+FFFF the difference is the units the reference reads, not
        # its data, and the library widening nothing there is asked below.
        skew &= (1 << 0x10000) - 1
    return skew


def compare(pin, dialect, named, theirs, ours, baseline):
    """`baseline` is the targeted JDK's answers, when `pin` is a later one."""
    compared, widened, mismatched, refused, skewed = set(), 0, [], 0, 0
    skew = shared_skew(dialect, theirs, ours)
    for name, pattern in named:
        for plain, caseless in MODES[dialect]:
            keys = ((plain, pattern), (caseless, pattern))
            values = [side[key] for side in (theirs, ours) for key in keys]
            if any(value is None for value in values):
                refused += 1
                continue
            their_plain, their_caseless, our_plain, our_caseless = values
            before = their_plain ^ our_plain
            wrong = (their_caseless ^ our_caseless) & ~(before | skew)
            if baseline:
                # The library targets the earlier JDK. Where it agrees with
                # that one and the later one changed, that is no finding.
                earlier = baseline[(caseless, pattern)]
                if earlier is not None:
                    wrong &= ~(~(our_caseless ^ earlier)
                               & (earlier ^ their_caseless))
            skewed |= before | skew
            compared.add(name)
            widened += their_caseless != their_plain
            if wrong:
                mismatched.append((pattern, caseless, wrong))
    print("%s: %d names compared, %d rows where the flag changes the set, "
          "%d refused by a side, %d code points differ without the flag, "
          "%d rows wrong" % (pin, len(compared), widened, refused, bin(skewed).count("1"),
                             len(mismatched)), flush=True)
    for pattern, flags, wrong in mismatched[:40]:
        print("  %s under %r: %d, e.g. %s" % (
            pattern, flags, bin(wrong).count("1"),
            " ".join("U+%04X" % c
                     for c, _ in zip(members(wrong), range(6)))),
            file=sys.stderr)
    missing = sorted(set(REQUIRED[dialect]) - compared)
    if missing:
        print("%s: not compared: %s" % (pin, " ".join(missing)),
              file=sys.stderr)
    if not widened:
        print("%s: the flag changed no set, so nothing was asked" % pin,
              file=sys.stderr)
    return bool(mismatched or missing or not widened)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", default=os.path.join(
        ROOT, "build", "linux", "release", "apps", "tools", "grx_properties"))
    args = parser.parse_args()
    print(oracle_env.provenance(["java25", "java27", "dotnet"]), flush=True)
    failed = False
    for dialect, pins in (("java", ("java25", "java27")),
                          ("dotnet", ("dotnet",))):
        named = patterns(dialect)
        rows = sorted({(flags, pattern) for _, pattern in named
                       for pair in MODES[dialect] for flags in pair})
        ours = library(args.driver, dialect, rows)
        baseline = None
        for pin in pins:
            theirs = reference(pin, rows)
            failed |= compare(pin, dialect, named, theirs, ours, baseline)
            if pin == "java25":
                baseline = theirs
    return failed


if __name__ == "__main__":
    sys.exit(main())
