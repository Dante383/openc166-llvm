; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Bits 15-30 and 1-16 of a 32-bit value: one shift and the bit that
; crosses moved with BMOV (SHL hi, #1 / BMOV hi.0, lo.15).

; CHECK-LABEL: _q15:
; CHECK:      SHL R4, #1
; CHECK-NEXT: BMOV R4.0, R5.15
; CHECK-NEXT: RET

; CHECK-LABEL: _h1:
; CHECK:      SHR R4, #1
; CHECK-NEXT: BMOV R4.15, R13.0
; CHECK-NEXT: RET

; CHECK-LABEL: _s15:
; CHECK:      SHL R4, #1
; CHECK-NEXT: BMOV R4.0, R5.15
define i16 @q15(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %conv = zext i16 %a to i32
  %conv1 = zext i16 %b to i32
  %mul = mul nuw i32 %conv1, %conv
  %shr = lshr i32 %mul, 15
  %conv2 = trunc i32 %shr to i16
  ret i16 %conv2
}
define noundef i16 @h1(i32 noundef %x) addrspace(3) {
entry:
  %shr = lshr i32 %x, 1
  %conv = trunc i32 %shr to i16
  ret i16 %conv
}
define i16 @s15(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %conv = sext i16 %a to i32
  %conv1 = sext i16 %b to i32
  %mul = mul nsw i32 %conv1, %conv
  %shr = lshr i32 %mul, 15
  %conv2 = trunc i32 %shr to i16
  ret i16 %conv2
}
