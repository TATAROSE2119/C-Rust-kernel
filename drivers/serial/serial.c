#include "kernel/ffi.h"
#include <io.h>
#include <serial.h>

static inline int is_transmit_empty(void) {
    return inb(PORT + 5) & 0x20;
}

static inline int serial_received(void) {
    return inb(PORT + 5) & 1;
}

int init_serial(void) {
    outb(0x00, PORT + 1); // Disable all interrupts
    outb(0x80, PORT + 3); // Enable DLAB (set baud rate divisor)
    outb(0x01, PORT + 0); // Set divisor to 1 (lo byte) 115200 baud
    outb(0x00, PORT + 1); //                  (hi byte)
    outb(0x03, PORT + 3); // 8 bits, no parity, one stop bit
    outb(0xC7, PORT + 2); // Enable FIFO, clear them, with 14-byte threshold
    outb(0x0B, PORT + 4); // IRQs enabled, RTS/DSR set
    outb(0x1E, PORT + 4); // Set in loopback mode, test the serial chip
    outb(0xAE, PORT + 0); // Test serial chip (send byte 0xAE)

    if (inb(PORT + 0) != 0xAE) {
        return 1;
    }

    // Normal operation mode
    outb(0x0F, PORT + 4);
    return 0;
}

char read_serial(void) {
    while (serial_received() == 0) {
    }
    return (char)inb(PORT);
}

void write_serial(char a) {
    while (is_transmit_empty() == 0) {
    }
    outb((uint8_t)a, PORT);
}

void kputs(const char *s) {
    while (*s) {
        if (*s == '\n') {
            write_serial('\r');
        }
        write_serial(*s++);
    }
}

void kputs_len(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (s[i] == '\n') {
            write_serial('\r');
        }
        write_serial(s[i]);
    }
}
