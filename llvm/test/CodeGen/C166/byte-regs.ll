; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Only R0-R7 have byte halves, and R6/R7 are callee-saved. A word value
; that lives across the function (n, stored as a byte only at the end)
; moves out of R1-R5 rather than the byte loads taking R6, which would have
; to be saved and restored.

; CHECK-LABEL: _bx:
; CHECK-NOT:  R6
; CHECK-NOT:  R7
; CHECK:      DIVLU
; CHECK-NOT:  R6
; CHECK:      RETS
define void @bx(i16 noundef %off, i16 noundef %pag, i16 noundef %x) addrspace(3) {
entry:
  %shr = lshr i16 %pag, 2
  %conv = zext nneg i16 %shr to i32
  %shl = shl nuw nsw i32 %conv, 16
  %and = shl i16 %pag, 14
  %and2 = and i16 %off, 16383
  %or = or disjoint i16 %and, %and2
  %conv3 = zext i16 %or to i32
  %or4 = or disjoint i32 %shl, %conv3
  %0 = inttoptr i32 %or4 to ptr addrspace(1)
  %1 = load i8, ptr addrspace(1) %0, align 1
  %conv5 = zext i8 %1 to i16
  %add = add i16 %off, 1
  %add6 = add i16 %off, %conv5
  %and7 = and i16 %x, 255
  %and13 = and i16 %add6, 16383
  %or14 = or disjoint i16 %and13, %and
  %conv15 = zext i16 %or14 to i32
  %or16 = or disjoint i32 %shl, %conv15
  %2 = inttoptr i32 %or16 to ptr addrspace(1)
  %3 = load i8, ptr addrspace(1) %2, align 1
  %conv17 = zext i8 %3 to i16
  %cmp = icmp samesign ult i16 %and7, %conv17
  br i1 %cmp, label %if.then, label %out
if.then:                                          ; preds = %entry
  %and24 = and i16 %add, 16383
  %or25 = or disjoint i16 %and, %and24
  %conv26 = zext i16 %or25 to i32
  %or27 = or disjoint i32 %shl, %conv26
  %4 = inttoptr i32 %or27 to ptr addrspace(1)
  %5 = load i8, ptr addrspace(1) %4, align 1
  %conv28 = zext i8 %5 to i16
  %cmp29.not = icmp samesign ugt i16 %and7, %conv28
  br i1 %cmp29.not, label %do.body, label %out
do.body:                                          ; preds = %if.then, %do.body
  %p.0 = phi i16 [ %sub, %do.body ], [ %add6, %if.then ]
  %sub = add i16 %p.0, -1
  %and37 = and i16 %sub, 16383
  %or38 = or disjoint i16 %and37, %and
  %conv39 = zext i16 %or38 to i32
  %or40 = or disjoint i32 %shl, %conv39
  %6 = inttoptr i32 %or40 to ptr addrspace(1)
  %7 = load i8, ptr addrspace(1) %6, align 1
  %conv41 = zext i8 %7 to i16
  %cmp42 = icmp samesign ult i16 %and7, %conv41
  br i1 %cmp42, label %do.body, label %do.end
do.end:                                           ; preds = %do.body
  %cmp44.not = icmp eq i16 %and7, %conv41
  br i1 %cmp44.not, label %out, label %if.then46
if.then46:                                        ; preds = %do.end
  %sub47 = sub nsw i16 %and7, %conv41
  %conv48 = zext i16 %sub47 to i32
  %shl49 = shl nuw i32 %conv48, 16
  %and56 = and i16 %p.0, 16383
  %or57 = or disjoint i16 %and56, %and
  %conv58 = zext i16 %or57 to i32
  %or59 = or disjoint i32 %shl, %conv58
  %8 = inttoptr i32 %or59 to ptr addrspace(1)
  %9 = load i8, ptr addrspace(1) %8, align 1
  %conv60 = zext i8 %9 to i16
  %sub61 = sub nsw i16 %conv60, %conv41
  %conv.i = zext i16 %sub61 to i32
  %div.i = udiv i32 %shl49, %conv.i
  %cmp.i = icmp ult i32 %div.i, 65536
  tail call addrspace(3) void @llvm.assume(i1 %cmp.i)
  %conv2.i = trunc nuw i32 %div.i to i16
  br label %out
out:                                              ; preds = %if.then, %entry, %if.then46, %do.end
  %p.1 = phi i16 [ %add6, %entry ], [ %sub, %if.then46 ], [ %sub, %do.end ], [ %add, %if.then ]
  %f.0 = phi i16 [ 0, %entry ], [ %conv2.i, %if.then46 ], [ 0, %do.end ], [ 0, %if.then ]
  %sub64 = sub i16 %p.1, %add
  %conv65 = trunc i16 %sub64 to i8
  store i8 %conv65, ptr inttoptr (i16 -2793 to ptr), align 1
  store i8 %1, ptr inttoptr (i16 -2792 to ptr), align 8
  store i16 %f.0, ptr inttoptr (i16 -1856 to ptr), align 64
  ret void
}
declare void @llvm.assume(i1 noundef) addrspace(3)
