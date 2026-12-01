; RUN: llc -mtriple=c166 < %s | FileCheck %s

; One EXTP covers two reads of the same page with register-only
; instructions between, within its four instructions.

; CHECK-LABEL: _d8:
; CHECK:      EXTP R12, #4
; CHECK-NEXT: MOVB RL4, [R13]
; CHECK-NEXT: MOVBZ R4, RL4
; CHECK-NEXT: SUB R14, R4
; CHECK-NEXT: MOVB RL5, [R13+#1]
; CHECK-NOT:  EXTP

; CHECK-LABEL: _d16:
; CHECK:      EXTP R12, #3
; CHECK-NEXT: MOV R4, [R13]
; CHECK-NEXT: SUB R14, R4
; CHECK-NEXT: MOV R5, [R13+#2]
; CHECK-NOT:  EXTP
define i16 @d8(i16 noundef %pag, i16 noundef %p, i16 noundef %x) addrspace(3) {
entry:
  %shr = lshr i16 %pag, 2
  %conv = zext nneg i16 %shr to i32
  %shl = shl nuw nsw i32 %conv, 16
  %and = shl i16 %pag, 14
  %and2 = and i16 %p, 16383
  %or = or disjoint i16 %and2, %and
  %conv3 = zext i16 %or to i32
  %or4 = or disjoint i32 %shl, %conv3
  %0 = inttoptr i32 %or4 to ptr addrspace(1)
  %1 = load i8, ptr addrspace(1) %0, align 1
  %conv5 = zext i8 %1 to i16
  %sub = sub i16 %x, %conv5
  %add = add i16 %p, 1
  %and11 = and i16 %add, 16383
  %or12 = or disjoint i16 %and11, %and
  %conv13 = zext i16 %or12 to i32
  %or14 = or disjoint i32 %shl, %conv13
  %2 = inttoptr i32 %or14 to ptr addrspace(1)
  %3 = load i8, ptr addrspace(1) %2, align 1
  %conv15 = zext i8 %3 to i16
  %sub16 = sub nsw i16 %conv15, %conv5
  %mul = mul i16 %sub16, %sub
  ret i16 %mul
}
define i16 @d16(i16 noundef %pag, i16 noundef %p, i16 noundef %x) addrspace(3) {
entry:
  %shr = lshr i16 %pag, 2
  %conv = zext nneg i16 %shr to i32
  %shl = shl nuw nsw i32 %conv, 16
  %and = shl i16 %pag, 14
  %and2 = and i16 %p, 16383
  %or = or disjoint i16 %and2, %and
  %conv3 = zext i16 %or to i32
  %or4 = or disjoint i32 %shl, %conv3
  %0 = inttoptr i32 %or4 to ptr addrspace(1)
  %1 = load i16, ptr addrspace(1) %0, align 2
  %sub = sub i16 %x, %1
  %add = add i16 %p, 2
  %and10 = and i16 %add, 16383
  %or11 = or disjoint i16 %and10, %and
  %conv12 = zext i16 %or11 to i32
  %or13 = or disjoint i32 %shl, %conv12
  %2 = inttoptr i32 %or13 to ptr addrspace(1)
  %3 = load i16, ptr addrspace(1) %2, align 2
  %sub14 = sub i16 %3, %1
  %mul = mul i16 %sub14, %sub
  ret i16 %mul
}
