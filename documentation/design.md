# Design

This page is the design: the pipeline from pattern text to a program, the
engines, and the rules for memory, limits and errors. Which dialects compile,
and what each one means, is in [dialects.md](dialects.md).

Companion pages, each owned by this one:

| Page | What it settles |
| --- | --- |
| [dialects.md](dialects.md) | What each syntax accepts and what it means; the semantic profile per dialect; deviations |
| [unicode.md](unicode.md) | The Unicode data: which version, which tables, how they are generated and checked |
| [testing.md](testing.md) | How correctness is established: oracles, conformance vectors, cross-engine checks, fuzzing |
| [work-packages.md](work-packages.md) | What each package produced, and what "done" means. What compiles is in [dialects.md](dialects.md) |

## 1. What the library is for

The brief is a C library that is correct, stable, full-featured, safe, robust
and useful, across every regular-expression dialect a programmer is likely to
meet. Each of those words is a mechanism in this design, and it is worth
saying which, because a design that only promises them is a design nobody can
check against the code.

| Property | Mechanism |
| --- | --- |
| **Correct** | Semantics are written down per dialect *before* they are coded ([dialects.md](dialects.md)), every dialect is checked against the real implementation it names ([testing.md](testing.md) §2), and every pattern both engines can run is checked to produce identical captures from both (§3.5). |
| **Stable** | `GRX_Regex` is immutable and carries no match state. Dialect behaviour is data (§4), so correcting one dialect cannot change another. Every exported symbol and type carries a per-version token, so two majors can be loaded into one process at once; see `include/ghoti.io/regex/libver.h`. |
| **Full-featured** | Named groups, lookbehind of any length, Unicode properties, class set operations, atomic groups, conditionals, recursion, backtracking verbs, substitution with per-dialect templates. Feature bits per dialect say which of these a syntax *has*; the library implements the union. |
| **Safe** | Time and memory are bounded by default (§6). No engine recurses on the C stack in proportion to the subject or the program. Every allocation goes through the caller's allocator. Both the pattern and the subject are fuzzed, because both are untrusted (§1.2). |
| **Robust** | A limit is a promise: exceeding one is `GRX_ERR_LIMIT`, never a truncated result and never a hang. Invalid input at any layer is an error with a position, not undefined behaviour. |
| **Useful** | The first consumer exists today (§1.1). The library says *which* engine can run a pattern, so a caller can ask for the linear-time one by name. Errors carry an offset and a message a user can be shown. |

### 1.1 The first consumer

`text`'s JSON Schema engine used to refuse every schema that used `pattern` or
`patternProperties`, and its header said why: "these need a regular-expression
engine, which is a dependency decision rather than an implementation detail"
(`text/include/ghoti.io/text/json/json_schema.h`). This library is that
engine, and as of WP-11 the seam below exists and both keywords work through
it; a schema is refused only when no provider was supplied. The dialect is
fixed by the specification:

> JSON Schema 2020-12 core, §6.4 *Regular Expressions*: keywords that use
> regular expressions "SHOULD be valid according to the regular expression
> dialect described in ECMA-262, section 21.2.1", "SHOULD be built with the
> `u` flag (or equivalent)", and "implementations MUST NOT take regular
> expressions to be anchored, neither at the beginning nor at the end".

(ECMA-262 §21.2.1 is the ES2015 numbering; the same grammar is clause 22.2.1
*Patterns* in the current edition.) So the first dialect is
`GRX_SYNTAX_ECMASCRIPT` with `GRX_OPT_UTF`, searched rather than matched.
§6.4 also lists the subset schema authors "SHOULD limit themselves to" -
characters, classes, the simple and range quantifiers and their lazy forms,
`^`, `$`, groups and alternation - which is the subset that is regular in the
formal sense and so the subset the linear-time engine runs. That is not a
coincidence and it is the reason the engine split in §3.5 is worth having.

The integration is [work-packages.md](work-packages.md)'s WP-11, and it went the
way the constraint here required: `text` does not link this library. It accepts
a regular-expression *provider* - `GTEXT_JSON_Regex_Provider` in
`GTEXT_JSON_Schema_Options`, with `compile_fn`, `search_fn`, `free_fn` and a
`ctx` - and the application supplies one backed by `ghoti.io-regex`.
`examples/json_schema_provider.c` is that adapter. This library stays
optional, and a third party could supply PCRE2 through the same seam.

One thing the sketch above did not have, and the implementation needed:
`search_fn` returns **three** answers, not two. Positive is a match, zero is
no match, and negative is *the search could not be completed* - a step budget
spent, an allocation refused. That third answer is the whole point of §1.2's
threat model reaching the caller: a pattern that exhausted its budget has not
said the instance is invalid, and folding that into "no match" would turn the
defence into a wrong validation result. `text` surfaces it as
`GTEXT_JSON_E_LIMIT`, which is neither its OK nor its schema-failure code.

### 1.2 The threat model

A schema is often loaded from a file the application did not write. The
patterns in it are therefore untrusted input, and a regular expression is the
one kind of untrusted input where a *small* input can cost *unbounded* time:
`(a+)+$` against thirty `a`s and a `b` is the standard demonstration, and it
is a real class of vulnerability with a name (ReDoS). The rest of the suite
fuzzes bytes against a fixed parser; here the bytes *are* the program.

The design consequences:

- The pattern is untrusted: the parser is bounded in depth, node count and
  pattern length, and is fuzzed.
- The subject is untrusted: the engines are bounded in steps and stack, and
  are fuzzed with the pattern held fixed and with both varying.
- The *combination* is untrusted: a pattern that is fine on every subject the
  author tried can be pathological on one an attacker chooses. The default
  engine for a regular pattern is the one whose worst case is linear, and the
  backtracking engine's worst case is capped by `max_steps`, so that the
  answer to a pathological pair is `GRX_ERR_LIMIT` in bounded time rather than
  a stalled process.
- Nothing recurses on the C stack in proportion to input. The parser's
  recursion depth is `max_nesting_depth` (a small number; §6.2); the engines
  use explicit stacks the allocator provides and the limits cap.

## 2. Non-goals for the first stable release

Stated so that nobody builds them by accident and so that the reason is on
record when one of them is wanted.

- **A JIT.** The engines are interpreters. A JIT is a large, platform-specific
  piece of work that changes nothing about correctness, and the suite has no
  other platform-specific code of that kind.
- **Streaming or non-contiguous subjects.** A subject is one buffer. The
  rest of the suite streams because its input is a file of unknown size; a
  subject here is a string the caller already holds. (`development.md`
  records the same decision for the scaffold.)
- **UTF-32 subjects, and UTF-16 for every dialect.** Subjects are UTF-8 or
  bytes (§5.1) and offsets are byte offsets. ECMAScript is the exception: a
  JavaScript engine's strings are UTF-16, its offsets are code units, and no
  conversion gives its answers, because half of a surrogate pair is a position
  its matches have. `GRX_OPT_UTF16` and `run.h` are for that caller (§3.7). Java
  and .NET count the same units and have the same positions, and are not built:
  [work-packages.md](work-packages.md) WP-49.
- **Locale-dependent behaviour.** Nothing consults `LC_*`. POSIX collating
  elements (`[[.ch.]]`) and equivalence classes (`[[=a=]]`) are accepted only
  for single characters. Every dialect's "current locale" is Unicode.
- **Perl code blocks** `(?{ ... })` and `(??{ ... })`. They run Perl.
- **.NET balancing groups** `(?<open-close>...)` are deferred to the .NET
  dialect ([work-packages.md](work-packages.md)); they are a capture-stack no
  semantics other dialect has.
- **Partial matching** (PCRE2's `PCRE2_PARTIAL_SOFT`/`HARD`). Reserved as a
  future flag on the search request; nothing in the engines precludes it.

## 3. The pipeline

```
   pattern text  +  dialect  +  options
          │
          ▼
   ┌─────────────┐  profile-driven lexer and recursive-descent parser
   │  front end  │  (src/parse, reads src/syntax)
   └─────────────┘
          │  GRX_Pattern: the AST - what the text SAYS, dialect-shaped
          ▼
   ┌─────────────┐  resolve options, fold case, canonicalise classes,
   │  lowering   │  number and name groups, resolve references,
   └─────────────┘  mark lookbehind bodies as reverse (src/ir)
          │  IR: what the pattern MEANS, dialect-free
          ▼
   ┌─────────────┐  is it regular? min/max length, anchoring, literal
   │  analysis   │  prefix, first-byte set, can-match-empty (src/ir)
   └─────────────┘
          │  facts
          ▼
   ┌─────────────┐  IR to instructions; counted repeats expanded under
   │  codegen    │  max_program_size (src/compile)
   └─────────────┘
          │  GRX_Program
          ▼
   GRX_Regex = program + facts + capture names + the profile it was built under
          │
          │   subject + search request
          ▼
   ┌─────────────┐  engine selection from facts and the request
   │  exec       │  Pike VM  |  bit-state backtracker  |  backtracker
   └─────────────┘  (src/exec)
          │
          ▼
   GRX_Match: capture spans, which engine ran, step count
```

The invariant the whole design rests on: **the dialect is gone after
lowering.** The engines never consult `GRX_Syntax`, a `GRX_SyntaxSpec`, or
anything derived from one; every dialect-dependent decision has been made by
the time the IR exists, and it is encoded in the IR as an explicit node,
flag or instruction. Two consequences:

- A dialect bug is a front-end or lowering bug, and is fixed there. An
  engine bug affects every dialect equally and shows up in the cross-engine
  check (§3.5) regardless of which dialect found it.
- Adding a dialect adds no code to an engine. If it seems to, the construct
  it needs is missing from the IR, and that is what gets added.

### 3.1 The front end: text to AST

One recursive-descent parser, parameterised by the dialect's *profile* and
*hooks* (§4), producing a `GRX_Pattern`. The AST is what the text says, with
the dialect's spelling resolved but its semantics not yet applied: `\(` in
BRE and `(` in ERE are both `GRX_NODE_GROUP`, but a literal under `(?i)` is
still a literal, and a class is still a list of the items the user wrote.

The AST keeps that fidelity because three consumers need it and the engines
are not among them: `grx_pattern_dump()` (tests and debugging), a future lint
(the JSON Schema subset check, §1.1), and a future translator between
dialects. All three want to know what was written, not what it compiles to.

Shape, keeping the scaffold's choice: a node array with index links, one
allocation that grows, so a pattern is freed as a unit and every child
reference is bounds-checkable. Node kinds are the scaffold's plus what the
dialects need and it lacks:

| Kind | For |
| --- | --- |
| `GRX_NODE_EMPTY`, `LITERAL`, `CLASS`, `ANY`, `CONCAT`, `ALTERNATE`, `REPEAT`, `GROUP`, `BACKREF`, `ANCHOR`, `LOOKAROUND`, `CONDITIONAL`, `RECURSE`, `CONTROL` | as scaffolded |
| `GRX_NODE_OPTIONS` | an inline flag change, `(?i)` bare or `(?i:...)` scoped; carries set/clear masks and applies to what follows in its group |
| `GRX_NODE_CLASS_OP` | a set operation on classes: union, intersection (`&&`), subtraction (`--`), nested class - ECMAScript `v`, Java, Rust, Ruby |
| `GRX_NODE_STRING_SET` | a class item that is a *string*, not a code point: ECMAScript `v`'s `\q{abc\|de}` and the properties of strings such as `\p{RGI_Emoji}` |
| `GRX_NODE_KEEP` | `\K`, which resets the reported match start |
| `GRX_NODE_BRANCH_RESET` | `(?\|...)`, which renumbers captures per alternative |

Per node: kind, flags, the byte offset and length in the pattern (every
error and every dump reports a position), the payload for its kind, and the
`min`/`max`/greediness for a repeat. Literal runs, class item lists and
group names live in side tables the node indexes.

### 3.2 Lowering: AST to IR

The IR is the same node-array shape with a different vocabulary, and it is
the point at which the dialect's semantics are applied and then discarded:

- **Options are resolved away, not carried.** An earlier draft of this page
  said each IR node knows the effective caseless/multiline/dotall bits it was
  written under. Building it showed that is weaker than what the design
  actually needs and than what is achievable: every option becomes something
  explicit instead. Caseless folds literals into classes; multiline chooses
  between the subject and line assertion kinds; dot-all chooses what `ANY`
  excludes; extended and literal are consumed by the lexer; ungreedy chooses a
  repeat mode. `GRX_NODE_OPTIONS` does not survive, and neither does an
  options field. The single survivor is UTF mode, which decides whether a step
  is a byte or a code point and so belongs to the whole program rather than to
  any node. A node that still needed to know its options would be a node an
  engine has to interpret two ways, which is the thing §3's invariant
  forbids.
- **Case is folded at compile time.** Under caseless, a literal becomes a
  class containing its fold orbit (every code point with the same simple
  case fold), and a class is closed under the same operation. The fold
  function is the dialect's ([dialects.md](dialects.md) §5.8; ECMAScript
  without `u` folds differently from everything else). The engines never
  fold: a caseless match is an ordinary class match.
