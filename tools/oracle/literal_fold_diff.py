#!/usr/bin/env python3
"""Compare the whole caseless relation of each dialect with its reference.

For every character that any case mapping relates to another, the pattern
spelling that character is put to the reference and to this library under the
dialect's case-insensitive mode, with every such character as a subject. What
matched is the dialect's fold relation, read directly rather than from a list
of pairs somebody thought of: a relation that joins two unrelated characters
is as visible as one that fails to join two related ones.

The same is asked of the character as a class, `[a]`, as a range, `[a-a]`,
negated, `[^a]`, and by a backreference, because several engines compare each
of those their own way.

The characters come from this Python's case mappings and from the library's
own orbits. That decides only which questions are put, never what either side
answers. A reference older than the library's Unicode data does not know the
newest characters; those it reports as unassigned are left out of its arm, and
the count is printed.

Copyright 2026 by Corey Pennycuff
"""

import argparse
import json
import os
import subprocess
import sys
import tempfile
import unicodedata

import dotnet_runner
import go_runner
import oracle_env
import pcre2_runner
import posix_runner
import python_match
import rust_runner
import vim_runner

ROOT = oracle_env.ROOT

# Pairs no one-character mapping of Python's links: the dotted capital I, whose
# lowercase mapping in UnicodeData.txt is `i` but whose full mapping is longer.
EXTRA_LINKS = [(0x130, 0x69), (0x130, 0x49)]


