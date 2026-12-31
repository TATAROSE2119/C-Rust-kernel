#pragma once
#include <stddef.h>
#include <stdint.h>

struct trap_frame {
    /*15 个通用寄存器*/
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;

    uint64_t r9;
    uint64_t r8;
    uint64_t rbp;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rbx;
    uint64_t rax;
    /*15*/
    uint64_t vector;
    uint64_t err_code;

    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
};

_Static_assert(sizeof(struct trap_frame) == 22 * 8, "trap frame size is not correct!");
_Static_assert(offsetof(struct trap_frame, r15) == 0, "offset of  r15 is not correct!");
_Static_assert(offsetof(struct trap_frame, rax) == 112, "offset of rax is not correct!");
_Static_assert(offsetof(struct trap_frame, vector) == 120, "offset of vector is not correct!");
_Static_assert(offsetof(struct trap_frame, err_code) == 128, "offset of err_code is not correct!");
_Static_assert(offsetof(struct trap_frame, rip) == 136, "offset of rip is not correct!");
_Static_assert(offsetof(struct trap_frame, ss) == 168, "offset of ss is not correct!");
void idt_init(void);
void trap_dispatch(struct trap_frame *tf);
void idt_selftest(void);
void idt_run_fault_test(void);
