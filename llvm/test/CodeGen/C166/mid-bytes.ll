; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; Bits 8-23 of a 32-bit value are moved as bytes: from MDL and MDH straight
; after the multiply (the high byte of MDL at 0FE0FH, the low byte of MDH
; at 0FE0CH), between byte registers otherwise. The high byte of a 16-bit
; product is MOVBZ/MOVBS from its odd address.

; CHECK-LABEL: _mid:
; CHECK:      MULU R13, R12
; CHECK-NEXT: MOVB RL4, 0FE0FH
; CHECK-NEXT: MOVB RH4, 0FE0CH
; CHECK-NEXT: RET
define i16 @mid(i16 noundef %a, i16 noundef %b) {
entry:
  %conv = zext i16 %a to i32
  %conv1 = zext i16 %b to i32
  %mul = mul nuw i32 %conv1, %conv
  %shr = lshr i32 %mul, 8
  %conv2 = trunc i32 %shr to i16
  ret i16 %conv2
}
; CHECK-LABEL: _smid:
; CHECK:      MUL R13, R12
; CHECK-NEXT: MOVB RL4, 0FE0FH
; CHECK-NEXT: MOVB RH4, 0FE0CH
define i16 @smid(i16 noundef %a, i16 noundef %b) {
entry:
  %conv = sext i16 %a to i32
  %conv1 = sext i16 %b to i32
  %mul = mul nsw i32 %conv1, %conv
  %shr = lshr i32 %mul, 8
  %conv2 = trunc i32 %shr to i16
  ret i16 %conv2
}
; Not byte registers: shifts.
; CHECK-LABEL: _mid32:
; CHECK:      MOV R4, R12
; CHECK-NEXT: SHR R4, #8
; CHECK-NEXT: SHL R13, #8
; CHECK-NEXT: OR R4, R13
define noundef i16 @mid32(i32 noundef %x) {
entry:
  %shr = lshr i32 %x, 8
  %conv = trunc i32 %shr to i16
  ret i16 %conv
}
; CHECK-LABEL: _hib:
; CHECK:      MUL R13, R12
; CHECK-NEXT: MOVBZ R4, 0FE0FH
; CHECK-NEXT: RET
define noundef range(i16 0, 256) i16 @hib(i16 noundef %a, i16 noundef %b) {
entry:
  %mul = mul i16 %b, %a
  %shr = lshr i16 %mul, 8
  ret i16 %shr
}
; CHECK-LABEL: _shib:
; CHECK:      MUL R13, R12
; CHECK-NEXT: MOVBS R4, 0FE0FH
; CHECK-NEXT: RET
define range(i16 -128, 128) i16 @shib(i16 noundef %a, i16 noundef %b) {
entry:
  %mul = mul nsw i16 %b, %a
  %shr = ashr i16 %mul, 8
  ret i16 %shr
}
; CHECK-LABEL: _mdhb:
; CHECK:      MULU R13, R12
; CHECK-NEXT: MOVBZ R4, 0FE0DH
; CHECK-NEXT: RET
define range(i16 0, 256) i16 @mdhb(i16 noundef %a, i16 noundef %b) {
entry:
  %conv = zext i16 %a to i32
  %conv1 = zext i16 %b to i32
  %mul = mul nuw i32 %conv1, %conv
  %shr = lshr i32 %mul, 24
  %conv2 = trunc nuw nsw i32 %shr to i16
  ret i16 %conv2
}
; A rotate stays one ROL.
; CHECK-LABEL: _rot:
; CHECK:      ROL R4, #8
define noundef i16 @rot(i16 noundef %a) {
entry:
  %or = tail call i16 @llvm.bswap.i16(i16 %a)
  ret i16 %or
}
declare i16 @llvm.bswap.i16(i16)

declare i32 @get()
; CHECK-LABEL: _midcall:
; CHECK:      CALL _get
; CHECK-NEXT: MOVB RL4, RH4
; CHECK-NEXT: MOVB RH4, RL5
; CHECK-NEXT: RET
define i16 @midcall() {
entry:
  %x = call i32 @get()
  %shr = lshr i32 %x, 8
  %t = trunc i32 %shr to i16
  ret i16 %t
}
