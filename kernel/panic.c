#include <panic.h>
#include <serial.h>
#include <stdint.h>

static size_t cstr_len(const char *s) {
    size_t n = 0;
    if (!s) {
        return 0;
    }
    while (s[n]) {
        n++;
    }
    return n;
}
static void kput_hex64(uint64_t val) {
    static const char hex[] = "0123456789abcdef";
    kputs("0x");
    for (int shift = 60; shift >= 0; shift -= 4) {
        write_serial(hex[(val >> shift) & 0xfU]);
    }
}

static void kput_u32(uint32_t val) {
    char buf[64];
    int i = 0;
    if (val == 0) {
        write_serial('0');
        return;
    }
    while (val > 0) {
        buf[i++] = (char)('0' + (val % 10));
        val /= 10;
    }
    while (i > 0) {
        write_serial(buf[--i]);
    }
}

// M0 只有一个启动栈，回溯到 kmain 即止，避免读取引导器的栈帧。
static uintptr_t stack_top;

void panic_set_stack_top(const void *frame) {
    stack_top = (uintptr_t)frame;
}

static void dump_backtrace(void) {
    const uintptr_t *rbp = __builtin_frame_address(0);
    kputs("Backtrace (return address - 1):\n");
    for (int frame = 0; frame < 16; frame++) {
        uintptr_t addr = (uintptr_t)rbp;

        if (addr >= stack_top || stack_top - addr < 2 * sizeof(*rbp) || addr % sizeof(*rbp) != 0) {
            break;
        }
        uint64_t next_rbp = rbp[0];
        uint64_t ret_rip = rbp[1];
        if (ret_rip < 0xffffffff80000000ULL) {
            break;
        }
        kputs(" #");
        kput_u32((uint32_t)frame);
        kputs(" ");
        // 返回地址可能已落在下一个函数内，减一后可直接用 addr2line 定位。
        kput_hex64(ret_rip - 1);
        kputs("\n");

        if (next_rbp <= addr) {
            break;
        }
        rbp = (const uintptr_t *)next_rbp;
    }
}

static volatile int in_panic = 0;
__attribute__((noreturn, noinline)) void kpanic_raw(const char *origin, const char *file,
                                                    size_t file_len, uint32_t line, const char *msg,
                                                    size_t msg_len) {
    __asm__ volatile("cli");
    if (in_panic) {
        kputs("\n[nested panic]\n");
        for (;;) {
            __asm__ volatile("cli; hlt");
        }
    }
    in_panic = 1;
    kputs("\n=== KERNEL PANIC [");
    kputs(origin ? origin : "?");
    kputs("] ===\n Location: ");
    if (file && file_len > 0) {
        kputs_len(file, file_len);
    } else {
        kputs("<unknown>");
    }
    kputs(":");
    kput_u32(line);

    kputs("\nReason:  ");
    if (msg && msg_len > 0) {
        kputs_len(msg, msg_len);
    } else {
        kputs("<none>");
    }
    kputs("\n");

    dump_backtrace();

    kputs("System halted.\n");
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

__attribute__((noreturn, noinline)) void kpanic_c(const char *file, uint32_t line,
                                                  const char *msg) {
    kpanic_raw("C", file, cstr_len(file), line, msg, cstr_len(msg));
}
