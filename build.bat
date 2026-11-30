@echo off
setlocal enabledelayedexpansion

REM =============================================================
REM MiniOS build script - Windows nativo, niente Linux/WSL
REM Richiede: LLVM/clang, ld.lld, llvm-objcopy, NASM, QEMU
REM Uso:
REM   build.bat       compila
REM   build.bat run   compila + avvia QEMU
REM =============================================================

where clang >nul 2>nul || goto missing_clang
where ld.lld >nul 2>nul || goto missing_lld
where llvm-objcopy >nul 2>nul || goto missing_objcopy
where nasm >nul 2>nul || goto missing_nasm

if /I "%1"=="run" (
    where qemu-system-x86_64 >nul 2>nul || goto missing_qemu
)

if not exist build mkdir build
if errorlevel 1 goto build_failed

set "CFLAGS=--target=x86_64-elf -std=c11 -ffreestanding -fno-builtin -fno-stack-protector -fno-stack-clash-protection -fno-pic -fno-pie -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -mno-80387 -m64 -Wall -Wextra -O2 -Isrc -c"

REM Pulizia oggetti vecchi: gli .o stanno in build, non in src
if exist build\*.o del /q build\*.o >nul 2>nul
if exist build\kernel del /q build\kernel >nul 2>nul
if exist build\kernel32 del /q build\kernel32 >nul 2>nul

set "OBJS="

echo [asm] sorgenti ASM
for %%f in (src\*.asm) do (
    echo      %%f
    nasm -felf64 "%%f" -o "build\%%~nf.o"
    if errorlevel 1 goto build_failed
    set "OBJS=!OBJS! build\%%~nf.o"
)

echo [cc] sorgenti C
for %%f in (src\*.c) do (
    echo      %%f
    clang %CFLAGS% "%%f" -o "build\%%~nf.o"
    if errorlevel 1 goto build_failed
    set "OBJS=!OBJS! build\%%~nf.o"
)

echo [ld] build\kernel
ld.lld -nostdlib -static -m elf_x86_64 -T linker.ld !OBJS! -o build\kernel
if errorlevel 1 goto build_failed

echo [objcopy] build\kernel32
llvm-objcopy -O elf32-i386 build\kernel build\kernel32
if errorlevel 1 goto build_failed

echo.
echo Build OK: build\kernel32

if /I "%1"=="run" (
    echo.
    echo Avvio QEMU...
    qemu-system-x86_64 -kernel build\kernel32 -serial stdio -m 256M
) else (
    echo Per avviare: build.bat run
)

goto :eof

:missing_clang
echo ERRORE: clang non trovato nel PATH. Installa LLVM e riapri cmd.
exit /b 1
:missing_lld
echo ERRORE: ld.lld non trovato nel PATH. Installa LLVM e riapri cmd.
exit /b 1
:missing_objcopy
echo ERRORE: llvm-objcopy non trovato nel PATH. Installa LLVM e riapri cmd.
exit /b 1
:missing_nasm
echo ERRORE: nasm non trovato nel PATH. Installa NASM e riapri cmd.
exit /b 1
:missing_qemu
echo ERRORE: qemu-system-x86_64 non trovato nel PATH. Installa QEMU e riapri cmd.
exit /b 1
:build_failed
echo.
echo *** BUILD FALLITA ***
exit /b 1
