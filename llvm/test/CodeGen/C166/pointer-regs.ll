; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Only R1-R3 can be the pointer of a memory operand (CMP R13, [R1]). A
; table read with a search: the axis start and the search pointer are such
; pointers, while the descriptor's fields (the pages, the data offset) are
; not, and go to R10-R15 rather than taking R1-R3, so nothing is spilled.

; CHECK-LABEL: _rd:
; CHECK-NOT:  R0
; CHECK:      CMP R13, [R{{[1-3]}}]
; CHECK-NOT:  R0
; CHECK:      RETS
define i16 @rd(ptr nofree noundef readonly captures(none) %t, i16 noundef %x) addrspace(3) {
entry:
  %data_pag = getelementptr inbounds nuw i8, ptr %t, i16 2
  %0 = load i16, ptr %data_pag, align 2
  %1 = load i16, ptr %t, align 2
  %axis_pag = getelementptr inbounds nuw i8, ptr %t, i16 6
  %2 = load i16, ptr %axis_pag, align 2
  %axis = getelementptr inbounds nuw i8, ptr %t, i16 4
  %3 = load i16, ptr %axis, align 2
  %add.i = add i16 %3, 2
  %shr6.i50.i = lshr i16 %2, 2
  %conv7.i51.i = zext nneg i16 %shr6.i50.i to i32
  %shl8.i52.i = shl nuw nsw i32 %conv7.i51.i, 16
  %and9.i53.i = shl i16 %2, 14
  %and11.i54.i = and i16 %3, 16383
  %or12.i55.i = or disjoint i16 %and11.i54.i, %and9.i53.i
  %conv13.i56.i = zext i16 %or12.i55.i to i32
  %or14.i57.i = or disjoint i32 %shl8.i52.i, %conv13.i56.i
  %4 = inttoptr i32 %or14.i57.i to ptr addrspace(1)
  %5 = load i16, ptr addrspace(1) %4, align 2
  %mul.i = shl i16 %5, 1
  %add1.i = add i16 %mul.i, %3
  %and11.i46.i = and i16 %add1.i, 16383
  %or12.i47.i = or disjoint i16 %and11.i46.i, %and9.i53.i
  %conv13.i48.i = zext i16 %or12.i47.i to i32
  %or14.i49.i = or disjoint i32 %shl8.i52.i, %conv13.i48.i
  %6 = inttoptr i32 %or14.i49.i to ptr addrspace(1)
  %7 = load i16, ptr addrspace(1) %6, align 2
  %cmp.i = icmp ult i16 %x, %7
  br i1 %cmp.i, label %if.then4.i, label %if.end11.i
if.then4.i:                                       ; preds = %entry
  %and11.i38.i = and i16 %add.i, 16383
  %or12.i39.i = or disjoint i16 %and11.i38.i, %and9.i53.i
  %conv13.i40.i = zext i16 %or12.i39.i to i32
  %or14.i41.i = or disjoint i32 %shl8.i52.i, %conv13.i40.i
  %8 = inttoptr i32 %or14.i41.i to ptr addrspace(1)
  %9 = load i16, ptr addrspace(1) %8, align 2
  %cmp6.not.i = icmp ugt i16 %x, %9
  br i1 %cmp6.not.i, label %do.body.i, label %ip_seek.exit
do.body.i:                                        ; preds = %if.then4.i, %do.body.i
  %p.0.i = phi i16 [ %sub.i, %do.body.i ], [ %add1.i, %if.then4.i ]
  %sub.i = add i16 %p.0.i, -2
  %and11.i.i = and i16 %sub.i, 16383
  %or12.i.i = or disjoint i16 %and11.i.i, %and9.i53.i
  %conv13.i.i = zext i16 %or12.i.i to i32
  %or14.i.i = or disjoint i32 %shl8.i52.i, %conv13.i.i
  %10 = inttoptr i32 %or14.i.i to ptr addrspace(1)
  %11 = load i16, ptr addrspace(1) %10, align 2
  %cmp10.i = icmp ult i16 %x, %11
  br i1 %cmp10.i, label %do.body.i, label %if.end11.i
if.end11.i:                                       ; preds = %do.body.i, %entry
  %p.1.i = phi i16 [ %add1.i, %entry ], [ %sub.i, %do.body.i ]
  %sub12.i = sub i16 %p.1.i, %add.i
  br label %ip_seek.exit
ip_seek.exit:                                     ; preds = %if.then4.i, %if.end11.i
  %retval.0.i = phi i16 [ %sub12.i, %if.end11.i ], [ 0, %if.then4.i ]
  %add = add i16 %retval.0.i, %1
  %shr6.i = lshr i16 %0, 2
  %conv7.i = zext nneg i16 %shr6.i to i32
  %shl8.i = shl nuw nsw i32 %conv7.i, 16
  %and9.i = shl i16 %0, 14
  %and11.i = and i16 %add, 16383
  %or12.i = or disjoint i16 %and11.i, %and9.i
  %conv13.i = zext i16 %or12.i to i32
  %or14.i = or disjoint i32 %shl8.i, %conv13.i
  %12 = inttoptr i32 %or14.i to ptr addrspace(1)
  %13 = load i16, ptr addrspace(1) %12, align 2
  ret i16 %13
}
