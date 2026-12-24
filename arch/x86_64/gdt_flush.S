.section .text
.global gdt_flush
.type gdt_flush, @function

/* void gdt_flush(const struct gdtr *gdtr_ptr, uint16_t tss_sel)
 * System V ABI: 第 1 个参数在 %rdi，第 2 个参数在 %si
 */
gdt_flush:
    /* 1. 把新 GDT 的 10 字节书皮装进 GDTR */
    lgdt (%rdi)
    /* 2. 刷新数据段和栈段寄存器为内核数据段 (0x10) */
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    /* 3. 把 TSS 选择子 (0x28) 装进任务寄存器 TR */
    ltr %si
    /* 4. 伪造一次“远返回”，把 CS 刷新为内核代码段 (0x08) */
    pushq $0x08
    leaq .Lreload_cs(%rip), %rax
    pushq %rax
    lretq

.Lreload_cs:
    ret

.size gdt_flush, . - gdt_flush