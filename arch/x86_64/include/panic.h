#ifndef KERNEL_PANIC_H
#define KERNEL_PANIC_H

#include <stddef.h>
#include <stdint.h>

void panic_set_stack_top(const void *frame);

__attribute__((noreturn, noinline)) void kpanic_raw(const char *origin, const char *file,
                                                    size_t file_len, uint32_t line, const char *msg,
                                                    size_t msg_len);

__attribute__((noreturn, noinline)) void kpanic_c(const char *file, uint32_t line, const char *msg);

#define kpanic(msg) kpanic_c(__FILE__, __LINE__, (msg))

#endif
