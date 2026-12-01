; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A 32 / 16-bit division whose quotient is used only where it fits 16 bits
; (tested as C writes it: (long)(int)q != q, q > 32767 || q < -32768,
; q > 0xFFFF) is one DIVL/DIVLU, and the test its V flag: JMP cc_V/cc_NV,
; with no call to the C runtime.

; CHECK-LABEL: _Mul_Q14_Sat_S16:
; CHECK:      MUL R13, R12
; CHECK-NEXT: DIVL R4
; CHECK-NEXT: MOV R4, MDL
; CHECK-NEXT: JMP cc_NV,

; CHECK-LABEL: _muldiv:
; CHECK:      MUL R4, R12
; CHECK-NEXT: DIVL R14
; CHECK-NEXT: MOV R5, MDL
; CHECK-NEXT: JMP cc_NV,

; CHECK-LABEL: _muldivu:
; CHECK:      MULU R13, R12
; CHECK-NEXT: DIVLU R14
; CHECK-NEXT: MOV R4, MDL
; CHECK-NEXT: JMP cc_NV,
; CHECK:      MOV R4, #65535
; CHECK-NOT:  CALL
define i16 @Mul_Q14_Sat_S16(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %conv = sext i16 %a to i32
  %conv1 = sext i16 %b to i32
  %mul = mul nsw i32 %conv1, %conv
  %div = sdiv i32 %mul, 16384
  %conv2 = trunc i32 %div to i16
  %conv3 = sext i16 %conv2 to i32
  %cmp.not = icmp eq i32 %div, %conv3
  %cmp9.not.unshifted = xor i16 %b, %a
  %cmp9.not = icmp sgt i16 %cmp9.not.unshifted, -1
  %cond = select i1 %cmp9.not, i16 32767, i16 -32768
  %retval.0 = select i1 %cmp.not, i16 %conv2, i16 %cond
  ret i16 %retval.0
}
define i16 @muldiv(i16 noundef %a, i16 noundef %b, i16 noundef %c) addrspace(3) {
entry:
  %conv = sext i16 %a to i32
  %conv1 = sext i16 %b to i32
  %mul = mul nsw i32 %conv1, %conv
  %conv2 = sext i16 %c to i32
  %div = sdiv i32 %mul, %conv2
  %0 = add nsw i32 %div, -32768
  %or.cond = icmp ult i32 %0, -65536
  %cmp10.not.unshifted = xor i16 %b, %a
  %cmp10.not = icmp sgt i16 %cmp10.not.unshifted, -1
  %cond = select i1 %cmp10.not, i16 32767, i16 -32768
  %conv12 = trunc nsw i32 %div to i16
  %retval.0 = select i1 %or.cond, i16 %cond, i16 %conv12
  ret i16 %retval.0
}
define i16 @muldivu(i16 noundef %a, i16 noundef %b, i16 noundef %c) addrspace(3) {
entry:
  %conv = zext i16 %a to i32
  %conv1 = zext i16 %b to i32
  %mul = mul nuw i32 %conv1, %conv
  %conv2 = zext i16 %c to i32
  %div = udiv i32 %mul, %conv2
  %retval.06 = tail call addrspace(3) i32 @llvm.umin.i32(i32 %div, i32 65535)
  %retval.0 = trunc nuw i32 %retval.06 to i16
  ret i16 %retval.0
}
declare i32 @llvm.umin.i32(i32, i32) addrspace(3)
