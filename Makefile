CC      := clang
LD      := ld.lld
READELF := llvm-readelf

BUILD_DIR := build
KERNEL    := $(BUILD_DIR)/kernel.elf
LINKER    := arch/x86_64/linker.ld

CFLAGS := -target x86_64-unknown-none-elf \
          -ffreestanding -fno-stack-protector -fno-stack-check -fno-PIC \
          -fno-lto -ffunction-sections -fdata-sections \
          -m64 -march=x86-64 -mabi=sysv \
          -mno-80387 -mno-mmx -mno-sse -mno-sse2 -mno-red-zone \
          -mcmodel=kernel -g -O2 -Wall -Wextra \
          -Iarch/x86_64/include \
          -Iinclude \
          -Ithird_party/limine-protocol/include

LDFLAGS := -m elf_x86_64 -nostdlib -static \
           -z max-page-size=0x1000 -z noexecstack --gc-sections \
           -T $(LINKER)

SRCS := arch/x86_64/boot/limine_requests.c \
        kernel/kmain.c

OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRCS))

.PHONY: all clean check-elf compdb



all: $(KERNEL)

$(KERNEL): $(OBJS) $(LINKER)
	@mkdir -p $(dir $@)
	$(LD) $(LDFLAGS) $(OBJS) -o $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

check-elf: $(KERNEL)
	$(READELF) -l $(KERNEL)

clean:
	rm -rf $(BUILD_DIR)

compdb: clean
		bear -- make all