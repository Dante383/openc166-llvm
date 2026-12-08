; RUN: llc -mtriple=c166 -O2 < %s | FileCheck %s

; The firmware's Get_Word_2D_Table_DWord_YWord: an axis search loop, then
; t->data read. Folding that read into ADD Rd, [Rw] held t in R1-R3 across
; the loop, whose own pointers fill them: t was spilled and reloaded
; (compiler issue 22). It stays in another register now.

target datalayout = "e-m:o-P3-p:16:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-p5:32:16:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

; CHECK-LABEL: rd2d:
; CHECK-NOT:   Spill
; CHECK-NOT:   Reload
; CHECK:       RETS
define dso_local i16 @rd2d(ptr nofree noundef readonly captures(none) %t, i16 noundef %x) local_unnamed_addr addrspace(3) {
entry:
  %axis_pag.i = getelementptr inbounds nuw i8, ptr %t, i16 6
  %0 = load i16, ptr %axis_pag.i, align 2
  %axis.i = getelementptr inbounds nuw i8, ptr %t, i16 4
  %1 = load i16, ptr %axis.i, align 2
  %add.i1 = add i16 %1, 2
  %shr6.i22 = lshr i16 %0, 2
  %conv7.i23 = zext nneg i16 %shr6.i22 to i32
  %shl8.i24 = shl nuw nsw i32 %conv7.i23, 16
  %and9.i25 = shl i16 %0, 14
  %and11.i26 = and i16 %1, 16383
  %or12.i27 = or disjoint i16 %and11.i26, %and9.i25
  %conv13.i28 = zext i16 %or12.i27 to i32
  %or14.i29 = or disjoint i32 %shl8.i24, %conv13.i28
  %2 = inttoptr i32 %or14.i29 to ptr addrspace(1)
  %3 = load i16, ptr addrspace(1) %2, align 2
  %mul.i = shl i16 %3, 1
  %add1.i = add i16 %mul.i, %1
  %and11.i17 = and i16 %add1.i, 16383
  %or12.i18 = or disjoint i16 %and11.i17, %and9.i25
  %conv13.i19 = zext i16 %or12.i18 to i32
  %or14.i20 = or disjoint i32 %shl8.i24, %conv13.i19
  %4 = inttoptr i32 %or14.i20 to ptr addrspace(1)
  %5 = load i16, ptr addrspace(1) %4, align 2
  %cmp.i = icmp ult i16 %x, %5
  br i1 %cmp.i, label %if.then4.i, label %if.end11.i

if.then4.i:                                       ; preds = %entry
  %and11.i8 = and i16 %add.i1, 16383
  %or12.i9 = or disjoint i16 %and11.i8, %and9.i25
  %conv13.i10 = zext i16 %or12.i9 to i32
  %or14.i11 = or disjoint i32 %shl8.i24, %conv13.i10
  %6 = inttoptr i32 %or14.i11 to ptr addrspace(1)
  %7 = load i16, ptr addrspace(1) %6, align 2
  %cmp6.not.i = icmp ugt i16 %x, %7
  br i1 %cmp6.not.i, label %do.body.i, label %ip_seek.exit

do.body.i:                                        ; preds = %if.then4.i, %do.body.i
  %p.0.i = phi i16 [ %sub.i, %do.body.i ], [ %add1.i, %if.then4.i ]
  %sub.i = add i16 %p.0.i, -2
  %and11.i = and i16 %sub.i, 16383
  %or12.i = or disjoint i16 %and11.i, %and9.i25
  %conv13.i = zext i16 %or12.i to i32
  %or14.i = or disjoint i32 %shl8.i24, %conv13.i
  %8 = inttoptr i32 %or14.i to ptr addrspace(1)
  %9 = load i16, ptr addrspace(1) %8, align 2
  %cmp10.i = icmp ult i16 %x, %9
  br i1 %cmp10.i, label %do.body.i, label %if.end11.i

if.end11.i:                                       ; preds = %do.body.i, %entry
  %p.1.i = phi i16 [ %add1.i, %entry ], [ %sub.i, %do.body.i ]
  %sub12.i = sub i16 %p.1.i, %add.i1
  br label %ip_seek.exit

ip_seek.exit:                                     ; preds = %if.then4.i, %if.end11.i
  %retval.0.i = phi i16 [ %sub12.i, %if.end11.i ], [ 0, %if.then4.i ]
  %data_pag.i = getelementptr inbounds nuw i8, ptr %t, i16 2
  %10 = load i16, ptr %data_pag.i, align 2
  %11 = load i16, ptr %t, align 2
  %add.i = add i16 %11, %retval.0.i
  %shr6.i31 = lshr i16 %10, 2
  %conv7.i32 = zext nneg i16 %shr6.i31 to i32
  %shl8.i33 = shl nuw nsw i32 %conv7.i32, 16
  %and9.i34 = shl i16 %10, 14
  %and11.i35 = and i16 %add.i, 16383
  %or12.i36 = or disjoint i16 %and11.i35, %and9.i34
  %conv13.i37 = zext i16 %or12.i36 to i32
  %or14.i38 = or disjoint i32 %shl8.i33, %conv13.i37
  %12 = inttoptr i32 %or14.i38 to ptr addrspace(1)
  %13 = load i16, ptr addrspace(1) %12, align 2
  ret i16 %13
}
