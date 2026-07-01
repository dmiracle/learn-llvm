// C driver that calls the function we wrote in MLIR and lowered to LLVM IR.
// ABI mapping (arm64): MLIR `index` -> i64 -> C `long`;  MLIR `i32` -> C `int`.
#include <stdio.h>

int sum_to(long n);   // defined by sum_to.ll, generated from sum.mlir

int main(void) {
    for (long n = 0; n <= 5; n++)
        printf("sum_to(%ld) = %d\n", n, sum_to(n));
    return 0;
}
