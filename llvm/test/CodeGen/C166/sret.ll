; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; A result too big for R4:R5 (here a soft double) comes back through a
; hidden pointer. The pointer goes in R12 like any pointer, on both sides of
; the call, even though floating-point arguments go on the stack.

source_filename = "sret.c"

; The callee writes the result through R12; a and b are on the stack.
; CHECK-LABEL: _twice:
; CHECK:       MOV [R12+#6],
; CHECK:       RET
define double @twice(double %a, double %b) {
  ret double %a
}

; The caller passes the result's address in R12.
; CHECK-LABEL: _caller:
; CHECK:       MOV R12, R0
; CHECK:       CALL _twice
define double @caller(double %x) {
  %r = call double @twice(double %x, double %x)
  ret double %r
}
