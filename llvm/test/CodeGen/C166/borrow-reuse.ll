; RUN: llc -mtriple=c166 < %s | FileCheck %s

; a < b after r = a - b, with a bit jump on r and moves between: the SUB's
; borrow, no CMP on either side.

; CHECK-LABEL: _ssub:
; CHECK:      SUB R4, R13
; CHECK-NOT:  CMP
; CHECK:      ENDP
define noundef i16 @ssub(i16 noundef %a, i16 noundef %b) addrspace(3) {
entry:
  %sub = sub i16 %a, %b
  %cmp = icmp ult i16 %a, %b
  %cond = select i1 %cmp, i16 %sub, i16 32767
  %cond5 = select i1 %cmp, i16 -32768, i16 %sub
  %tobool.not12 = icmp slt i16 %sub, 0
  %retval.0 = select i1 %tobool.not12, i16 %cond, i16 %cond5
  ret i16 %retval.0
}
