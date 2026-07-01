// Each function is bait for a specific optimization pass.

// mem2reg: the alloca/load/store noise from -O0 collapses into SSA registers.
int redundant(int x) {
    int a = x + 1;
    int b = x + 1;     // identical to a — GVN should reuse it
    return a + b;
}

// dead code: `waste` is computed but never used — DCE deletes it.
int has_dead_code(int x) {
    int useful = x * 2;
    int waste   = x * x * x * x;   // never returned
    return useful;
}

// constant folding + inlining: callee folds to a constant once inlined.
static int triple(int v) { return v * 3; }
int calls_triple(void) {
    return triple(14);             // -> inline -> 14*3 -> fold to 42
}
