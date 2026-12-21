#![no_std]

use core::panic::PanicInfo;

// M0.6 再接入串口日志和内核停机处理。
#[panic_handler]
fn panic(_info: &PanicInfo<'_>) -> ! {
    loop {
        core::hint::spin_loop();
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn rust_probe(x:u64) -> u64 {
    x.wrapping_add(1)
}
