; RUN: llc -mtriple=c166 < %s | FileCheck %s

; p / c under a branch on c > p >> 16 (the high word below the divisor):
; the quotient fits 16 bits, so one DIVLU, and MDH:MDL still hold the
; product the branch looked at (no MOV MDL/MDH before the DIVLU).

; CHECK-LABEL: _muldiv:
; CHECK:      MULU R13, R12
; CHECK:      CMP R14,
; CHECK-NEXT: JMP cc_ULE,
; CHECK-NOT:  MDL
; CHECK:      DIVLU R14
; CHECK-NEXT: MOV R4, MDL
; CHECK-NOT:  CALL
define i16 @muldiv(i16 noundef %a, i16 noundef %b, i16 noundef %c) addrspace(3) {
entry:
  %conv = zext i16 %a to i32
  %conv1 = zext i16 %b to i32
  %mul = mul nuw i32 %conv1, %conv
  %shr = lshr i32 %mul, 16
  %conv2 = trunc nuw i32 %shr to i16
  %cmp = icmp ugt i16 %c, %conv2
  br i1 %cmp, label %if.then, label %cleanup
if.then:                                          ; preds = %entry
  %conv4 = zext i16 %c to i32
  %div = udiv i32 %mul, %conv4
  %conv5 = trunc i32 %div to i16
  br label %cleanup
cleanup:                                          ; preds = %entry, %if.then
  %retval.0 = phi i16 [ %conv5, %if.then ], [ -1, %entry ]
  ret i16 %retval.0
}
