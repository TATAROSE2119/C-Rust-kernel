use core::ffi::{CStr, c_char};
use core::mem::{align_of, offset_of, size_of};

pub const BOOT_INFO_MAGIC: u64 = 0x4352_5553_544F_5330;
pub const BOOT_INFO_VERSION: u32 = 1;

#[repr(C)]
pub struct boot_info {
    pub magic: u64,
    pub version: u32,
    pub flag: u16,
    pub abi_major: u8,
    pub abi_minor: u8,
}
/*先确保boot_info 结构体本身的大小和对齐值不要出错*/
const _: () = {
    assert!(size_of::<boot_info>() == 16);
    assert!(align_of::<boot_info>() == 8);
    assert!(offset_of!(boot_info, magic) == 0);
    assert!(offset_of!(boot_info, version) == 8);
    assert!(offset_of!(boot_info, flag) == 12);
    assert!(offset_of!(boot_info, abi_major) == 14);
    assert!(offset_of!(boot_info, abi_minor) == 15);
};

// SAFETY: kputs 由 C 侧 drivers/serial/serial.c 定义，接受以 '\0' 结尾的有效 C 字符串指针。
unsafe extern "C" {
    fn kputs(s: *const c_char);
}

pub fn puts(s: &CStr) {
    // SAFETY: CStr 保证末尾有 NUL，kputs 在返回前读完字符串且不保存指针。
    unsafe {
        kputs(s.as_ptr());
    }
}
