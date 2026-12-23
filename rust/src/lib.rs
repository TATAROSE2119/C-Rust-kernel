#![no_std]

pub mod ffi;

use core::panic::PanicInfo;
use ffi::{BOOT_INFO_MAGIC, BOOT_INFO_VERSION, boot_info};

/// 检查 C 入口传入的启动信息，成功后通过 C 串口驱动输出启动标记。
///
/// # Safety
/// 非空的 `info` 必须指向对齐且已初始化的 `boot_info`。
/// 调用期间，调用方必须保证该对象可读且不会被修改或释放。
// SAFETY: 内核仅在此处定义 rust_main，C 调用约定和签名与 kernel/ffi.h 一致。
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rust_main(info: *const boot_info) -> i32 {
    if info.is_null() {
        return -1;
    }

    // SAFETY: 已排除空指针，调用方保证这里可以只读借用原对象。
    let info = unsafe { &*info };
    if info.magic != BOOT_INFO_MAGIC || info.version != BOOT_INFO_VERSION {
        ffi::puts(c"[ERROR] Invalid boot info\n");
        return -2;
    }

    ffi::puts(c"[INFO] BOOT RUST\n");

    #[cfg(feature = "test-panic")]
    rust_trigger_test_panic();

    #[cfg(not(feature = "test-panic"))]
    {
        0
    }
}

#[panic_handler]
fn panic(info: &PanicInfo<'_>) -> ! {
    let (file, line) = match info.location() {
        Some(loc) => (loc.file(), loc.line()),
        None => ("<unknown>", 0),
    };
    let msg = info.message().as_str().unwrap_or("<formatted panic>");

    ffi::panic_abort(file, line, msg)
}

#[cfg(feature = "test-panic")]
#[inline(never)]
fn rust_trigger_test_panic() -> ! {
    panic!("M0.6 test panic from Rust");
}
