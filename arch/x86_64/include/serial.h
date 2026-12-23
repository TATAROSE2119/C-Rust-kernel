#ifndef __serial_H
#define __serial_H

#include <stddef.h>

#define PORT 0x3f8 /*COM1 基地址是 0x3F8*/

int init_serial(void);
char read_serial(void);
void write_serial(char a);
void kputs(const char *s);
void kputs_len(const char *s, size_t len);

#endif // !__serial_H
