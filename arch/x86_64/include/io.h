#ifndef ARCH_X86_64_IO_H
#define ARCH_X86_64_IO_H

#include <stdint.h>

/* 约定：与 Linux 一致，out*(value, port) 为值在前、端口在后 */

static __attribute__((always_inline)) inline void outb(uint8_t value, uint16_t port) {
    __asm__ volatile("outb  %b0, %w1" : : "a"(value), "Nd"(port) : "memory");
}
static __attribute__((always_inline)) inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %w1, %b0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

static __attribute__((always_inline)) inline void outw(uint8_t value, uint16_t port) {
    __asm__ volatile("outw  %w0,%w1" : : "a"(value), "Nd"(port) : "memory");
}
static __attribute__((always_inline)) inline uint8_t inw(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inw %w1, %w0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

static __attribute__((always_inline)) inline void outl(uint8_t value, uint16_t port) {
    __asm__ volatile("outl  %0,%w1" : : "a"(value), "Nd"(port) : "memory");
}
static __attribute__((always_inline)) inline uint8_t inl(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inl %w1, %0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

#endif