#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
as --32 -o build/start.o START.S
gcc -m16 -march=i386 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-builtin -Wall -Wextra -Werror -x c -c MESH.C -o build/main.o
ld -m elf_i386 -T DOS.LD -o build/mesh.elf build/start.o build/main.o
objcopy -O binary build/mesh.elf build/mesh.bin
python3 MZ.PY build/mesh.bin MESHTERM.EXE
