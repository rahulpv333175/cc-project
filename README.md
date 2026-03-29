# Regular Expression → NFA → DFA (C Implementation)

**Compiler Construction Project**

Full pipeline: Regular Expression → ε-NFA (Thompson's) → DFA (Subset Construction) → Minimized DFA (Table-Filling)

---

## Features

| Feature | Details |
|---|---|
| **Operators** | `a–z`, `\|` (union), `*` (Kleene star), `+` (one-or-more), `?` (zero-or-one), `()` grouping |
| **Implicit concatenation** | `ab` → `a.b` automatically |
| **Input validation** | Detects unbalanced parens, bad operator placement, invalid characters |
| **NFA construction** | Thompson's algorithm, ε-transitions, Graphviz dot output |
| **DFA construction** | Subset (powerset) construction, ε-closure, bitset state sets |
| **DFA minimization** | Table-filling (Myhill-Nerode), reports reduction percentage |
| **String simulation** | Accept / Reject any test string interactively |
| **Multi-regex loop** | Test multiple expressions without restarting |
| **Safe input** | `fgets` with length limit; no buffer overflow |
| **Visualization** | `nfa.dot`, `dfa.dot`, `min_dfa.dot` → PNG via Graphviz |

---

## Build

### Linux / macOS
```bash
sudo apt install build-essential graphviz   # Ubuntu/Debian
brew install gcc graphviz                   # macOS

make          # build
make run      # build + run
make viz      # render dot files to PNG (run program first)
make clean    # remove all generated files
```

### Windows (MSYS2 UCRT64)
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-graphviz

make
make run
make viz
```

### Manual compile (no make)
```bash
gcc -Wall -o regex main.c nfa.c dfa.c
```

---

## Usage

```
$ ./regex
=== Regular Expression → NFA → DFA ===
Supports: a-z, |, *, +, ?, ()
Type 'quit' to exit.

Enter regex: (a|b)*abb
  With concat : (a|b)*.a.b.b
  Postfix     : ab|*a.b.b.

--- NFA Transition Table (14 states) ---
  ...

--- DFA Transition Table (5 states) ---
  State  0 {0,2,4,6,7,8}    --a--> 1 --b--> 2  <-- start
  ...

--- Minimized DFA (4 states, was 5) ---
  Reduced from 5 to 4 states (20% reduction)

Test strings against this regex (blank line to enter new regex):
  Test string: abb
  Simulating "abb": ACCEPTED (ended in state 3)
  Test string: ab
  Simulating "ab": REJECTED (ended in state 2)
  Test string:

Enter regex: quit
Goodbye!
```

---

## Generated Files

| File | Contents |
|---|---|
| `nfa.dot` | ε-NFA in Graphviz format |
| `dfa.dot` | DFA with NFA-set labels |
| `min_dfa.dot` | Minimized DFA |
| `nfa.png` | NFA diagram (after `make viz`) |
| `dfa.png` | DFA diagram |
| `min_dfa.png` | Minimized DFA diagram |

---

## Algorithm Summary

### Thompson's Construction (NFA)
- Symbol `c` → two states with one `c`-transition
- `f1 . f2` → link `f1.end` to `f2.start` via ε
- `f1 | f2` → new start/end with ε-splits
- `f*` → new start/end with loop-back ε
- `f+` → loop-back from end, no skip at start
- `f?` → ε-bypass from start to end

### Subset Construction (DFA)
- `T0 = ε-closure({nfa_start})`
- For each unmarked DFA state T and symbol a: `U = ε-closure(move(T,a))`
- DFA state is accepting iff it contains the NFA final state
- States represented as bitsets over NFA state IDs

### Table-Filling Minimization
- Mark `(p,q)` distinguishable if one is final, other is not
- Propagate: if `move(p,a)` and `move(q,a)` are distinguishable, so are `p,q`
- Merge remaining equivalent states into groups
- Rebuild transition table on group IDs

---

## File Structure

| File | Role |
|---|---|
| `main.c` | Input, validation, concat insertion, shunting-yard, main loop |
| `nfa.h/c` | Thompson's NFA; `+`, `?`, `*`, `|`, `.`; dot output |
| `dfa.h/c` | Subset construction, string simulation, minimization, dot output |
| `Makefile` | Build, run, visualize, clean |
| `regex.l` | Flex scanner (optional, not used in default build) |
