@echo off
rem C1 OS build script (no make required) - Milestone M0
rem Toolchain lives on D:\opt\arm-gnu-toolchain-14.3.rel1
set PATH=D:\opt\arm-gnu-toolchain-14.3.rel1\bin;%PATH%
cd /d "%~dp0"

set FLAGS=-Wall -Wextra -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -mgeneral-regs-only -O2 -march=armv8-a -mcmodel=small -Iinclude

if not exist build mkdir build

aarch64-none-elf-gcc %FLAGS% -c src/boot.S -o build/boot.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/vectors.S -o build/vectors.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/uart.c -o build/uart.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/printf.c -o build/printf.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/exceptions.c -o build/exceptions.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/timer.c -o build/timer.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/fb.c -o build/fb.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/mmu.c -o build/mmu.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/boot_anim.c -o build/boot_anim.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/shell.c -o build/shell.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -c src/main.c -o build/main.o || goto :fail
aarch64-none-elf-gcc %FLAGS% -nostdlib -T kernel.ld -o kernel8.elf build/boot.o build/vectors.o build/uart.o build/printf.o build/exceptions.o build/timer.o build/fb.o build/mmu.o build/boot_anim.o build/shell.o build/main.o || goto :fail
aarch64-none-elf-objcopy -O binary kernel8.elf kernel8.img || goto :fail

echo Build OK: kernel8.img
aarch64-none-elf-size kernel8.elf
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
