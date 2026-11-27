; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Multiply and divide go through MDH:MDL.

source_filename = "muldiv.c"

; CHECK-LABEL: _mul:
; CHECK:       MUL R{{[0-9]+}}, R{{[0-9]+}}
; CHECK-NEXT:  MOV R4, MDL
define i16 @mul(i16 %a, i16 %b) {
  %r = mul i16 %a, %b
  ret i16 %r
}

; CHECK-LABEL: _sdiv:
; CHECK:       MOV MDL, R12
; CHECK-NEXT:  DIV R13
; CHECK-NEXT:  MOV R4, MDL
define i16 @sdiv(i16 %a, i16 %b) {
  %r = sdiv i16 %a, %b
  ret i16 %r
}

; CHECK-LABEL: _urem:
; CHECK:       MOV MDL, R12
; CHECK-NEXT:  DIVU R13
; CHECK-NEXT:  MOV R4, MDH
define i16 @urem(i16 %a, i16 %b) {
  %r = urem i16 %a, %b
  ret i16 %r
}

; CHECK-LABEL: _shifts:
; CHECK:       SHL R{{[0-9]+}}, #3
; CHECK:       ASHR R{{[0-9]+}}, R13
define i16 @shifts(i16 %a, i16 %n) {
  %x = shl i16 %a, 3
  %y = ashr i16 %a, %n
  %r = xor i16 %x, %y
  ret i16 %r
}
