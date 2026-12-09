; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Issue 51: a jump to a block that only returns (RETS) was made the return
; itself before branch relaxation, after a bit test that branch relaxation
; then had to relax: JB R4.0, far / RETS cannot be analyzed, and llc
; crashed. Before branch relaxation only a lone JMP becomes the return; after
; it, the bit test is turned over a JMP to the far block.

; CHECK-LABEL: _f:
; CHECK:       [[FAR:\?LBB0_[0-9]+]]:
; CHECK-NEXT:  MOV R4, #34
; CHECK:       MOV R4, [R0+#18]
; CHECK-NEXT:  MOV R5, 0H
; CHECK-NEXT:  JNB R4.0, [[RET:\?LBB0_[0-9]+]]
; CHECK-NEXT:  JMP cc_UC, [[FAR]]
; CHECK-NEXT:  [[RET]]:
; CHECK-NEXT:  RETS

target triple = "c166"

define void @f(ptr %0, i16 %1, i16 %2, i1 %tobool.not, ptr %3, ptr %4, i8 %5, ptr %6, i1 %cmp22.not, i1 %tobool35.not, ptr %7, i1 %cmp38, i1 %cmp65, i1 %tobool43.not) addrspace(3) {
entry:
  br i1 %tobool.not, label %if.then, label %if.end

common.ret1:                                      ; preds = %if.then67, %if.else64, %if.then57, %if.else48, %if.then44, %if.then40, %if.then36, %sw.bb, %if.end27, %if.then
  ret void

if.then:                                          ; preds = %entry
  store i8 34, ptr inttoptr (i16 -6559 to ptr), align 1
  br label %common.ret1

if.end:                                           ; preds = %entry
  %cmp9 = icmp eq i8 %5, 0
  br i1 %cmp9, label %if.then11, label %if.end27

if.then11:                                        ; preds = %if.end
  %8 = load volatile i16, ptr null, align 256
  %9 = load volatile i16, ptr null, align 2
  br i1 %cmp22.not, label %if.else, label %if.then24

if.then24:                                        ; preds = %if.then11
  store i8 0, ptr %0, align 1
  br label %if.end27thread-pre-split

if.else:                                          ; preds = %if.then11
  %10 = load i32, ptr addrspace(2) null, align 2
  %11 = inttoptr i32 %10 to ptr addrspace(3)
  tail call addrspace(3) void %11()
  br label %if.end27thread-pre-split

if.end27thread-pre-split:                         ; preds = %if.else, %if.then24
  %.pr = load i8, ptr inttoptr (i16 -6832 to ptr), align 1
  br label %if.end27

if.end27:                                         ; preds = %if.end27thread-pre-split, %if.end
  %12 = phi i8 [ %.pr, %if.end27thread-pre-split ], [ 0, %if.end ]
  switch i8 %12, label %common.ret1 [
    i8 2, label %sw.bb
    i8 3, label %sw.bb50
  ]

sw.bb:                                            ; preds = %if.end27
  %call = tail call fastcc addrspace(3) i16 @allowed(i8 0)
  %tobool30.not = icmp eq i16 %call, 0
  br i1 %tobool30.not, label %common.ret1, label %if.end32

if.end32:                                         ; preds = %sw.bb
  %13 = load volatile i16, ptr null, align 256
  br i1 %tobool35.not, label %if.else48, label %if.then36

if.then36:                                        ; preds = %if.end32
  br i1 %cmp38, label %if.then40, label %common.ret1

if.then40:                                        ; preds = %if.then36
  %call411 = load volatile i16, ptr null, align 2
  br i1 %tobool43.not, label %if.then44, label %common.ret1

if.then44:                                        ; preds = %if.then40
  store i8 34, ptr inttoptr (i16 -6559 to ptr), align 1
  br label %common.ret1

if.else48:                                        ; preds = %if.end32
  store i16 0, ptr %7, align 2
  br label %common.ret1

sw.bb50:                                          ; preds = %if.end27
  %call51 = tail call fastcc addrspace(3) i16 @allowed(i8 0)
  %tobool52.not = icmp eq i16 %call51, 0
  br i1 %tobool52.not, label %if.then53, label %if.end54

if.then53:                                        ; preds = %sw.bb50
  store i8 0, ptr %6, align 1
  br label %if.end54

if.end54:                                         ; preds = %if.then53, %sw.bb50
  %call55 = tail call fastcc addrspace(3) i16 @allowed(i8 0)
  %tobool56.not = icmp eq i16 %call55, 0
  br i1 %tobool56.not, label %if.then57, label %if.else64

if.then57:                                        ; preds = %if.end54
  store i8 0, ptr %4, align 1
  br label %common.ret1

if.else64:                                        ; preds = %if.end54
  br i1 %cmp65, label %if.then67, label %common.ret1

if.then67:                                        ; preds = %if.else64
  store i8 0, ptr %3, align 1
  br label %common.ret1
}

declare fastcc i16 @allowed(i8) addrspace(3)

