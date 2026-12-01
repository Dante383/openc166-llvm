; RUN: llc -mtriple=c166 < %s | FileCheck %s

; An unsigned compare as 0 or 1 is the carry of the CMP: MOV r, #0 / CMP
; / ADDC r, #0 (a < b) or SUBC r, #0FFFFH (a >= b), no branch.

; CHECK-LABEL: _lt:
; CHECK:      MOV R4, #0
; CHECK-NEXT: CMP R12, R13
; CHECK-NEXT: ADDC R4, #0
; CHECK-LABEL: _ge:
; CHECK:      CMP R12, R13
; CHECK-NEXT: SUBC R4, #65535
; CHECK-LABEL: _gtk:
; CHECK:      CMP R12, #101
; CHECK-NEXT: SUBC R4, #65535
; CHECK-LABEL: _lek:
; CHECK:      CMP R12, #101
; CHECK-NEXT: ADDC R4, #0
define range(i16 0, 2) i16 @lt(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %cmp = icmp ult i16 %a, %b
  %conv = zext i1 %cmp to i16
  ret i16 %conv
}
define range(i16 0, 2) i16 @ge(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %cmp = icmp uge i16 %a, %b
  %conv = zext i1 %cmp to i16
  ret i16 %conv
}
define range(i16 0, 2) i16 @gtk(i16 noundef %a) addrspace(3) {
entry:
  %cmp = icmp ugt i16 %a, 100
  %conv = zext i1 %cmp to i16
  ret i16 %conv
}
define range(i16 0, 2) i16 @lek(i16 noundef %a) addrspace(3) {
entry:
  %cmp = icmp ult i16 %a, 101
  %conv = zext i1 %cmp to i16
  ret i16 %conv
}
