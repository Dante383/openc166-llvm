; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A select or branch on a && b (a || b) is a jump per condition (JB/JNB on
; a bit, CMP + JMP), not the two as 0/1 values ANDed and tested again; also
; when the && is used twice and a branch has moved away from it.

; CHECK-LABEL: _lim:
; CHECK-NOT:  AND
; CHECK:      JNB R{{[0-9]+}}.12,
; CHECK:      JNB R{{[0-9]+}}.12,
; CHECK:      BSET 0FD10H.3
; CHECK:      BCLR 0FD10H.3

; CHECK-LABEL: _orsel:
; CHECK:      CMP R12, #10
; CHECK-NEXT: JMP cc_UGT,
; CHECK:      CMP R13, #3
; CHECK-NEXT: JMP cc_EQ,
@sub = global i16 0, align 2
@req = global i16 0, align 2
define void @lim(i16 noundef %t) addrspace(3) {
entry:
  %0 = load volatile i16, ptr inttoptr (i16 -724 to ptr), align 4
  %and = and i16 %0, 4096
  %tobool = icmp ne i16 %and, 0
  %1 = load i16, ptr @sub, align 2
  %cmp = icmp ult i16 %t, %1
  %2 = select i1 %tobool, i1 %cmp, i1 false
  %cond = select i1 %2, i16 %t, i16 %1
  store i16 %cond, ptr @req, align 2
  %3 = load volatile i16, ptr inttoptr (i16 -752 to ptr), align 16
  %and3 = and i16 %3, -9
  %masksel = select i1 %2, i16 8, i16 0
  %and3.sink = or disjoint i16 %and3, %masksel
  store volatile i16 %and3.sink, ptr inttoptr (i16 -752 to ptr), align 16
  ret void
}
define noundef i16 @orsel(i16 noundef %a, i16 noundef %b, i16 noundef %x, i16 noundef %y) addrspace(3) {
entry:
  %cmp = icmp ugt i16 %a, 10
  %cmp1 = icmp eq i16 %b, 3
  %or.cond = or i1 %cmp, %cmp1
  %cond = select i1 %or.cond, i16 %x, i16 %y
  ret i16 %cond
}
