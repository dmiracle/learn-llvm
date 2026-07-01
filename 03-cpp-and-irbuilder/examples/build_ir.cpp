// Build LLVM IR *programmatically* with the C++ API — the same IR you learned to
// read in modules 01-02, now emitted from code. This is what a compiler frontend
// actually does internally.
//
// Build & run (after `source env.sh`):
//   clang++ build_ir.cpp $(llvm-config --cxxflags --ldflags --libs core) -o build_ir
//   ./build_ir
//
// llvm-config prints the exact include paths, C++ std flag, and libraries to link
// ("core" is the library holding IR construction). That command IS the answer to
// "how do I compile against LLVM."

#include "llvm/IR/IRBuilder.h"   // IRBuilder — the instruction factory
#include "llvm/IR/LLVMContext.h" // LLVMContext — owns types/constants, one per thread
#include "llvm/IR/Module.h"      // Module — a translation unit (your .ll file)
#include "llvm/IR/Verifier.h"    // verifyModule — the same checks mlir/opt run
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

// Emit:  int square(int x) { return x * x; }
static void buildSquare(Module &M, LLVMContext &Ctx) {
  IRBuilder<> B(Ctx);
  Type *I32 = B.getInt32Ty();

  // FunctionType: (i32) -> i32.  Then create the function in the module.
  FunctionType *FT = FunctionType::get(I32, {I32}, /*isVarArg=*/false);
  Function *F = Function::Create(FT, Function::ExternalLinkage, "square", M);
  Argument *X = F->getArg(0);
  X->setName("x");

  // A function needs at least one basic block; point the builder at it.
  BasicBlock *Entry = BasicBlock::Create(Ctx, "entry", F);
  B.SetInsertPoint(Entry);

  // Each CreateX returns the SSA Value* it defines — you literally wire the graph.
  Value *Sq = B.CreateMul(X, X, "sq");
  B.CreateRet(Sq);
}

// Emit:  int max(int a, int b) { return a > b ? a : b; }
// Shows control flow + the phi node from module 02, built by hand.
static void buildMax(Module &M, LLVMContext &Ctx) {
  IRBuilder<> B(Ctx);
  Type *I32 = B.getInt32Ty();

  FunctionType *FT = FunctionType::get(I32, {I32, I32}, false);
  Function *F = Function::Create(FT, Function::ExternalLinkage, "max", M);
  Argument *A = F->getArg(0); A->setName("a");
  Argument *Bb = F->getArg(1); Bb->setName("b");

  // Four basic blocks, exactly like the CFG you read in module 02.
  BasicBlock *Entry = BasicBlock::Create(Ctx, "entry", F);
  BasicBlock *Then  = BasicBlock::Create(Ctx, "then", F);
  BasicBlock *Else  = BasicBlock::Create(Ctx, "else", F);
  BasicBlock *Merge = BasicBlock::Create(Ctx, "merge", F);

  B.SetInsertPoint(Entry);
  Value *Cond = B.CreateICmpSGT(A, Bb, "cmp");   // a > b  (signed)
  B.CreateCondBr(Cond, Then, Else);

  B.SetInsertPoint(Then);
  B.CreateBr(Merge);

  B.SetInsertPoint(Else);
  B.CreateBr(Merge);

  // The phi: its value depends on which predecessor branched here.
  B.SetInsertPoint(Merge);
  PHINode *Phi = B.CreatePHI(I32, /*numIncoming=*/2, "result");
  Phi->addIncoming(A, Then);
  Phi->addIncoming(Bb, Else);
  B.CreateRet(Phi);
}

int main() {
  LLVMContext Ctx;
  Module M("built_in_cpp", Ctx);   // <- becomes the module name in the IR

  buildSquare(M, Ctx);
  buildMax(M, Ctx);

  // verifyModule returns TRUE on error; print any problems to stderr.
  if (verifyModule(M, &errs())) {
    errs() << "module failed verification\n";
    return 1;
  }

  // Print the module as textual .ll to stdout — compare it to modules 01-02!
  M.print(outs(), nullptr);
  return 0;
}
