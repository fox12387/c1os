@echo off
rem C1 OS - QEMU run with display window (M6: shell usable in-window!)
rem -display gtk     : the emulated HDMI screen (framebuffer) opens in a QEMU window
rem -serial vc       : UART0 (the C1 OS shell) opens as a second tab in the same window
rem Switch tabs with the View menu, or Ctrl-Alt-1 (screen) / Ctrl-Alt-2 (shell).
rem Exit QEMU with Ctrl-Alt-Q, or close the window.
set PATH=D:\opt\QEMU;%PATH%
cd /d "%~dp0"
if not exist kernel8.img (
    echo kernel8.img not found - run build.cmd first.
    exit /b 1
)
qemu-system-aarch64 -M raspi3b -kernel kernel8.img -display gtk -serial vc
