# 03 · C++ meets LLVM — building IR with `IRBuilder`

**Goal:** write your first real C++ against LLVM's libraries. You'll *construct*
the exact IR you learned to *read* in modules 01–02 — which is precisely what a
compiler frontend does inside. This is the fastest honest way into the C++ API,
and it doubles as C++ practice.

> `source env.sh` first. Everything real in LLVM/MLIR — passes, frontends,
> dialects — is C++ against these libraries. Reading IR was the warm-up; from here
> you touch the machine directly.

---

## A 5-minute C++-for-LLVM refresher

LLVM's C++ is idiomatic but has a house style. You only need a handful of things
to read and write the code in this module — here they are, each one used in
`examples/build_ir.cpp`:

- **It's C++17.** That's why the build commands below pass `-std=c++17` (the
  `llvm-config` flags include it; the CMake file sets `cxx_std_17`). LLVM 22
  headers won't compile older.

- **Ownership lives in the `LLVMContext`.** You create one `LLVMContext`; it owns
  all the `Type`s and constants (they're uniqued — one `i32` type, shared). You
  don't `new`/`delete` `Type`s or `Value`s. A `Module` owns its `Function`s; a
  `Function` owns its `BasicBlock`s; a block owns its instructions. So you mostly
  pass raw pointers (`Value *`, `Function *`) that point *into* those owners —
  they're non-owning views, not things you free.

- **`Value *` is the universal currency.** Every instruction result, argument, and
  constant is a `Value *`. Each `Builder.CreateX(...)` call returns the `Value *`
  it just defined — and you feed that into the next call. **You are literally
  wiring the SSA graph from module 01 by hand.**

- **`cast<>` / `dyn_cast<>` / `isa<>`** are LLVM's RTTI. `cast<PHINode>(v)` asserts
  and downcasts; `dyn_cast<PHINode>(v)` returns null if `v` isn't a `PHINode`;
  `isa<...>(v)` is a bool test. You'll use these constantly in module 05 when you
  *inspect* IR. (Never use C++ `dynamic_cast` in LLVM code.)

- **`StringRef` / `ArrayRef`** are lightweight non-owning views over a string /
  array (like a pointer+length). APIs take these instead of `std::string` /
  `std::vector` to avoid copies. Passing a string literal or a `{a, b}` braced
  list just works.

- **`raw_ostream`** is LLVM's `std::ostream`. `outs()` is stdout, `errs()` is
  stderr. `Module::print(outs(), nullptr)` dumps textual `.ll`.

That's enough. The rest you learn by doing the exercises.

---

## How to compile against LLVM

This is a genuine skill — "how do I build a program that uses LLVM." Two ways;
know both.

### Fast way: `llvm-config` one-liner

```sh
cd 03-cpp-and-irbuilder/examples
clang++ build_ir.cpp $(llvm-config --cxxflags --ldflags --libs core) -o build_ir
./build_ir
```

`llvm-config` is a helper that prints the right flags for *your* LLVM install:
- `--cxxflags` → include paths + `-std=c++17`
- `--ldflags` → library search paths
- `--libs core` → the specific `.a`/`.dylib` files for the **`core`** component
  (IR construction lives there). Ask for only the components you use; other names
  you'll meet: `analysis`, `passes`, `native`, `orcjit`.

Run `llvm-config --libs core` alone to see what it expands to — it's not magic.

### Real-project way: CMake

Larger projects (and LLVM itself) use CMake to *find* LLVM and link it. See
`examples/CMakeLists.txt`, then:

```sh
cmake -S examples -B examples/build -G Ninja -DLLVM_DIR="$(llvm-config --cmakedir)"
cmake --build examples/build
./examples/build/build_ir
```

Two gotchas baked into that CMake file, both worth understanding because they bite
everyone once: you must `enable` the **C** language (LLVM's config runs a C header
check) and you must request **C++17** explicitly (CMake won't infer it from LLVM).

---

## Read `examples/build_ir.cpp`

The program builds two functions and prints them. The shape of *every* IR-building
routine you'll ever write is right here:

1. `LLVMContext Ctx;` and `Module M("name", Ctx);` — the container.
2. `FunctionType::get(ret, {args}, isVarArg)` then `Function::Create(...)` — declare.
3. `BasicBlock::Create(Ctx, "label", F)` — a block to hold instructions.
4. `B.SetInsertPoint(BB)` — aim the builder at a block.
5. `B.CreateMul(...)`, `B.CreateRet(...)` — append instructions, chaining the
   returned `Value *`s.
6. `verifyModule(M, &errs())` — run the same structural checks the tools run.
7. `M.print(outs(), nullptr)` — emit `.ll`.

### `square` — straight-line SSA

```cpp
Value *Sq = B.CreateMul(X, X, "sq");   // X is the function's argument (a Value*)
B.CreateRet(Sq);                        // Sq is the Value* CreateMul returned
```

emits exactly:

```llvm
define i32 @square(i32 %x) {
entry:
  %sq = mul i32 %x, %x
  ret i32 %sq
}
```

Note what you *didn't* write: no `alloca`/`load`/`store`. When you build IR
directly you produce clean SSA from the start — the messy `-O0` memory pattern
from module 01 was clang being deliberately naive; here you're the compiler and
you emit registers straight away.

### `max` — you build the `phi` by hand

This is the module-02 payoff. Four basic blocks (`entry`/`then`/`else`/`merge`), a
conditional branch, and a `phi` you assemble explicitly:

```cpp
PHINode *Phi = B.CreatePHI(I32, 2, "result");
Phi->addIncoming(A,  Then);   // "result is a, if we came from the 'then' block"
Phi->addIncoming(Bb, Else);   // "...or b, if we came from 'else'"
```

emits:

```llvm
merge:                          ; preds = %else, %then
  %result = phi i32 [ %a, %then ], [ %b, %else ]
  ret i32 %result
```

The `phi` you *read* in module 02 is now a `phi` you *wrote*. `addIncoming(value,
block)` is literally the `[ value, %block ]` pair. If that connection lands, the
whole SSA/CFG model is now something you can manipulate, not just recognize.

---

## The IR you built is real IR

The output isn't a toy — pipe it into the tools from earlier modules:

```sh
./build_ir > built.ll
opt -passes='instcombine' -S built.ll -o -    # optimize IR you generated in C++
llc built.ll -o built.s                        # or send it to the backend
```

Your C++ program is now a (tiny) compiler frontend: it emits LLVM IR that the rest
of the pipeline happily consumes.

---

## Exercises (these are C++ — write real code)

**1. Build it yourself.** From `llvm-config`, compile and run `build_ir.cpp`. Then
build it again with CMake. Confirm both produce identical `.ll`.

**2. Add `axpy`.** Write `buildAxpy` emitting `int axpy(int a,int x,int y){return
a*x+y;}` — two instructions (`CreateMul`, `CreateAdd`) chaining `Value *`s. Verify
the printed IR matches what you'd get from clang on the C version (module 01).

**3. Build a loop (the real test).** Emit `sum_to` from module 02:
`int sum_to(int n){int t=0; for(int i=0;i<n;i++) t+=i; return t;}`. You'll need a
header block with **two `PHINode`s** (for `t` and `i`), an `icmp`/`CondBr`, a body,
and a back-edge (`CreateBr` back to the header). Tip: create the header's `phi`s
*before* the body so you have the `Value *`s to `addIncoming` from the back-edge.
Compare your output to module 02's `mem2reg` result — it should be structurally the
same.

**4. Break the verifier.** Comment out one `addIncoming` in `max` and rerun. Read
what `verifyModule` prints. (This is the safety net you'll rely on constantly.)

**5. Emit a float function.** `float favg(float a, float b){return (a+b)/2.0f;}` —
find the float builder calls (`getFloatTy`, `CreateFAdd`, `CreateFDiv`) and a
float constant (`ConstantFP::get`). Note how the API mirrors the `arith` int/float
split you'll meet in MLIR (module 07).

---

## Check yourself

- Show two ways to compile a program against LLVM, and what `llvm-config --libs`
  does.
- Explain who *owns* `Type`s, `Function`s, and `BasicBlock`s — and why you rarely
  write `new`/`delete`.
- Explain why IR you build with `IRBuilder` has no `alloca`/`load`/`store` noise.
- Map `phi->addIncoming(v, bb)` to its textual `.ll` form.

➡️ Next: [04 · The optimizer](../04-the-optimizer/) — back to `opt`, now that you
can both read *and* build the IR it transforms. (Then in module 05 you'll write a
pass that transforms it yourself, in C++.)
