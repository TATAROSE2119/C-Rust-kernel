#include "gdt.h"
#include "serial.h"
#include <stdint.h>
#include <stddef.h>
// #include <stdio.h>
// #include <x86_64-linux-gnu/sys/cdefs.h>

/* 1. 硬件规定的 64 位 TSS，必须严格 104 字节（packed 防止编译器插空洞） */
struct __attribute__((packed)) tss64 {
    uint32_t reserved0;
    uint64_t rsp[3]; /* rsp0..rsp2：切特权级时的内核栈顶 */
    uint64_t reserved1;
    uint64_t ist[7]; /* ist[0] = IST1 .. ist[6] = IST7 */
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base; /* 设为 sizeof(tss64) 表示不使用 I/O 位图 */
};

/* 2. 64 位系统段描述符（TSS 占 GDT 两格，共 16 字节） */
struct __attribute__((packed)) tss_desc64 {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_mid1;
    uint8_t access; /*P=1, DPL=00, 0, Type=1001 = 0x89*/
    uint8_t granularity;
    uint8_t base_mid2;
    uint32_t base_high;
    uint32_t reserved;
};

/* 3. 传给 lgdt 指令的 10 字节指针（长度-1 + 表首地址） */
struct __attribute__((packed)) gdtr {
    uint16_t limit;
    uint64_t base;
};

/* 把整个 7 格 GDT 打包成一个结构体，前 5 格普通段 + 后 2 格 TSS */
struct __attribute__((packed)) gdt_table {
    uint64_t entries[5];
    struct tss_desc64 tss_desc;
};

_Static_assert(sizeof(struct tss64) == 104, "tss64 must be 104 bytes");
_Static_assert(sizeof(struct tss_desc64) == 16, "tss_desc64 must be 16 bytes");
_Static_assert(sizeof(struct gdt_table) == 56, "gdt_table must be 7 * 8 bytes");

/* 第 3 步用汇编实现：执行 lgdt、刷新 CS/DS 和 ltr */
extern void gdt_flush(const struct gdtr *gdtr_ptr, uint16_t tss_sel);
#define IST1_STACK_SIZE (16u * 1024u)

static uint8_t ist1_df_stack[IST1_STACK_SIZE] __attribute__((aligned(16)));
static struct tss64 g_tss;
static struct gdt_table g_gdt;

static void write_hex64(uint64_t val) {
    static const char hex[] = "0123456789abcdef";
    char buf[19];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buf[2 + i] = hex[(val >> ((15 - i) * 4)) & 0xFu];
    }
    buf[18] = '\0';
    kputs(buf);
}
static void fill_tss_desc(struct tss_desc64 *d, uint64_t base, uint32_t limit) {
    d->limit_low = (uint16_t)(limit & 0xFFFFu);
    d->base_low = (uint16_t)(base & 0xFFFFu);
    d->base_mid1 = (uint8_t)((base >> 16) & 0xFFu);
    d->access = 0x89u; /* P=1, DPL=0, S=0, Type=0x9 (Available 64-bit TSS) */
    d->granularity = (uint8_t)((limit >> 16) & 0x0Fu);
    d->base_mid2 = (uint8_t)((base >> 24) & 0xFFu);
    d->base_high = (uint32_t)(base >> 32);
    d->reserved = 0;
}
void gdt_set_rsp0(uint64_t rsp0) {
    g_tss.rsp[0] = rsp0;
}

void gdt_init(void) {
    /* 1. 填前 5 格普通描述符（64 位平坦模式） */
    g_gdt.entries[0] = 0x0000000000000000ULL; /* 0x00: Null */
    g_gdt.entries[1] = 0x00209A0000000000ULL; /* 0x08: Kernel Code (Ring 0, L=1) */
    g_gdt.entries[2] = 0x0000920000000000ULL; /* 0x10: Kernel Data (Ring 0) */
    g_gdt.entries[3] = 0x0000F20000000000ULL; /* 0x18: User Data   (Ring 3) */
    g_gdt.entries[4] = 0x0020FA0000000000ULL; /* 0x20: User Code   (Ring 3, L=1) */

    uint64_t ist1_low = (uint64_t)(uintptr_t)ist1_df_stack;
    uint64_t ist1_high = (uint64_t)(uintptr_t)ist1_df_stack + IST1_STACK_SIZE;

    g_tss.ist[0] = ist1_high;
    g_tss.iomap_base = (uint16_t)sizeof(struct tss64);

    fill_tss_desc(&g_gdt.tss_desc, (uint64_t)(intptr_t)&g_tss,
                  (uint32_t)(sizeof(struct tss64) - 1u));
    struct gdtr ptr = {
        .limit = (uint64_t)(sizeof(struct gdt_table) - 1UL),
        .base = (uint64_t)(uintptr_t)&g_gdt,
    };
    gdt_flush(&ptr, GDT_TSS_SEL);

    /* 5. 按 M1.1 要求记录异常栈地址、大小与增长方向 */
    kputs("[INFO] GDT & TSS loaded, IST1(#DF) stack: ");
    write_hex64(ist1_low);
    kputs(" .. ");
    write_hex64(ist1_high);
    kputs(" (16 KiB, grows down)\n");
}