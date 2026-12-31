#ifndef __serial_H
#define __serial_H

#include <stddef.h>
#include <stdint.h>

#define PORT 0x3f8 /*COM1 基地址是 0x3F8*/

int init_serial(void);
char read_serial(void);
void write_serial(char a);
void kputs(const char *s);
void kputs_len(const char *s, size_t len);

void kput_hex64(uint64_t val);

void kput_u32(uint32_t val);

#endif // !__serial_H
