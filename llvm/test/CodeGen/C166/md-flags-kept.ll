; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A DIVLU whose high word is the remainder the DIVU before it left in MDH
; loads only MDL. And moves between the OR that set Z and the branch on
; its result go onto the edge that needs them, so no CMP.

; CHECK-LABEL: _div32:
; CHECK:      DIVU R14
; CHECK:      MOV MDL, R12
; CHECK-NOT:  MOV MDH
; CHECK:      DIVLU R14

; CHECK-LABEL: _nz:
; CHECK:      OR R12, R13
; CHECK-NOT:  CMP
; CHECK:      JMP cc_NE,
define i32 @div32(i32 noundef %n, i16 noundef %d) addrspace(3) {
entry:
  %shr = lshr i32 %n, 16
  %conv = trunc nuw i32 %shr to i16
  %div = udiv i16 %conv, %d
  %rem = urem i16 %conv, %d
  %conv2 = zext i16 %rem to i32
  %shl = shl nuw i32 %conv2, 16
  %conv3 = and i32 %n, 65535
  %or = or disjoint i32 %shl, %conv3
  %conv4 = zext i16 %div to i32
  %shl5 = shl nuw i32 %conv4, 16
  %conv.i = zext i16 %d to i32
  %div.i = udiv i32 %or, %conv.i
  %cmp.i = icmp ult i32 %div.i, 65536
  tail call addrspace(3) void @llvm.assume(i1 %cmp.i)
  %or7 = or disjoint i32 %shl5, %div.i
  ret i32 %or7
}
define noundef i32 @nz(i16 noundef %a, i16 noundef %b, i32 noundef %x) addrspace(3) {
entry:
  %or = or i16 %b, %a
  %tobool.not = icmp eq i16 %or, 0
  %cond = select i1 %tobool.not, i32 -1, i32 %x
  ret i32 %cond
}
declare void @llvm.assume(i1 noundef) addrspace(3)
