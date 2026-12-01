; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A word read for a bit test becomes JB on the word's bit even with an
; ordinary load between; not past a volatile read, whose order with the
; first is kept.

; CHECK-LABEL: _h:
; CHECK:      MOV R{{[0-9]+}}, NOF _lim
; CHECK-NEXT: JB 0FD28H.15,
; CHECK-LABEL: _k:
; CHECK:      MOV [[W:R[0-9]+]], 0FD28H
; CHECK-NEXT: MOV R{{[0-9]+}}, 0FD2AH
; CHECK-NEXT: JB [[W]].15,
@lim = global i16 0, align 2
@out = global i16 0, align 2
define void @h(i16 noundef %x) addrspace(3) {
entry:
  %0 = load volatile i16, ptr inttoptr (i16 -728 to ptr), align 8
  %1 = load i16, ptr @lim, align 2
  %tobool.not = icmp sgt i16 %0, -1
  br i1 %tobool.not, label %if.else, label %if.then
if.then:                                          ; preds = %entry
  %call = tail call addrspace(3) i16 @sub(i16 noundef %1, i16 noundef %x)
  %cmp = icmp ult i16 %x, %call
  br i1 %cmp, label %if.end5.sink.split, label %if.end5
if.else:                                          ; preds = %entry
  %cmp2 = icmp ugt i16 %x, %1
  br i1 %cmp2, label %if.end5.sink.split, label %if.end5
if.end5.sink.split:                               ; preds = %if.else, %if.then
  %.sink = phi i16 [ 1, %if.then ], [ 2, %if.else ]
  store i16 %.sink, ptr @out, align 2
  br label %if.end5
if.end5:                                          ; preds = %if.end5.sink.split, %if.else, %if.then
  ret void
}
declare i16 @sub(i16 noundef, i16 noundef) addrspace(3)
define void @k(i16 noundef %x) addrspace(3) {
entry:
  %0 = load volatile i16, ptr inttoptr (i16 -728 to ptr), align 8
  %1 = load volatile i16, ptr inttoptr (i16 -726 to ptr), align 2
  %tobool.not = icmp sgt i16 %0, -1
  br i1 %tobool.not, label %if.else, label %if.then
if.then:                                          ; preds = %entry
  %call = tail call addrspace(3) i16 @sub(i16 noundef %1, i16 noundef %x)
  %cmp = icmp ult i16 %x, %call
  br i1 %cmp, label %if.end5.sink.split, label %if.end5
if.else:                                          ; preds = %entry
  %cmp2 = icmp ugt i16 %x, %1
  br i1 %cmp2, label %if.end5.sink.split, label %if.end5
if.end5.sink.split:                               ; preds = %if.else, %if.then
  %.sink = phi i16 [ 1, %if.then ], [ 2, %if.else ]
  store i16 %.sink, ptr @out, align 2
  br label %if.end5
if.end5:                                          ; preds = %if.end5.sink.split, %if.else, %if.then
  ret void
}
