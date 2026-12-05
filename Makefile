AS		:= nasm
QEMU	:= qemu-system-i386

# ---- toolchain ----
# Pakai cross-compiler i686-elf kalau ada. Kalau tidak ada (mis. Windows/MinGW),
# pakai LLVM: clang dengan target i386-unknown-elf + ld.lld.
ifeq ($(OS),Windows_NT)
  CROSS_GCC := $(shell where i686-elf-gcc 2>NUL)
else
  CROSS_GCC := $(shell command -v i686-elf-gcc 2>/dev/null)
endif

ifneq ($(strip $(CROSS_GCC)),)
  CC      := i686-elf-gcc
  LD      := i686-elf-ld
  TARGET  :=
  LDEXTRA := --no-warn-rwx-segments
else
  # clang tidak ada di PATH? pakai lokasi instalasi LLVM standar di Windows
  CLANG_PATH := $(shell where clang 2>NUL)
  ifeq ($(strip $(CLANG_PATH)),)
    CC := "C:/Program Files/LLVM/bin/clang.exe"
    LD := "C:/Program Files/LLVM/bin/ld.lld.exe"
  else
    CC := clang
    LD := ld.lld
  endif
  TARGET  := --target=i386-unknown-elf
  LDEXTRA :=
endif

CFLAGS  := -m32 -std=gnu11 -O2 -Wall -Wextra -Iinclude -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -mno-sse -mno-mmx -mno-80387 $(TARGET)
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
