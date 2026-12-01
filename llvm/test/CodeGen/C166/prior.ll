; RUN: llc -mtriple=c166 -O2 < %s | FileCheck %s
; __builtin_clz is PRIOR (compiler issue 37); cttz is PRIOR of the lowest
; set bit.

; CHECK-LABEL: _clz_nz:
; CHECK:      PRIOR R4, R12
; CHECK-NEXT: RETS
define i16 @clz_nz(i16 %x) {
  %r = call i16 @llvm.ctlz.i16(i16 %x, i1 true)
  ret i16 %r
}

; 16 for 0, which PRIOR gives as 0.
; CHECK-LABEL: _clz:
; CHECK:      JMP cc_EQ, [[Z:\?LBB[0-9_]+]]
; CHECK:      PRIOR R4, R12
; CHECK-NEXT: RETS
; CHECK:      [[Z]]:
; CHECK-NEXT: MOV R4, #16
define i16 @clz(i16 %x) {
  %r = call i16 @llvm.ctlz.i16(i16 %x, i1 false)
  ret i16 %r
}

; CHECK-LABEL: _ctz_nz:
; CHECK:      MOV R4, R12
; CHECK-NEXT: NEG R4
; CHECK-NEXT: AND R4, R12
; CHECK-NEXT: PRIOR R5, R4
; CHECK-NEXT: MOV R4, #15
; CHECK-NEXT: SUB R4, R5
; CHECK-NEXT: RETS
define i16 @ctz_nz(i16 %x) {
  %r = call i16 @llvm.cttz.i16(i16 %x, i1 true)
  ret i16 %r
}

; The high word's PRIOR, or 16 + the low word's.
; CHECK-LABEL: _clz32:
; CHECK:      PRIOR R4, R12
; CHECK:      ADD R4, #16
; CHECK:      PRIOR R4, R13
define i32 @clz32(i32 %x) {
  %r = call i32 @llvm.ctlz.i32(i32 %x, i1 true)
  ret i32 %r
}
