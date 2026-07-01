# 01 · Reading LLVM IR

**Goal:** read a `.ll` file and know what every line means — modules, functions,
basic blocks, types, instructions, and the SSA `%` values that tie them together.

> Run `source env.sh` from the repo root first (every new terminal).

---

## Generate some IR

```sh
cd 01-reading-llvm-ir/examples
clang -O0 -S -emit-llvm arith.c -o arith.ll
```

- `-emit-llvm` → emit LLVM IR instead of machine code
- `-S` → text form (`.ll`). Drop `-S` and you get binary bitcode (`.bc`).
- `-O0` → no optimization. We *want* the verbose, literal version first; it maps
  cleanly back to the C and shows you the raw shape of IR.

Open `arith.ll`. Below we read it piece by piece.

---

## Anatomy, top to bottom

### The module

A `.ll` file is one **module** — LLVM's translation unit. At the top you'll see:

```llvm
; ModuleID = 'arith.c'
source_filename = "arith.c"
target datalayout = "..."          ; how big types are, alignment, endianness
target triple = "arm64-apple-..."  ; the machine this IR is aimed at
```

Then **functions**, and at the bottom **attribute groups** (`#0 = { ... }`) and
**metadata** (`!0 = ...`). Ignore those two for now; they're annotations.

### A function

Here is `square`, the simplest case:

```llvm
define i32 @square(i32 noundef %0) #0 {
  %2 = alloca i32, align 4
  store i32 %0, ptr %2, align 4
  %3 = load i32, ptr %2, align 4
  %4 = load i32, ptr %2, align 4
  %5 = mul nsw i32 %3, %4
  ret i32 %5
}
```

Reading the signature `define i32 @square(i32 noundef %0)`:

| Piece          | Meaning |
|----------------|---------|
| `define`       | a function *with a body* (vs. `declare`, an external prototype) |
| `i32`          | return type — a 32-bit integer. **LLVM types are bit-widths**, not `int`/`long`. |
| `@square`      | a **global** name. `@` = global (functions, globals); `%` = local (per-function). |
| `i32 ... %0`   | first parameter, type `i32`, named `%0` |
| `noundef`      | a *parameter attribute* (here: "never undefined"). Hints/contracts; skim past them. |
| `#0`           | use attribute group `#0` (defined at the bottom) |

### Values are `%`-named and assigned exactly once (SSA)

Every `%N` is a **virtual register** — an SSA value. **SSA = Static Single
Assignment**: each named value is written *once* and never reassigned. So `%5`
*is* the result of `mul %3, %4`, forever. This is the single most important
property of LLVM IR — it's what makes optimization tractable, because "where did
this value come from?" always has exactly one answer.

(LLVM auto-numbers unnamed values `%0, %1, %2…` in order, mixing parameters,
basic blocks, and instruction results. That's why `square`'s first instruction
result is `%2`: `%0` is the parameter and `%1` is the implicit entry block.)

### The instructions

| Instruction | What it does |
|-------------|--------------|
| `alloca i32` | allocate space for one `i32` **on the stack**; result is a `ptr` to it |
| `store i32 %0, ptr %2` | write value `%0` into the memory at `%2` |
| `load i32, ptr %2` | read an `i32` from the memory at `%2` |
| `mul nsw i32 %3, %4` | multiply; `nsw` = "no signed wrap" (UB on overflow → lets the optimizer assume it doesn't) |
| `ret i32 %5` | return `%5` |

### Why all the stack traffic? (the `-O0` pattern)

`square(x)` is just `x*x`, yet the IR allocates a stack slot, stores the
parameter into it, then loads it back *twice*. Why?

Because the **frontend (clang) is deliberately dumb**. Every C local variable
becomes an `alloca`, every read a `load`, every write a `store`. This is a
direct, correct, un-clever translation. *Optimizing it away is the optimizer's
job*, not the frontend's — and you'll watch exactly that happen in module 04
(the `mem2reg` pass turns this memory traffic into clean SSA registers).

This separation — dumb frontend, smart middle-end — is a recurring LLVM theme.

---

## Two more examples worth reading

**`axpy(a, x, y) → a*x + y`** shows how a compound expression becomes a chain of
SSA values, each feeding the next:

```llvm
  %9  = mul nsw i32 %7, %8     ; a * x
  %11 = add nsw i32 %9, %10    ; (a*x) + y      <- consumes %9
  ret i32 %11
```

**`widen(x) → (long)x + 1`** shows that **type conversions are explicit
instructions**. C silently widens `int`→`long`; LLVM never does anything
silently:

```llvm
  %4 = sext i32 %3 to i64      ; sign-extend 32 bits -> 64 bits
  %5 = add nsw i64 %4, 1       ; now both operands are i64
```

`sext` (sign-extend) vs `zext` (zero-extend) vs `trunc` (narrow) — the IR always
says which. Lesson: **LLVM IR is strongly, explicitly typed.** If you ever see an
`i32` flowing into an `i64` operation without a cast, the verifier would reject
it.

---

## Reference card: the IR you'll see constantly

```
Types        i1 i8 i32 i64        integers (i1 = bool)
             float double         floats
             ptr                  opaque pointer (modern LLVM: no pointee type!)
             [4 x i32]            array of 4 i32
             {i32, ptr}           struct

Sigils       @name                global (function / global var)
             %name  %0            local SSA value / basic-block label

Memory       alloca / load / store
Arith        add sub mul / udiv sdiv / and or xor / shl lshr ashr
Convert      sext zext trunc / fptosi sitofp / bitcast
Compare      icmp <pred> ...      e.g. icmp slt i32 %a, %b  (signed less-than)
Control      br / ret / call      (control flow → module 02)
```

> **Opaque pointers** (you'll only ever see `ptr`, never `i32*`) are modern LLVM.
> Older tutorials show typed pointers like `i32*` — same idea, the pointee type
> now lives on the `load`/`store`/`getelementptr` instead of the pointer itself.

---

## Exercises

Work in `examples/`. Generate IR with the command at the top of this file.

**1. Map IR back to source.** In `square`'s IR, which instruction is the `*` from
`return x * x`? Which `%` value is the function's return value?

**2. Predict, then check.** Add this to `arith.c`:
```c
int diff_sq(int a, int b) { return a*a - b*b; }
```
*Before* regenerating, write down how many `mul`, `sub`, `load` instructions you
expect at `-O0`. Then:
```sh
clang -O0 -S -emit-llvm arith.c -o arith.ll
sed -n '/define.*diff_sq/,/^}/p' arith.ll      # check yourself
```

**3. Types are explicit.** Write `unsigned char clamp(int x)` returning `x`
truncated to a byte. Find the conversion instruction in the IR. Is it `trunc`,
`zext`, or `sext`? Why that one?

**4. `declare` vs `define`.** Add a `printf` call inside one function and
regenerate. Find the line starting with `declare`. Why is `printf` *declared* but
not *defined* in this module? (Hint: where does `printf`'s body actually live?)

---

## Check yourself

You're ready for module 02 when you can:

- Point at any `%N` and say where its value comes from (SSA: exactly one place).
- Explain the `alloca`/`store`/`load` pattern and whose job it is to remove it.
- State why `sext`/`trunc` exist as explicit instructions.

➡️ Next: [02 · SSA & control flow](../02-ssa-control-flow/) — what happens to SSA
when there's an `if` or a loop, and the `phi` node that makes it work.
