@echo off
rem C1 OS - quick QEMU smoke test (Milestone M0)
rem QEMU raspi3b machine emulates BCM2837; UART0 (PL011) is attached to stdio.
rem Exit QEMU with Ctrl-A then X.
set PATH=D:\opt\QEMU;%PATH%
cd /d "%~dp0"
if not exist kernel8.img (
    echo kernel8.img not found - run build.cmd first.
    exit /b 1
)
qemu-system-aarch64 -M raspi3b -kernel kernel8.img -serial stdio -display none
