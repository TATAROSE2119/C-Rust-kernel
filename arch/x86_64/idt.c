#include <stdint.h>
#include <stddef.h>
#include "idt.h"
#include "gdt.h"
#include "serial.h"
#include "panic.h"

#define IDT_ENTRIES 256

enum x86_pf_err_code {
    X86_PF_ERR_PRESENT = (1ULL << 0),
    X86_PF_ERR_WRITE = (1ULL << 1),
    X86_PF_ERR_USER = (1ULL << 2),
    X86_PF_ERR_RESERVED_WRITE = (1ULL << 3),
    X86_PF_ERR_INSTRUCTION_FETCH = (1ULL << 4),
    // X86_PF_ERR_WRITE = 1,
    // X86_PF_ERR_WRITE = 1,
    // X86_PF_ERR_WRITE = 1,
    // X86_PF_ERR_WRITE = 1,
    // X86_PF_ERR_WRITE = 1,
};

static inline uint64_t read_cr2(void) {
    uint64_t val;
    __asm__ volatile("movq %%cr2,%0" : "=r"(val));
    return val;
}
static void print_reg(const char *name, uint64_t val) {
    kputs(name);
    kput_hex64(val);
}
static void dump_trap_frame(const struct trap_frame *tf) {
    print_reg("  RIP=", tf->rip);
    print_reg("  CS=", tf->cs);
    print_reg("  RFLAGS=", tf->rflags);
    kputs("\n");

    print_reg("  RSP=", tf->rsp);
    print_reg("  SS=", tf->ss);
    kputs("\n");

    print_reg("  RAX=", tf->rax);
    print_reg("  RBX=", tf->rbx);
    print_reg("  RCX=", tf->rcx);
    kputs("\n");

    print_reg("  RDX=", tf->rdx);
    print_reg("  RSI=", tf->rsi);
    print_reg("  RDI=", tf->rdi);
    kputs("\n");

    print_reg("  RBP=", tf->rbp);
    print_reg("  R8 =", tf->r8);
    print_reg("  R9 =", tf->r9);
    kputs("\n");

    print_reg("  R10=", tf->r10);
    print_reg("  R11=", tf->r11);
    print_reg("  R12=", tf->r12);
    kputs("\n");

    print_reg("  R13=", tf->r13);
    print_reg("  R14=", tf->r14);
    print_reg("  R15=", tf->r15);
    kputs("\n");
}

static void print_exc_header(const char *name, const struct trap_frame *tf) {
    kputs("\n[EXCEPTION] ");
    kputs(name);
    kputs(" vec=");
    kput_u32(tf->vector);
    kputs(" err=");
    kput_hex64(tf->err_code);
}

/* 64 位 IDT 门描述符：严格 16 字节，对应上图和 Linux gate_desc */
struct __attribute__((packed)) idt_entry64 {
    uint16_t offset_low;  /* handler[15:0]  2字节 */
    uint16_t selector;    /* 内核代码段选择子 0x08  2字节*/
    uint8_t ist;          /* 低 3 位：IST 索引 (0=不用, 1=IST1) 1字节*/
    uint8_t type_attr;    /* P | DPL | 0 | Type (0x8E) 1字节*/
    uint16_t offset_mid;  /* handler[31:16] 2字节*/
    uint32_t offset_high; /* handler[63:32] 4字节*/
    uint32_t reserved;    /* 必须为 0 4字节*/
};

/* IDTR 门牌号：2 字节界限 + 8 字节基址 = 10 字节 */
struct __attribute__((packed)) idtr {
    uint16_t limit; /*2字节*/
    uint64_t base;  /*8字节*/
};

_Static_assert(sizeof(struct idt_entry64) == 16, "idt_entry64 must be 16 bytes");
_Static_assert(sizeof(struct idtr) == 10, "idtr must be 10 bytes");

static __attribute__((aligned(16))) struct idt_entry64 g_idt[IDT_ENTRIES];
extern void *const idt_stub_table[IDT_ENTRIES];

/* 记录 #BP (int3) 被捕获的次数，给自测验收用 */
static volatile uint64_t _bp_count = 0;

static void idt_set_gate(unsigned vector, uintptr_t addr, uint8_t ist) {
    g_idt[vector] = (struct idt_entry64){
        .offset_low = (uint16_t)addr,
        .selector = GDT_KERNEL_CS,
        .ist = ist,
        .type_attr = 0x8e,
        .offset_mid = (uint16_t)(addr >> 16),
        .offset_high = (uint32_t)(addr >> 32),
        .reserved = 0,
    };
}

