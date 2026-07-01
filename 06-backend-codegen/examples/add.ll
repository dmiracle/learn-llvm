; Hand-written, target-neutral LLVM IR — no datalayout, no triple, no
; target-specific function attributes. That's what lets llc retarget it to ANY
; backend (see the README). Contrast with clang's output, which bakes in
; arm64/apple-m1 attributes and therefore won't cross-compile as-is.

define i32 @add(i32 %a, i32 %b) {
  %sum = add i32 %a, %b
  ret i32 %sum
}
