# 05 · Writing an LLVM pass in C++

**Goal:** write, build, and run your own optimization pass — a real one, loaded
into `opt`. Module 04 ran passes; now you *are* the pass author. This cements the
C++ API and the pass-manager model from both directions.

> `source env.sh` first.

---

## What a pass is, in the new pass manager

A pass in modern LLVM is astonishingly small: a struct with a `run` method. The
one in `InstCount.cpp` counts blocks and instructions in each function:

```cpp
struct CountInsts : PassInfoMixin<CountInsts> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &) {
    unsigned NumInsts = 0, NumBlocks = 0;
    for (BasicBlock &BB : F) {          // Function  contains BasicBlocks
      ++NumBlocks;
      for (Instruction &I : BB)          // BasicBlock contains Instructions
        ++NumInsts;
    }
    errs() << "count-insts: " << F.getName() << " has "
           << NumBlocks << " block(s), " << NumInsts << " instruction(s)\n";
    return PreservedAnalyses::all();     // we only read; nothing invalidated
  }
};
```

Three things to notice:

- **`run(Function &, ...)`** makes this a *function pass* — it's called once per
  function. (Return-type variants exist for modules, loops, etc.) `PassInfoMixin`
  supplies the boilerplate so you write only `run`.
- **The nested `for` loops** are the whole game of IR inspection:
  `Function ⊃ BasicBlock ⊃ Instruction`. Every analysis walks this hierarchy. It's
  the write-side of the structure you *read* in modules 01–02.
- **`PreservedAnalyses`** tells the pass manager what you invalidated. `::all()`
  means "I changed nothing," so cached analyses stay valid. A transform that
  rewrites the CFG would return `::none()`.

## How `opt` finds your pass: the plugin hookup

Your pass lives in a shared library `opt` loads at runtime. The bottom of
`InstCount.cpp` registers the textual name so `-passes=count-insts` resolves to
your struct:

```cpp
PB.registerPipelineParsingCallback(
    [](StringRef Name, FunctionPassManager &FPM, ...) {
      if (Name == "count-insts") { FPM.addPass(CountInsts()); return true; }
      return false;
    });
```

`opt` calls the well-known entry point `llvmGetPassPluginInfo()` in your `.dylib`,
which hands it this callback. That's the entire extension mechanism.

---

## Build it (two ways, plus the macOS gotchas)

### Fast way

```sh
cd 05-writing-a-pass
clang++ -shared -fPIC InstCount.cpp $(llvm-config --cxxflags) \
        -Wl,-undefined,dynamic_lookup -o libInstCount.dylib
```

Two non-obvious things here — both cost people an afternoon if they don't know:

1. **No `--libs`, no `--ldflags`.** A plugin does *not* link LLVM in. Its LLVM
   symbols are resolved from the `opt` process when `opt` `dlopen`s it. Linking
   LLVM into the plugin too would be wrong (and huge).
2. **`-Wl,-undefined,dynamic_lookup`** (macOS) tells the linker "it's fine that
   these LLVM symbols are undefined — they'll be found at load time." Without it
   you get a wall of `Undefined symbols for architecture arm64`.

### Real-project way (CMake)

`CMakeLists.txt` builds the same thing as a **MODULE** library:

```sh
cmake -S . -B build -G Ninja -DLLVM_DIR="$(llvm-config --cmakedir)"
cmake --build build
```

Note CMake names a MODULE library `libInstCount.so` on macOS (not `.dylib`) — that
naming difference is harmless; `opt` loads either.

> A third gotcha you already hit if you looked closely at the source: in **LLVM
> 22 the plugin header moved to `llvm/Plugins/PassPlugin.h`** (older tutorials
> `#include "llvm/Passes/PassPlugin.h"`). Version drift like this is normal in the
> LLVM API — trust the headers in *your* install over any tutorial.

---

## Run it

```sh
# generate some IR to chew on (reuse module 02's control.c, promoted to SSA):
clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm \
      ../02-ssa-control-flow/examples/control.c -o examples/sample.ll
opt -passes=mem2reg -S examples/sample.ll -o examples/sample.ll

# load the plugin and run your pass by name:
opt -load-pass-plugin=./libInstCount.dylib -passes=count-insts \
    -disable-output examples/sample.ll
```

```
count-insts: max has 4 block(s), 6 instruction(s)
count-insts: sum_to has 5 block(s), 10 instruction(s)
```

`-disable-output` because we don't care about the (unchanged) IR, only the pass's
`errs()` printout. Your pass **composes with built-in ones** — try
`-passes='mem2reg,count-insts'` to count *after* promotion, or run it inside a
bigger pipeline. It's a first-class citizen now.

---

## Exercises (all C++)

**1. Build both ways.** Compile with the `llvm-config` one-liner, run it. Then
build with CMake and run the `.so`. Confirm identical output. Deliberately drop
`-Wl,-undefined,dynamic_lookup` from the one-liner and read the error, so you
recognize it next time.

**2. Count by opcode.** Extend `run` to also report how many of the instructions
are `mul`s. Use the RTTI from module 03: `if (isa<BinaryOperator>(I) &&
I.getOpcode() == Instruction::Mul) ++NumMul;` — or `dyn_cast`. Print the tally.

**3. Your first *transform*: strength reduction.** Write a new pass
`mul2-to-add` that rewrites `mul %x, 2` into `add %x, %x`. Sketch:
   - iterate instructions; `auto *BO = dyn_cast<BinaryOperator>(&I)` and check
     `getOpcode()==Instruction::Mul`;
   - check the second operand is the constant 2 with
     `dyn_cast<ConstantInt>(BO->getOperand(1))` and `->equalsInt(2)`;
   - build the replacement with an `IRBuilder` (module 03!) positioned at `&I`:
     `B.CreateAdd(x, x)`;
   - `I.replaceAllUsesWith(NewVal)` then collect `&I` for deletion after the loop
     (don't erase while iterating);
   - return `PreservedAnalyses::none()` since you changed the IR.
   Verify on IR containing `x*2` that the `mul` becomes an `add`.

**4. Prove it composes.** Run `-passes='mul2-to-add,instcombine'`. Does
`instcombine` further simplify your output? What about the reverse order?

**5. Read a real pass.** Open `llvm/lib/Transforms/Utils/` or the docs for a
simple in-tree pass and map its structure onto yours. (You now have the vocabulary
to read LLVM's own source.)

---

## Check yourself

- Sketch the minimal new-PM pass from memory (`struct : PassInfoMixin`, `run`,
  register callback).
- Explain why a plugin is built *without* linking LLVM, and what
  `dynamic_lookup` is for.
- Explain what `PreservedAnalyses::all()` vs `::none()` communicates.
- Walk the `Function ⊃ BasicBlock ⊃ Instruction` iteration without notes.

➡️ Next: [06 · Backend & codegen](../06-backend-codegen/) — leave the
target-independent world and turn IR into actual arm64 instructions.
