#!/bin/bash
# Builds trios.iso (64-bit PCs) and trios-32.iso (32-bit PCs) from source. "./build.sh 64" or "./build.sh 32" builds one.
# files/ goes on the 64-bit desktop, files32/ on the 32-bit one.
# Needs: gcc (with 32-bit support: gcc-multilib), nasm, binutils, python3 (python3-pil + DejaVu fonts only if kernel/font.h is missing).
set -e; cd "$(dirname "$0")"
[ -f kernel/font.h ] || python3 tools/mkfont.py kernel/font.h
F="-O2 -std=gnu11 -ffreestanding -fno-tree-loop-distribute-patterns -fno-strict-aliasing -Wall -Wno-misleading-indentation -Wno-maybe-uninitialized -Wno-parentheses -fno-pic -fno-stack-protector -fcf-protection=none -fno-asynchronous-unwind-tables"
one(){ local b=$1 O=build/$1 A M D E L ISO FILES
  if [ $b = 32 ]; then A="-m32 -march=pentium4 -mfpmath=sse -mincoming-stack-boundary=2 -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast"; M=elf_i386; D=-DB32; E=entry32; L="--defsym KBASE=0x40100000"; ISO=trios-32.iso; FILES=files32
  else A="-mno-red-zone -Wno-format"; M=elf_x86_64; D=; E=entry; L=; ISO=trios.iso; FILES=files; fi
  mkdir -p $O release; local p=() c x
  for c in kernel/*.c; do gcc $F $A -c "$c" -o "$O/$(basename "$c" .c).o" & p+=($!); done
  for x in "${p[@]}"; do wait "$x"; done
  nasm $D -f bin boot/boot.asm -o $O/boot.bin; nasm -DROOTS="'${ROOTS:-kernel/roots.bin}'" -f elf$b kernel/$E.asm -o $O/entry.o
  ld -m $M -nostdlib -static -z max-page-size=4096 --no-warn-rwx-segments $L -T kernel/link.ld -o $O/kernel.elf $O/entry.o $(ls kernel/*.c | sed "s#kernel/\(.*\)\.c#$O/\1.o#") $([ $b = 32 ] && gcc -m32 -print-libgcc-file-name)
  objcopy -O binary $O/kernel.elf $O/kernel.bin; python3 tools/mkiso.py $O/boot.bin $O/kernel.bin release/$ISO $FILES; }
for v in ${1:-64 32}; do one $v; done