void idt_init(void) {
    for (unsigned i = 0; i < IDT_ENTRIES; i++) {
        uint8_t ist = (i == 8) ? TSS_IST_DF : 0;
        idt_set_gate(i, (uintptr_t)idt_stub_table[i], ist);
    }
    const struct idtr desc = {
        .limit = sizeof(g_idt) - 1,
        .base = (uintptr_t)g_idt,
    };

    __asm__ volatile("lidt %0" : : "m"(desc) : "memory");
}

void trap_dispatch(struct trap_frame *tf) {
    // if (tf->vector == 3 && tf->err_code == 0) {
    //     ++_bp_count;
    //     kputs("[IDT] #BP vector=3 error=0\n");
    //     return;
    // }
    // kpanic("unexpected exception");
    switch (tf->vector) {
    case 3:
        _bp_count++;
        kputs("[INFO] #BP (int3) caught! rip=");
        kput_hex64(tf->rip);
        kputs(" rsp=");
        kput_hex64(tf->rsp);
        kputs(" rax=");
        kput_hex64(tf->rax);
        kputs("\n");
        return;
    case 6: /* #UD */
        print_exc_header("#UD (Invalid Opcode)", tf);
        kputs("\n");
        dump_trap_frame(tf);
        kpanic("Invalid Opcode (#UD)");

    case 8: /* #DF (已在 IST1 救生栈上) */
        print_exc_header("#DF (Double Fault)", tf);
        kputs("\n");
        dump_trap_frame(tf);
        kpanic("Double Fault (#DF)");

    case 13: /* #GP */
        print_exc_header("#GP (General Protection Fault)", tf);
        if (tf->err_code == 0) {
            kputs(" (non-canonical addr or privilege violation)\n");
        } else {
            kputs(" (selector idx=");
            kput_u32((tf->err_code >> 3) & 0x1FFFULL);
            kputs(" tbl=");
            kput_u32((tf->err_code >> 1) & 0x3ULL);
            kputs(" ext=");
            kput_u32(tf->err_code & 0x1ULL);
            kputs(")\n");
        }
        dump_trap_frame(tf);
        kpanic("General Protection Fault (#GP)");

    case 14: { /* #PF —— 入口第一行立刻抢救 CR2 */
        uint64_t cr2 = read_cr2();
        uint64_t e = tf->err_code;

        print_exc_header("#PF (Page Fault)", tf);
        kputs(" cr2=");
        kput_hex64(cr2);
        kputs("\n  reason: ");
        kputs((e & X86_PF_ERR_USER) ? "[user] " : "[kernel] ");
        kputs((e & X86_PF_ERR_WRITE) ? "[write] " : "[read] ");
        kputs((e & X86_PF_ERR_PRESENT) ? "[protection-violation]" : "[not-present]");
        if (e & X86_PF_ERR_RESERVED_WRITE) {
            kputs(" [rsvd-bit]");
        }
        if (e & X86_PF_ERR_INSTRUCTION_FETCH) {
            kputs(" [instr-fetch]");
        }
        kputs("\n");
        dump_trap_frame(tf);
        kpanic("Page Fault (#PF)");
    }

    default:
        print_exc_header("Unhandled", tf);
        kputs("\n");
        dump_trap_frame(tf);
        kpanic("Unhandled CPU exception");
    }
}

void idt_selftest(void) {
    uint64_t before = _bp_count;

    __asm__ volatile("int3" : : : "memory");

    if (_bp_count != before + 1) {
        kpanic("int3 count mismatch");
    }

    kputs("[IDT] returned from int3\n");
}

void idt_run_fault_test(void) {
#if defined(FAULT_TEST_PF)
    const uint64_t bad_addr = 0x00004000dead0000ULL;
    kputs("[TEST] Triggering #PF at ");
    kput_hex64(bad_addr);
    kputs("\n");
    volatile uint64_t v = *(const volatile uint64_t *)bad_addr;
    (void)v;
#elif defined(FAULT_TEST_GP)
    const uint64_t non_canonical = 0x123456789abcdef0ULL;
    kputs("[TEST] Triggering #GP at ");
    kput_hex64(non_canonical);
    kputs("\n");
    volatile uint64_t v = *(const volatile uint64_t *)non_canonical;
    (void)v;
#elif defined(FAULT_TEST_UD)
    kputs("[TEST] Triggering #UD via ud2\n");
    __asm__ volatile("ud2");
#endif
}
