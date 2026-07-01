// A few pure-arithmetic functions. No control flow yet (that's module 02),
// so the IR stays linear and easy to read.

int square(int x) {
    return x * x;
}

int axpy(int a, int x, int y) {
    return a * x + y;
}

long widen(int x) {
    return (long)x + 1;   // watch how the IR makes the i32 -> i64 widening explicit
}
