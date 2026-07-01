# 06 · MLIR dialects & lowering

**Goal:** see **progressive lowering** for real — take one function from a
high-level structured dialect down through the levels to LLVM IR, one pass at a
time. This is the single most important MLIR workflow.

> `source env.sh` first.

---

## The idea: lower in small, legal steps

MLIR's superpower is that you don't jump from "high-level" to "machine code" in
one leap. You **rewrite one dialect into a lower one at a time**, and after every
step the IR is still valid, verifiable MLIR. The driver is `mlir-opt` with
`--convert-X-to-Y` **conversion passes**.

Our subject is `examples/sum.mlir` — the same `sum_to(n) = 0+1+...+(n-1)` from
module 02, but written with the high-level `scf.for` loop. Watch it descend.

The whole descent is scripted in **`lower.sh`** (run it: `./lower.sh`), but do the
stages by hand the first time — that's the learning.

---

## Stage 0 — the source: `scf` + `arith` + `func`

```mlir
func.func @sum_to(%n: index) -> i32 {
  %c0_i32 = arith.constant 0 : i32
  %c0 = arith.constant 0 : index
  %c1 = arith.constant 1 : index
  %sum = scf.for %i = %c0 to %n step %c1 iter_args(%acc = %c0_i32) -> (i32) {
    %i_i32 = arith.index_cast %i : index to i32
    %next  = arith.addi %acc, %i_i32 : i32
    scf.yield %next : i32
  }
  return %sum : i32
}
```

`scf.for` is **structured** control flow: the loop body is a *region nested inside
the op*, and loop-carried state is explicit via `iter_args` (`%acc`). There are no
branches and no `phi` — the structure is the loop. This is much easier to analyze
and transform than raw branches, which is the whole reason to optimize up here.

```sh
cd 08-mlir-dialects-lowering/examples
mlir-opt sum.mlir          # verify it round-trips
```

---

## Stage 1 — `scf` → `cf`: structure becomes branches

```sh
mlir-opt --convert-scf-to-cf sum.mlir
```

```mlir
  cf.br ^bb1(%c0, %c0_i32 : index, i32)        // jump into the loop header
^bb1(%0: index, %1: i32):  // 2 preds: ^bb0, ^bb2     <- the loop-carried values...
  %2 = arith.cmpi slt, %0, %arg0 : index             //    ...are now BLOCK ARGUMENTS
  cf.cond_br %2, ^bb2, ^bb3
^bb2:
  %3 = arith.index_cast %0 : index to i32
  %4 = arith.addi %1, %3 : i32
  %5 = arith.addi %0, %c1 : index
  cf.br ^bb1(%5, %4 : index, i32)              // back-edge feeds next iteration
^bb3:
  return %1 : i32
```

The structured loop flattened into a **control-flow graph** (the `cf` dialect):
header block, body block, exit block, a back-edge. Recognize the shape? **It's
exactly module 02's loop CFG.** And the `iter_args` became **block arguments** on
`^bb1` — MLIR's stand-in for `phi` nodes. Compare this side by side with the
`mem2reg` output from module 02; it's the same picture in a different notation.

---

## Stage 2 — everything → the `llvm` dialect

Now lower the remaining dialects (`cf`, `arith`, `index`, `func`) into the `llvm`
dialect — a near-1:1 mirror of LLVM IR, still expressed as MLIR:

```sh
mlir-opt --convert-scf-to-cf --convert-cf-to-llvm --convert-index-to-llvm \
         --convert-arith-to-llvm --convert-func-to-llvm \
         --reconcile-unrealized-casts sum.mlir
```

```mlir
  llvm.func @sum_to(%arg0: i64) -> i32 {
    %0 = llvm.mlir.constant(0 : i32) : i32
    llvm.br ^bb1(%1, %0 : i64, i32)
  ^bb1(%3: i64, %4: i32):
    %5 = llvm.icmp "slt" %3, %arg0 : i64
    llvm.cond_br %5, ^bb2, ^bb3
  ^bb2:
    %6 = llvm.trunc %3 : i64 to i32
    %7 = llvm.add %4, %6 : i32
    ...
```

Now *every* op is in the `llvm` dialect (`llvm.func`, `llvm.add`, `llvm.icmp`, …).
Two things worth understanding:

- **`index` became `i64`.** The abstract target-width `index` type is resolved to
  a concrete machine integer during lowering.
