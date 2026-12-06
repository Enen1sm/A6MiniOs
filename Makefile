AS		:= nasm
QEMU	:= qemu-system-i386

# ---- toolchain ----
# Urutan pilihan:
#   1. cross-compiler i686-elf-gcc (kalau ada)
#   2. LLVM: clang + ld.lld dengan target i386-unknown-elf (kalau keduanya ada)
#   3. Windows tanpa keduanya: lokasi instalasi LLVM standar
#   4. Linux/WSL: gcc + ld bawaan (butuh paket gcc-multilib)
ifeq ($(OS),Windows_NT)
  CROSS_GCC  := $(shell where i686-elf-gcc 2>NUL)
  CLANG_PATH := $(shell where clang 2>NUL)
  LLD_PATH   := $(CLANG_PATH)   # di Windows ld.lld terpasang bersama clang (LLVM)
else
  CROSS_GCC  := $(shell command -v i686-elf-gcc 2>/dev/null)
  CLANG_PATH := $(shell command -v clang 2>/dev/null)
  LLD_PATH   := $(shell command -v ld.lld 2>/dev/null)
endif

ifneq ($(strip $(CROSS_GCC)),)
  CC      := i686-elf-gcc
  LD      := i686-elf-ld
  TARGET  :=
  LDEXTRA := --no-warn-rwx-segments
  CCEXTRA :=
else ifneq ($(and $(strip $(CLANG_PATH)),$(strip $(LLD_PATH))),)
  CC      := clang
  LD      := ld.lld
  TARGET  := --target=i386-unknown-elf
  LDEXTRA :=
  CCEXTRA :=
else ifeq ($(OS),Windows_NT)
  CC      := "C:/Program Files/LLVM/bin/clang.exe"
  LD      := "C:/Program Files/LLVM/bin/ld.lld.exe"
  TARGET  := --target=i386-unknown-elf
  LDEXTRA :=
  CCEXTRA :=
else
  CC      := gcc
  LD      := ld
  TARGET  :=
  LDEXTRA := --no-warn-rwx-segments
  CCEXTRA := -fcf-protection=none -fno-stack-clash-protection
endif

CFLAGS  := -m32 -std=gnu11 -O2 -Wall -Wextra -Iinclude -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -mno-sse -mno-mmx -mno-80387 $(CCEXTRA) $(TARGET)
LDFLAGS := -m elf_i386 -T linker.ld -z noexecstack $(LDEXTRA) -nostdlib

C_SRC	:= $(wildcard src/*.c)
ASM_SRC	:= $(wildcard src/*.asm)
OBJ	:= $(patsubst src/%.c,build/%.o,$(C_SRC)) $(patsubst src/%.asm,build/%.ao,$(ASM_SRC))
KERNEL	:= build/kernel.elf

all: $(KERNEL)

$(KERNEL): $(OBJ) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJ)

build/%.o: src/%.c $(wildcard include/*.h) | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.ao: src/%.asm | build
	$(AS) -f elf32 $< -o $@

build:
ifeq ($(OS),Windows_NT)
	@if not exist build mkdir build
else
	mkdir -p build
endif

run: $(KERNEL)
	$(QEMU) -kernel $(KERNEL) -m 64M -serial stdio -no-reboot

clean:
ifeq ($(OS),Windows_NT)
	@if exist build rmdir /s /q build
else
	rm -rf build
endif

.PHONY: all run clean
