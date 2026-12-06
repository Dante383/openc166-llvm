// _using(bank) interrupt functions (issues 47 and 48).
// RUN: %clang --target=c166 -O2 -S -o - %s | FileCheck %s

#include <c166.h>
#include <reg167.h>
extern void f(int);
volatile int g;

// A bank given as an address is printed in A166 notation and gets no
// REGDEF. Inline assembly that names no register (_bfld) needs no bank
// and does not save the multiply/divide unit.
// CHECK-LABEL: _bf?T PROC TASK
// CHECK-NOT: CP
// CHECK-NOT: MD
// CHECK: EXTR #1
// CHECK-NEXT: BFLDL CC30IC, #255, #83
// CHECK-NOT: MD
// CHECK: RETI
_interrupt(0x20) _using(0xFC56) void bf(void) { _bfld(CC30IC, 0xFF, 0x53); }

// No stack: the bank does not get the interrupted R0.
// CHECK-LABEL: _regs?T PROC TASK
// CHECK-NOT: R0
// CHECK: SCXT CP, #DPP3:0FC60H
// CHECK-NOT: R0
// CHECK: POP CP
_interrupt(0x21) _using(0xFC60) void regs(void) { g = g * 3 + 1; }

// A call or locals: it does.
// CHECK-LABEL: _calls?T PROC TASK
// CHECK: MOV DPP3:0FC80H, R0
// CHECK-NEXT: SCXT CP, #DPP3:0FC80H
_interrupt(0x22) _using(0FC80H) void calls(void) { f(1); }
// CHECK-LABEL: _locals?T PROC TASK
// CHECK: MOV DPP3:0FCA0H, R0
// CHECK-NEXT: SCXT CP, #DPP3:0FCA0H
// CHECK: SUB R0, #8
_interrupt(0x23) _using(64672) void locals(void) { volatile int a[4]; a[g] = 1; g = a[1]; }

// Inline assembly that names registers: a bank as big as it needs, R0
// only where it names R0, and the NOP after SCXT CP before it.
// CHECK-LABEL: _asmr?T PROC TASK
// CHECK-NOT: R0
// CHECK: SCXT CP, #DPP3:BANKX
// CHECK-NEXT: NOP
// CHECK-LABEL: _asmr0?T PROC TASK
// CHECK: MOV DPP3:BANKY, R0
// CHECK-NEXT: SCXT CP, #DPP3:BANKY
// CHECK-NEXT: NOP
_interrupt(0x24) _using(BANKX) void asmr(void) { __asm__ volatile("MOV R3, #1"); }
_interrupt(0x25) _using(BANKY) void asmr0(void) { __asm__ volatile("MOV [-R0], R1\n\tMOV R1, [R0+]"); }

// Inline assembly that names MDL saves the multiply/divide unit.
// CHECK-LABEL: _asmmd?T PROC TASK
// CHECK: PUSH MDL
_interrupt(0x26) void asmmd(void) { __asm__ volatile("MOV MDL, ONES"); }

// CHECK-NOT: 0x
// CHECK-NOT: 0FC{{.*}}REGDEF
// CHECK-DAG: BANKX REGDEF R0-R3
// CHECK-DAG: BANKY REGDEF R0-R1
