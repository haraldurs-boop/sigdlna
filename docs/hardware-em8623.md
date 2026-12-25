# Sigma EM8623 media player — hardware & software notes

Reverse-engineering notes for EM8623-class network media players (observed on a
Sarotech Abigs DVP-570X). Collected to help the preservation/retro community; some
points are **confirmed**, others **strong evidence** or **unconfirmed** — labelled
accordingly. Nothing here is device-specific-secret.

## SoC / system (confirmed)
* Sigma Designs **EM8623** family, ARM**v4T**, **no MMU** (µClinux-style).
* Kernel **Linux 2.4.22-em86xx-uc0-sigma** (vendor 2.4 tree, ~2009).
* ~128 MiB RAM. Shell is **BusyBox v1.00 `msh`** (no `$(...)`, no `{ ; }` groups;
  use backticks and simple `for`/`if`).
* User programs are **bFLT v4** flat binaries. Syscalls are **OABI** — `swi 0x9000<nr>`
  (e.g. `exit`=`0x900001`, `socketcall`=`0x900066`, `_llseek`=`0x90008c`). Verified
  by running our own bFLT programs on the device.

## bFLT toolchain quirk (confirmed, important)
The loader expects bFLT relocations/pointer words in **big-endian**, even though the
CPU runs little-endian. A stock `arm-none-eabi` GCC plus the `elf2flt` project's
`elf2flt -a -r` produces exactly this (big-endian relocations), so native code built
this way is format-compatible. Build freestanding (no libc on the device) with
`-mabi=apcs-gnu` (OABI) `-march=armv4 -ffreestanding`. Default bFLT stack is tiny
(~4 KiB) — grow it with `flthdr -s 32768` and keep large buffers in `.bss`, not on
the stack (no MMU = no stack guard).

## Networking (confirmed from kernel modules)
`/lib/modules/2.4.22-em86xx-uc0-sigma/`:
* `8139too` + `mii` — RTL8139 wired Ethernet (`eth0`), the RJ45 LAN port (10/100).
* `rt73` — the only Wi-Fi driver (needs a Ralink rt73 USB dongle; WEP via `iwconfig`,
  WPA2 only via vendor `iwpriv` calls — untested).
* `nfs` + `lockd` + `sunrpc` — **NFS client** (no `nfsd`: the box can mount NFS, not
  serve it).
* No USB-Ethernet host driver (`usbnet`/`cdc_ether`/`asix`/…) is present.

## Ports (from device labelling / manual)
* **USB-A (front):** USB host (for storage sticks).
* **USB-B (rear):** a **Cypress AT2LP (04b4:6830)** mass-storage bridge that exposes
  the *internal disk* to a PC. It is a fixed-function disk bridge, **not** a general
  CPU interface — you cannot drive networking through it.
* **RJ45 LAN 10/100**, HDMI, S-video/composite/component, analog + S/PDIF audio, Ext.IR.
* Internal disk: SATA drive behind an **EM86xx bus-master IDE** path (DMA + 48-bit LBA
  strings present in the kernel), mounted **NTFS** via a Paragon UFSD module. The exact
  IDE channel/DMA behaviour on a given unit is **unconfirmed** without a live `dmesg`.

## Flash layout (`/proc/mtd`, 128 KiB erase) — confirmed on the observed unit
| mtd | region        | size   |
|-----|---------------|--------|
| mtd1| Bootloader    | 256 KiB|
| mtd2| Kernel        | 2 MiB  |
| mtd3| Ramdisk/romfs | 2.75 MiB|
| mtd4| /home (jffs2) | 5 MiB  |
| mtd5| /font (jffs2) | 5.75 MiB|
| mtd6| config        | 256 KiB|
| mtd0| whole device  | 16 MiB |

The root filesystem is a **RAM ramdisk unpacked from romfs at boot** — it resets on
every boot, so changes to `/etc/*` do not persist unless re-applied at boot (see
`root-shell.md`). The romfs is a "mambo"/MAMB image.

## Boot / exec path (confirmed) — the hook point
At boot `/home/start.sh` → `/home/admin`, which `chmod 755`es and runs
`/mnt/hd0/saro_sys/hdplayer.sta` (the GUI player launcher) **from the internal disk**.
`hdplayer.sta` must be a **bFLT** binary — `admin` has no `binfmt_script` path, so a
`#!/bin/sh` text file there will not run, but a flat binary will (`binfmt_flat` is
registered — this is how the stock player loads). This disk-launched, bFLT-required
entry point is what both the root shell and this media server hook into.