def families(orbits_driver):
    """Code point to the set of characters any case mapping links it with."""
    parent = {}

    def find(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def link(a, b):
        parent[find(a)] = find(b)

    folds = {}
    for code in range(0x110000):
        if 0xD800 <= code < 0xE000:
            continue
        char = chr(code)
        for mapped in (char.lower(), char.upper(), char.title(),
                       char.casefold()):
            if len(mapped) == 1 and mapped != char:
                link(code, ord(mapped))
        # U+1FD3 and U+0390 fold to the same three characters, and nothing
        # shorter says they are related.
        if len(char.casefold()) > 1 and code != 0x130:
            folds.setdefault(char.casefold(), []).append(code)
    for members in folds.values():
        for other in members[1:]:
            link(members[0], other)
    for a, b in EXTRA_LINKS:
        link(a, b)
    finished = subprocess.run([orbits_driver], capture_output=True, text=True,
                              check=True)
    for line in finished.stdout.splitlines():
        points = [int(word, 16) for word in line.split()]
        for other in points[1:]:
            link(points[0], other)
    classes = {}
    for code in list(parent):
        classes.setdefault(find(code), []).append(code)
    return {chr(code): sorted(chr(m) for m in members)
            for members in classes.values() if len(members) > 1
            for code in members}


def hexed(text, encoding):
    return text.encode(encoding).hex()


def run(command, text, rows, env=None):
    finished = subprocess.run(command, input=text, capture_output=True,
                              text=True, env=env)
    if finished.returncode:
        sys.exit("%r exited %d: %s" % (command[-3:], finished.returncode,
                                       finished.stderr[-2000:]))
    lines = finished.stdout.splitlines()
    if len(lines) != rows:
        sys.exit("%r: %d answers for %d rows" % (command[-3:], len(lines),
                                                 rows))
    return lines


def pieces_matched(joined, spans, encoding):
    """The text of each byte span of the encoded subject."""
    data = joined.encode(encoding)
    return [data[a:b].decode(encoding, "replace") for a, b in spans]


def all_mode(command, flags, rows, encoding="utf-8",
             pattern_encoding=None):
    """A driver speaking `<flags> <pattern> <subject>` -> `all n a:b ...`."""
    joined = [" ".join(pieces) for _, pieces in rows]
    cache = {}
    for text in joined:
        if text not in cache:
            cache[text] = hexed(text, encoding)
    lines = run(command, "".join(
        "%s\t%s\t%s\n" % (flags, hexed(pattern,
                                          pattern_encoding or encoding),
                            cache[text])
        for (pattern, _), text in zip(rows, joined)), len(rows))
    out = []
    for line, text in zip(lines, joined):
        words = line.split()
        if words[0] == "compile":
            out.append(None)
            continue
        if words[0] != "all":
            sys.exit("%r: unexpected answer %r" % (command[-1], line[:80]))
        spans = [tuple(map(int, w.split(",")[0].split(":")))
                 for w in words[2:]]
        out.append(pieces_matched(text, spans, encoding))
    return out


def pair_mode(command, flags, rows, encoding, pattern_encoding=None):
    """A driver with no search-all mode: one question per pattern and piece."""
    asked = [(pattern, piece) for pattern, pieces in rows for piece in pieces]
    lines = run(command, "".join(
        "%s\t%s\t%s\n" % (flags, hexed("^%s$" % pattern,
                                          pattern_encoding or encoding),
                          hexed(piece, encoding))
        for pattern, piece in asked), len(asked))
    out = []
    answers = iter(lines)
    for _, pieces in rows:
        matched = []
        refused = False
        for piece in pieces:
            word = next(answers).split(" ", 1)[0]
            if word == "compile":
                refused = True
            elif word == "match":
                matched.append(piece)
            elif word != "nomatch":
                sys.exit("unexpected answer %r" % word)
        out.append(None if refused else matched)
    return out


def jdk_like(command, flags, rows, mode_line):
    """JavaOracle and DotNetOracle: five hex fields in, hex JSON out."""
    lines = []
    for pattern, pieces in rows:
        lines.append("\t".join(["all", hexed(pattern, "utf-8"),
                                hexed(flags, "utf-8"),
                                hexed(" ".join(pieces), "utf-8"), ""]) + "\n")
    answers = run(command, "".join(lines), len(rows))
    out = []
    for line, (_, pieces) in zip(answers, rows):
        state, _, payload = line.partition("\t")
        answer = json.loads(bytes.fromhex(payload).decode("utf-8"))
        if answer.get("kind") == "syntax":
            out.append(None)
        elif state == "ok" and answer.get("kind") == "all":
            out.append(pieces_matched(" ".join(pieces),
                                      [m[0] for m in answer["matches"]],
                                      "utf-8"))
        else:
            sys.exit("%s: unexpected answer %r" % (mode_line, answer))
    return out


PYTHON_PROGRAM = r"""
import json, re, sys, unicodedata
rows = json.load(sys.stdin)
if rows[0] == "unassigned":
    print(json.dumps([c for c in rows[1] if unicodedata.category(c) == "Cn"]))
    sys.exit()
flags = 0
for letter in rows[0]:
    flags |= {"i": re.I, "a": re.A}[letter]
out = []
for pattern, pieces in rows[1]:
    out.append([m.group() for m in
                re.finditer(pattern, " ".join(pieces), flags)])
print(json.dumps(out))
"""

NODE_PROGRAM = (
    "const t = JSON.parse(require('fs').readFileSync(0, 'utf8'));"
    "const seen = new Map();"
    "console.log(JSON.stringify(t[1].map(([p, pieces]) => {"
    "  let r = seen.get(p);"
    "  if (!r) seen.set(p, r = new RegExp(p, t[0] + 'g'));"
    "  return Array.from(pieces.join(' ').matchAll(r), (m) => m[0]); })));")

VIM_PROGRAM = r"""
let s:out = []
for s:line in readfile(g:fold_in)
  let [s:pattern, s:pieces] = json_decode(s:line)
  let s:found = []
  for s:piece in s:pieces
    if s:piece =~# s:pattern
      call add(s:found, s:piece)
    endif
  endfor
  call add(s:out, json_encode(s:found))
endfor
call writefile(s:out, g:fold_out)
qa!
"""


def ask_json(command, payload):
    finished = subprocess.run(command, input=json.dumps(payload),
                              capture_output=True, text=True)
    if finished.returncode:
        sys.exit("%r failed: %s" % (command[-3:], finished.stderr[-2000:]))
    return json.loads(finished.stdout)


def ask_vim(rows):
    """One vim process, one `=~#` per pattern and piece."""
    with tempfile.TemporaryDirectory(prefix="fold_vim.") as work:
        paths = {name: os.path.join(work, name)
                 for name in ("in", "out", "run.vim")}
        with open(paths["run.vim"], "w") as handle:
            handle.write(VIM_PROGRAM)
        with open(paths["in"], "w", encoding="utf-8") as handle:
            for pattern, pieces in rows:
                handle.write(json.dumps([pattern, pieces],
                                        ensure_ascii=False) + "\n")
        command = vim_runner.command([
            "--cmd", "let g:fold_in=%s" % json.dumps(paths["in"]),
            "--cmd", "let g:fold_out=%s" % json.dumps(paths["out"]),
            "-c", "source " + paths["run.vim"]], scratch=work)
        subprocess.run(command, check=True, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=1800)
        with open(paths["out"], encoding="utf-8") as handle:
            answers = [json.loads(line) for line in handle]
    if len(answers) != len(rows):
        sys.exit("vim: %d answers for %d rows" % (len(answers), len(rows)))
    return answers


class Arm:
    """One dialect under one case-insensitive mode."""

    def __init__(self, name, pin, syntax, flags, reference, prefix="",
                 options=None, narrow=False, bmp=False, groups=("(", ")"),
                 backref=True, unassigned=None, encoding="utf-8",
                 pairs=False, astral_literal_only=False, probe=None):
        self.__dict__.update(locals())


def arms():
    perl = oracle_env.command(
        "perl", ["perl", os.path.join(ROOT, "tools", "corpus",
                                      "perl_match.pl"), "all"])
    pcre = pcre2_runner.command("all")
    java = lambda pin: oracle_env.command(
        pin, ["java", "tools/oracle/JavaOracle.java"])

    def node(flags):
        command = oracle_env.command(
            "node", ["node", "--regexp-interpret-all", "-e", NODE_PROGRAM])
        return lambda rows: ask_json(command, [flags, rows])

    def python(flags):
        command = oracle_env.command(
            "python", ["python3", "-I", "-c", PYTHON_PROGRAM])
        return lambda rows: ask_json(command, [flags, rows])

    def posix(flags):
        command = posix_runner.command("posix_match")
        return lambda rows: pair_mode(command, flags, rows, "latin-1")

    def lines(command, flags, encoding="utf-8"):
        return lambda rows: all_mode(command, flags, rows, encoding)

    def jdk(flags, pin="java25"):
        command = java(pin)
        return lambda rows: jdk_like(command, flags, rows, pin)

    def dotnet(flags):
        command = dotnet_runner.command()
        return lambda rows: jdk_like(command, flags, rows, "dotnet")

    def vim(engine):
        def ask(rows):
            return ask_vim([("\\%%#=%d\\c%s" % (engine, p), pieces)
                            for p, pieces in rows])
        return ask

    probes = {
        "node": node("u"),
        "perl": lines(perl, ""),
        "pcre2": lines(pcre, "u"),
        "java25": jdk(""),
        "dotnet": dotnet(""),
        "go": lines(go_runner.command("all"), ""),
        "rust": lines(rust_runner.command("all"), ""),
    }

    vim_groups = ("\\(", "\\)")
    bre = ("\\(", "\\)")
    ecma = ("ascii-digit,ascii-space,ascii-word,prefix-backreference")
    table = [
        Arm("ecmascript i", "node", "ecmascript", "i", node("i"), bmp=True),
        Arm("ecmascript iu", "node", "ecmascript", "iu", node("iu")),
        Arm("perl i", "perl", "perl", "i", lines(perl, "i")),
        Arm("perl aai", "perl", "perl", "i", lines(perl, "i"), prefix="(?aa)"),
        Arm("python i", "python", "python", "i", python("i")),
        Arm("python ia", "python", "python", "ia", python("ia")),
        Arm("pcre i", "pcre2", "pcre", "i", lines(pcre, "i", "latin-1"),
            narrow=True, encoding="latin-1"),
        Arm("pcre iu", "pcre2", "pcre", "iu", lines(pcre, "iu")),
        Arm("pcre iuP", "pcre2", "pcre", "iuP", lines(pcre, "iuP")),
        Arm("gnu-bre i", "glibc", "gnu-bre", "ib", posix("ib"), narrow=True,
            groups=bre, encoding="latin-1", pairs=True),
        Arm("posix-ere i", "glibc", "posix-ere", "i", posix("i"),
            narrow=True, encoding="latin-1", pairs=True, backref=False),
        Arm("java i", "java25", "java", "i", jdk("i")),
        Arm("java iu", "java25", "java", "iu", jdk("iu")),
        Arm("java iU", "java25", "java", "iU", jdk("iU")),
        Arm("dotnet i", "dotnet", "dotnet", "i", dotnet("i"),
            astral_literal_only=True),
        Arm("dotnet i ecma", "dotnet", "dotnet", "i", dotnet("iE"),
            options=ecma, astral_literal_only=True),
        Arm("vim-backtrack c", "vim", "vim-backtrack", "", vim(1),
            prefix="\\c", groups=vim_groups),
        Arm("vim-nfa c", "vim", "vim-nfa", "", vim(2), prefix="\\c",
            groups=vim_groups),
        Arm("re2 i", "go", "re2", "i", lines(go_runner.command("all"), "i"),
            backref=False),
        Arm("rust i", "rust", "rust", "i",
            lines(rust_runner.command("all"), "i"), backref=False),
    ]
    for arm in table:
        if not arm.narrow:
            arm.probe = probes.get(arm.pin)
    return table


def unassigned(arm, population):
    """The characters this arm's reference has not heard of."""
    if arm.pin == "python":
        return set(ask_json(oracle_env.command(
            "python", ["python3", "-I", "-c", PYTHON_PROGRAM]),
            ["unassigned", population]))
    # Byte-oriented references and Vim have no such property to ask for, and
    # the byte-oriented ones hold no character newer than Latin-1.
    if arm.probe is None:
        return set()
    return set(arm.probe([("\\p{Cn}", population)])[0])


def points(*spans):
    return {chr(c) for first, last in spans for c in range(first, last + 1)}


# Characters an arm leaves out because its reference is built on older Unicode
# data and has no way to say so. Each is (set, witness): the reference must
# still *not* relate the witness pair, or the exclusion is stale.
OLDER_DATA = {
    # Vim 9.2's tables predate the case pairs Unicode 17 added, and Vim has no
    # property that reports an unassigned character.
    "vim": [(points((0xA7CE, 0xA7CF), (0xA7D2, 0xA7D5)), "\uA7CE\uA7CF"),
            (points((0x16EA0, 0x16EB8), (0x16EBB, 0x16ED3)),
             "\U00016EA0\U00016EBB")],
    # Three simple foldings CaseFolding.txt gained in 15.1, for characters
    # assigned long before; Go's tables are 15.0.
    "go": [(points((0x390, 0x390), (0x1FD3, 0x1FD3)), "\u0390\u1FD3"),
           (points((0x3B0, 0x3B0), (0x1FE3, 0x1FE3)), "\u03B0\u1FE3"),
           (points((0xFB05, 0xFB06)), "\uFB05\uFB06")],
}

# Vim contradicting itself: a character that does not match itself, or a class
# of one that matches what it does not, under one regexp engine and not the
# other or in one pattern shape and not another. Exact rows, as (kind,
# character, subject); one that stops being observed fails the run.
# dialects.md section 6.
VIM_SELF = {
    "vim-backtrack c": {
        ("literal", "\xC3", "\xC3"), ("literal", "\xE3", "\xC3"),
        ("class", "\xC3", "\xC3"), ("class", "\xC3", "\xE3"),
        ("range", "\xC3", "\xC3"), ("range", "\xC3", "\xE3"),
        ("negated", "\xC3", "\xC3"), ("negated", "\xC3", "\xE3"),
    },
    "vim-nfa c": {
        ("literal", "\xC3", "\xC3"), ("literal", "\xE3", "\xC3"),
        ("negated", "\u0345", "\u0345"), ("negated", "\u0345", "\u0399"),
        ("negated", "\u0345", "\u03B9"), ("negated", "\u0345", "\u1FBE"),
    },
}

# The shape in which Vim folds less: a literal the pattern anchors at both
# ends. Its backtracking engine relates K and U+212A, s and U+017F and some
# sixty other pairs everywhere else and not here. Pinned so that a Vim that
# changes its mind is noticed: (engine, pattern, subject, Vim's answer).
VIM_CONTEXT = [
    (1, "K", "\u212A", True), (1, "^K$", "\u212A", False),
    (2, "^K$", "\u212A", True),
    (1, "s", "\u017F", True), (1, "^s$", "\u017F", False),
    (2, "^s$", "\u017F", True),
]


def is_mark(piece):
    return any(unicodedata.category(c).startswith("M") for c in piece)


def questions(arm, family, population):
    """(kind, character, pattern, pieces) for every question of one arm."""
    left, right = arm.groups
    for char in population:
        astral = ord(char) > 0xFFFF
        yield "literal", char, char, population
        # .NET's classes hold UTF-16 units, so a class spelling an astral
        # character is two surrogates there; dialects.md section 6.
        if astral and arm.astral_literal_only:
            yield "run", char, "1" + char, ["1" + p for p in population]
            continue
        kin = [c for c in family[char] if c in population_set[arm.name]]
        # A literal beside another one, which the JDK compares differently
        # from a literal alone.
        # In Vim a combining mark composes with the "1" and there is no run.
        vim = arm.syntax.startswith("vim")
        if not (vim and is_mark(char)):
            yield ("run", char, "1" + char,
                   ["1" + p for p in population if not (vim and is_mark(p))])
        yield "class", char, "[%s]" % char, population
        yield "range", char, "[%s-%s]" % (char, char), population
        yield "negated", char, "[^%s]" % char, kin
        if arm.backref:
            yield ("backref", char, "%s.%s\\1" % (left, right),
                   [char + other for other in kin if other != char])


population_set = {}


def ask_ours(driver, arm, rows):
    command = [driver, arm.syntax, "auto", "all"]
    if arm.options:
        command.append("--options=" + arm.options)
    if arm.pairs:
        command = [driver, arm.syntax]
        return pair_mode(command, arm.flags, rows, arm.encoding, "utf-8")
    return all_mode(command, arm.flags, rows, arm.encoding, "utf-8")


def with_marks_apart(ask, arm, rows):
    """A combining mark joins whatever precedes it in Vim, the separator
    included, so each piece that is one is its own subject there."""
    if not arm.syntax.startswith("vim"):
        return ask(rows)
    split = []
    for pattern, pieces in rows:
        plain = [p for p in pieces if not is_mark(p)]
        parts = [plain] if plain else []
        parts += [[p] for p in pieces if is_mark(p)]
        split.append(parts)
    flat = [(pattern, part) for (pattern, _), parts in zip(rows, split)
            for part in parts]
    answers = iter(ask(flat))
    out = []
    for parts in split:
        found = [next(answers) for _ in parts]
        out.append(None if None in found
                   else [piece for one in found for piece in one])
    return out


def code(text):
    return " ".join("U+%04X" % ord(c) for c in text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", required=True, help="grx_match")
    parser.add_argument("--orbits", required=True, help="grx_folds")
    parser.add_argument("--arm", action="append", help="only these arms")
    parser.add_argument("--report", help="write every disagreement here")
    options = parser.parse_args()

    family = families(options.orbits)
    every = sorted(family)
    table = arms()
    if options.arm:
        table = [a for a in table if a.name in options.arm]
        if len(table) != len(options.arm):
            sys.exit("unknown arm among %r" % options.arm)
    for pin in sorted({a.pin for a in table}):
        print("%s: %s" % (pin, oracle_env.check_pin(pin)))

    failures = 0
    report = []
    for arm in table:
        population = every
        if arm.bmp:
            population = [c for c in population if ord(c) <= 0xFFFF]
        if arm.narrow:
            population = [c for c in population if ord(c) <= 0xFF]
        unknown = unassigned(arm, population)
        for members, pair in OLDER_DATA.get(arm.pin, []):
            found = arm.reference([(arm.prefix + pair[0], [pair[1]])])[0]
            if found:
                sys.exit("%s: the reference now relates %s; drop the "
                         "exclusion" % (arm.name, code(pair)))
            unknown |= members
        population = [c for c in population if c not in unknown]
        population_set[arm.name] = set(population)

        asked = list(questions(arm, family, population))
        rows = [(arm.prefix + pattern, pieces)
                for _, _, pattern, pieces in asked]
        theirs = with_marks_apart(arm.reference, arm, rows)
        ours = with_marks_apart(
            lambda r: ask_ours(options.driver, arm, r), arm, rows)

        wrong = {}
        for (kind, char, pattern, pieces), t, o in zip(asked, theirs, ours):
            if t is None and o is None:
                continue
            tset = None if t is None else set(t) & set(pieces)
            oset = None if o is None else set(o) & set(pieces)
            if tset != oset:
                if tset is None or oset is None:
                    differ = {("refused by %s" % ("reference" if tset is None
                                                  else "library"), False)}
                else:
                    differ = {(p, p in tset) for p in tset ^ oset}
                for piece, matches in differ:
                    wrong.setdefault(kind, []).append((char, piece, matches))
        if arm.name in VIM_SELF:
            seen = {(kind, char, piece) for kind, found in wrong.items()
                    for char, piece, _ in found}
            for row in sorted(VIM_SELF[arm.name] - seen):
                failures += 1
                print("    stale exception: %s %s on %s"
                      % (row[0], code(row[1]), code(row[2])))
            wrong = {kind: [w for w in found if (kind, w[0], w[1])
                            not in VIM_SELF[arm.name]]
                     for kind, found in wrong.items()}
            wrong = {kind: found for kind, found in wrong.items() if found}
        related = sum(len(t or []) for (k, *_), t in zip(asked, theirs)
                      if k == "literal")
        total = sum(map(len, wrong.values()))
        failures += total
        print("%-16s %5d characters (%d unknown to the reference), %6d "
              "literal matches, %d disagreements%s"
              % (arm.name, len(population), len(unknown), related, total,
                 "".join(" %s=%d" % (k, len(v)) for k, v in wrong.items())))
        for kind, found in wrong.items():
            for char, piece, matches in found[:4]:
                print("    %s %s on %s: reference %s" % (
                    kind, code(char), code(piece)
                    if not piece.startswith("refused") else piece,
                    "matches" if matches else "does not match"))
            report += [{"arm": arm.name, "kind": kind, "char": ord(char),
                        "piece": piece, "reference": matches}
                       for char, piece, matches in found]
    if any(a.pin == "vim" for a in table):
        for engine, pattern, subject, expected in VIM_CONTEXT:
            got = ask_vim([("\\%%#=%d\\c%s" % (engine, pattern), [subject])])
            if bool(got[0]) != expected:
                failures += 1
                print("    Vim engine %d, %s on %s: no longer %s"
                      % (engine, pattern, code(subject), expected))
    if options.report:
        with open(options.report, "w") as handle:
            json.dump(report, handle)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
