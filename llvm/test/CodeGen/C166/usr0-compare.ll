; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A _Bool result that is an unsigned compare: the CMP's carry goes to USR0
; (BMOV USR0, C; BMOVN for the opposite).

; CHECK-LABEL: _blt:
; CHECK:      CMP R12, R13
; CHECK-NEXT: BMOV USR0, C
; CHECK-NEXT: RET
; CHECK-LABEL: _bge:
; CHECK:      CMP R12, R13
; CHECK-NEXT: BMOVN USR0, C
; CHECK-LABEL: _bgtk:
; CHECK:      CMP R12, #101
; CHECK-NEXT: BMOVN USR0, C
define noundef zeroext i1 @blt(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %cmp = icmp ult i16 %a, %b
  ret i1 %cmp
}
define noundef zeroext i1 @bge(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %cmp = icmp uge i16 %a, %b
  ret i1 %cmp
}
define noundef zeroext i1 @bgtk(i16 noundef %a) addrspace(3) {
entry:
  %cmp = icmp ugt i16 %a, 100
  ret i1 %cmp
}
