# 07 · Capstone

**Goal:** put the whole course in one motion — take a function written in
**high-level MLIR** and drive it down to a **running native executable**, naming
every tool as you pass through it. If you can narrate this pipeline, you have the
basic proficiency you came for.

> `source env.sh` first.

---

## The full pipeline

We reuse `sum_to` from module 08 (written in `scf`/`arith`/`func` MLIR) and run it
from a small C `driver.c`. One command does it all:

```sh
cd 09-capstone
./build.sh
```

```
sum_to(0) = 0
sum_to(1) = 0
sum_to(2) = 1
sum_to(3) = 3
sum_to(4) = 6
sum_to(5) = 10
```

Here's every stage and the tool that owns it — the entire course on one line:

```
sum.mlir                                    high-level MLIR (scf + arith + func)
   │  mlir-opt  --convert-*-to-llvm         │ progressive lowering   (module 08)
   ▼                                        ▼
llvm dialect (still MLIR)
   │  mlir-translate --mlir-to-llvmir       │ cross the IR boundary  (module 08)
   ▼
sum_to.ll          LLVM IR                  ◄── read (01-02) & build (03) it in C++
   │  opt -passes='default<O2>'             │ optimize               (module 04)
   ▼
sum_to.opt.ll      optimized LLVM IR
   │  clang  (= llc + assembler + linker)   │ backend + link         (module 06)
   ▼
capstone           native arm64 executable
   │  ./capstone
   ▼
output
```

Six tools (`mlir-opt`, `mlir-translate`, `opt`, `llc` (inside clang), the
assembler, the linker), three IRs (MLIR dialects → LLVM IR → machine code), one
mental model: **a pipeline of lowerings.**

---

## Do it by hand once

Don't just run the script — run each stage and *look*:

```sh
SRC=../08-mlir-dialects-lowering/examples/sum.mlir

# 1. MLIR -> LLVM IR
mlir-opt --convert-scf-to-cf --convert-cf-to-llvm --convert-index-to-llvm \
         --convert-arith-to-llvm --convert-func-to-llvm \
         --reconcile-unrealized-casts "$SRC" \
  | mlir-translate --mlir-to-llvmir > sum_to.ll
cat sum_to.ll                       # the phi nodes, the loop — all familiar now

# 2. optimize
opt -passes='default<O2>' -S sum_to.ll -o sum_to.opt.ll
cat sum_to.opt.ll                   # did -O2 close-form the loop like in module 04?

# 3. inspect the asm the backend will produce
llc -O2 sum_to.opt.ll -o sum_to.s
cat sum_to.s                        # arm64 instructions (module 06)

# 4. assemble + link with the driver, run
clang -O2 sum_to.opt.ll driver.c -o capstone && ./capstone
```

> You'll see a harmless warning: `overriding the module target triple`. The IR
> from `mlir-translate` carries a generic triple; `clang` retargets it to your
> arm64 machine. Expected.

---

## The narration (your proficiency check)

Say this out loud, in your own words, pointing at each artifact:

> "`sum.mlir` is a function in high-level MLIR — a structured `scf.for` loop. I
> *progressively lower* it with `mlir-opt`: `scf`→`cf` turns the structured loop
> into a branch CFG with block arguments; then the `convert-*-to-llvm` passes
> rewrite every dialect into the `llvm` dialect. `mlir-translate` crosses out of
> MLIR into real LLVM IR, where the block arguments become `phi` nodes. `opt`
> optimizes that IR — same passes as `-O2`. Then `clang` runs the backend (`llc`:
> instruction selection, register allocation), assembles, and links it into a
> native arm64 binary. MLIR fed LLVM from a higher level; LLVM took it the rest of
> the way to the metal."

If that sentence flows, you're done. That's the architecture, and you can defend
every claim in it by re-running a command.

---

## Where to go next (beyond "basic proficiency")

You now have the map — and, from modules 03 and 05, you can already *build* and
*transform* IR in C++. Deeper territory, roughly in order of usual interest:

- **Build a whole frontend with `IRBuilder`** — extend module 03 into the classic
  *Kaleidoscope* tutorial: lex/parse a tiny language and emit LLVM IR for it.
- **Write meatier passes** — build on module 05 toward real analyses/transforms
  (dominators, a simple constant-propagation), reading LLVM's own passes for
  reference.
- **Define your own MLIR dialect** with TableGen (`.td` files) — the path to
  modeling a domain (DSL, hardware, quantum). The official *Toy* tutorial, and the
  natural "module 10" for this repo. (Ask and I'll scaffold it.)
- **Study a high-level dialect end to end** — `linalg`/`tensor` lowering if ML
  compilers interest you; `affine` for loop-transformation theory.
- **Read the source of a real frontend/backend** to see these tools at production
  scale.

Pointers: the LLVM *Kaleidoscope* tutorial, the MLIR *Toy* tutorial, the MLIR
*Tutorials* and *Dialects* docs at llvm.org, and the 2020 MLIR paper
("MLIR: Scaling Compiler Infrastructure for Domain Specific Computation").

---

## Check yourself (the whole course)

- Narrate the pipeline above without notes, naming the tool at each arrow.
- For any artifact (`.mlir`, `.ll`, `.s`), say what produced it and what consumes it.
- Explain, to a skeptical peer: why a common IR (LLVM), and why a *multi-level*
  one (MLIR)?

🎉 That's the pathway. Re-run any module's exercises until the commands are reflex.
