#!/usr/bin/env bash
# Capstone: drive a function written in high-level MLIR all the way to a running
# native executable, touching every tool from the course.
#   source ../env.sh && ./build.sh
set -euo pipefail
cd "$(dirname "$0")"
SRC=../08-mlir-dialects-lowering/examples/sum.mlir

echo "[1/4] MLIR (scf+arith+func)  --lower-->  llvm dialect  --translate-->  LLVM IR"
mlir-opt --convert-scf-to-cf --convert-cf-to-llvm --convert-index-to-llvm \
         --convert-arith-to-llvm --convert-func-to-llvm \
         --reconcile-unrealized-casts "$SRC" \
  | mlir-translate --mlir-to-llvmir > sum_to.ll
echo "      wrote sum_to.ll"

echo "[2/4] opt: optimize the LLVM IR (-O2 pipeline)"
opt -passes='default<O2>' -S sum_to.ll -o sum_to.opt.ll

echo "[3/4] clang: assemble + link IR with the C driver  (clang drives llc + linker)"
clang -O2 sum_to.opt.ll driver.c -o capstone 2>/dev/null

echo "[4/4] run:"
./capstone
