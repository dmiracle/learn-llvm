; A complete program in hand-written LLVM IR. Run it with `lli hello.ll`,
; or compile it to a native executable (see the README).
; Note: declared-but-not-defined functions like printf are resolved at link time
; (or by lli against the C library).

@.msg = private constant [20 x i8] c"hello from LLVM IR\0A\00"

declare i32 @printf(ptr, ...)

define i32 @main() {
  %r = call i32 (ptr, ...) @printf(ptr @.msg)
  ret i32 0
}
