# 00 · Setup & the big picture

**Goal:** install the LLVM + MLIR toolchain *yourself*, understand what you
installed and why it's shaped the way it is, and be able to recite the pipeline
mental model. Setting up the tools is part of learning the ecosystem — don't skip
it.

---

## 1. What you're about to install (and why it's one big package)

You already have Apple's `clang` at `/usr/bin/clang`. Try it:

```sh
clang --version           # "Apple clang version ..."
which opt llc mlir-opt    # all "not found"
```

Apple ships a *frontend* (enough to compile C/C++) but **not** the tools this
course lives in: `opt` (the optimizer), `llc` (the backend), `lli` (the JIT), or
any of the MLIR tools. Those come with the **full LLVM distribution**.

Here's the thing to internalize before installing: **LLVM is one big monorepo, and
all these tools are built from it together.** `clang`, `opt`, `llc`, `lli`, the
`llvm-*` utilities, and the whole MLIR toolset (`mlir-opt`, `mlir-translate`) are
*subprojects of the same source tree*, sharing the same core libraries. When you
install "llvm" you get the lot. That co-packaging is itself a lesson: these aren't
separate products glued together — they're layers of one system, which is exactly
why IR flows so cleanly between them.

On macOS the easy path is Homebrew. (Alternatives, for context: `apt install
llvm` on Debian/Ubuntu, the official pre-built releases on github.com/llvm, or
building from source with CMake — which you'd do if you were *developing* LLVM
itself. We use Homebrew because it's fast and gives us MLIR out of the box.)

---

## 2. Install it

```sh
brew install llvm
```

This pulls ~2 GB and takes a few minutes (it also drags in a dependency or two,
e.g. `z3`, a solver LLVM uses). When it finishes, Homebrew prints a **caveats**
block — read it. It says something like:

```
llvm is keg-only, which means it was not symlinked into /opt/homebrew,
because macOS already provides this software and installing another version
in parallel can cause all kinds of trouble.

If you need to have llvm first in your PATH, run:
  echo 'export PATH="/opt/homebrew/opt/llvm/bin:$PATH"' >> ~/.zshrc
```

**Understand "keg-only," because it trips everyone up.** Normally Homebrew
symlinks a formula's binaries into `/opt/homebrew/bin` (which is on your `PATH`).
For `llvm` it deliberately does *not* — because that would put a second `clang`
ahead of Apple's and "cause all kinds of trouble." So the tools are installed and
real, living under `/opt/homebrew/opt/llvm/bin`, but **not on your `PATH` yet**.
You have to opt in.

---

## 3. Put the tools on your PATH

You *could* edit `~/.zshrc` as the caveats suggest. For this course we keep it
scoped to the moment with a tiny helper at the repo root, so it never
permanently shadows Apple's clang:

```sh
# from the repo root:
source env.sh
```

Look at what it does (`cat env.sh`) — it's three lines: find Homebrew's llvm
prefix and prepend its `bin` to `PATH` for the current shell only. **Re-run
`source env.sh` in every new terminal** (or, if you decide you want it always on,
add the `export PATH=...` line to `~/.zshrc` as the caveats showed).

---

## 4. Verify — and meet the toolbox

```sh
source env.sh          # if you haven't this shell
which clang opt llc lli mlir-opt mlir-translate
clang --version        # should now say "Homebrew clang version 22.x", NOT "Apple clang"
```

If `which clang` still shows `/usr/bin/clang`, you didn't `source env.sh` (or a
new terminal forgot it). Every tool below should resolve under
`/opt/homebrew/opt/llvm/bin`:

| Tool             | Role in the pipeline                          |
|------------------|-----------------------------------------------|
| `clang`          | frontend: C/C++ → LLVM IR or machine code     |
| `opt`            | middle-end: optimizes LLVM IR → LLVM IR        |
| `llc`            | backend: LLVM IR → target assembly            |
| `lli`            | JIT: runs LLVM IR directly                    |
| `llvm-as`/`-dis` | LLVM IR text ↔ bitcode                        |
| `mlir-opt`       | MLIR optimizer & dialect-conversion driver     |
| `mlir-translate` | MLIR ↔ LLVM IR                                |

> Rule for the whole course: **`source env.sh` first, always use the Homebrew
> tools.** Apple's clang can compile C but can't do the rest, and it hides which
> LLVM version you're on.

---

## 5. The mental model (say it out loud)

A compiler is a **pipeline of lowerings**. Each stage rewrites the program into a
lower-level form:

```
source ──clang──▶ LLVM IR ──opt──▶ LLVM IR' ──llc──▶ asm ──linker──▶ executable
                  (the middle-end optimizes; the backend targets hardware)
```

Three ideas to internalize before module 01:

1. **LLVM IR is a real, inspectable language.** Two forms: human-readable text
   (`.ll`) and compact binary "bitcode" (`.bc`). Equivalent; you'll read the text.

2. **The "hourglass."** Frontends (C, C++, Rust, Swift, …) all lower to the *same*
   IR. Backends (x86, arm64, RISC-V, …) all generate from that *same* IR. So an
   optimization written once against the IR helps every language on every target.
   That reuse is LLVM's reason to exist.

3. **MLIR generalizes the waist.** Where LLVM has one IR, MLIR is a *toolkit for
   building IRs* (called **dialects**) at many abstraction levels, lowering
   step-by-step until it reaches the `llvm` dialect and hands off to LLVM proper.
   That's the second half of the course (modules 05–07).

---

## 6. Quick taste (optional, ~30 seconds)

See the whole pipeline in three commands. Don't worry about understanding the
output yet — that's literally the rest of the course.

```sh
cd 00-setup

# 1. C source → LLVM IR (text)
clang -O0 -S -emit-llvm hello_pipeline.c -o hello.ll
#    open hello.ll in your editor — that's LLVM IR

# 2. LLVM IR → arm64 assembly
llc hello.ll -o hello.s
#    open hello.s — that's machine assembly

# 3. The normal one-shot path (source → executable) for comparison
clang hello_pipeline.c -o hello && ./hello
```

You just did by hand, in stages, what `clang hello_pipeline.c` does in one shot.
Every module zooms into one of these arrows.

---

## Check yourself

You're ready for module 01 when you can answer, without looking:

- Why does Apple's `clang` work but `opt`/`llc`/`mlir-opt` don't — what did
  `brew install llvm` actually give you that Xcode didn't?
- What does "keg-only" mean, and why is LLVM installed that way?
- What does each of `clang`, `opt`, `llc` take as input and produce as output?
- What are the two forms of LLVM IR?
- In one sentence each: why does LLVM use a single common IR? Why does MLIR use many?

➡️ Next: [01 · Reading LLVM IR](../01-reading-llvm-ir/)
