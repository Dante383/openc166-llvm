; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A select's constant between the load that set Z and the branch on the
; loaded value goes onto the path that needs it (here into a block before
; a lone return), so the branch takes the load's flags: no CMP.

; CHECK-LABEL: _f:
; CHECK:      MOVBZ R5, NOF _v
; CHECK-NEXT: JMP cc_NE,
; CHECK-NOT:  CMP
; CHECK:      ENDP
@v = global i8 0, align 1
define i16 @f(i16 noundef %x) addrspace(3) {
entry:
  %0 = load i8, ptr @v, align 1
  %tobool.not = icmp eq i8 %0, 0
  %cond = select i1 %tobool.not, i16 64, i16 %x
  ret i16 %cond
}
define noundef range(i16 7, 10) i16 @g(i16 noundef %x) addrspace(3) {
entry:
  %tobool.not = icmp eq i16 %x, 0
  %cond = select i1 %tobool.not, i16 9, i16 7
  ret i16 %cond
}
