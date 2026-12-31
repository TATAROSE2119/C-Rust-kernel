CC      := clang
HOSTCC  ?= cc
LD      := ld.lld
READELF := llvm-readelf

BUILD_DIR := build
# make run PANIC_TEST=rust 或 PANIC_TEST=c，测试镜像使用独立的构建目录。
ifeq ($(PANIC_TEST),rust)
override BUILD_DIR := $(BUILD_DIR)/panic-rust
RUST_TEST_FLAGS := --features test-panic
else ifeq ($(PANIC_TEST),c)
override BUILD_DIR := $(BUILD_DIR)/panic-c
$(BUILD_DIR)/kernel/kmain.o: CFLAGS += -DTEST_C_PANIC
else ifneq ($(PANIC_TEST),)
$(error PANIC_TEST must be rust or c)
endif

ifeq ($(FAULT_TEST),pf)
override BUILD_DIR := $(BUILD_DIR)/fault-pf
$(BUILD_DIR)/arch/x86_64/idt.o: CFLAGS += -DFAULT_TEST_PF
else ifeq ($(FAULT_TEST),gp)
override BUILD_DIR := $(BUILD_DIR)/fault-gp
$(BUILD_DIR)/arch/x86_64/idt.o: CFLAGS += -DFAULT_TEST_GP
else ifeq ($(FAULT_TEST),ud)
override BUILD_DIR := $(BUILD_DIR)/fault-ud
$(BUILD_DIR)/arch/x86_64/idt.o: CFLAGS += -DFAULT_TEST_UD
else ifneq ($(FAULT_TEST),)
$(error FAULT_TEST must be pf, gp, or ud)
endif

KERNEL    := $(BUILD_DIR)/kernel.elf
LINKER    := arch/x86_64/linker.ld

RUST_TARGET	:= x86_64-unknown-none
RUST_LIB	:= $(BUILD_DIR)/rust/$(RUST_TARGET)/release/libkernel_rust.a

TARGET := x86_64-unknown-none-elf
ASFLAGS := -target $(TARGET) -g
CFLAGS := -target $(TARGET) \
          -ffreestanding -fno-stack-protector -fno-stack-check -fno-PIC \
          -fno-lto -ffunction-sections -fdata-sections \
          -fno-omit-frame-pointer \
          -m64 -march=x86-64 -mabi=sysv \
          -mno-80387 -mno-mmx -mno-sse -mno-sse2 -mno-red-zone \
          -mcmodel=kernel -g -O2 -Wall -Wextra \
          -Iarch/x86_64/include \
          -Iinclude \
          -Ithird_party/limine-protocol/include

LDFLAGS := -m elf_x86_64 -nostdlib -static \
           -z max-page-size=0x1000 -z noexecstack --gc-sections \
           -T $(LINKER)

ISO       := $(BUILD_DIR)/kernel.iso
ISO_ROOT  := $(BUILD_DIR)/iso_root
LIMINE_DIR  := third_party/limine
LIMINE_TOOL := $(LIMINE_DIR)/limine-host
LIMINE_CONF := arch/x86_64/boot/limine.conf
QEMU        := qemu-system-x86_64
QEMU_FLAGS	:= 	-machine q35 -m 256M -cdrom $(ISO)	\
				-serial stdio -display none -no-reboot -no-shutdown

SRCS := arch/x86_64/boot/limine_requests.c \
        drivers/serial/serial.c \
        kernel/kmain.c \
        kernel/panic.c \
        arch/x86_64/gdt.c \
        arch/x86_64/idt.c

ASM_SRCS := arch/x86_64/gdt_flush.S \
            arch/x86_64/idt_stubs.S

OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRCS)) \
        $(patsubst %.S,$(BUILD_DIR)/%.o,$(ASM_SRCS))

.PHONY: all clean check-elf compdb iso run debug
.PHONY: FORCE test

all: $(KERNEL)

FORCE:

$(RUST_LIB): FORCE
	cargo build --manifest-path rust/Cargo.toml	\
		--target $(RUST_TARGET)	\
		--target-dir $(BUILD_DIR)/rust	\
		--release $(RUST_TEST_FLAGS)

$(KERNEL): $(OBJS) $(LINKER) $(RUST_LIB)
	@mkdir -p $(dir $@)
	$(LD) $(LDFLAGS) $(OBJS) $(RUST_LIB) -o $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c $< -o $@

check-elf: $(KERNEL)
	$(READELF) -l $(KERNEL)

clean:
	rm -rf $(BUILD_DIR)

compdb: clean
		bear -- make all

# 使用宿主机编译器构建 Limine 安装工具
$(LIMINE_TOOL): $(LIMINE_DIR)/limine.c $(LIMINE_DIR)/limine-bios-hdd.h
	@mkdir -p $(@D)
	$(HOSTCC) -O2 -std=c99 -D_FILE_OFFSET_BITS=64 $< -o $@

iso: $(ISO)

$(ISO): $(KERNEL) $(LIMINE_CONF) $(LIMINE_TOOL)
	rm -rf $(ISO_ROOT)
	mkdir -p $(ISO_ROOT)/boot/limine $(ISO_ROOT)/EFI/BOOT
	cp -v $(KERNEL) $(ISO_ROOT)/boot/kernel.elf
	cp -v $(LIMINE_CONF) \
		$(LIMINE_DIR)/limine-bios.sys \
		$(LIMINE_DIR)/limine-bios-cd.bin \
		$(LIMINE_DIR)/limine-uefi-cd.bin \
		$(ISO_ROOT)/boot/limine/
	cp -v $(LIMINE_DIR)/BOOTX64.EFI $(ISO_ROOT)/EFI/BOOT/
	cp -v $(LIMINE_DIR)/BOOTIA32.EFI $(ISO_ROOT)/EFI/BOOT/
	xorriso -as mkisofs -R -r -J \
		-b boot/limine/limine-bios-cd.bin \
		-no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus \
		-apm-block-size 2048 \
		--efi-boot boot/limine/limine-uefi-cd.bin \
		-efi-boot-part --efi-boot-image --protective-msdos-label \
		$(ISO_ROOT) -o $(ISO)
	$(LIMINE_TOOL) bios-install $(ISO)

run: $(ISO)
	$(QEMU) $(QEMU_FLAGS)

debug: $(ISO)
	$(QEMU) $(QEMU_FLAGS) -s -S

test:
		$(MAKE) clean
		$(MAKE) $(ISO)
		python3 scripts/test_$(STAGE).py "$(QEMU)" "$(ISO)"
