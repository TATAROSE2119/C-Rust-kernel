#ifndef __serial_H
#define __serial_H

#define PORT 0x3f8  /*COM1 基地址是 0x3F8*/

int init_serial();
// int serial_received();
char read_serial();
// int is_transmit_empty();
void write_serial(char a);
void kputs(const char *s);

#endif // !__serial_H