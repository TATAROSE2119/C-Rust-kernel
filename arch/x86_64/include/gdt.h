#pragma once
#include <stdint.h>

// #define GDT_ENTRY_KERNEL32_CS		1
#define GDT_ENTRY_KERNEL_CS 1
#define GDT_ENTRY_KERNEL_DS 2

#define GDT_ENTRY_DEFAULT_USER_DS 3
#define GDT_ENTRY_DEFAULT_USER_CS 4

#define GDT_ENTRY_TSS 5

// #define __KERNEL32_CS			(GDT_ENTRY_KERNEL32_CS*8)
#define GDT_KERNEL_CS (GDT_ENTRY_KERNEL_CS * 8)
#define GDT_KERNEL_DS (GDT_ENTRY_KERNEL_DS * 8)
// #define GDT_USER32_CS			(GDT_ENTRY_DEFAULT_USER32_CS*8 + 3)
#define GDT_USER_DS (GDT_ENTRY_DEFAULT_USER_DS * 8)
#define GDT_USER_CS (GDT_ENTRY_DEFAULT_USER_CS * 8)

#define GDT_TSS_SEL (GDT_ENTRY_TSS * 8)

#define TSS_IST_DF 1u

void gdt_init(void);
void gdt_set_rsp0(uint64_t rsp0);