@echo off
cd /d %~dp0
gcc -o test_lif test_lif.c -lm
if %errorlevel% equ 0 (
    test_lif.exe
) else (
    echo Compilation failed!
)
pause
