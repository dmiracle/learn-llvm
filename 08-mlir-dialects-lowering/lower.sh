#!/usr/bin/env bash
# Drive sum.mlir all the way down to LLVM IR, printing each stage.
# Usage:  source ../env.sh && ./lower.sh
set -euo pipefail
cd "$(dirname "$0")/examples"

echo "############ stage 0: source (scf + arith + func) ############"
mlir-opt sum.mlir          # round-trip / verify

echo; echo "############ stage 1: --convert-scf-to-cf (structured loop -> branches + block args) ############"
mlir-opt --convert-scf-to-cf sum.mlir

echo; echo "############ stage 2: lower everything to the llvm dialect ############"
mlir-opt --convert-scf-to-cf --convert-cf-to-llvm --convert-index-to-llvm \
         --convert-arith-to-llvm --convert-func-to-llvm \
         --reconcile-unrealized-casts sum.mlir | tee /tmp/sum_llvm.mlir

echo; echo "############ stage 3: mlir-translate -> real LLVM IR (block args become phi!) ############"
mlir-translate --mlir-to-llvmir /tmp/sum_llvm.mlir
