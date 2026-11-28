; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; A result too big for R4:R5 (here a soft double, and a struct) comes back
; in TASKING's return block: the caller reserves it on the user stack above
; the stack arguments, the callee writes it there and returns its address
; in R4. No hidden pointer argument.

source_filename = "sret.c"

; a and b are on the stack (16 bytes), the block above them.
; CHECK-LABEL: _twice:
; CHECK:       MOV R4, R0
; CHECK-NEXT:  ADD R4, #16
; CHECK:       MOV [R4+#6],
; CHECK:       RET
define double @twice(double %a, double %b) {
  ret double %a
}

; The caller copies the result out of the block at R0+16.
; CHECK-LABEL: _caller:
; CHECK-NOT:   R12
; CHECK:       CALL _twice
; CHECK-NEXT:  MOV R4, [R0+#22]
define double @caller(double %x) {
  %r = call double @twice(double %x, double %x)
  ret double %r
}

%struct.S = type { i16, i16, i16 }

; A struct result: with all arguments in registers the block is at R0.
; CHECK-LABEL: _mk:
; CHECK:       MOV [R0], R12
; CHECK:       MOV R4, R0
; CHECK-NEXT:  RET
define void @mk(ptr sret(%struct.S) %r, i16 %a, i16 %b, i16 %c) {
  store i16 %a, ptr %r
  %p1 = getelementptr i8, ptr %r, i16 2
  store i16 %b, ptr %p1
  %p2 = getelementptr i8, ptr %r, i16 4
  store i16 %c, ptr %p2
  ret void
}

; The caller passes a, b, c in R12-R14, not the result's address, and
; copies the result from the block at R0.
; CHECK-LABEL: _usemk:
; CHECK:       MOV R12, #1
; CHECK-NEXT:  MOV R13, #2
; CHECK-NEXT:  MOV R14, #3
; CHECK-NEXT:  CALL _mk
; CHECK:       MOV R4, [R0+#2]
define i16 @usemk() {
  %s = alloca %struct.S, align 2
  call void @mk(ptr sret(%struct.S) %s, i16 1, i16 2, i16 3)
  %p1 = getelementptr i8, ptr %s, i16 2
  %b = load i16, ptr %p1
  ret i16 %b
}
