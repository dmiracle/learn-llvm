// Two dialects coexisting in one module:
//   func.*  — function boundaries (func.func, return)
//   arith.* — arithmetic on integers/floats (arith.addi)
// This is the defining feature of MLIR: dialects mix freely in the same IR.

func.func @add(%a: i32, %b: i32) -> i32 {
  %0 = arith.addi %a, %b : i32
  return %0 : i32
}
