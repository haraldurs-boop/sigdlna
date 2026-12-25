#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build sigdlna -> dlna.bflt  (bFLT v4, Load-to-RAM) for Sigma EM8623 media players
# (Linux 2.4.22-em86xx, ARMv4T, no-MMU, OABI syscalls).
#
# Requires: arm-none-eabi-gcc + arm-none-eabi-ld, and elf2flt (+flthdr) from the
# elf2flt project (https://github.com/uclinux-dev/elf2flt). If elf2flt/flthdr are
# not on PATH, set ELF2FLT=/path/to/elf2flt FLTHDR=/path/to/flthdr.
#
# The directory scanned on the device is fixed at build time via MEDIADIR (default
# /mnt/hd0 = the player's internal disk mount point).
#
#   MEDIADIR=/mnt/hd0 sh build.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-arm-none-eabi-gcc}; LD=${LD:-arm-none-eabi-ld}
ELF2FLT=${ELF2FLT:-elf2flt}; FLTHDR=${FLTHDR:-flthdr}

# OABI / old ABI (apcs-gnu) => "swi 0x9000<nr>" syscalls, as the 2.4 kernel expects.
ARCH="-march=armv4 -marm -mno-thumb-interwork -mabi=apcs-gnu -mfloat-abi=soft"
# -fno-tree-loop-distribute-patterns: keep gcc from turning our own loops into
#  memcpy/memset calls (there is no libc to link against).
CFLAGS="$ARCH -std=gnu99 -Os -ffreestanding -fno-builtin -fno-stack-protector \
        -fno-tree-loop-distribute-patterns -Wa,--noexecstack \
        -Wall -Wno-unused-function -Wno-misleading-indentation \
        ${MEDIADIR:+-DMEDIADIR=\"$MEDIADIR\"}"

echo "[*] compile"
$CC $CFLAGS -c "$HERE/dlna.c" -o "$HERE/dlna.o"
echo "[*] link (no libc, no libgcc: freestanding OABI/EABI0)"
$LD -T "$HERE/elf2flt.ld" --emit-relocs -e _start "$HERE/dlna.o" -o "$HERE/dlna.elf"
echo "[*] elf2flt -> bFLT"
"$ELF2FLT" -a -r -o "$HERE/dlna.bflt" "$HERE/dlna.elf"
echo "[*] stack 32 KiB"
"$FLTHDR" -s 32768 "$HERE/dlna.bflt" || true
"$FLTHDR" "$HERE/dlna.bflt" || true
echo "built: $HERE/dlna.bflt"
