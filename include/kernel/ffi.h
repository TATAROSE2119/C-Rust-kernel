#ifndef KERNEL_FFI_H
#define KERNEL_FFI_H

#include <stddef.h>
#include <stdint.h>

#define BOOT_INFO_MAGIC 0x43525553544F5330ULL /* "CRUSTOS0" */
#define BOOT_INFO_VERSION 1U

struct boot_info {
    uint64_t magic;    /*8字节*/
    uint32_t version;  /*4字节*/
    uint16_t flag;     /*2字节*/
    uint8_t abi_major; /*1字节*/
    uint8_t abi_minor; /*1字节*/
};

/*C 侧编译器的布局断言，要保证和rust/src/ffi.rs 一致*/

/*先确保boot_info 结构体本身的大小和对齐值不要出错*/
_Static_assert(sizeof(struct boot_info) == 16, "boot_info size mismatch");
_Static_assert(_Alignof(struct boot_info) == 8, "boot_info align mismatch");
/*在确保里面的每个成员的值不要出错*/
_Static_assert(offsetof(struct boot_info, magic) == 0, "magic offset");
_Static_assert(offsetof(struct boot_info, version) == 8, "version offset");
_Static_assert(offsetof(struct boot_info, flag) == 12, "flag offset");
_Static_assert(offsetof(struct boot_info, abi_major) == 14, "abi_major offset");
_Static_assert(offsetof(struct boot_info, abi_minor) == 15, "abi_minor offset");

void kputs(const char *s);

int32_t rust_main(const struct boot_info *info);

#endif // !KERNEL_FFI_H