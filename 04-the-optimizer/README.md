# 03 · The optimizer (`opt`)

**Goal:** drive `opt` yourself — run individual passes, watch each one rewrite the
IR, and understand what `-O2` is really doing under the hood.

> `source env.sh` first.

---

## `opt` is just IR → IR

`opt` reads LLVM IR, runs the **passes** you name, and writes LLVM IR back out.
That's the entire interface. It's the middle-end from the pipeline diagram, and
it's where almost all of LLVM's famous optimization lives.

```sh
opt -passes='<pass>,<pass>,...' -S input.ll -o output.ll
```

- `-passes='a,b,c'` runs passes `a`, then `b`, then `c`, in order (the **new pass
  manager** syntax — modern LLVM. Old tutorials write `opt -mem2reg`; today it's
  `opt -passes=mem2reg`).
- `-S` keeps input/output as text `.ll` (otherwise it's bitcode).
- `-o -` writes to stdout, handy for piping into `sed`/`less`.

List every available pass: `opt --print-passes`.

---

## Getting "optimizable" IR out of clang

`clang -O0` adds two attributes that tell the optimizer *hands off*: `optnone`
(skip all passes) and `noinline`. So to *study* optimization you need IR that's
unoptimized but not locked. Two recipes — know both:

```sh
# A) Keep the verbose -O0 memory form, but allow passes to run.
#    Best for watching mem2reg / gvn / dce clean up the noise.
clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm opt_demo.c -o demo.ll

# B) Frontend IR with normal optimization attributes, but no passes run yet.
#    Best for inlining and full-pipeline demos (functions aren't 'noinline').
clang -O1 -Xclang -disable-llvm-passes -S -emit-llvm opt_demo.c -o demo1.ll
```

```sh
cd 04-the-optimizer/examples
```

---

## Pass by pass

### `mem2reg` — the keystone

You met it in module 02. It promotes stack slots (`alloca`/`load`/`store`) into
SSA registers + `phi` nodes. **Almost nothing else optimizes well until this
runs** — it's what turns clang's dumb memory-shuffling output into clean SSA. It
is always one of the first passes in any real pipeline.

### `gvn` — Global Value Numbering (eliminate redundancy)

`redundant(x)` computes `x+1` twice. GVN recognizes the two as the *same value*
and computes it once:

```sh
clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm opt_demo.c -o demo.ll
opt -passes='mem2reg,gvn' -S demo.ll -o - | sed -n '/@redundant/,/^}/p'
```

```llvm
define i32 @redundant(i32 %0) {
  %2 = add nsw i32 %0, 1     ; computed ONCE
  %3 = add nsw i32 %2, %2    ; a + b  ==  (x+1) + (x+1)
  ret i32 %3
}
```

Note we ran `mem2reg` *first* — GVN reasons about SSA values, so the memory had
to become registers before it could see the two `add`s are identical. **Pass
order matters**, and it's not arbitrary: passes set each other up.

### `dce` — Dead Code Elimination

`has_dead_code` computes `x*x*x*x` and throws it away. Because SSA makes "is this
value used by anyone?" trivial to answer, DCE just deletes unused definitions:

```sh
opt -passes='mem2reg,dce' -S demo.ll -o - | sed -n '/@has_dead_code/,/^}/p'
```

```llvm
define i32 @has_dead_code(i32 %0) {
  %2 = mul nsw i32 %0, 2     ; the three dead muls are gone
  ret i32 %2
}
```

### `inline` + `instcombine` — inlining unlocks everything

The big one. `inline` splices a callee's body into the caller. That alone isn't
the win — the win is what becomes *visible* afterward. Once `triple(14)` is
inlined, `instcombine` (a peephole/algebraic simplifier that also folds
constants) sees `14 * 3` and computes it:

```sh
opt -passes='inline,instcombine' -S demo1.ll -o - | sed -n '/@calls_triple/,/^}/p'
```

```llvm
define i32 @calls_triple() {
  ret i32 42         ; inlined, then constant-folded
}
```

This is the central lesson of the optimizer: **passes compose.** Inlining exposes
constants; constant folding exposes dead branches; DCE removes them; that exposes
more. The pipeline is a carefully ordered assembly line where each pass creates
opportunities for the next.

---

## What `-O2` actually is

`-O2` is not magic — it's a *named, fixed sequence* of these passes (hundreds of
them). You can run the exact same pipeline through `opt`:

```sh
opt -passes='default<O2>' -S demo1.ll -o - | sed -n '/@redundant/,/^}/p'
```

```llvm
define i32 @redundant(i32 %0) {
  %2 = shl i32 %0, 1     ; x * 2  via a left shift
  %3 = add i32 %2, 2     ; (x+1)+(x+1) == 2x+2
  ret i32 %3
}
```

`mem2reg` → `gvn` → `instcombine` (and strength reduction turning `*2` into a
shift), all from one flag. See the whole list with:

```sh
llvm-as < /dev/null | opt -passes='default<O2>' -print-pipeline-passes -o /dev/null -
```

---

## Bitcode interlude (`.ll` ↔ `.bc`)

IR has a binary form, **bitcode** (`.bc`) — what gets stored on disk and passed
between tools in real builds. They're interconvertible and equivalent:

```sh
llvm-as demo.ll -o demo.bc        # text  -> bitcode
llvm-dis demo.bc -o roundtrip.ll  # bitcode -> text
```

You read `.ll`; tools ship `.bc`. That's the only distinction.

---

## Exercises

**1. Find the minimal pipeline.** Starting from `demo.ll`, what is the *shortest*
`-passes=` list that reduces `redundant` to two instructions? Does `gvn` alone
(without `mem2reg`) do anything? Explain why/why not.

**2. Order matters — prove it.** Run `-passes='gvn,mem2reg'` vs
`-passes='mem2reg,gvn'` on `redundant`. Which order wins, and why? (Think about
what each pass can "see".)

**3. Watch a pass work.** Add `-print-after-all` (a lot of output) or target one
pass:
```sh
opt -passes='mem2reg' -print-before=mem2reg -print-after=mem2reg -S demo.ll -o /dev/null 2>&1 | less
```

**4. Defeat DCE.** Modify `has_dead_code` so the "waste" value can't be deleted
(e.g. return it, or mark it `volatile`). Confirm DCE now leaves it alone. What
does that tell you about when the optimizer is *allowed* to remove code?

**5. Inlining threshold.** Make `triple` huge (a long computation) and see whether
the cost-model-based `inline` still inlines it. Try `alwaysinline` (add
`__attribute__((always_inline))`) to force it.

---

## Check yourself

- Explain why `mem2reg` runs before almost everything else.
- Give a concrete example of one pass creating work for another.
- State what `-O2` *is* in terms of passes.

➡️ Next: [05 · Writing an LLVM pass in C++](../05-writing-a-pass/) — you've *run*
passes; now write one of your own and load it into `opt`.
