#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Smoke-test the server logic on a build host under qemu-arm (user mode), WITHOUT
# the target device. qemu-arm emulates OABI "swi" syscalls, so the freestanding
# ELF build runs and serves real HTTP/SOAP on 127.0.0.1:8200. This validates SSDP
# discovery replies, the ContentDirectory tree, DIDL-Lite, posters and HTTP Range
# (including files > 4 GiB) before touching real hardware.
#
# Requires: arm-none-eabi-gcc, qemu-arm, curl.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
MED="$WORK/media"; BIN="$WORK/dlna.elf"
mkdir -p "$MED/Movies/Some Movie (2019)" "$MED/TV/A Show S1"
# a sparse 5 GiB file exercises 64-bit offsets / HTTP Range on >4 GiB content
truncate -s 5000000000 "$MED/Movies/Some Movie (2019)/movie.1080p.x264.mkv"
truncate -s     2000   "$MED/Movies/Some Movie (2019)/poster.jpg"
printf '<movie><title>Some Movie</title></movie>' > "$MED/Movies/Some Movie (2019)/movie.nfo"
truncate -s 350000000  "$MED/TV/A Show S1/Show.S01E02.avi"
truncate -s 350000000  "$MED/TV/A Show S1/Show.S01E10.avi"

ARCH="-march=armv4 -marm -mno-thumb-interwork -mabi=apcs-gnu -mfloat-abi=soft"
arm-none-eabi-gcc $ARCH -std=gnu99 -Os -ffreestanding -fno-builtin -fno-stack-protector \
  -fno-tree-loop-distribute-patterns -Wa,--noexecstack -w \
  -DMEDIADIR="\"$MED\"" -nostdlib -Wl,-e,_start "$HERE/dlna.c" -o "$BIN"
qemu-arm "$BIN" & QP=$!; sleep 1.2
echo "== rootDesc =="; curl -s --max-time 4 http://127.0.0.1:8200/rootDesc.xml | head -c 400; echo
echo "== Browse root =="; curl -s --max-time 4 -X POST http://127.0.0.1:8200/ctl/ContentDir \
  --data '<u:Browse><ObjectID>0</ObjectID><BrowseFlag>BrowseDirectChildren</BrowseFlag><StartingIndex>0</StartingIndex><RequestedCount>0</RequestedCount></u:Browse>' \
  | sed 's/&lt;/</g;s/&gt;/>/g;s/&quot;/"/g;s/&amp;/\&/g'
echo; echo "== Range > 4 GiB =="
MID=$(curl -s --max-time 4 -X POST http://127.0.0.1:8200/ctl/ContentDir \
  --data '<u:Browse><ObjectID>0</ObjectID><BrowseFlag>BrowseDirectChildren</BrowseFlag></u:Browse>' \
  | grep -o 'media/[0-9]*\.mkv' | head -1)
curl -s --max-time 6 -r 4500000000-4500000019 -o "$WORK/r.bin" -D - "http://127.0.0.1:8200/$MID" \
  | sed 's/\r//' | grep -iE '206|Content-Range'
echo "received bytes: $(wc -c < "$WORK/r.bin") (expect 20)"
kill $QP 2>/dev/null || true; wait 2>/dev/null || true
rm -rf "$WORK"
