# 02 · SSA & control flow

**Goal:** understand how SSA survives branches and loops. This is where the `phi`
node — the one piece of IR that confuses everyone at first — finally clicks.

> `source env.sh` first.

---

## The puzzle

SSA says every value is assigned **exactly once**. Fine for straight-line code.
But what about this?

```c
int max(int a, int b) {
    if (a > b) return a;
    else       return b;
}
```

The returned value is "either `a` or `b`, depending on which branch ran." That's
*one* value with *two* possible definitions. How can SSA — one definition per
value — express "it depends on the path taken"? That tension is the whole module.

---

## Step 1: control flow = basic blocks + branches

Generate the unoptimized IR:

```sh
cd 02-ssa-control-flow/examples
clang -O0 -S -emit-llvm control.c -o control.ll
```

A function body is a list of **basic blocks**. A basic block is a straight-line
run of instructions with:
- **one entry** (you can only jump to its top, labeled like `9:`), and
- **one exit**: it *must* end in a **terminator** — `br` (branch), `ret`, etc.

Blocks are wired into a **control-flow graph (CFG)** by their terminators. In the
`-O0` IR for `max` you'll see:

```llvm
  %8 = icmp sgt i32 %6, %7         ; a > b ?  (sgt = signed greater-than) -> i1
  br i1 %8, label %9, label %11    ; conditional branch: if %8 goto %9 else %11

9:   ...   br label %13            ; "then" block, then jump to the merge block
11:  ...   br label %13            ; "else" block, then jump to the merge block
13:  ...   ret                     ; the merge block
```

- `icmp` produces an `i1` (a boolean). `br i1 %cond, label %T, label %F` is the
  two-way branch. `br label %X` is an unconditional jump.
- Note the `; preds = %11, %9` comments — LLVM annotates each block with its
  **predecessors** (who can jump here). Hold that thought.

At `-O0`, `max` dodges the SSA puzzle by *cheating with memory*: each branch
`store`s its result to a stack slot, and the merge block `load`s it back. No
value spans the branch — the merge happens in memory. Correct, but clunky.

---

## Step 2: promote to registers → meet `phi`

Now ask the `mem2reg` pass to do what `-O0` refused: pull those stack slots into
SSA registers. (We pass `-disable-O0-optnone` because `clang -O0` tags functions
"do not optimize"; this lets `opt` touch them while keeping the verbose shape.)

```sh
clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm control.c -o control.ll
opt -passes=mem2reg -S control.ll -o control.m2r.ll
sed -n '/define.*@max/,/^}/p' control.m2r.ll
```

```llvm
define i32 @max(i32 %0, i32 %1) {
  %3 = icmp sgt i32 %0, %1
  br i1 %3, label %4, label %5
4:                       ; preds = %2
  br label %6
5:                       ; preds = %2
  br label %6
6:                       ; preds = %5, %4
  %.0 = phi i32 [ %0, %4 ], [ %1, %5 ]   ; <-- THE phi node
  ret i32 %.0
}
```

The memory is gone. The merge block now starts with:

```llvm
%.0 = phi i32 [ %0, %4 ], [ %1, %5 ]
```

Read it literally: **"`%.0` is `%0` if we arrived from block `%4`, or `%1` if we
arrived from block `%5`."** A `phi` is a value defined *by which predecessor you
came from*. One `phi` instruction, one resulting SSA value — single-assignment is
preserved — but its value is chosen by control flow.

That's the answer to the puzzle. `phi` is how SSA represents "it depends on the
path." Each `[ value, %block ]` pair must cover exactly the block's predecessors
(those `; preds =` comments — now you see why they matter). `phi` nodes are
*always* at the very top of a block, before any real instruction.

> Mental model: a `phi` is a multiplexer wired to the incoming edges of the CFG.

---

## Step 3: loops — `phi` carries values around the back-edge

A loop has a **back-edge**: the bottom of the body jumps back to the top. So the
loop header has two predecessors — the *outside* (first entry) and the *bottom of
the body* (every subsequent iteration). Any variable that changes across
iterations therefore needs a `phi` at the header.

```sh
sed -n '/define.*@sum_to/,/^}/p' control.m2r.ll
```

```llvm
2:                                  ; preds = %6, %1   <- two preds: entry %1, back-edge %6
  %.01 = phi i32 [ 0, %1 ], [ %5, %6 ]   ; total: 0 on entry, else updated total
  %.0  = phi i32 [ 0, %1 ], [ %7, %6 ]   ; i:     0 on entry, else i+1
  %3 = icmp slt i32 %.0, %0              ; i < n ?
  br i1 %3, label %4, label %8
4:
  %5 = add nsw i32 %.01, %.0             ; total + i   (feeds %.01 next iteration)
  br label %6
6:
  %7 = add nsw i32 %.0, 1                ; i + 1       (feeds %.0 next iteration)
  br label %2                            ; back-edge
8:
  ret i32 %.01
```

Trace one variable, say `i` (`%.0`):
- First entry (from `%1`): `i = 0`.
- Every later entry (from `%6`, the back-edge): `i = %7 = i + 1`.

The two `phi` nodes are the **loop-carried values** (`total` and `i`). This is
*exactly* how you should picture any loop in SSA: header `phi`s for everything
that changes, the body computing the next-iteration values, a back-edge feeding
them back. Recognizing this shape on sight is a core IR-reading skill.

---

## Why this representation? (the payoff)

SSA + `phi` isn't bureaucracy — it's what makes optimization cheap. Because each
value has a single definition and the `phi`s make data flow explicit:
- "Is this value a constant?" → follow its one definition.
- "Is this value loop-invariant?" → it's not fed by a header `phi`.
- "Can I delete this?" → does anything use it? (uses are explicit too)

You'll cash this in next module, when passes rewrite the IR.

---

## Exercises

**1. Count predecessors.** In `sum_to`'s header block, why does it have exactly
two predecessors, and why does that force *two* entries in each `phi`? What would
adding a `break` inside the loop do to the merge block's predecessor list?

**2. Hand-trace a phi.** For `sum_to(3)`, write out the value of both `phi` nodes
at the start of each iteration. Confirm the function returns 0+1+2 = 3.

**3. Ternary vs if.** Add `int absdiff(int a,int b){ return a>b ? a-b : b-a; }`,
regenerate with `mem2reg`. Does the `?:` produce a `phi`? Compare its CFG shape to
`max`.

**4. Predict the phi.** Write a `while` loop that doubles `x` until it exceeds
1000, returning the count of doublings. *Before* generating IR, sketch the header
`phi` nodes you expect (how many loop-carried values?). Then check.

**5. See it as a graph.** Render the CFG and look at it:
```sh
opt -passes='dot-cfg' -disable-output control.m2r.ll   # writes .dot files in cwd
dot -Tpng .sum_to.dot -o sum_to_cfg.png && open sum_to_cfg.png   # needs graphviz
```
(If you don't have graphviz: `brew install graphviz`. Optional but illuminating.)

---

## Check yourself

- Define "basic block" and "terminator" without notes.
- Explain a `phi` node to someone in one sentence.
- Given a loop, predict which variables get header `phi` nodes and why.

➡️ Next: [03 · C++ meets LLVM](../03-cpp-and-irbuilder/) — you can now *read* IR
and understand SSA. Time to *build* it: your first C++ against LLVM's libraries,
constructing this exact `phi`-laden IR by hand with `IRBuilder`.
