; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; 32-bit integers in word pairs, low word first: R12:R13 and R14:R15 in,
; R4:R5 out. ADD/ADDC and SUB/SUBC stay one pseudo instruction until
; printing, because the carry passes through the flags.

source_filename = "long.c"

; CHECK-LABEL: _add:
; CHECK:       ADD R4, R14
; CHECK-NEXT:  ADDC R5, R15
define i32 @add(i32 %a, i32 %b) {
  %r = add i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: _sub:
; CHECK:       SUB R4, R14
; CHECK-NEXT:  SUBC R5, R15
define i32 @sub(i32 %a, i32 %b) {
  %r = sub i32 %a, %b
  ret i32 %r
}

; Multiplication is inline: low x low with MULU for the high word, plus
; the two cross products.
; CHECK-LABEL: _mul:
; CHECK:       MULU R12, R14
; CHECK-NOT:   CALL
; CHECK:       RET
define i32 @mul(i32 %a, i32 %b) {
  %r = mul i32 %a, %b
  ret i32 %r
}

; Division and variable shifts call openc166's runtime.
; CHECK-LABEL: _div:
; CHECK:       CALL ___divsi3
define i32 @div(i32 %a, i32 %b) {
  %r = sdiv i32 %a, %b
  ret i32 %r
}

; A variable count: inline (wide-shift.ll), no ___ashlsi3.
; CHECK-LABEL: _shl:
; CHECK:       JNB R14.4,
; CHECK-NOT:   CALL
define i32 @shl(i32 %a, i32 %n) {
  %r = shl i32 %a, %n
  ret i32 %r
}

; CHECK: EXTRN ___divsi3 : NEAR
; CHECK-NOT: ___ashlsi3
