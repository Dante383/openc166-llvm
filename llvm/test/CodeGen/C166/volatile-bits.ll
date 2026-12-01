; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Flag words are shared with interrupts: a bit set or cleared by a
; condition, merged by the optimiser into one read-modify-write (a select of
; the mask, or a PHI of the address in a join), goes back onto each path,
; where it is one BSET/BCLR.

; if (f) flags |= 4; else flags &= ~4;
; CHECK-LABEL: _setbit:
; CHECK:      BSET 0FD3AH.2
; CHECK-NEXT: RETS
; CHECK:      BCLR 0FD3AH.2
; CHECK-NEXT: RETS

; if (x) { a |= 32; return; } if (y) b |= 32;
; CHECK-LABEL: _f:
; CHECK:      BSET 0FD46H.5
; CHECK:      BSET 0FD48H.5
; CHECK-NOT:  [R

; if (x) a |= 32; else b |= 32;
; CHECK-LABEL: _g:
; CHECK:      BSET 0FD46H.5
; CHECK:      BSET 0FD48H.5

; CHECK-LABEL: _h:
; CHECK:      BCLR 0FD46H.5
; CHECK:      BCLR 0FD48H.5

; The read above the second branch, the write in the join.
; CHECK-LABEL: _k:
; CHECK:      BSET 0FD3AH.2
; CHECK:      BCLR 0FD3AH.2
; CHECK:      BSET 0FD3AH.3
; CHECK-NOT:  MOV
; CHECK:      ENDP
define void @setbit(i8 noundef zeroext %f) addrspace(3) {
entry:
  %tobool.not = icmp eq i8 %f, 0
  %0 = load volatile i16, ptr inttoptr (i16 -710 to ptr), align 2
  %and = and i16 %0, -5
  %masksel = select i1 %tobool.not, i16 0, i16 4
  %and.sink = or disjoint i16 %and, %masksel
  store volatile i16 %and.sink, ptr inttoptr (i16 -710 to ptr), align 2
  ret void
}
define void @f(i16 noundef %x, i16 noundef %y) addrspace(3) {
entry:
  %tobool.not = icmp eq i16 %x, 0
  br i1 %tobool.not, label %if.end, label %if.end4.sink.split
if.end:                                           ; preds = %entry
  %tobool1.not = icmp eq i16 %y, 0
  br i1 %tobool1.not, label %if.end4, label %if.end4.sink.split
if.end4.sink.split:                               ; preds = %if.end, %entry
  %.sink6 = phi ptr [ inttoptr (i16 -698 to ptr), %entry ], [ inttoptr (i16 -696 to ptr), %if.end ]
  %0 = load volatile i16, ptr %.sink6, align 2
  %or = or i16 %0, 32
  store volatile i16 %or, ptr %.sink6, align 2
  br label %if.end4
if.end4:                                          ; preds = %if.end4.sink.split, %if.end
  ret void
}
define void @g(i16 noundef %x) addrspace(3) {
entry:
  %tobool.not = icmp eq i16 %x, 0
  %. = select i1 %tobool.not, ptr inttoptr (i16 -696 to ptr), ptr inttoptr (i16 -698 to ptr)
  %0 = load volatile i16, ptr %., align 2
  %or1 = or i16 %0, 32
  store volatile i16 %or1, ptr %., align 2
  ret void
}
define void @h(i16 noundef %x) addrspace(3) {
entry:
  %tobool.not = icmp eq i16 %x, 0
  %. = select i1 %tobool.not, ptr inttoptr (i16 -696 to ptr), ptr inttoptr (i16 -698 to ptr)
  %0 = load volatile i16, ptr %., align 2
  %and1 = and i16 %0, -33
  store volatile i16 %and1, ptr %., align 2
  ret void
}
define void @k(i16 noundef %x, i16 noundef %y) addrspace(3) {
entry:
  %tobool.not = icmp eq i16 %x, 0
  br i1 %tobool.not, label %if.else, label %if.then
if.then:                                          ; preds = %entry
  %0 = load volatile i16, ptr inttoptr (i16 -710 to ptr), align 2
  %or = or i16 %0, 4
  br label %if.end5
if.else:                                          ; preds = %entry
  %tobool1.not = icmp eq i16 %y, 0
  %1 = load volatile i16, ptr inttoptr (i16 -710 to ptr), align 2
  br i1 %tobool1.not, label %if.else3, label %if.then2
if.then2:                                         ; preds = %if.else
  %and = and i16 %1, -5
  br label %if.end5
if.else3:                                         ; preds = %if.else
  %or4 = or i16 %1, 8
  br label %if.end5
if.end5:                                          ; preds = %if.then2, %if.else3, %if.then
  %and.sink = phi i16 [ %and, %if.then2 ], [ %or4, %if.else3 ], [ %or, %if.then ]
  store volatile i16 %and.sink, ptr inttoptr (i16 -710 to ptr), align 2
  ret void
}
