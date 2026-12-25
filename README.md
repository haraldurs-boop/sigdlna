# sigdlna

A tiny, self-contained **DLNA / UPnP MediaServer** for very old **Sigma Designs
EM8623**-class network media players (e.g. the Sarotech Abigs DVP-570X) running
their stock **Linux 2.4.22**, **ARMv4T without an MMU**, **µClibc / bFLT**.

It turns such a player — or any no-MMU 2.4 box with an Ethernet port and a disk —
into a media server that smart TVs can browse and play from over the LAN. The TV
does the decoding; the player just lists files and streams bytes. No transcoding,
no database, **no external libraries, no libc at all** — one ~900-line freestanding
C file that talks to the kernel through raw OABI syscalls and builds to a bFLT flat
binary with `elf2flt`.

> Status: **validated under `qemu-arm` (user mode, OABI)** — discovery, browsing,
> DIDL-Lite, posters and HTTP Range (incl. files > 4 GiB) all work. Running on real
> EM8623 hardware and playback on physical TVs is the next step; this README will
> be updated once that is confirmed. See `docs/` for the reverse-engineering notes
> that made it possible.

## Why this is unusual
Normal DLNA servers (minidlna, Plex, …) need an MMU, a C library, SQLite and image
libraries. The EM8623 has **no MMU** (so `fork()` is unavailable and modern packages
will not build or run) and the stock root filesystem ships **no shared libraries**.
`sigdlna` is therefore written as a single freestanding translation unit:

* one process, `select()` + non-blocking sockets, fixed client slots in `.bss`
  (no `fork`, no `malloc`);
* raw OABI syscalls (`swi 0x9000xx`) — `socketcall`, `_llseek`, `getdents64`, … ;
* its own tiny string/number/XML helpers (including a division-free 64-bit decimal
  formatter, so no `libgcc` is needed either);
* `_llseek`/`O_LARGEFILE` throughout for correct HTTP Range on files > 4 GiB.

## Features
* UPnP **ContentDirectory** + **ConnectionManager** (the DMS-1.50 minimum) and SSDP
  discovery; replies tuned for the native DLNA browsers on LG webOS and Philips
  Titan OS (stable UUID from the NIC MAC, `X_DLNADOC`, `DLNA.ORG_OP=01` byte-seek
  flags, `HEAD` handled like `GET`).
* Recursive, hierarchical browse mirroring the disk, with server-side **natural
  sort** (so `S01E2` sorts before `S01E10`), **empty/Sample folder pruning**,
  **title cleanup** (`<title>` from a sibling Kodi `.nfo`, else filename tidy-up),
  **posters** (`albumArtURI` + a JPEG `<res>` from `poster.jpg`/`folder.jpg`,
  served from `/art/<id>.jpg`), and **single-movie-folder flattening** so a genre
  folder shows a wall of movie posters instead of sub-folders.

## Build
```
MEDIADIR=/mnt/hd0 sh build.sh      # -> dlna.bflt
```
Needs `arm-none-eabi-gcc`/`-ld` and `elf2flt`/`flthdr` (see comments in `build.sh`).
`MEDIADIR` is the directory scanned on the device (the player's disk mount point).

## Test without hardware
```
sh test-qemu.sh                    # runs under qemu-arm, exercises HTTP/SOAP/Range
```

## Getting it onto a device
`docs/root-shell.md` explains how to obtain a (reversible, authenticated) root shell
on a stock player and have it launch `dlna.bflt` at boot, and `docs/hardware-em8623.md`
documents the board, kernel, bFLT format and flash layout. `docs/firmware-analysis.md`
analyses the stock firmware-update path (**analysis only — not executed; flashing
risks bricking**).

## Safety / scope
This targets **discontinued hardware you physically own**, in the spirit of
right-to-repair and preservation (the same scene that kept the Networked Media Tank /
Popcorn Hour devices alive). The root method requires physical USB access to your own
device, keeps everything reversible, and uses an **authenticated** telnet login whose
password **you** generate — no credentials are shipped here. Do not use any of this on
hardware you do not own.

## Authorship
`sigdlna` was built through human–AI collaboration: a human directing the project,
doing all physical hardware work and decisions, and an AI coding assistant (Anthropic's
Claude) doing reverse-engineering analysis and writing the code, under the human's
review. A second AI model was consulted for DLNA/TV-compatibility and no-MMU
architecture review.

## License
GPL-3.0-or-later. Copyright (C) 2026 haraldurs-boop. See `LICENSE` and `COPYING`.
