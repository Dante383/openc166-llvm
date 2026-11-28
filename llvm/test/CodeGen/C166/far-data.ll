; RUN: llc -mtriple=c166 -target-abi=medium < %s | FileCheck %s
; RUN: sed -e 's/P4-A4/P3-A4/' -e 's/addrspace(4) {/addrspace(3) {/' \
; RUN:     -e 's/@use(ptr) addrspace(4)/@use(ptr) addrspace(3)/' \
; RUN:     -e 's/call addrspace(4)/call addrspace(3)/' %s \
; RUN:   | llc -mtriple=c166 -target-abi=large | FileCheck --check-prefix=LARGE %s

; The medium and large memory models: data is far. Unqualified pointers are
; 32-bit (segment offset, segment) and variables go into the huge sections;
; address space 4 is near (the stack, _system data). Medium's functions are
; near, large's far.

target datalayout = "e-m:o-P4-A4-p:32:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

@g = global i16 5, align 2
@sys = addrspace(4) global i16 0, align 2
@rom = constant { i16, [6 x i8] } { i16 1, [6 x i8] zeroinitializer }, align 2
@spaces = constant [8 x i8] c"        ", align 1

declare void @use(ptr) addrspace(4)

; CHECK-LABEL: _load_global:
; CHECK: EXTS #SEG _g, #1
; CHECK-NEXT: MOV R4, SOF _g
; CHECK-NEXT: ADD R4, SOF _sys
; CHECK-NEXT: RET
; LARGE-LABEL: _load_global?F PROC FAR
; LARGE: RETS
define i16 @load_global() addrspace(4) {
  %v = load i16, ptr @g, align 2
  %w = load i16, ptr addrspace(4) @sys, align 2
  %s = add i16 %v, %w
  ret i16 %s
}

; Pointer plus a constant: ADD and ADDC with immediates.
; CHECK-LABEL: _plus8:
; CHECK: ADD R4, #8
; CHECK-NEXT: ADDC R5, #0
define ptr @plus8(ptr %p) addrspace(4) {
  %q = getelementptr inbounds i8, ptr %p, i32 8
  ret ptr %q
}

; A local whose address is passed on is made far through its DPP (at
; 0FE00H + 2n); reading it afterwards stays near.
; CHECK-LABEL: _local:
; CHECK: SHR R4, #13
; CHECK-NEXT: AND R4, #6
; CHECK-NEXT: MOV R13, [R4+#65024]
; CHECK: CALL _use
; CHECK-NEXT: MOV R4, [R0+#2]
; LARGE-LABEL: _local?F PROC FAR
; LARGE: CALLS SEG _use, SOF _use
define i16 @local() addrspace(4) {
  %a = alloca [2 x i16], align 2, addrspace(4)
  %c = addrspacecast ptr addrspace(4) %a to ptr
  call addrspace(4) void @use(ptr %c)
  %q = getelementptr inbounds i8, ptr %c, i32 2
  %v = load i16, ptr %q, align 2
  ret i16 %v
}

; CHECK: C166_HDATA SECTION HDATA WORD PUBLIC 'CHUGE'
; CHECK: _g:
; CHECK-NEXT: DSB 2
; CHECK: C166_HDATA_INIT SECTION HCONST WORD PUBLIC 'CHUGEROM'
; CHECK: DW 5
; CHECK: C166_BSS SECTION DATA WORD PUBLIC 'CNEAR'
; CHECK: _sys:
; Zeros in ROM are bytes: DSB would only reserve the space.
; CHECK: _HC SECTION HCONST WORD PUBLIC 'CHUGEROM'
; CHECK: _rom:
; CHECK-NEXT: DW 1
; CHECK-NEXT: DB 0,0,0,0,0,0
; ... and so is a run of any other byte.
; CHECK: _spaces:
; CHECK-NEXT: DB 32,32,32,32,32,32,32,32
