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

> Status: **running on real EM8623 hardware and confirmed on a TV.** Validated first
> under `qemu-arm` (user mode, OABI), then on a Sarotech Abigs DVP-570X serving its
> own disk over the LAN: SSDP discovery, browsing, DIDL-Lite, posters and HTTP Range
> (incl. files > 4 GiB, verified by seeking past the 2 GiB and 4 GiB marks) all work,
> and a Philips Titan OS TV discovers the server and plays 720p H.264 MKV/AVI from it
> directly. Real-hardware testing also surfaced one bug the emulator did not — SSDP
> `M-SEARCH` replies — now fixed (see *Real-hardware notes* below). See `docs/` for
> the reverse-engineering notes that made it possible.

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

## Real-hardware notes
Validating on an actual EM8623 player surfaced one issue the `qemu-arm` run could not:

* **SSDP `M-SEARCH` replies.** The header lookup matched a header name as a bare
  substring, so `ST:` was found inside the `HOST:` line that precedes it in every
  `M-SEARCH`. The server parsed the wrong value and so never answered active
  discovery queries — no TV could find it, even though HTTP and SOAP worked
  perfectly. Header names are now matched only at the start of a line. (Confirmed on
  the device: `M-SEARCH` went from zero replies to the expected five.)

Large-file streaming, for the record, needed no fix: `_llseek`/`O_LARGEFILE` Range
requests were verified on the real 2.4 NTFS driver at offsets past 2 GiB and 4 GiB,
and a 720p MKV with DTS audio streamed and played end-to-end (whether a given file
actually *plays* then depends on the TV's own codec support, not the server).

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
