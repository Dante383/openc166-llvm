; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; Saturating add and subtract: the operation, a jump over the limit when
; there was no carry (borrow, overflow), and the limit; signed, the limit
; from the sign of the wrapped result.

; CHECK-LABEL: _uadd:
; CHECK:       ADD R4, R13
; CHECK-NEXT:  JMP cc_NC, [[L:.*]]
; CHECK-NEXT:  MOV R4, #65535
; CHECK-NEXT:  [[L]]:
define i16 @uadd(i16 %a, i16 %b) {
  %r = call i16 @llvm.uadd.sat.i16(i16 %a, i16 %b)
  ret i16 %r
}

; CHECK-LABEL: _usub:
; CHECK:       SUB R4, R13
; CHECK-NEXT:  JMP cc_NC,
; CHECK-NEXT:  MOV R4, #0
define i16 @usub(i16 %a, i16 %b) {
  %r = call i16 @llvm.usub.sat.i16(i16 %a, i16 %b)
  ret i16 %r
}

; CHECK-LABEL: _sadd:
; CHECK:       ADD R4, R13
; CHECK-NEXT:  JMP cc_NV,
; CHECK-NEXT:  ASHR R4, #15
; CHECK-NEXT:  XOR R4, #32768
define i16 @sadd(i16 %a, i16 %b) {
  %r = call i16 @llvm.sadd.sat.i16(i16 %a, i16 %b)
  ret i16 %r
}

; CHECK-LABEL: _ssub:
; CHECK:       SUB R4, R13
; CHECK-NEXT:  JMP cc_NV,
; CHECK-NEXT:  ASHR R4, #15
; CHECK-NEXT:  XOR R4, #32768
define i16 @ssub(i16 %a, i16 %b) {
  %r = call i16 @llvm.ssub.sat.i16(i16 %a, i16 %b)
  ret i16 %r
}

; 32 bits: ADD/ADDC (SUB/SUBC), then the limit in both halves.
; CHECK-LABEL: _sadd32:
; CHECK:       ADD R4, R14
; CHECK-NEXT:  ADDC R5, R15
; CHECK-NEXT:  JMP cc_NV,
; CHECK-NEXT:  ASHR R5, #15
; CHECK-NEXT:  MOV R4, R5
; CHECK-NEXT:  XOR R5, #32768
define i32 @sadd32(i32 %a, i32 %b) {
  %r = call i32 @llvm.sadd.sat.i32(i32 %a, i32 %b)
  ret i32 %r
}

; CHECK-LABEL: _ssub32:
; CHECK:       SUB R4, R14
; CHECK-NEXT:  SUBC R5, R15
; CHECK-NEXT:  JMP cc_NV,
define i32 @ssub32(i32 %a, i32 %b) {
  %r = call i32 @llvm.ssub.sat.i32(i32 %a, i32 %b)
  ret i32 %r
}
