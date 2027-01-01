@echo off
rem C1 OS - QEMU run with display window (Milestone M4: framebuffer!)
rem QEMU raspi3b machine emulates BCM2837; UART0 (PL011) goes to stdio
rem and the emulated HDMI screen opens in a QEMU window.
rem Exit QEMU with Ctrl-A then X.
set PATH=D:\opt\QEMU;%PATH%
cd /d "%~dp0"
if not exist kernel8.img (
    echo kernel8.img not found - run build.cmd first.
    exit /b 1
)
qemu-system-aarch64 -M raspi3b -kernel kernel8.img -serial stdio
