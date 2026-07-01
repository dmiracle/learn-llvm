// An out-of-tree LLVM pass, written for the NEW pass manager (the `-passes=`
// world from module 04). It's a *plugin*: a shared library `opt` loads at
// runtime. Two jobs in this file:
//   1. Define the pass (what it does when run on a function).
//   2. Register it under a name so `opt -passes=count-insts` can find it.
//
// Build & use (after `source env.sh`):
//   clang++ -shared -fPIC InstCount.cpp \
//       $(llvm-config --cxxflags --ldflags) -o libInstCount.dylib
//   opt -load-pass-plugin=./libInstCount.dylib -passes=count-insts \
//       -disable-output examples/sample.ll

#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Plugins/PassPlugin.h"   // NOTE: llvm/Plugins/ in LLVM 22 (was llvm/Passes/)
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

// A pass over a Function. `PassInfoMixin` supplies boilerplate; we just write run().
struct CountInsts : PassInfoMixin<CountInsts> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &) {
    unsigned NumInsts = 0, NumBlocks = 0;

    // Walk the IR with the C++ API: a Function contains BasicBlocks, each of
    // which contains Instructions. This nested iteration is the bread and butter
    // of every analysis pass.
    for (BasicBlock &BB : F) {
      ++NumBlocks;
      for (Instruction &I : BB) {
        ++NumInsts;
        (void)I;
      }
    }

    errs() << "count-insts: " << F.getName() << " has " << NumBlocks
           << " block(s), " << NumInsts << " instruction(s)\n";

    // We only read the IR, so every existing analysis is still valid.
    return PreservedAnalyses::all();
  }

  // Even a pass marked "preserves all" is skipped on `optnone` functions unless
  // it opts in. This lets us run on -O0 IR (see module 03's optnone note).
  static bool isRequired() { return true; }
};

} // namespace

// This is the entry point `opt` looks for in the plugin. It hooks our pass into
// the PassBuilder so the textual name "count-insts" resolves to CountInsts.
llvm::PassPluginLibraryInfo getPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "CountInsts", LLVM_VERSION_STRING,
          [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "count-insts") {
                    FPM.addPass(CountInsts());
                    return true;
                  }
                  return false;
                });
          }};
}

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
  return getPassPluginInfo();
}