- **Classes are canonical:** sorted, disjoint code-point ranges, negation
  applied, set operations evaluated, `\d`/`\w`/`\s`/POSIX/property items
  expanded from the Unicode tables under the dialect's definition of each.
- **Groups are numbered and named** under the dialect's rule (branch reset,
  duplicate names), and every backreference, conditional and recursion
  target is an index.
- **Lookbehind bodies are marked reverse.** They compile to instructions
  that step backwards through the subject (§3.4); this is how lookbehind of
  arbitrary length works without a second engine, and it is the approach
  the ECMAScript specification itself describes.
- **Repeats are normalised** to `{min,max}` plus one of greedy, lazy,
  possessive, with `?`/`*`/`+` gone.
- **Semantic rules become nodes.** The empty-iteration rule and the
  capture-reset-per-iteration rule ([dialects.md](dialects.md) §5.5) are
  attached to the repeat node as explicit modes, so the engines implement a
  mode, not a dialect.

A small set of simplifications runs here - `x{0}` to empty, empty
non-capturing groups removed, adjacent literals merged - and every one of
them has a written justification and a test, because the dialects' rules for
empty iterations mean that rewrites which are "obviously" equivalent are not:
`(a*)*` and `(a*)?` report different captures under ECMAScript.

### 3.3 Analysis: facts about the program

Computed once at compile time, stored in the `GRX_Regex`, and exposed to the
caller (§7):

| Fact | Used for |
| --- | --- |
| `is_regular` | no backreference, lookaround, atomic group, possessive quantifier, conditional, recursion, verb or `\K`: the Pike VM can run it, and the caller can be promised linear time |
| `min_length`, `max_length` (or unbounded) | rejecting a subject that is too short without running, which §3.5.5 does and a caller may too; sizing lookbehind |
| `anchored_start`, `anchored_end` | skipping the unanchored-search loop |
| `can_match_empty` | the iteration rule in `grx_regex_search_next()` |
| first-byte set | the prefilter (§3.5.5): both engines skip a start position whose byte is not in it |
| literal prefix, required literal | the rest of the prefilter (§3.5.5), still a later phase, whose slot exists from the first commit so that adding them changes no interface |
| capture count, names, name-to-index map, duplicate-name groups | the match API |
| program size, lookbehind maximum, recursion present | limits and engine selection |

### 3.4 The program

One instruction set for every engine. The scaffold's opcodes are the core;
the additions are what the dialects need:

