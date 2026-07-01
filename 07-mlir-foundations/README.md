# 05 · MLIR foundations

**Goal:** read MLIR, and explain *what it is* and *why it exists* — operations,
dialects, regions, and the multi-level idea. This is mostly a concepts module;
the hands-on lowering is module 08.

> `source env.sh` first.

---

## Why MLIR exists (the problem it solves)

LLVM IR is brilliant but it sits at **one level**: roughly "C with infinite
registers." That's great for CPU codegen, but it's *too low* for many modern
problems:

- A machine-learning compiler wants to reason about **tensors**, **convolutions**,
  and **loop tiling** — concepts that vanish the moment you lower to LLVM IR's
  scalars and pointers. Optimize *before* you throw that information away.
- Everyone building a domain compiler (TensorFlow, Swift, hardware DSLs, quantum,
  …) kept **re-implementing the same infrastructure**: an SSA IR, a pass manager,
  constant folding, a textual format, location tracking. Wasted effort, every
  time.

MLIR's answer: don't ship one IR — ship a **framework for building IRs**, with all
that infrastructure provided once and reused. You define your *own* operations at
*your* problem's abstraction level, and reuse MLIR's pass manager, verifier,
printer, and lowering machinery. Hence the name: **Multi-Level** IR.

> One-sentence version for a conversation: *"LLVM IR is a single fixed
> low-level IR; MLIR is a toolkit for defining many IRs at many abstraction
> levels and progressively lowering between them, sharing one set of compiler
> infrastructure."*

---

## The universal structure: everything is an Operation

LLVM IR has a fixed, baked-in set of instructions. MLIR has essentially **one
concept — the Operation (`Op`)** — and *everything* is one: an `add`, a function,
even the whole module. Every op has the same anatomy. See it with the generic
form:

```sh
cd 07-mlir-foundations/examples
mlir-opt --mlir-print-op-generic add.mlir
```

```mlir
"arith.addi"(%arg0, %arg1) <{overflowFlags = ...}> : (i32, i32) -> i32
   └─ name      └─ operands       └─ attributes        └─ type signature
```

Every operation, without exception, is made of these parts:

| Part | What it is | In `arith.addi` above |
|------|-----------|------------------------|
| **Name** | `dialect.opname` — namespaced | `arith.addi` |
| **Operands** | input SSA values | `%arg0, %arg1` |
| **Results** | output SSA values | the `%0` it defines |
| **Attributes** | compile-time constants (in `<{...}>` or `{...}`) | `overflowFlags` |
| **Types** | every value is typed | `(i32, i32) -> i32` |
| **Regions** | nested blocks of *more* ops (!) | (none here; see below) |

The pretty syntax `%0 = arith.addi %a, %b : i32` is just sugar over that generic
form. When you're confused by custom syntax, `--mlir-print-op-generic` always
reveals the real structure.

---

## Regions and blocks: nesting is built in

The game-changer vs LLVM IR: an operation can **contain regions**, a region
contains **blocks**, and a block contains **operations** — recursively. That's how
a `func.func` *holds* its body, and how a loop op can *hold* its loop body as a
nested region.

Look at the generic form of the whole module:

```mlir
"builtin.module"() ({                              // module is an op with a region
  "func.func"() <{sym_name = "add", ...}> ({       // func is an op holding a region
  ^bb0(%arg0: i32, %arg1: i32):                    // a block, with block ARGUMENTS
    %0 = "arith.addi"(%arg0, %arg1) ...
    "func.return"(%0) ...
  }) : () -> ()
}) : () -> ()
```

Two things to notice:

1. **It's ops all the way down.** `module` contains `func.func` contains
   `arith.addi`. Uniform structure at every level — one pass infrastructure walks
   all of it.

2. **Block arguments instead of `phi`.** See `^bb0(%arg0: i32, %arg1: i32)`? In
   MLIR, values entering a block are **block arguments**, not `phi` nodes. It's
   the same idea as module 02's `phi` — "this value depends on which predecessor
   jumped here" — but attached to the block's parameter list instead of a special
   instruction. (You'll watch block arguments turn back *into* `phi` nodes when we
   reach LLVM IR in module 08. Same concept, two notations.)

---

## Dialects: vocabularies that coexist

A **dialect** is just a namespace of related ops, types, and attributes. The
`add.mlir` example already mixes two:

- `func.func`, `return` → the **func** dialect (function structure)
- `arith.addi` → the **arith** dialect (arithmetic)

Crucially, **dialects coexist in one module**. High-level and low-level ops can
sit side by side during lowering. Some dialects you'll hear about:

| Dialect | Level | For |
|---------|-------|-----|
| `func`, `arith`, `cf` | low/mid | functions, math, raw branches |
| `scf` | mid | **structured** control flow (`scf.for`, `scf.if`) |
| `affine` | mid | loops with affine bounds → polyhedral optimization |
| `memref` | mid | memory buffers with layout |
| `tensor`, `linalg` | high | tensors & linear algebra (the ML-compiler entry point) |
| `llvm` | low | a 1:1 mirror of LLVM IR — the exit door to LLVM proper |
| `gpu`, `spirv`, `vector`, `async` | various | accelerators, SIMD, concurrency |

You can define your *own* dialect too (TableGen-driven) — that's how you'd model
a domain like quantum gates or a custom DSL. We don't build one here, but knowing
that's the extension point is the point.

---

## Verify your reading

```sh
mlir-opt add.mlir                       # round-trip: parse + verify + reprint
mlir-opt --mlir-print-op-generic add.mlir   # reveal the underlying structure
mlir-opt --help | grep convert | head   # peek at the lowering passes (module 08)
```

If `mlir-opt add.mlir` prints your IR back without complaint, it parsed and
**verified** — every op satisfied its dialect's rules. That verifier is free
infrastructure you'd otherwise have written yourself.

---

## Exercises

**1. Generic ↔ pretty.** Run `add.mlir` through `--mlir-print-op-generic`. Map
each generic op back to its pretty form. Which attribute does `arith.addi` carry
that the pretty form hides?

**2. Add a float op.** Add a second function `fadd(%x: f32, %y: f32) -> f32`
using `arith.addf`. Round-trip it through `mlir-opt`. Note how the *same* dialect
(`arith`) covers ints and floats with different op names.

**3. Break it on purpose.** Change a result type to mismatch (e.g. make `add`
claim to return `i64` while `arith.addi` produces `i32`). Run `mlir-opt add.mlir`
and read the verifier error. This is the infrastructure catching your mistake.

**4. Name the levels.** Without notes, place these on the abstraction ladder from
high to low: `llvm`, `linalg`, `scf`, `arith`, `cf`. Which one is the handoff to
LLVM proper?

---

## Check yourself

- Explain in one sentence why MLIR exists, contrasting it with LLVM IR.
- Name the parts of an MLIR operation.
- Explain what a dialect is and why multiple can appear in one module.
- Explain block arguments and how they relate to LLVM's `phi`.

➡️ Next: [08 · MLIR dialects & lowering](../08-mlir-dialects-lowering/) — make
"progressive lowering" concrete: `scf` → `cf` → `llvm` dialect → LLVM IR.
