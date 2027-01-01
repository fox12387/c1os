# C1 OS - Raspberry Pi 3B+ bare metal (Milestone M0)

CROSS   ?= aarch64-none-elf-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
OBJDUMP := $(CROSS)objdump

CFLAGS  := -Wall -Wextra -ffreestanding -nostdlib -fno-builtin \
           -fno-stack-protector -mgeneral-regs-only -O2 \
           -march=armv8-a -mcmodel=small -Iinclude
LDFLAGS := -nostdlib -T kernel.ld
OBJ     := build/boot.o build/vectors.o build/uart.o build/printf.o \
           build/exceptions.o build/timer.o build/fb.o build/mmu.o \
           build/boot_anim.o build/shell.o build/main.o
IMG     := kernel8.img
ELF     := kernel8.elf

.PHONY: all clean dump run
all: $(IMG)

build:
	mkdir -p build

build/boot.o: src/boot.S | build
	$(CC) $(CFLAGS) -c $< -o $@

build/vectors.o: src/vectors.S | build
	$(CC) $(CFLAGS) -c $< -o $@

build/uart.o: src/uart.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/printf.o: src/printf.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/exceptions.o: src/exceptions.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/timer.o: src/timer.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/fb.o: src/fb.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/mmu.o: src/mmu.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/boot_anim.o: src/boot_anim.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/shell.o: src/shell.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/main.o: src/main.c | build
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJ) kernel.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJ)

$(IMG): $(ELF)
	$(OBJCOPY) -O binary $< $@

# Debug helper: disassemble and check the image layout
dump: $(ELF)
	$(OBJDUMP) -d $(ELF)
	$(CROSS)size $(ELF)

# Run in QEMU (raspi3b machine emulates BCM2837, UART0 -> stdio)
run: $(IMG)
	qemu-system-aarch64 -M raspi3b -kernel $(IMG) -serial stdio -display none

clean:
	rm -rf build $(ELF) $(IMG)