| Group | Instructions |
| --- | --- |
| **Consuming** | `CHAR c`, `CLASS id`, `ANY` (with the dialect's newline set), `ANY_NL`. Each carries a *direction* bit; a reverse instruction steps back one code point instead of forward, which is all a lookbehind body needs. |
| **Control** | `SPLIT x, y` (try `x` first), `JMP`, `MATCH` |
| **Captures** | `SAVE n` |
| **Assertions** | `ASSERT kind`: start/end of subject, start/end of line (dialect newline set), end-or-before-final-newline (`\Z`), word/non-word boundary (dialect word set), `\G` |
| **Loop guards** | `PROGRESS_SET r` records the position in per-thread register `r` at loop entry; `PROGRESS_CHECK r, mode` implements the dialect's empty-iteration rule at loop end (fail, or exit the loop, or continue); `RESET lo, hi` clears a span of capture slots, which is the other half of §5.5 - ECMAScript clears the captures inside a repeat at each iteration and the Perl family does not. `RESET` was added during WP-07: the rule has no other representation, because a rewrite of the loop cannot say "clear these on entry but keep them if the loop exits here". |
| **Backtracking only** | `BACKREF n` (with caseless and unset-group mode), `LOOK kind, body` (ahead/behind, positive/negative), `ATOMIC_BEGIN`/`ATOMIC_END`, `COND kind, n`, `CALL n`/`RET` (recursion and subroutines), `KEEP`, `VERB kind` (`(*FAIL)`, `(*ACCEPT)`, `(*COMMIT)`, `(*PRUNE)`, `(*SKIP)`, `(*THEN)`) |

Counted repetition `{m,n}` is compiled by expansion in both engines, bounded
by `max_program_size`, so that a `{1000}` on a large group is
`GRX_ERR_LIMIT` at compile time rather than a surprise at match time. This
is what RE2 does, and it keeps the Pike VM free of counters. It is also a
documented deviation from ECMAScript, whose grammar admits a repeat count of
2^53 - 1 ([dialects.md](dialects.md) §7).

A `GRX_OPT_UTF16` program does not have that deviation, having one engine,
which backtracks and can hold a counter in a slot. A repeat that would be laid
out more than 64 times over, the repeats around it included, is a loop with a
count (`TALLY_*`). A body that can take nothing is repeated once. A subject is
shorter than 2^32 units, so a written count of 2^32-1 or more is, as a maximum,
no maximum, and as a minimum one no consuming atom can meet.

`GRX_Inst` grows from the scaffold's `{op, x, y}` to carry the direction bit
and a mode byte; it stays fixed-size so the program is one array.

### 3.5 The engines

There are four, and only one of them is a new algorithm:

| Engine | Runs | Cost | Guarantees |
| --- | --- | --- | --- |
| **Lazy DFA** | the regular subset, byte-level, leftmost-longest only | O(subject) time once the states it needs exist, O(states × 256) memory | linear in the subject and independent of the program's size; reports the *extent* and never the groups |
| **Pike VM** | the regular subset | O(subject × program × masks) time, O(program × masks) memory | linear in the subject; `GRX_ERR_LIMIT` for time when `max_steps` is set below what the closure walks |
| **Bit-state backtracker** | anything without a backreference, lookaround or recursion, when `program × subject` fits a memory budget | O(subject × program) time, O(subject × program / 8) memory | linear; leftmost-first captures exactly as the backtracker would report them |
| **Backtracker** | everything | exponential worst case, capped by `max_steps` and `max_backtrack` | terminates; `GRX_ERR_LIMIT` when the cap is hit |

`GRX_ENGINE_AUTO` picks the first row that applies. A caller who names
`GRX_ENGINE_PIKE` gets `GRX_ERR_UNSUPPORTED` for a program the Pike VM cannot
run, never a quiet substitution - and naming it does not get the DFA either,
for the same reason: an engine asked for by name is the engine that runs.

The first row is the odd one, and the way it is odd is the point. The other
three *simulate the program*; the DFA runs a different automaton that accepts
the same language, built by subset construction, so a state there is a set of
program counters. It can therefore say where a match is and cannot say which
path found it - which is why it reports the extent and a search needing
groups fills them in over the span it found rather than over the subject.
Which machine does that filling is section 3.5.5's one-pass table where the
program allows one, and the Pike VM otherwise.
It is offered only for a leftmost-longest program, because the extent of a
leftmost-first match is decided by the order the arms were written in and a
state set has merged that away. Section 3.5.5 has the rest.

`masks` in the first row is the number of distinct stall masks a program
counter can carry, and it is there because the row used to read `O(subject ×
program)` and that stopped being true when the stall mask arrived (section
3.5.1). A program counter holds one thread per distinct mask, and `n`
potentially-empty loops *in sequence* produce 2^n of them - so a
forty-five-byte pattern is not bounded by its length the way the old row
implied. The Pike VM is still linear in the *subject*, which is the guarantee
that distinguishes it from the backtracker; it is the other factor that is
not small.

That is why the row no longer says "never `GRX_ERR_LIMIT` for time". It said
so on the reasoning that a closure visits each program counter at most once
per position, which the mask ended; and because the closure walk was not
charged to `max_steps` at all, the sentence was true for the wrong reason -
the engine could not report a limit for time because it was not counting the
time. Both halves are fixed: the walk is charged (section 3.5.1) and a caller
who sets `max_steps` gets a bound that holds.

#### 3.5.1 Pike VM

Cox's lockstep simulation: two thread lists as sparse sets keyed by program
counter *and by a stall mask*, so a thread's survival is decided structurally
rather than by a counter. What that costs is counted, and charged (below).

The mask is what makes the set sound. A plain `(pc, position)` key assumes
two threads at one program counter have the same future - true of a pure NFA,
and false here, because `GRX_OP_PROGRESS_CHECK` consults a register and two
arrivals can carry different values in it. `(a?b??)*` against `"abc"` is the
case that showed it: the first iteration reaches the lazy `b??` at position 1
with the register holding 0, the second reaches the same program counter at
the same position with it holding 1, so one of them is a stalled iteration
and the other is not - and the second arrival was dropped as a duplicate,
taking with it the thread that goes on to match `b`. The engine answered
`0-1` where the backtracker, the bit-state engine and ECMA-262 all answer
`0-2`.

Only *equality with the current position* can distinguish two register
values, because that is the only question `PROGRESS_CHECK` asks and positions
only advance, so a register holding anything else can never equal a later
one. One bit per register is therefore the whole of the distinction, and
threads at one program counter with the same bits really are interchangeable.
The lists and the closure stack grow against `max_match_memory` rather than
assuming one thread per program counter, so a pattern that needs an
unreasonable number of them is refused with `GRX_ERR_LIMIT` - an answer,
where the fixed size would have had to choose between a wrong result and a
write past the end.

This is worth stating plainly because the invariant the sparse set exists to
provide is the library's headline claim. It still holds in the subject: the
mask does not grow as the subject does. It is not otherwise small, and this
paragraph used to say it was - "bounded by the number of potentially-empty
loops *enclosing* a program counter". That is not what `stall_mask()`
computes. It walks every progress register in the program and sets a bit for
each one whose slot equals the current position, so loops in *sequence*
contribute bits just as nested ones do: after `(a?)*(a?)*` both registers can
equal the position at once. `n` potentially-empty loops anywhere in a program
therefore admit 2^n masks, and a program counter can hold a thread for each.

"Enclosing" made the factor look like nesting depth, which is small in real
patterns and bounded by `max_nesting_depth` besides. The true factor is a
count of loops, which nothing bounds but `max_program_size`. Forty-five bytes
of `(a?)*` repeated nine times walks 1,587,969 program counters over a
256-byte subject, and 101,079,031 over sixteen kilobytes.

Which is why the closure walk is charged to `max_steps`: one step per program
counter visited, plus one for each extra thread `list_find()` has to walk
past on a program counter's chain. Both, because both grow with the masks -
capping visits alone left a visit costing 427 nanoseconds at nine loops
against a plain pattern's 12, and the bound then held in the subject but not
in the loop count. It was not charged at all, once: `max_steps` counted the
dispatch loop -
the threads that survived into a list - on the old reasoning that the closure
visits each program counter at most once per position. The mask ended that
reasoning and the count was not revisited, so the engine's dominant cost was
free. The pattern above returned `GRX_OK` after forty-six seconds having
charged 163,850 of its ten million steps, and no value of `max_steps` would
have stopped it, because the quantity being capped was not the quantity being
spent. `max_match_memory` did not catch it either, and could not: it bounds
the state alive at one position, and that state is reused at the next. The
cost here is the *sum* over positions, which is what a step count is for.

With both charged, `(a?)*` repeated is refused in 38 to 52 milliseconds at
the default budget - at any subject length from 64 bytes to 64 kilobytes, and
at any loop count from seven to twenty-two, because what ends the run is the
budget rather than either of those. It was 46 seconds and `GRX_OK`.

Threads are ordered by
priority, which is what makes the result leftmost-*first*; a leftmost-*longest*
mode for the POSIX dialects keeps running after the first `MATCH` and reports
the last one. Per-thread state is the capture array plus the progress
registers, reference-counted and copied on write, so a `SPLIT` costs a
pointer and a `SAVE` costs a copy only when the array is shared.

The subject is decoded once per position, not once per thread.

Unanchored search adds a thread at the program's entry point at each
position, rather than compiling a leading `SPLIT` loop over `ANY_NL` as this
page first specified. The two are equivalent and the second is simpler: the
sparse set already refuses a program counter that is occupied, so the search
costs no more than the match and the linear bound holds for both. Compiling
the loop instead would mean two programs per pattern, or one program that an
anchored match has to enter past its own prologue.

#### 3.5.2 Backtracker

An explicit stack of frames, never the C stack. Frame kinds: an alternative
to resume (`pc`, position), a capture to undo, a progress register to undo,
an atomic barrier (pop through to it and discard on `ATOMIC_END`), a
lookaround frame (the position to restore and the polarity), a call frame
(return address and the capture frame for recursion), a verb marker.
`max_backtrack` caps the stack depth; `max_steps` caps instructions executed.
Either exhausted is `GRX_ERR_LIMIT` with the count in the match object, and
is never reported as "no match", because "no match" is a fact about the
subject and a limit is a fact about the budget.

**Aggregate scratch.** All live backtracking heap scratch shares one memory
budget: frames, call and mark arrays, capture and input snapshots, deferred and
atomic state, callback capture storage, longest-match storage and memo bitmaps.
Allocated capacity stays charged across search starts, and is released when its
owner releases the allocation. Copied interpreters share the meter. A recursive
query receives only the remaining allowance; exported priority storage transfers
its charge to the caller exactly once.

The meter counts requested live payload bytes, including rounded internal
records. Immutable program and subject storage, caller-owned output, and the
allocator's own bookkeeping or temporary realloc implementation are outside this
budget. Successful realloc replaces the old charge; failure preserves it.
Required storage is refused before calling the allocator when it cannot fit:
`GRX_ERR_LIMIT` with `GRX_DIAG_LIMIT_MATCH_MEMORY`. Failure of a required allocation
within the budget is OOM. Zero means unlimited match memory. The late memo may
skip either a budget refusal or an allocator failure, because it is optional.
An explicitly requested bit-state bitmap remains required.

**The late memo.** This engine is the one that has to be able to run
anything, but that is no reason for it to be exponential on the programs it
does *not* have to. When the program is memoizable (§3.5.3) it arms the same
visited bitmap partway through a run: once the step count passes the number
of `(instruction, position)` states, which is exactly the work a memoised run
could do before running out of states to visit, and so the point at which the
run has provably repeated itself. Perl does this and calls it the super-linear
cache. The bitmap is charged against `max_match_memory` and simply not
allocated if it will not fit, because here it is an optimisation rather than
the promise it is on the bit-state engine.

This is why the ReDoS corpus ([testing.md](testing.md) §10) records fifteen
of its seventeen rows as *answered*. The exponential worst case that remains
is the programs the memo would be unsound for, and the corpus's two remaining
`limit` rows are that case written down.

**The two lookbehind models.** There are two ways to match a lookbehind and
the *dialect* picks, because the pick costs what the dialect is willing to
pay. `GRX_LookbehindLimit` ([dialects.md](dialects.md) §5.4) is the axis.

*Reverse* — run the body's reverse-direction instructions from the current
position backwards. This is what ECMA-262 describes (22.2.2.4, direction -1)
and what lets a lookbehind of **any** length cost what its body costs,
however far back the body reaches. It is the model for ECMAScript and .NET
lookbehind, which may be unbounded. A body may contain anything the
backtracker runs, captures included.

*Forward from a candidate start* — try each start the body's length allows,
furthest back first, and require the body to arrive exactly where the
assertion stands. This is Perl's and PCRE2's, and it is affordable only
because those dialects also bound the body's *variation* at 255 bytes: the
number of candidate starts is `max - min + 1`, so a body of one fixed length
has one candidate however long it is, and the worst case is a bounded
constant rather than a second factor of the subject. Java and the two Vim
profiles also use forward bodies with unbounded spans. Java and Vim
backtracking try the nearest successful start first; Vim NFA
tries the furthest allowed start first. Their scans are charged to the normal
execution step limit, so the bound is a resource policy rather than a
requirement that every forward body have finite variation.

The two are observably different in three places, all of them in the corpus:

| | reverse | forward |
| --- | --- | --- |
| which of several candidates | whichever the *body* prefers | nearest or furthest, by profile |
| `(?=foo)(?<=(a??))` on `afoo` | `1-1 1-1` | `1-1 0-1` ← Perl |
| `(*ACCEPT)` in the body | nowhere to stop | ends the assertion where it fires |

An alternative in the **tail** of a forward body carries a length guard
(`GRX_ASSERT_LOOK_LENGTH`): the distance left to the assertion is exactly
what it has to span, so one that cannot is skipped rather than walked and
undone. Perl prunes the same way. Only in the tail — an alternative with more
of the body after it shares the distance, and a guard asking it for all of
that would throw away the branch that matches, which
`(?<=([cd](*ACCEPT)|x)gggg)blrph` is the corpus record for.

The forward model is the more expensive of the two per assertion, and
honestly so: a wide alternation costs the branches the guard cannot rule out,
where running the body backwards costs the first branch that fits. It buys
agreement with the reference, which for these dialects is the point.

#### 3.5.3 Bit-state backtracker

The backtracker plus a visited bitmap over `(pc, position)`: a state already
tried is not tried again, which turns the exponential case into a linear
one for any program whose behaviour at `(pc, position)` does not depend on
history - that is, any program without backreferences (whose success depends
on earlier captures) or lookaround (whose body would need its own bitmap) or
recursion. RE2 uses exactly this for small programs because it delivers
leftmost-first captures more cheaply than the Pike VM. Here its second value
is that it extends the linear-time guarantee to atomic groups, possessive
quantifiers and conditionals on group-set, none of which the Pike VM can run.
The memory budget is `max_match_memory` (§6.2), and a bitmap that will not
fit in it is `GRX_ERR_LIMIT` rather than a silent fall back to the engine
that can hang. What separates this engine from the plain backtracker on a
program both can run is *when* the bitmap starts working: here from the first
step, there only once the run has shown it needs one. So there is a step
budget at which this engine answers and the other has not yet finished, which
is what `tests/unit/test_bitstate.cpp` measures by binary-searching the
smallest budget each needs.

**Built.** One condition was missing from the list above and is worth
naming, because it is not obvious: a program carrying an *empty-iteration
guard* is also not memoizable. The guard's progress register records where
the current iteration began, and two paths reaching the same instruction at
the same position with different register values behave differently - so
the memo would skip a state that had not really been tried. Codegen
therefore emits the guard only for a repeat whose body can match the empty
string, which is both the condition for needing it and, as `registers=0` in
a disassembly, the way to see that a program is memoizable.

#### 3.5.4 The equivalence invariant

Any pattern and subject that two engines can both run must yield the same
`matched`, the same group 0, and the same spans for every group, from both.
This is checked in the unit tests on every conformance vector
([testing.md](testing.md) §4) and by a fuzz harness that runs all eligible
engines and aborts on disagreement. "All eligible" is four as of 2026-09-29
and was three for as long as the lazy DFA existed: both populations named
every engine in a comment and enumerated three in the code, and the count of
vectors the DFA answers is now printed so that a population which quietly
stops holding it cannot read as agreement. It is the cheapest strong test the
library has, because the two implementations share nothing below the program,
and it is why the Pike VM carries progress registers rather than relying on
a rewrite: the captures have to come out the same.

#### 3.5.5 Prefilters, and later a lazy DFA

Speed, not correctness, and phased after every implemented dialect is
conformant ([work-packages.md](work-packages.md)). The facts in §3.3 carry the
literal prefix, the required literal, the first-byte set and `min_length`, and
all four are built and all four reach a search.

**The shortest possible match.** The cheapest of them: `end - begin <
min_length` is one comparison and no scan, and a window that cannot hold the
shortest match has no match in it. `src/exec/exec.c` answers such a search
without starting an engine, which is observable as `grx_match_steps()` of zero
and as a search that does not reach `GRX_ERR_LIMIT` under a budget of one
step. A callout is excluded for the reason the required literal excludes it.
The soundness direction is that `min_length` is a *lower* bound, so a bound
that understates makes the test fire less often and never wrongly - and the
day this was wired, two conformance vectors proved the number could overstate
for a conditional with no `else`, which is fixed in `src/ir/analyze.c` and
recorded in [work-packages.md](work-packages.md)'s Phase 8.

**The first-byte set.** `src/compile/prefilter.c` walks the compiled program
from its entry point, following everything that consumes nothing, and unions
what the consuming instructions it reaches can begin with. Both engines then
step over a start position whose byte is absent - the Pike VM when its thread
list is empty and nothing has matched, the backtracker between attempts - which
turns an unanchored search for a literal that is not there from a closure per
byte into a byte test per byte. Measured against a 4 KB subject: 30.6 ns per
subject byte before, 0.51 after.

The walk is over the *program* rather than the tree because that is the one
form every engine shares, so one answer serves them and cannot drift from
what they run. Its single claim is that the set is a **superset**: it may name
a byte no match begins with, and it may never omit one. Every instruction the
walk does not model therefore abandons the whole set rather than contributing
nothing to it, and an assertion is walked *past* rather than interpreted, since
ignoring a condition can only add starts. It is unknown for 6,671 of the 53,062
compilable conformance vectors, and those searches behave exactly as they did.

Three things do not skip, and each is a rule about the search rather than about
the pattern: a program carrying a callout, because a callout is a side effect
of *trying* a position and suppressing it would make a tracing facility lie; a
program under `(*CRLF)` that cannot itself begin with CR or LF, because the
skip and that rule both decide where an attempt may begin; and an anchored
search, which tries one position anyway. A non-atomic lookbehind is refused by
the walk instead, since it is inlined and consumes *backwards* - its bytes are
not at the start position.

**The two literals.** `grx_program_literal_prefix()` walks the forced path out
of the entry point - while there is exactly one way onwards and it consumes one
known code point, those bytes are bytes every match starts with - and
`grx_program_required_literal()` asks a different question that a walk cannot:
an instruction on every path from the entry to every `MATCH` is executed by
every match, so a run of such instructions, chained so that each is the only
way on from the one before, is a string every match *contains* wherever it
falls. That is dominance, computed with Cooper, Harvey and Kennedy's
algorithm over the program's control flow. An opcode whose control flow is not
modelled refuses the whole analysis rather than being given no edges, since a
missing edge is what would make an instruction look like a dominator when a
match can reach the end without it.

The engines use them as a substring search rather than a byte test. The prefix
replaces the byte set in the skip - it can only skip further, since it begins
with a byte the set contains - and the required literal is checked once over
the whole window before either engine starts, which is the only one of the
three that helps a pattern whose match begins with something unconstrained.

**And the required literal names *where* it has to be, not only that it is
there.** `grx_program_required_literal()` reports the least and greatest
distance in bytes from the start of a match to the literal, computed as a
forward dataflow over the same program CFG the dominance uses. A match
containing the literal at subject position `p` therefore began somewhere in
`[p - max, p - min]`, so an occurrence names a *window* of start positions
rather than only proving the subject worth searching: the skip finds the first
occurrence at or after `from + min` and jumps to `p - max`, and ends the
search outright when there is none. Both bounds are conservative towards a
wider window, because a wider one holds every position a true one would, and
anything that can repeat before the literal gives the maximum up rather than
counting it. The window is applied only when it is bounded and no wider than
64 bytes; inside a window the scan restarts a byte further along each time, so
a wide one costs more than the attempts it saves.

Which literal is chosen matters as much as the window. Among candidates the
longest wins - a longer literal is rarer under any subject distribution worth
assuming, and that needs no corpus - but `a.{20}q` has `a` and `q` both
dominating every match and both one byte, and taking the earlier made the
answer identical to the literal prefix, which is one fact written twice. A
candidate that always sits at offset 0 and is no longer than the prefix is
therefore the last choice among equals. On 4 KB of `a`, `a.{20}q` went from
174.75 ns per subject byte to 0.02 and `(a+)(b+)` from 80.12 to 0.02.
Measured on the same 4 KB subject as the byte set above, `aaaaaaaaab` goes from
5.19 ns per subject byte to 0.010, and `.*foo`, which the byte set cannot
answer for at all, from a closure per position to 0.011.

Two things the scan gets right by construction and one it does not. The search
looks for the needle's **last** byte and not its first, because
`aaaaaaaaab` has a candidate at every position of a subject of `a` otherwise -
that is the 5.19 above. A hit cannot land inside a UTF-8 character, because a
literal begins with the first byte of an encoded code point and a continuation
byte is never one. And a needle whose first *and* last bytes are both common
is still quadratic in the worst case; the fix for that is the two-way or
Boyer-Moore search this paragraph used to promise for the literals themselves.

`required_literal` is deliberately weaker than it could be: `cat|car` requires
`ca` and dominance cannot see it, because the two `c` instructions are
different instructions and neither is on every path. Finding it needs the tree
rather than the program, and an answer this cannot justify is no answer.

#### The lazy DFA

Built, and it is the fourth row of §3.5's table. `src/exec/exec_dfa.c` lifts
the program into a byte-labelled NFA once - nodes are instructions, edges are
zero-width or one byte from a set, `MATCH` accepts - and builds the subset
construction over that a state at a time, into a cache that is thrown away
and rebuilt when it fills. That is the "lazy": a program whose state set is
larger than the cache still answers, and answers the same thing.

**What it can run is narrow on purpose.** The lift is byte-level, so a
program in UTF mode is refused - a character there is one to four bytes and a
class matches a code point. Every opcode has to be zero-width or consume
exactly one byte, which rules out backreferences, lookaround, recursion,
script runs, callouts and assertions. `GRX_OP_PROGRESS_CHECK` is lifted as
zero-width *both ways*, because the empty-iteration rule decides which
division an iteration may produce and not which strings match: an iteration
it refuses consumed nothing, so every byte-path through it exists without it.

**How a search uses it.** The prefilter still chooses the start positions;
the DFA replaces the attempt at each one, which is exact and quadratic in the
worst case, so it runs on a budget of two bytes read per subject byte. When
that runs out the *unanchored* automaton gets one pass - it carries every
start position at once, so "is there a match anywhere" is linear by
construction - and only then does the search fall back to the Pike VM. The
budget was swept over seven values rather than chosen; past it, the work
spent before giving up costs more than the anchored scan can win.

**The obligation §3.5.4 names is discharged.** The DFA is the fourth engine
in `tools/oracle/engine_diff.py`, which is the right place for it precisely
because it shares nothing with the other three below the instruction set:
zero disagreements over every dialect, alongside a generated population in
`tests/unit/test_dfa.cpp`. Measured over eighteen patterns and five subjects
at 4 KB, the two builds interleaved: **-48.1% over ninety cells with no
answer changed**, the largest wins near a hundredfold, and seven cells up to
1.24x slower where the budget is spent and handed back.

#### The one-pass capture table

Built, and it is what the DFA leaves undone. `src/exec/exec_onepass.c`
answers the second half of a search - not where the match is but how the
groups divide it - for the programs where that division is not a choice.

**The property.** A program is *one-pass* when, from every set of
instructions the machine can be in, each input byte leads to at most one
instruction that accepts it. The subject alone then determines the whole
path: every branch taken, every `GRX_OP_SAVE` crossed. `(a+)(b+)` is
one-pass, because after an `a` the next byte says whether the first group
continues or the second begins; `(a+)(a+)` is not, because after an `a` both
do, and which one gets the byte is exactly the question the Pike VM exists to
answer.

**Why that lets it sit under a leftmost-longest dialect.**
[dialects.md](dialects.md) section 5.1 splits the four of them by how the
groups divide one match - POSIX BRE/ERE compare candidate divisions, GNU
BRE/ERE take the first path - and refuses the bit-state engine on that same
axis. Here there is no split to fall on: one path exists, so the first path
and the best path are the same path, and the two rules cannot disagree about
which. `tests/unit/test_onepass.cpp` runs the identical pattern under both
dialects and requires identical spans, which is that argument written as a
gate rather than left in a comment.

**The machine is a table.** One state is one program counter - the entry to a
closure, which is a sufficient key precisely *because* the closure is
deterministic - carrying for each of 256 bytes the state to go to and the
list of capture slots to write on the way there, plus one more list for the
route to `MATCH`. Building it walks the zero-width graph once per state and
refuses the moment two instructions want the same byte, or two routes to one
instruction disagree about what to save. Running it is one indexed read and a
handful of stores per byte, over the span and not over the subject.

**What it refuses**, and it is narrower than the DFA: no assertion, because a
row cannot ask where it stands; no empty-width loop, because the zero-width
walk would not leave it; no conditional save, because a transition's action
list cannot express "only if still unset"; and nothing the DFA refuses
either. It also refuses an alternation both of whose arms can be empty -
`(a*)|(b*)` is the smallest - because two zero-width routes reach `MATCH`
saving different groups and the extent cannot separate them. Priority order
would answer that one; refusing is what this engine does with a question it
would have to answer *by* priority, which is the whole basis for it running
here at all. A refusal costs one table build, is remembered on the match
object, and the search proceeds as it did before.

**Measured**, the two builds interleaved over thirty-two patterns and six
subjects at 4 KB, with glibc and musl as drift controls that moved less than
1.5% between rounds: **-53.4% over the eighty-one cells the clock can
separate, 55 of them faster by more than 5% and none slower by more than
5.4%, with no answer changed.** `(a+)(b+)` over a four-kilobyte match - the
row the DFA's own measurement lost worst - goes from 50.66 to 3.16 ns per
subject byte. The cells that did not move are the ones where the program is
not one-pass (`(a+)(a+)`, `(.*)(foo)`), which is the fallback working, and
the ones where the DFA spent its budget and handed the search back, which is
a different piece of work.

### 3.6 Search semantics

Two entry points, as scaffolded: `grx_regex_search()` finds the leftmost
match at or after `start`; `grx_regex_match()` requires the match to begin
at `start` (ECMAScript's `y`, PCRE2's `PCRE2_ANCHORED`). Both take a search
request (§7) that adds what the scaffold lacks:

- **A window.** `start` and `end` bound the search within a larger buffer,
  with lookbehind still able to see before `start` and `$` still meaning the
  end of the buffer unless told otherwise. This is what makes iteration and
  "search this field of a larger record" correct without copying.
- **`NOTBOL` / `NOTEOL`:** `^` and `$` do not match at the subject's two
  ends, for a caller feeding a buffer in pieces. The subject's ends and not
  the *window's*: `begin` says where a match may start, and a `^` suppressed
  there would make a search-all loop report a different answer on its second
  call than on its first. And `^` and `$` only - `\A`, `\Z`, `\z` and GNU's
  `` \` `` and `\'` stand, which is what PCRE2 and glibc both do and what
  `tools/oracle/window_diff.py` checks.
- **`NOTEMPTY` / `NOTEMPTY_ATSTART`:** an empty match is refused (anywhere,
  or at `start`), which is one of the two iteration rules below.
- **`NO_UTF_CHECK`:** the caller guarantees the subject is valid UTF-8, and
  the O(n) validation is skipped (§5.1).

**Iteration.** `grx_regex_search_next()` advances from a previous match and
applies the dialect's rule for an empty match, of which there are two in the
wild: retry at the same position refusing an empty match, then advance one
character (Perl, PCRE2, Python), or advance one character unconditionally
(ECMAScript's `lastIndex`, Go). The profile names which
([dialects.md](dialects.md) §5.10); the caller does not have to know.

**"No match" is an outcome, not an error.** `out_matched` carries it; the
result code is reserved for things that went wrong, and `GRX_ERR_LIMIT` is
one of them.

### 3.7 The code-unit engine

`GRX_OPT_UTF16` compiles a pattern for one engine that the others here are not
alternatives to, `src/exec/exec_units.c`. It reads UTF-16 and Latin-1, counts
in code units, and can stop at any point and go on. Those are two requirements
of one caller, a JavaScript engine, and they were built together because both
are about the engine's inner loop.

**It is a second engine and not a mode of the backtracker.** The backtracker
reads bytes in several hundred places, calls itself for an assertion's body,
and carries the semantics of thirteen dialects. Either change to it would have
been a cost to every dialect for the sake of one. ECMAScript lowers to
twenty-odd instructions, and an engine for those is small enough to be written
around the two requirements. Any other instruction is refused when the pattern
is compiled.

**What a character is** is the mode's only semantic difference. Without
`GRX_OPT_UTF` it is a code unit, and the pattern is read the same way: a
literal astral character is two atoms, because the source is rewritten so
that the parser sees two characters. With it a character is a code point, and an
unpaired surrogate is one. Every position the engine can hold is then at a
character's edge, so nothing has to check for the inside of a pair.

**The state is data.** Slots, and two stacks: the choices left to try, and a
trail of what each slot held before it was overwritten. An assertion is an
entry on the first stack, so a nested one is not a nested call. A successful
assertion cuts that stack back to its own entry, which costs nothing whatever its
body left there, and leaves the trail, which is how a later failure still
undoes the captures the body made. The stacks grow by adding a segment
twice the size of the last and never by copying.

**Work is counted where it is done.** Every loop whose length the pattern or
the subject decides takes one unit of work before each pass, and a pass does a
bounded amount: one instruction, or sixteen characters, slots or trail entries.
There is no construct a step can be long in, and the total is a property of the
pattern and the text: not of the sizes of the steps, nor of the subject's
width, nor of the machine. The tests hold it to that exactly. Limits count what
the current search uses, so whether one is refused does not depend on what the
run was used for before.

**It rules texts out.** Two things about a pattern are worked out when it is
compiled: the units a match can begin with, and one unit that every match
consumes, if there is such a thing. The search goes from one possible beginning
to the next. When it has done 64 units of work without an answer it looks ahead,
once, for the needed unit; where there is none the search is over, so `/^.*?Z/`
costs a scan of a text without a `Z` and not an attempt over all of it, and
`/(a+)+Z/` is not exponential in one. Where there is one, the search goes on and
looks again when its work has doubled, if it has passed the unit it found. A
short search never looks, so a loop over many near matches pays nothing for it,
and what looking costs in such a loop is bounded by the text: a match reaches
the unit that was found, and the next search begins after it. A sticky search
does not look ahead, because it is one position's search and its caller makes
one at each position. When to look is a total of work and not a place in the
steps, and a scan is charged a unit for each sixteen characters.

**What it does not have** is a linear bound. `(a+)+$` is exponential in it, as
in the engines it answers to, and a caller polls between steps or sets
`max_steps`. The lazy DFA and the bit-state memo read bytes.

### 3.8 A compile that can be ended

The limits bound what a compile makes and not what it costs. Within the
defaults, 64 KB of pattern can take seconds: a run of `[\p{L}]` closes the same
large set under case folding once for each class, and intersecting sets of
strings compares them all. A caller that must answer to somebody while it
compiles gives a `GRX_CompilePoll`, and `grx_regex_compile_polled()` and
`grx_pattern_parse_polled()` call it as they go.

**It is asked, not suspended.** A compile that could be left and come back to
would keep the parser's and the lowering's recursion as data, for every dialect,
and what it would buy over being ended is the ability to do something else in
the middle of making a regex. The hook is called from inside the compile, on its
thread, and answers whether to go on. A regex compile ended is a regex compile
that can be done again.

**Work is counted as a match's is.** One counter goes through the whole of a
compile, carried by the parser, the IR, the program, the sets and the arenas.
Every loop whose length the pattern decides charges it, and so does growing an
array, which is a copy made in counted pieces rather than one `realloc()`. A
total is a property of the pattern, the options, the limits and this version's
tables: not of how often the hook is called, nor of the machine.

**Stopping is sticky**, so a phase that notices late, or cannot fail, is
harmless: every later charge fails, the hook is not called again, and the entry
point asks the counter and not the phases whether the compile was stopped. It
reports `GRX_DIAG_COMPILE_STOPPED` and has released everything.

**How often, in time.** Measured once, on x86-64 at `-O2`, over 63 patterns
chosen to be long somewhere and six sets of flags, the best of nine compiles
for each question: at the default interval of 4,096 units the hook is asked
every 7 to 41 microseconds on average, and the longest it waited anywhere was
0.33 milliseconds. A compile told to stop returned within 0.35 milliseconds,
nearly all of it giving memory back. The longest compile of them took six
seconds, and its longest wait was 0.07 milliseconds. Asking made the long ones
up to 17% slower, most of them less, because arrays are then grown by copying;
the counting that is always there costs a compile that is not polled 1 to 4% of
its instructions.

**Native stack.** Reading a pattern and lowering it are recursive, one level for
each the pattern nests, and nothing else in a compile is. `compile.h` publishes
what that comes to, `GRX_COMPILE_STACK_BASE` and
`GRX_COMPILE_STACK_PER_LEVEL`, for a caller that checks its headroom; with
`max_nesting_depth` they bound it. `tests/unit/test_stack.cpp` measures each
construct that nests against them. The most it has found is 20 KB for one level
and 860 bytes for each more.

## 4. The dialect model

The scaffold represents a dialect as a set of feature bits. That is
necessary and not sufficient: feature bits say which constructs a syntax
*has*, and most of what separates two dialects is what a construct *means*
once both have it. Three examples that a feature bit cannot express:

- `\1` in ECMAScript without `u` is a backreference if there is a group 1
  and a legacy octal escape otherwise; in PCRE2 it is a backreference, and
  `\01` is octal; in Python `\1` is a backreference and octal needs three
  digits. All three have `BACKREFERENCE` and `OCTAL_ESCAPE`.
- `(a*)*` against `b`: ECMAScript reports group 1 as unset, Perl reports it
  as empty. Both have `BOUNDED_REPEAT` and `NON_CAPTURING`.
- `$` in Ruby matches at every line end whether or not a multiline flag is
  set; in PCRE2 it matches at the end of the subject or before a final
  newline; in ECMAScript it matches at the end only. All three spell it `$`.

So a dialect is three things, and the scaffold's `GRX_SyntaxSpec` grows into
the first two of them:

1. **Features** - which constructs exist. The `GRX_Feature` bits, extended
   as [dialects.md](dialects.md) §3 lists. A construct the dialect lacks is
   `GRX_ERR_SYNTAX` if the dialect gives the characters another meaning
   (`+` is a literal in POSIX BRE), or a literal if the dialect says so
   (`{` in ECMAScript without `u`), and `GRX_ERR_UNSUPPORTED` only when the
   dialect has it and this library does not yet.
2. **The semantic profile** - what the constructs mean. A struct of small
   enums, one per axis on which real implementations differ: match
   preference, empty-iteration rule, capture reset in loops, unset
   backreference behaviour, lookbehind constraint, newline set, `$` rule,
   `.` rule, case-fold rule, the definitions of `\w`/`\d`/`\s`, the
   backreference-versus-octal rule, property-name matching, the iteration
   rule, the replacement-template grammar. The complete list with every
   dialect's value is [dialects.md](dialects.md) §5, and filling that table
   from the real implementations is a work package in its own right
   ([work-packages.md](work-packages.md) WP-03).
3. **Hooks** - code, for the syntax that is not expressible as data. A
   `GRX_Frontend` vtable with a default implementation (the Perl family) and
   overrides where a family's *lexical* rules differ: the POSIX/GNU family
   (escaped operators, no escapes inside brackets), ECMAScript (Annex B
   legacy grammar, the `u` and `v` modes), Python, Java, .NET, Ruby, the
   RE2/Rust family, Tcl (advanced-RE directors), Vim (the four "magic"
   levels), Emacs (syntax-class escapes). A hook decides how to *read* a
   construct; it never decides what the construct *means* - that is the
   profile's job, and keeping the two apart is what keeps the hooks small.

   Three of the hooks were added by the Perl family and are worth naming,
   because each is a thing the shared grammar cannot do without them and none
   of them is a dialect decision in disguise:

   - `skip_ignorable`, called before an atom, before a quantifier, and before
     the `|` or `)` that ends a branch. Extended mode is why: under `(?x)` a
     space is not part of the pattern at all, and a front end that turned one
     into an empty node would make `a +` a repeat of nothing rather than
     `a+`. `\Q...\E` and `(?#...)` are the same shape of problem - `a\Q\E*`
     and `a(?#x)*` are both `a*`, and `(?#x)*` on its own is "nothing to
     repeat", which only a *lexical* skip gets right.
   - `GRX_GroupOpen::read_body`, for a body that is not one alternation. A
     conditional is the construct that needs it: `(?(1)yes|no)` has exactly
     two branches, and reading the body as an alternation would make
     `(?(1)a|b|c)` a conditional with three rather than the error both
     references report. The parser keeps the depth accounting and the closing
     `)`, so those diagnostics still have one home.
   - `GRX_Parser::quote_end`, the extent of a quoted run. The *mechanism* is
     shared and the *spelling* is not: `\Q` and `\E` belong to the front ends
     that have them, but "the characters in this span are literals whatever
     the grammar would make of them" can only be acted on by the grammar,
     which is what decides `*` is a quantifier and `|` ends a branch. The
     feature table has said `GRX_FEATURE_QUOTING` since it was written.

Two rules about what a dialect is not:

- **Not a superset.** A dialect that accepts everything is a bug. A caller
  uses this library to learn whether a pattern is valid *for that engine*;
  accepting PCRE's `(?>...)` under `GRX_SYNTAX_ECMASCRIPT` would tell them it
  is, and it is not.
- **Not a family.** `GRX_SYNTAX_PERL` and `GRX_SYNTAX_PCRE` stay separate
  because PCRE2 has verbs and `\K` restrictions Perl does not, and Perl has
  full case folding PCRE2 does not - `(?i)ß` matches "ss" under one and
  nothing under the other. Where two names genuinely agree, they
  share a profile row rather than being merged.

Each dialect is pinned to a version of the implementation it names
([dialects.md](dialects.md) §2). The versions are the ones this machine can
run as oracles, because a dialect the library cannot check against its
reference is a dialect the library cannot claim.

**Options** are dialect-independent bits, as scaffolded, plus
`grx_options_parse(syntax, "imsu", &bits)` for a flag string in the
dialect's own alphabet, because every consumer has one of those strings and
should not have to know that `s` is dot-all in PCRE and multiline in Ruby.

### Vim compatibility profiles

`GRX_SYNTAX_VIM_BACKTRACK` and `GRX_SYNTAX_VIM_NFA` share the Vim frontend
and syntax specification. Each semantic profile states the behavior measured
against its corresponding forced reference engine. Profile settings select
lowering and instruction policies; the execution engine sees no Vim dialect
identifier. These choices cover assertion captures, lookbehind starts and
UTF-8 thresholds, match markers, optional sequences, and empty iterations.
The exact measured rules and limitations are in [dialects.md](dialects.md).

Optional-sequence group acceptance is a grammar profile policy: NFA permits
ordinary grouped members and nested optional sequences, while backtracking
refuses them. Direct optional members retain their distinct lexical context.
Global case/composing directives are collected by the actual Vim grammar and
applied before lowering, so grouped directives affect the whole pattern without
promoting literal direct-member letters into directives. Numeric references use
raw suffix text for Vim's later-lookbehind acceptance exception; validation
marks finally nonexistent references as empty comparisons without allocating
undeclared captures. Their comparison identity is retained through lowering: an
empty comparison can affect NFA frontier priority even though its width is zero.
The bytecode also retains the final absence fact. Dependency analysis skips
its incoming endpoints while preserving the comparison's execution. A capture
that exists but has not participated keeps its runtime endpoint policy.
Atomic accepting-frontier analysis follows a finally absent reference only when
its configured unset mode succeeds empty, so it can inspect the real following
continuation. Existing captures and failing unset modes retain their own
reference boundary. This analysis does not remove the comparison instruction
or its execution checkpoint.

Capture inputs and reported captures have separate ownership. Open references
read live endpoints: absent endpoints can mean empty, while inverted endpoints
fail. Competing NFA-compatible continuations retain their incoming capture
context and assertion encounter identity, so their own later output cannot
become an earlier input. Completed atomic BODY capture writes have a separate
per-search reporting history. Root deferred-assertion completion projects that
history; ordinary consuming and immediate zero-width continuations retain their
existing output context. Continuation snapshots share the invocation's charged
capture-state budget and step counter.

Forward programs eligible for ordered comparison execution use CURRENT and NEXT
frontiers. Consuming an atom expands its continuation into NEXT; an empty
comparison or completed pending predicate rejoins CURRENT. Matching inputs and
capture reports remain separate during coalescing. CURRENT capture-close
reentry has its own first-visit records, keyed by genuine future matching reads,
pending constraints and live control state. Epsilon expansion while constructing
NEXT never seeds those records. All records belong to the search allocator and
are released when the frontier ends, including limit and allocation failures.

When a compiled program contains backreferences and no lookaround instructions,
terminal visit markers can move between frontiers. A duplicate NEXT arrival
updates the marker while preserving the first NEXT thread's matching inputs and
capture report. CURRENT can revisit a terminal whose marker moved to NEXT.
Lookaround programs retain their pending-predicate scheduling and cache lifecycle.

A pending predicate retains its operator and encounter position until evaluation.
After a stateless predicate succeeds, its cache lifecycle still distinguishes it
from an unused cache; dead activation counters do not distinguish equivalent
matching inputs. A backreference must validate pending context-free truth even
when that predicate does not write the referenced capture. Capture-dependent
predicates retain selective capture demand and their invocation context.

Eligible forward assertions whose references are local to their BODY use a
definition-owned input channel and separate capture reports. Immediate BODYs run
during epsilon expansion; deferred BODYs retain their pending encounter ownership.
An empty-fragment frontier demands these pending BODYs before continuing. Actual
BODY writes update only the captures they own, preserving unrelated caller reports.
The ordered run owns and releases its input records on success and failure.

Eligible backward assertions also distinguish the selected input provider from
the captures their BODY later reports. A successful provider can supply live
endpoints, while a selected failed CLOSE supplies a fixed comparison snapshot.
An atomic return can retain an earlier closed span separately from the later
live endpoint; an inverted open span then reads that closed fallback without
rewinding the live provider. Pending records carry run-owned binding identifiers,
and rollback releases their records without retaining pointers into providers.
The binding currently applies to one distinct local definition. Atomic replay
uses an unset root-entry snapshot only when a structural proof rules out an
earlier definition or feedback into the prefix. Each search origin has its own
entry position, including origins reached by repeated search and replacement;
the caller's requested start does not identify that origin. Unsupported ownership
or control-flow shapes retain their existing behavior.

Storage failures in compile-time nullability and span analysis return
`GRX_ERR_OOM`. Conservative fallback facts can change guards and capture priority,
so a failed exact query cannot publish a compiled matcher. Analysis failures stay
recorded across later queries; optional per-node caches can still fall back to
successful exact queries.

Exceptional star parsing retains lexical provenance and initial-operand state.
Direct literals, numeric scalar tokens, collections, group openers and transparent
directives can establish different boundaries even when they lower to similar
matching instructions. Profile data selects those grammar rules before lowering.

Complex repetition in the backtracking profile carries an explicit IR policy.
`COUNT_INIT`, `COUNT_STEP` and `COUNT_BACK` implement it in the existing
interpreter. Count entry, optional exit and unwind have separate lifetimes:
mandatory and greedy BODY entries decrement on unwind; maximum exits and lazy
optional exits retain their visit. Counts can temporarily become negative when
an inner loop is reentered, so the stored magnitude and sign are independent of
pointer width. A counted loop's last BODY end persists across reentry within one
search origin; an unbounded loop scopes that progress cache to its invocation.
Only a BODY backedge checks it. Empty BODY handling separately preserves the
profile's minimum and trailing-empty rules. Direct scalar/class/any repeats keep
their simpler lowering. The stateful policy is not regular or memoizable; AUTO
selects BACKTRACK and explicit automata reject it. Minimum width is conservative
because continuation backtracking can satisfy the old profile with fewer BODY
iterations than the written minimum.

Deferred look activations own heap snapshots and undo frames. Their continuations
stay in the interpreter loop; flat sequences and repeats do not add native
recursion. Actual nested assertion bodies retain the non-liftable native-depth
ceiling. Pending work entered inside an atomic barrier must complete before that
BODY records an accepting exit.

Repeated assertions carry both local activation state and an assertion-wide
marker/history channel. Lowering composes expanded copy coordinates through the
full repeat ancestry. Exact-one wrappers preserve the effective repeat count
and their explicit exit boundary; a nullable inner repeat expanded by an outer
repeat receives a fresh local activation. Dynamic visits and static copies are
therefore distinct instruction metadata.

A moved report start also tags captures already closed before that marker.
Their BODY input and reported context can have different owners. Atomic caller
overlap is summarized from validated accepting exits, separately from the marker
merge policy, and restored through the ordinary capture undo frames.

Atomic BODY-read identity projects only captures read by BACKREF instructions.
Caller closure, reporting spans, executed numbered-write provenance and inherited
reference spans have separate lifetimes. A later caller does not acquire a prior
caller's result merely because its BODY reads the same input. Per-group write
generations are undoable; implicit inherited-context installation does not count
as an executed SAVE or RESET. Marker-owning BODY completion tags its outgoing end
context so a later marker-free BODY cannot overwrite it with a consuming exit.
All discovery state is search-local, allocator charged and metered against the
caller's limits. Isolated discovery uses this interpreter with independently
owned mutable buffers and read-only borrowed program/context data.

## 5. Unicode and encodings

Details are in [unicode.md](unicode.md); the decisions that shape the rest
of the design are here.

### 5.1 Two subject encodings

- **UTF mode** (`GRX_OPT_UTF`): pattern and subject are UTF-8; consuming
  instructions step by code point; `.` is a code point; classes are over
  Unicode. The subject is validated once per search, O(n), before the
  engines run, unless `NO_UTF_CHECK` is given; an invalid subject is
  `GRX_ERR_INVALID`, on the reasoning that the caller declared an encoding
  the bytes do not have, which is a wrong argument. The decoder is strict
  ([unicode.md](unicode.md) §2): no overlongs, no surrogates, nothing above
  U+10FFFF, because an engine that decoded those would match against code
  points the subject does not contain.
- **Byte mode** (default): every byte is a code point 0-255. Nothing is
  validated. `\p{...}` and the Unicode definitions of `\w` still work, over
  U+0000-U+00FF.

A regex compiled with `GRX_OPT_UTF16` is outside both (§3.7).

Which mode a dialect *defaults* to is in its profile; the caller can always
override. There is no other mode, and in particular no "decode leniently"
mode, because there is no correct answer to what a malformed sequence
matches.

### 5.2 Case folding is a compile-time operation

§3.2. The Unicode module provides the simple fold, the fold *orbit* (every
code point sharing a fold), the full fold and the per-dialect variants; the
engines never call any of them.

Simple folding is a class: the orbit of `a` is `{A, a}`, and a caseless
literal is that set. **Full folding is not**, because it maps one code point
to a sequence - `ß` to "ss", the `ﬁ` ligature to "fi" - so a caseless match
can be a different length from the pattern that asked for it, in either
direction. That was recorded as a deviation for as long as it was one; it is
implemented now, and the way it stays a compile-time operation is worth
writing down.

A run of literal text is matched against its *fold*. Lowering builds that
folded string and, over its positions, the edges of a graph: an edge from
`i` to `j` carries the class of characters whose full fold is exactly
positions `i` to `j`. A path from one end to the other is a sequence of
subject characters whose folds concatenate to the whole of it, which is the
definition of the match. The edges leaving a position are disjoint - a
character has one full fold - so the walk is deterministic and a subject has
at most one path.

Codegen turns the graph into instructions rather than lowering turning it
into nodes, because the paths share their tails and a tree cannot say so:
`s` written thirty times has thirty-one positions and a Fibonacci number of
paths. As instructions it is `SPLIT`, `CLASS` and `JMP` - nothing an engine
had to learn, so all three still run it and a caseless Perl pattern keeps
the linear-time guarantee.

Most runs need none of this, and finding that out is done **once per run**
rather than once per literal. The plan asks two questions - is the fold longer
than the run, and is any span of two or more in the fold something a single
character folds to - and a "no" to both is inherited by every contiguous piece
of the run, so the whole run then lowers one class per code point. Asking per
literal instead made lowering quadratic in the pattern length, which nothing
in the suite was long enough to notice: a 5,227-character caseless Perl
pattern took 3.5 seconds to compile.

A *class* is still folded simply. UTS #18 applies full folding to the text a
pattern spells out and not to the sets it names, and a class matches one
character, so `[ß]` cannot match two. Perl agrees.

### 5.3 Properties and names

`\p{...}` supports General_Category, Script, Script_Extensions and the
binary properties ECMA-262 enumerates, which is the largest list any dialect
requires. Name matching is per profile: ECMAScript requires the exact
canonical name or alias, case-sensitive; Perl and PCRE2 match loosely per
UAX #44 (case, spaces, hyphens and underscores ignored). The tables are
generated from a pinned UCD release, committed, and checked by a Makefile
target that regenerates and diffs when the UCD is present
([unicode.md](unicode.md) §4).

## 6. Memory, limits, threads, errors

### 6.1 Allocation

Every byte comes from the `GRX_Allocator` the caller passed (`NULL` is the
default), which is the suite's allocator contract: a library allocates
through its caller's allocator or not at all, so a caller can account for
every byte and replace the allocator wholesale. Three ownership units:

- **`GRX_Pattern`**: the node array, the side tables. One growable arena.
- **`GRX_Regex`**: the program, the class table, the facts, the names. Built
  once, then read-only.
- **`GRX_Match`**: the capture array *and every engine's scratch* - the Pike
  VM's thread lists sized to the program, the backtracker's frame stack, the
  bit-state bitmap. Scratch is allocated on first use and kept, so that a
  caller matching in a loop allocates on the first iteration and never again
  for the same regex. This is why `GRX_Match` is created *for* a regex.

`cutil`'s typed vectors (`gcu_vector32` and kin) serve the parser's
integer-indexed tables; the instruction array and the ranges are their own
growable buffers because their element types are structs. Group names go in
a `gcu_hash64` keyed by the string hash.

The library opens no files and builds no paths. A pattern and a subject
arrive as a pointer and a length, and everything the library reports goes
back the same way, so `cutil`'s file and path modules are used only by the
things *around* it - the examples, the development tools and the test
helpers. That is worth stating because it is load-bearing: a caller can hand
this library bytes that came from a socket, a memory map or a database column
without the library having an opinion, and there is no platform branch inside
it to be wrong about.

Nothing is allocated for the caller to free on a failing call, and the
`CountingAllocator` in `tests/test_helpers.h` is how every failure path
proves it.

### 6.2 Limits

Every field of `GRX_Limits` is a promise about a specific quantity, enforced
at a specific place, and reported as `GRX_ERR_LIMIT` with the field named
in the error message. The scaffold's ten fields, plus three the engines
need:

| Field | Enforced in | Bounds |
| --- | --- | --- |
| `max_pattern_length` | entry | bytes of pattern |
| `max_nesting_depth` | parser | recursion depth of groups, classes and lookarounds - this is also the C stack bound, so its default is small (a few hundred) and it is the one limit a caller should not lift casually. It bounds the *parser's* stack; the backtracker's own recursion over nested assertions has its own floor under it, `GRX_BACKTRACK_MAX_C_DEPTH`, because this field is the caller's to raise and that one must not be (section 9 invariant 6) |
| `max_nodes` | parser | AST nodes - and, with `max_nesting_depth`, what sizes the two compile-time passes' working stacks. Neither recurses over the tree any more, so both keep one heap frame per level of nesting instead: 48 bytes a level in the analysis pass and 56 in codegen, freed when the compile ends. Raising either field raises that, and it is the whole cost - the C stack the passes use is flat in nesting (section 9 invariant 6) |
| `max_captures` | lowering | capturing groups |
| `max_repeat_count` | parser | any bound in `{m,n}` |
| `max_class_ranges` | lowering | ranges in one canonical class, after expansion of properties and folding |
| `max_program_size` | codegen | instructions, after repeat expansion |
| `max_lookbehind_length` | analysis, after lowering | maximum length of a lookbehind body. `GRX_NPOS` for an unbounded body, which exceeds every finite cap. A *caller's* policy rather than a dialect's rule, so its default is 0; a dialect that bounds its own lookbehind enforces that through its profile instead |
| `max_recursion_depth` | backtracker | nested `CALL` frames. Reserved until WP-18 brought a dialect that recurses; `tests/unit/test_limits.cpp:RecursionDepthIsEnforcedNowThatADialectHasRecursion` is the test that was waiting for it. Frames, not C frames - a subroutine call is heap bookkeeping |
| `max_subject_length` | entry | bytes of subject |
| `max_steps` | all engines | instructions executed in one search. On the Pike VM that is every program counter the closure walk visits and every chained thread it walks past, not only the threads that survive into a list: the walk is where that engine's work is, and a count that skipped it left `max_steps` unable to bound the one thing it exists to bound |
| `max_backtrack` | backtracker | frames on the stack |
| `max_match_memory` *(new)* | exec | bytes of scratch a match object may grow to; selects bit-state eligibility |

Every field reads 0 as "no limit", `grx_limits_unlimited()` fills in the
all-zero structure, and
`tests/unit/test_limits.cpp:EveryEnforcedLimitRefusesWhenTightAndCapsNothingAtZero`
checks both halves of that per field rather than leaving it a sentence.

Defaults are non-zero for every field except the two noted above, because a
regular expression is the one input whose cost is not bounded by its size. The
default values are measured, not guessed: [work-packages.md](work-packages.md)
WP-14 sets them from the conformance corpus so that no pattern in any oracle's
own test suite hits a default limit, and from the ReDoS corpus so that every
known pathological pair does.

### 6.3 Threads

`GRX_Regex` and `GRX_Pattern` are immutable after construction and may be
shared. `GRX_Match` is used from one thread at a time, and holds the scratch
that makes this the natural unit of per-thread state. Process-wide state is
the default allocator and the constant tables; nothing else.

### 6.4 Errors

`GRX_Error` grows from the scaffold's `{code, offset, message}` by two
fields: `length` (the span of the offending construct, so a caller can
underline it) and `diag`, an enum identifying the specific diagnostic, so
that tests assert `GRX_DIAG_UNMATCHED_PAREN` and not a string, and so the
strings can be improved without breaking anything. Every `GRX_ERR_SYNTAX`,
`GRX_ERR_UNSUPPORTED` and compile-time `GRX_ERR_LIMIT` carries an offset. A
match-time limit carries the exhausted count in the match object instead;
there is no meaningful pattern offset for "ran out of steps".

That "in the match object instead" is `grx_match_error()`, which returns a
`GRX_Error` describing the last attempt: the result code, the diagnostic
naming which limit or check stopped it, and - for a subject that is not
valid UTF-8 - an offset into the *subject* rather than into the pattern.
`GRX_NPOS` is the offset when there is nothing to point at. It sits beside
`grx_match_steps()` because both are facts about an attempt rather than
about the pattern, which is why closing this gap needed no new parameter on
any of the seven entry points, and left all 193 existing call sites alone.

The result vocabulary stays as scaffolded. Three of the codes carry a
precise meaning here that is worth restating: `GRX_ERR_SYNTAX` is "this
dialect rejects this text"; `GRX_ERR_UNSUPPORTED` is "this dialect accepts
it and this library does not yet"; `GRX_ERR_INVALID` is a wrong argument,
which includes a subject that is not the encoding the caller declared.

## 7. The public API: what changes from the scaffold

The scaffold's surface is kept. This is what is added, and the two structs
that grow. The library is at 0.0.0 and has no consumers, so growth is free
now and will not be later.

| Header | Change |
| --- | --- |
| `syntax.h` | `GRX_SyntaxSpec` gains the profile fields ([dialects.md](dialects.md) §5). `GRX_Feature` gains bits for branch reset, `\K`, string classes, duplicate names, `\G`, `\R`, `\X`, `\N`, `\h`/`\v`, callouts-rejected. `GRX_Option` gains `UNICODE_SETS` (ECMAScript `v`), `DOLLAR_ENDONLY`, `NO_UTF_CHECK`, `DUPNAMES`. `grx_options_parse()`. |
| `core.h` | `GRX_Error` gains `length` and `diag`; `GRX_Diag` enum; `grx_diag_string()`. `GRX_Limits` gains the three fields in §6.2. |
| `compile.h` | `GRX_Facts` and `grx_regex_facts()`: the analysis results of §3.3, so a caller can ask "is this regular" before deciding to run it. |
| `exec.h` | `GRX_SearchOptions` (window, flags, engine, limits) and `grx_regex_search_ex()` / `grx_regex_match_ex()`; `grx_regex_search_next()`; `grx_match_steps()`; `grx_match_mark()`; `grx_match_error()` (§6.4); `grx_match_span()` convenience for group 0. |
| `pattern.h`, `compile.h` | `GRX_CompilePoll`, `grx_pattern_parse_polled()` and `grx_regex_compile_polled()`: a compile its caller can end (§3.8). |
| `run.h` *(new)* | `GRX_Run`: matching over UTF-16 and Latin-1, in steps of bounded work (§3.7). |
| `subst.h` *(new)* | `grx_regex_replace()` with the dialect's template grammar, `grx_regex_split()`. See [dialects.md](dialects.md) §5.11 for the template decisions. |
| `unicode.h` *(new, small)* | `grx_utf8_validate()`, so a caller can find the offset of a bad sequence after `GRX_ERR_INVALID`. Nothing else from the Unicode module is public. |
| `pattern.h` | otherwise unchanged; `grx_pattern_lint()` reserved for the JSON Schema subset check, a later package. |

Nothing is removed. `grx_regex_search()` and `grx_regex_match()` become thin
wrappers over the `_ex` forms with default options.

## 8. Code layout

The target tree. Each part was owned by one lane, and the lanes are not
published: a reader of the code needs the tree, not who was assigned it.
The scaffold's tree is a subset of this; directories appear when their first
file does.

```
include/ghoti.io/regex/
  core.h syntax.h pattern.h compile.h exec.h run.h subst.h unicode.h version.h
  regex.h

src/core/        result strings, limits, diagnostics, allocator,
                 the work of a compile                              [core]
src/unicode/     utf8.c casefold.c props.c names.c                  [unicode]
src/unicode/tables/   generated from the UCD; never edited by hand  [unicode]
src/charclass/   range sets: canonicalise, union, intersect,
                 subtract, negate, fold-close                       [core]
src/syntax/      the profile table, one file per family's hooks, and
                 frontend.c - the one place that says which are built:
                 syntax.c frontend.c perl.c posix.c ecmascript.c
                 python.c java.c dotnet.c ruby.c re2.c tcl.c
                 vim.c emacs.c                                      [front ends]
src/parse/       lexer.c parser.c class_parse.c ast.c dump.c
                 source.c (a pattern in any encoding)               [core, then front ends]
src/ir/          lower.c fold.c simplify.c analyze.c                [core]
src/compile/     codegen.c program.c dump.c
                 units.c (the program for exec_units.c)             [core]
src/exec/        exec.c pike.c backtrack.c bitstate.c
                 exec_units.c (UTF-16 and Latin-1, in steps)
                 sparse.c (sets) stack.c (frames)                    [engines]
src/subst/       template.c replace.c split.c                       [surface]
src/regex.c      version                                            [core]

tests/unit/            one file per module, as scaffolded
tests/conformance/     the vector runner and the cross-engine check
tests/data/vectors/    <dialect>/*.rxt - generated from oracles, committed
tests/data/redos/      known pathological pattern/subject pairs
tests/fuzz/            fuzz_pattern fuzz_subject fuzz_crossengine fuzz_run
tools/unicode/         the table generator and the check script
tools/oracle/          one driver per oracle, and the probe suite
```

## 9. Invariants

The things the tests exist to hold. Each is checked somewhere named in
[testing.md](testing.md).

1. The dialect is gone after lowering: no engine source file includes
   `syntax.h`. (A grep in `make check-symbols`' spirit; testing.md §6.)
2. Every engine that can run a program agrees with every other on every
   span. (§3.5.4.)
3. Every `GRX_ERR_LIMIT` corresponds to a named field, and lifting that
   field makes the same call succeed. (The fuzzers' options byte.)
4. No failing call leaves an allocation. (`CountingAllocator`.)
5. Every pattern in every oracle's own test corpus is accepted or rejected
   as the oracle accepts or rejects it, and matches as the oracle matches.
   (The conformance vectors, per dialect, with the pass rate published.)
6. No engine's C stack depth depends on the subject, and depends on the
   program only through how deeply it nests assertions - which the engine
   caps itself, so that the depth is bounded whatever the caller's limits
   say. (`tests/unit/test_stack.cpp`, which measures the high-water mark
   rather than counting frames; and the fuzzers run with a small stack.)

   This used to read "nor the program", and was enforced by the word
   "Reviewed". Measuring it found the half that was not true: the
   backtracker's `run()` calls itself for an assertion body, a lookbehind's
   forward pass and a sub-match condition, so a nested assertion is a C
   frame and the cost is linear in the nesting. The assertion-context machinery
   measures about 864 bytes per run in the pinned GCC 16 build. Forward
   lookbehind adds a candidate-search frame, so its non-liftable native budget
   charges seven units per run and one per active forward-behind frame against
   148 * 7 units. The default 128 nested bodies plus the top-level run still
   fit. Measured peaks are 130,655 bytes for forward behind, 130,623 for mixed
   ahead/behind and 129,567 for ahead alone, below the stack test's
   128 KB budget; the previous 160-run ceiling peaked at 134,815 bytes.
   `max_nesting_depth` held it down at the defaults by accident, being 128;
   raised to the 480 the *parser* takes, the matcher wanted 241 KB and a
   256 KB stack gave a segmentation fault instead of a diagnostic.
   `GRX_BACKTRACK_MAX_C_DEPTH` is the floor underneath that field now, and
   over it the answer is `GRX_ERR_LIMIT`. Making the engine iterative here
   would let this invariant go back to its original wording; until somebody
   does, the wording follows the code.

   It says *engine*, and for a while that was a gap rather than a scope. The
   instrument was pointed only at a match, so `grx_codegen_program()` - which
   called itself over the IR at about four frames a level, with no bound of
   any kind - was unmeasured, and a fuzz campaign found it at 106 levels of
   nesting as a stack overflow inside `grx_regex_compile()` with nothing
   returned and nothing logged. A depth cap could not answer it: this suite
   requires a pattern nested 1920 deep to *compile*, so a constant would have
   had to be at least 1920 to keep that and at most 105 to stop the crash.
   Codegen keeps its stack on the heap instead, and its cost is now flat -
   about 4.5 KB from eight levels of nesting to nineteen hundred, measured the
   same way.

   The analysis pass went the same way, and for a reason worth stating on its
   own: it had a bound all along - `GRX_ANALYSIS_MAX_DEPTH`, 512 levels, over
   which a subtree reads as "nothing is known" - so it never crashed, and the
   bound was still wrong. 512 frames of `walk()` is 123 KB, half the stack
   testing.md section 12 gives a harness, spent by the pass that only measures.
   A frame count is not a byte budget, and nobody had multiplied the two. The
   cap refuses exactly what it refused before; reaching it costs 3.5 KB of C
   stack now instead of 123 KB, which also means the cap can be raised or
   dropped as a question about *analysis* rather than about the stack.

   So the compile path is flat in nesting end to end, at about 8 KB for a
   pattern nested nineteen hundred deep against the 130 KB the two passes
   wanted between them.
7. The Unicode tables regenerate byte-identical from the pinned UCD.
   (`make check-unicode-tables`.)

## 10. Open decisions

Recorded so they are decided on purpose. Each has a recommendation; none
blocks the first work packages.

1. **The `text` seam** (§1.1): a provider vtable in `text` versus a
   dependency. Recommendation: the vtable. `text`'s standalone status is a
   stated property of the suite, and the vtable costs one struct.
   **Decided, and built** in WP-11: the vtable, at four members. The cost was
   one struct as predicted; what was not predicted was that `search_fn` would
   need a third return value (§1.1).
2. **Offsets under ECMAScript** are bytes, not UTF-16 units (§2).
   Recommendation: bytes, documented; a conversion helper if a consumer
   asks. **Decided otherwise when one asked, and built**: a conversion for each
   match is quadratic over a loop of them, and cannot name a position inside a
   pair at all. `run.h` counts units throughout (§3.7), and `exec.h` keeps
   bytes.
3. **Invalid UTF-8 subjects** are `GRX_ERR_INVALID` (§5.1), not a new
   code. Recommendation: keep the suite vocabulary; the offset is one call
   away.
4. **Full case folding** for Perl and Ruby was a deviation (§5.2).
   **Decided against, and built**: the recommendation was to accept simple
   folding for now and revisit only if a consumer needed `ß`/`ss`, and what
   made it worth doing sooner was that the graph turns out to compile to
   instructions the engines already had. Eleven corpus records that had been
   listed as gaps now pass. Ruby has no front end yet and will get the same
   profile row when it does.
5. **UCD version policy** ([unicode.md](unicode.md) §1): pin one release
   per library minor version. Recommendation: 17.0.0 now, because Node 22 -
   the ECMAScript oracle - reports it, and vectors generated from an oracle
   on a newer UCD than the tables would fail for reasons that are not bugs.
6. **POSIX submatch fidelity**: approximate in the first POSIX release.
   Recommendation was yes - ship the deviation written down and schedule a
   work package, rather than hold the POSIX dialects for it.

   **Decided against, and built** (WP-26 in Which
   *[work-packages.md](work-packages.md)).
   substrings the subexpressions report under POSIX's "each subexpression,
   from left to right, longest possible consistent with the whole match" rule
   is exact, and this was a non-goal for one release only. It is no longer
   listed in §2.

   What made it worth doing sooner is that it turned out not to need
   Laurikari's or Okui-Suzuki's machinery: the comparison is on each
   subexpression's **end**, in subexpression order, and a subexpression only
   one candidate entered is skipped. src/exec/exec_internal.h's
   `grx_exec_submatch_better()` is the whole of it.

   **How it is known, which is the part worth keeping.** Neither reference
   can check this. `(a|ab)(c|bcd)(d*)` against "abcd" must give group 1 "ab",
   because it can while the whole match still reaches 4; glibc and musl both
   give it "a", so their agreeing says nothing. The gate is
   tests/unit/test_submatch.cpp, which enumerates *every* way a small
   extended RE can divide a small subject and then asks two things of our
   answer: whether it is a division the pattern can actually produce - which
   needs no reading of POSIX at all - and whether any achievable division
   beats it under the rule. 46,896 comparisons across both engines, 6,468 of
   them with more than one division to choose between, and the oracle is made
   to refuse the references' own answer first so that an instrument corrected
   three times towards agreement is shown still able to say no.


### Vim composing-frontier ownership

The Vim NFA profile distinguishes physical scalar consumption from logical
capture reporting when scalar literals compete with cluster atoms. Lowering
assigns root, LOOK and ATOMIC body scopes. Only programs requiring frontier
discovery retain the query guards and lose linear-engine eligibility. Compiled
instructions remain 12 bytes; an optional aligned scope arena carries ownership
where needed, with checked access and the ordinary program allocation lifetime.

Discovery uses isolated prefix executions of the existing backtracking machine.
Capture/shadow spans, pending assertions and undo prefixes, repeat state and
atomic read owners are copied into owned scratch. Query failures propagate
OOM or LIMIT. Cache bytes and priority traces are owned by a search/body
activation; each query reads the actual input context. Lookbehind discovers
all candidate frontiers before selection, and atomic schedules accumulate
frontiers across entries within one attempt. Public calls cannot retain them.
All newly instantiated scratch, including query stacks and recursive saved
contexts, shares the match-memory budget; query and main work share step caps.

Atomic cluster completion is an explicit ATOMIC_END policy after BODY captures
and read-owner bookkeeping. Its width and prefilter bounds include the possible
composing suffix. It adds no lexical continuation branch for assertion scheduling
to misclassify. Recursive caller state uses metered heap storage, preserving
the default 128 runtime nesting and native 128KiB ceiling.

Nested atomic entry preserves an enclosing open capture's current opening tag;
its inherited closed-capture baseline cannot replace that opening. Scheduling
uses an assertion frontier for an atomic BODY and keeps atomic continuation
completion separate. The whole-match composing guard carries an explicit policy.
A rejected guard can retain successful root lookahead activation for later search
arrivals; the BODY still executes with the current capture input. This activation
stores no capture values, is charged to match scratch and is cleared on every
public call. Discovery observes an immutable prefix and cannot commit speculative
activations. Nullable deferred forward bodies can remain pending across an initial
reference demand. Empty references consume no composing suffix. Nonempty references
owned by a forward assertion or an executed atomic capture write complete their
target cluster unless an active scalar frontier competes there. Atomic write
provenance remains separate from forward assertion reporting. An ordinary captured
reference does not acquire cluster completion merely by ending an atomic BODY;
an undoable physical endpoint records that distinction through rollback and nested
atomic exits. Zero-width assertions restore their caller's physical endpoint.

Local scope entry and lookbehind candidate discovery share the compiled cluster
consumer classification, including references that can complete a forward-owned
capture. Scalar competition controls physical reference advancement; the same
ordered path trace used by class arrivals controls its logical capture end.
Atomic incoming-prefix discovery resumes the existing BODY scope. Its scalar
queries expose a reached literal before deferred atomic entry selection, while
the ordinary execution still enforces that selection. A completed deferred ahead
retains its caller's capture reports separately from the fresh read input of a
later required assertion BODY. Discovery copies that input and never commits
speculative assertion activation.

The optional-composing lexical candidate retains its original encoded run and
an explicit effective case/composing policy in IR and compiled-program data.
Run selection precedes character comparison, so removing marks or folding
before choosing a run cannot change its encoded-length priority or barriers.
Policy-aware feasibility uses charged scalar decoding. Its caseless exact
query tests the first written cluster; the mark-ignoring fallback compares
bases until the selected run ends or the original encoded run bound is reached
across complete target clusters. Standalone marks do not start required lexical runs.
Unchanged character equality keeps the byte comparison. This needs no additional matcher, uncharged scratch or
larger instructions. Program dumps state the selected run length and policies.
