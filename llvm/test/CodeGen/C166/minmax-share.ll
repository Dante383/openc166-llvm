; RUN: llc -mtriple=c166 < %s | FileCheck %s

; if (x >= max) { max = x; best = q; }: InstCombine makes the max a umax
; (x > max), the index a select on x >= max. A min/max compares non-strict
; (equal values give the same either way), and a select on the opposite
; condition joins the other's diamond: one CMP, one jump in the loop.

; CHECK-LABEL: _argmax:
; CHECK:      CMP R{{[0-9]+}}, R
; CHECK-NOT:  {{CMP R[0-9]+, R}}
; CHECK:      RETS

define range(i16 -16384, 16384) i16 @argmax(ptr noundef %p, i16 noundef %n) addrspace(3) {
entry:
  br label %do.body
do.body:                                          ; preds = %do.body, %entry
  %n.addr.0 = phi i16 [ %n, %entry ], [ %dec, %do.body ]
  %q.0 = phi ptr [ %p, %entry ], [ %incdec.ptr, %do.body ]
  %best.0 = phi ptr [ %p, %entry ], [ %spec.select, %do.body ]
  %max.0 = phi i16 [ 0, %entry ], [ %spec.select6, %do.body ]
  %0 = load i16, ptr %q.0, align 2
  %cmp.not = icmp ult i16 %0, %max.0
  %spec.select = select i1 %cmp.not, ptr %best.0, ptr %q.0
  %spec.select6 = tail call addrspace(3) i16 @llvm.umax.i16(i16 %0, i16 %max.0)
  %incdec.ptr = getelementptr inbounds nuw i8, ptr %q.0, i16 2
  %dec = add i16 %n.addr.0, -1
  %tobool.not = icmp eq i16 %dec, 0
  br i1 %tobool.not, label %do.end, label %do.body
do.end:                                           ; preds = %do.body
  %sub.ptr.lhs.cast = ptrtoint ptr %spec.select to i16
  %sub.ptr.rhs.cast = ptrtoint ptr %p to i16
  %sub.ptr.sub = sub i16 %sub.ptr.lhs.cast, %sub.ptr.rhs.cast
  %sub.ptr.div = ashr exact i16 %sub.ptr.sub, 1
  ret i16 %sub.ptr.div
}
declare i16 @llvm.umax.i16(i16, i16) addrspace(3)