- **`--reconcile-unrealized-casts`.** During a multi-dialect conversion, MLIR
  inserts temporary `unrealized_conversion_cast` ops where a not-yet-lowered type
  meets a lowered one. This final pass removes the ones that cancel out. If you
  ever see leftover `unrealized_conversion_cast` ops or `mlir-translate` emits
  nothing, it means a dialect wasn't fully lowered — add the missing
  `--convert-*-to-llvm` pass. (That's a real debugging skill: missing
  `--convert-cf-to-llvm` is the classic culprit.)

The order/choice of conversion passes *is* the lowering pipeline you design. Get
one wrong and the verifier or the leftover-casts tell you.

---

## Stage 3 — `mlir-translate`: leave MLIR, enter LLVM IR

The `llvm` dialect is still MLIR. `mlir-translate` is the bridge that emits actual
LLVM IR text — the exact `.ll` you've been reading since module 01:

```sh
mlir-opt --convert-scf-to-cf --convert-cf-to-llvm --convert-index-to-llvm \
         --convert-arith-to-llvm --convert-func-to-llvm \
         --reconcile-unrealized-casts sum.mlir \
  | mlir-translate --mlir-to-llvmir
```

```llvm
define i32 @sum_to(i64 %0) {
  br label %2
2:                                  ; preds = %6, %1
  %3 = phi i64 [ %9, %6 ], [ 0, %1 ]   ; <-- block arguments became PHI NODES
  %4 = phi i32 [ %8, %6 ], [ 0, %1 ]
  %5 = icmp slt i64 %3, %0
  br i1 %5, label %6, label %10
6:
  %7 = trunc i64 %3 to i32
  %8 = add i32 %4, %7
  %9 = add i64 %3, 1
  br label %2
10:
  ret i32 %4
}
```

**There it is — the two halves of the course meet.** The block arguments from the
MLIR side turned into the `phi` nodes you learned in module 02. From here it's
pure LLVM: feed this `.ll` to `opt` (module 04) and `llc` (module 06) and you have
machine code. MLIR didn't replace LLVM — it fed it, from a higher starting point.

> `mlir-opt` distinguishes **passes** (MLIR→MLIR, including conversions) from what
> `mlir-translate` does: **translation** in/out of MLIR (MLIR↔LLVM IR, and other
> formats). Two different tools for two different jobs — mirroring how `opt` (IR→IR)
> differs from frontends/backends that cross the IR boundary.

---

## `mlir-opt` cheat sheet

```sh
mlir-opt file.mlir                         # parse + verify + reprint
mlir-opt --mlir-print-op-generic file.mlir # reveal raw op structure (module 07)
mlir-opt --convert-scf-to-cf file.mlir     # one conversion pass
mlir-opt --pass-A --pass-B file.mlir       # a pipeline, left to right
mlir-opt --canonicalize --cse file.mlir    # generic cleanups (≈ instcombine + gvn)
mlir-opt --help | grep -i convert          # discover conversion passes
mlir-translate --mlir-to-llvmir file.mlir  # llvm dialect -> LLVM IR
```

---

## Exercises

**1. Do all three stages by hand** on `sum.mlir`, reading the output each time.
Then run `./lower.sh` and confirm you predicted each stage.

**2. Find the phi correspondence.** In stage 2 (llvm dialect) the loop header is
`^bb1(%3: i64, %4: i32)`. In stage 3 (LLVM IR) there are two `phi` nodes. Match
each block argument to its `phi`, and each `cf.br ^bb1(...)` to a `phi` incoming
edge.

**3. Break the pipeline.** Drop `--convert-cf-to-llvm` from the stage-2 command.
What leftover ops appear? Now run `mlir-translate` on that — what happens, and why?

**4. Optimize high vs low.** Run `mlir-opt --canonicalize --cse` on `sum.mlir`
*before* lowering. Then compare lowering with and without it. (This is the thesis
of MLIR: some optimizations are cleaner at a high level.)

**5. Write your own.** Write `examples/dot.mlir`: a function taking an `index` n
that computes `sum of i*i for i in 0..n` using `scf.for` with one `iter_arg`. Lower
it to LLVM IR. (You'll need a second `arith.muli`.)

---

## Check yourself

- Define "progressive lowering" and why it beats one-shot translation.
- Explain the difference between an `mlir-opt` *pass* and `mlir-translate`.
- Explain why block arguments and `phi` nodes are the same concept.
- Diagnose: `mlir-translate` produced nothing — what probably went wrong?

➡️ Next: [09 · Capstone](../09-capstone/) — run a high-level MLIR program all the
way to a native executable, narrating every tool you touch.
