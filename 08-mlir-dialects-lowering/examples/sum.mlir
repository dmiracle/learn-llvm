// sum_to(n) = 0 + 1 + ... + (n-1), written with high-level STRUCTURED control
// flow (scf.for). This is the SAME function as module 02's C `sum_to`, but
// starting several abstraction levels higher. We lower it step by step down to
// LLVM IR in the README. Key feature: scf.for carries its loop state explicitly
// via iter_args (the running %acc) — no mutable variables, pure SSA.
//
//   index      : a target-width integer type (like size_t) for loop counters
//   iter_args  : loop-carried values; %acc starts at %c0_i32, updates each step
//   scf.yield  : hands the next iteration's value back to iter_args

func.func @sum_to(%n: index) -> i32 {
  %c0_i32 = arith.constant 0 : i32
  %c0 = arith.constant 0 : index
  %c1 = arith.constant 1 : index
  %sum = scf.for %i = %c0 to %n step %c1 iter_args(%acc = %c0_i32) -> (i32) {
    %i_i32 = arith.index_cast %i : index to i32
    %next = arith.addi %acc, %i_i32 : i32
    scf.yield %next : i32
  }
  return %sum : i32
}
