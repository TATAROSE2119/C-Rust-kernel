.section .text
.extern trap_dispatch

/* 公共入口：所有 256 个中断/异常最终都汇流到这里 */
trap_common:
    /* 按与 struct trap_frame 相反的顺序压入 15 个通用寄存器 */
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    /* System V ABI 要求进 C 函数前清方向标志 DF=0，%rdi 传 &trap_frame */
    cld
    movq %rsp, %rdi
    call trap_dispatch

    /* 原样弹回 15 个通用寄存器 */
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax

    /* 跳过栈上的 vector(8B) 和 err_code(8B)，让 %rsp 对准硬件压的 rip */
    addq $16, %rsp
    iretq

/* 两个宏：无硬件错误码的先补压一个 0，有硬件错误码的直接压向量号 */
.macro ISR_NOERR vec
isr_stub_\vec:
    pushq $0
    pushq $\vec
    jmp trap_common
.endm

.macro ISR_ERR vec
isr_stub_\vec:
    pushq $\vec
    jmp trap_common
.endm

/* 0~31 号 CPU 异常（8,10,11,12,13,14,17,21,29,30 由硬件压错误码） */
ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

/* 32~255 号外部硬件中断：全部无硬件错误码，用循环宏自动生成 */
.altmacro
.set i, 32
.rept 224
    ISR_NOERR %i
    .set i, i + 1
.endr
.noaltmacro

/* 导出 256 个入口地址数组，给 C 侧 idt_init() 循环填表用 */
.macro ISR_TABLE_ENTRY vec
    .quad isr_stub_\vec
.endm

.section .rodata
.global idt_stub_table
.align 8
idt_stub_table:
.altmacro
.set i, 0
.rept 256
    ISR_TABLE_ENTRY %i
    .set i, i + 1
.endr
.noaltmacro