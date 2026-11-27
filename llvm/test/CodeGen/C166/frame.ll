; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; The frame is on the user stack (R0). Callee-saved R6-R9 are pushed
; highest first and popped lowest first, as TASKING does; stack arguments
; start at R0 on entry.

source_filename = "frame.c"

declare i16 @ext(i16, i16)

; CHECK-LABEL: _keep:
; CHECK:       MOV [-R0], R7
; CHECK-NEXT:  MOV [-R0], R6
; CHECK:       CALL _ext
; CHECK:       CALL _ext
; CHECK:       MOV R6, [R0+]
; CHECK-NEXT:  MOV R7, [R0+]
; CHECK-NEXT:  RET
define i16 @keep(i16 %a) {
  %x = call i16 @ext(i16 %a, i16 3)
  %y = call i16 @ext(i16 %a, i16 4)
  %s = add i16 %x, %y
  %r = add i16 %s, %a
  ret i16 %r
}

; The fifth argument is the first on the stack.
; CHECK-LABEL: _fifth:
; CHECK:       MOV R4, [R0]
define i16 @fifth(i16 %a, i16 %b, i16 %c, i16 %d, i16 %e) {
  ret i16 %e
}

; ... and the caller puts it at R0.
; CHECK-LABEL: _call_fifth:
; CHECK:       SUB R0, #2
; CHECK:       MOV [{{R[0-9]+}}], {{R[0-9]+}}
; CHECK:       CALL _fifth
; CHECK:       ADD R0, #2
define i16 @call_fifth(i16 %v) {
  %r = call i16 @fifth(i16 1, i16 2, i16 3, i16 4, i16 %v)
  ret i16 %r
}

; TASKING never starts a long in R15: it goes on the stack, and so does
; everything after it.
; CHECK-LABEL: _long_after_three:
; CHECK:       MOV R4, [R0]
; CHECK-NEXT:  MOV R5, [R0+#2]
define i32 @long_after_three(i16 %a, i16 %b, i16 %c, i32 %l) {
  ret i32 %l
}

; CHECK-LABEL: _local:
; CHECK:       SUB R0, #8
; CHECK:       ADD R0, #8
; CHECK-NEXT:  RET
define i16 @local(i16 %i) {
  %a = alloca [4 x i16]
  %p = getelementptr [4 x i16], ptr %a, i16 0, i16 %i
  store i16 %i, ptr %p
  call void @use(ptr %a)
  %v = load i16, ptr %a
  ret i16 %v
}
declare void @use(ptr)

; Names defined elsewhere get an EXTRN.
; CHECK: EXTRN _ext : NEAR
; CHECK: EXTRN _use : NEAR
