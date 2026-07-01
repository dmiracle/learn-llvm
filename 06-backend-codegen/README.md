# 04 · Backend & codegen (`llc`, `lli`)

**Goal:** turn LLVM IR into real machine instructions; understand what the backend
does, what a target triple is, and why one IR can target many CPUs.

> `source env.sh` first.

---

## `llc`: IR → assembly

The backend is the bottom arrow of the pipeline. `llc` takes LLVM IR and produces
**target assembly** — the actual instructions for a CPU.

```sh
cd 06-backend-codegen/examples
llc -O2 add.ll -o add.s        # writes arm64 assembly (your native target)
```

Look at `add.s`. Buried in the directives is the real work:

```asm
_add:
    add  w0, w1, w0     ; arm64: w0 = w1 + w0   (w = 32-bit register)
    ret
```

Two LLVM IR instructions (`add`, `ret`) became two arm64 instructions. The
backend did three big jobs to get here, and these are the words to know:

1. **Instruction selection** — map IR ops to machine ops (`add i32` → `add w`).
2. **Register allocation** — assign SSA values to the CPU's finite real registers
   (`%a`,`%b` → `w0`,`w1`; arm64 passes args in `w0,w1,...` and returns in `w0`).
3. **Scheduling** — order instructions for the pipeline.

These are *target-dependent*, which is exactly why they live in the backend and
not in `opt`.

---

## The hourglass, made concrete

This is the payoff of the whole "common IR" design. The **same** `add.ll`
retargets to completely different CPUs — just change the **target triple**:

```sh
llc -mtriple=arm64-apple-macosx        add.ll -o - | grep -A2 '_add:'
llc -mtriple=x86_64-unknown-linux-gnu  add.ll -o - | grep -A4 '^add:'
llc -mtriple=riscv64                   add.ll -o - | grep -A2 '^add:'
```

```
arm64:    add   w0, w1, w0          ; then ret
x86-64:   leal  (%rdi,%rsi), %eax   ; then retq   (clever: uses LEA to add)
riscv64:  addw  a0, a0, a1          ; then ret
```

One IR, three instruction sets, three calling conventions — and you wrote the
optimization passes only once. **That reuse is LLVM's entire reason for
existing.** Frontends pour into the IR; backends pour out of it.

> **Target triple** = `arch-vendor-os[-abi]`, e.g. `arm64-apple-macosx`. It tells
> the backend which CPU, OS conventions, and ABI to generate for. `llc --version`
> lists every registered target.

### Gotcha: clang's IR is *not* target-neutral

If you try the above on IR straight from `clang`, the x86 and RISC-V targets
error out (`'apple-m1' is not a recognized processor`). That's because clang
stamps each function with `target-cpu`/`target-features` attributes for *your*
machine. `add.ll` here is hand-written without those, so it travels freely. Real
cross-compilation passes `--target=...` to clang up front so the right attributes
are baked in from the start.

---

## All the way to an executable

`llc` stops at assembly. To get a runnable binary you assemble + link — which
`clang` does for you:

```sh
llc -O2 add.ll -o add.s          # IR -> asm
clang add.s -c -o add.o          # asm -> object file (assembler)
# add has no main; link it with a caller, or just compile hello.ll which has one:

clang hello.ll -o hello && ./hello      # IR -> executable -> run
```

You can also let `clang` swallow the whole backend in one step — `clang` *is* a
driver that orchestrates frontend + opt + llc + assembler + linker:

```sh
clang -O2 hello.ll -o hello      # one shot: IR -> executable
```

---

## `lli`: run IR without compiling it

For quick experiments, `lli` JIT-compiles and executes IR immediately — no
`.o`, no linking:

```sh
lli hello.ll        # prints: hello from LLVM IR
```

Great for "what does this IR actually do?" loops while you're learning. It
resolves `declare`d functions like `printf` against the system C library at
runtime.

---

## Useful inspection flags

```sh
llc -O2 add.ll -o add.s                 # assembly (text)
llc -O2 -filetype=obj add.ll -o add.o   # straight to object code
llc --version                           # list all registered targets/triples
llc -mtriple=riscv64 -mattr=+m add.ll   # enable target features (here: M extension)
```

To see the boundary between middle-end and backend, compare `clang -O2 -S` (asm)
with `clang -O2 -S -emit-llvm` (IR) on the same source — everything different
between them is the backend's doing.

---

## Exercises

**1. Read three ISAs.** Generate `add.s` for arm64, x86-64, and riscv64. Identify
in each: which register holds the first argument, which holds the return value.
(These are calling-convention facts; every architecture differs.)

**2. Why `lea` for an add?** On x86-64 the backend used `leal (%rdi,%rsi), %eax`
instead of an `add`. Look up what `lea` does and guess why instruction selection
preferred it. (Hint: it writes the destination without clobbering a source and
doesn't touch flags.)

**3. Optimization reaches the asm.** Compile `square` from module 01 to assembly
at `-O0` vs `-O2` (`clang -O0 -S` vs `clang -O2 -S`). Count the memory accesses
(`ldr`/`str` on arm64). Where did they go, and which stage removed them?

**4. Object code is real.** `llc -filetype=obj add.ll -o add.o`, then
`llvm-objdump -d add.o` to disassemble the machine bytes back to instructions.
Confirm they match the `.s` you saw.

**5. lli round-trip.** Edit `hello.ll` to print something else (remember to fix
the array length `[N x i8]` and keep the `\00` terminator), then `lli hello.ll`.

---

## Check yourself

- Name the backend's three core jobs and why they belong in the backend, not `opt`.
- Explain what a target triple is and what changing it does.
- Describe two ways to get from `.ll` to a running program (`lli`; `llc`+link).

➡️ Next: [07 · MLIR foundations](../07-mlir-foundations/) — everything so far was
LLVM's *single* IR. Now meet the framework for building *many* IRs.
