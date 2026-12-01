; RUN: llc -mtriple=c166 < %s | FileCheck %s

; max(x, 0), min(x, 7FFFH) unsigned and max(x, 8000H) unsigned test x's
; sign: the MOV of x has set N, so no CMP.

; CHECK-LABEL: _Max0_S16:
; CHECK:      MOV R4, R12
; CHECK-NEXT: JMP cc_NN,
; CHECK:      MOV R4, #0

; CHECK-LABEL: _SatNeg_To_7fff:
; CHECK:      MOV R4, R12
; CHECK-NEXT: JMP cc_NN,
; CHECK:      MOV R4, #32767

; CHECK-LABEL: _umx:
; CHECK-NOT:  CMP
; CHECK:      ENDP
define noundef range(i16 0, -32768) i16 @Max0_S16(i16 noundef %a) addrspace(3) {
entry:
  %cond = tail call addrspace(3) i16 @llvm.smax.i16(i16 %a, i16 0)
  ret i16 %cond
}
define noundef range(i16 0, -32768) i16 @SatNeg_To_7fff(i16 noundef %a) addrspace(3) {
entry:
  %cond = tail call addrspace(3) i16 @llvm.umin.i16(i16 %a, i16 32767)
  ret i16 %cond
}
define noundef range(i16 -32768, 0) i16 @umx(i16 noundef %a) addrspace(3) {
entry:
  %cond = tail call addrspace(3) i16 @llvm.umax.i16(i16 %a, i16 -32768)
  ret i16 %cond
}
define noundef range(i16 -32768, 1) i16 @Min0(i16 noundef %a) addrspace(3) {
entry:
  %cond = tail call addrspace(3) i16 @llvm.smin.i16(i16 %a, i16 0)
  ret i16 %cond
}
declare i16 @llvm.smax.i16(i16, i16) addrspace(3)
declare i16 @llvm.umin.i16(i16, i16) addrspace(3)
declare i16 @llvm.umax.i16(i16, i16) addrspace(3)
declare i16 @llvm.smin.i16(i16, i16) addrspace(3)
