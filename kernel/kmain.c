#include <stdint.h>
#include <stdbool.h>
#include <limine.h>
#include "serial.h"
#include "log.h"
#include <kernel/ffi.h>

extern volatile uint64_t limine_base_revision[];

static void hcf(void) {
    while (1) {
        /*hlt 是 x86 的特权汇编指令（Halt），意思是让 CPU
         * 立刻暂停执行、进入低功耗休眠，直到有中断到来才唤醒。*/
        __asm__ volatile("hlt");
    }
}

void kmain(void) {
    /*确认limine引导器支持我们请求的协议版本*/
    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        hcf();
    }
    /* M0.3 在这里初始化 COM1 并打印 "BOOT C" */
    init_serial();
    pr_info("BOOT C");

    const struct boot_info info = {
        .magic = BOOT_INFO_MAGIC,
        .version = BOOT_INFO_VERSION,
        .flag = 0,
        .abi_major = 0,
        .abi_minor = 5,
    };

    if (rust_main(&info) == 0) {
        pr_info("FFI OK");
    } else {
        pr_err("FFI FAILED");
    }

    hcf();
}
