; RUN: llc -mtriple=c166 < %s | FileCheck %s

; TASKING C166 Classic: arguments in R12-R15, result in R4.

source_filename = "args.c"

; CHECK-LABEL: _first:
; CHECK:       MOV R4, R12
; CHECK-NEXT:  RET
define i16 @first(i16 %a, i16 %b) {
  ret i16 %a
}

; CHECK-LABEL: _fourth:
; CHECK:       MOV R4, R15
; CHECK-NEXT:  RET
define i16 @fourth(i16 %a, i16 %b, i16 %c, i16 %d) {
  ret i16 %d
}

; CHECK-LABEL: _add:
; CHECK:       MOV R4, R12
; CHECK-NEXT:  ADD R4, R13
; CHECK-NEXT:  RET
define i16 @add(i16 %a, i16 %b) {
  %r = add i16 %a, %b
  ret i16 %r
}

; CHECK-LABEL: _const:
; CHECK:       MOV R4, #65535
; CHECK-NEXT:  RET
define i16 @const() {
  ret i16 -1
}

; A char result goes back in RL4 as part of R4.
; CHECK-LABEL: _ch:
; CHECK:       MOV R4, R12
; CHECK-NEXT:  RET
define i8 @ch(i8 %c) {
  ret i8 %c
}
