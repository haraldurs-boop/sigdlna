# EM8623 stock firmware / update-path analysis

Static analysis of the stock firmware and its GUI "Firmware Update" path, from the
public R110 update package and offline disassembly. Published so others can judge
feasibility of custom firmware.

> **Not executed. Flashing the NOR (especially bank 0) can brick the device, and we
> have not verified a recovery path. Treat everything here as analysis, not a recipe.**
> Full flash backups are a prerequisite before any write; those backups are
> device-specific and are intentionally **not** included in this repository.

## Boot-time recovery hook (confirmed from `/usr/bin/start`)
`/usr/bin/start` reads the first 2 bytes of `/dev/mtdblock/5` and compares to `0x5678`.
If the flag matches **and** `/mnt/hd0/saro_sys/update/recover.stz` exists, it
`mount -t iso9660 -o loop`s it on `/opt` and runs `/opt/recover.sh` as root instead of
continuing the normal boot. Consequences:

* This is **not** an unconditional, flash-free root hook on a healthy boot: the flag
  lives in flash and there is no proven safe way to set/clear it or make it one-shot.
* The ISO mount command does not appear to be validated before the script runs, but
  early NTFS + loop/ISO support on a live unit is unconfirmed.

## GUI "Firmware Update" (strong evidence)
The updater inside `hdplayer.stz` is a **CFI parallel-NOR programmer** that reads, from
the disk's `saro_sys/update/`:
* `hdupdate0.stz` — a **MAMB** image (bootloader @0x0 + a "mambo" ROMFS @0x40000 +
  `linux.bin.gz` @~0xf28e0), i.e. the low NOR bank; and
* `hdupdate.stz` — a **JFFS2** image for `/home`.

Crucially, the updater does **only a size check and a read-back verify — no signature,
no CRC, no version gate**. So a custom-built image in the same format would be accepted
and flashed. The official R110 package contains `hdplayer.sta`, `hdplayer.stz`,
`update/hdupdate.stz`, `update/hdupdate0.stz` and **no `recover.stz`** — claims that the
GUI update auto-invokes the recovery branch above have no supporting evidence.

## Practical implication (opinion)
A realistic "own firmware" route keeps the stock **2.4.22 + EM86xx drivers** (there is
no Sigma source for the video-decode/IDE blocks, and the SoC has no MMU, so a mainline
kernel is both very hard and low-value) and only replaces the **userspace / ROMFS**,
repacked as a MAMB image. Suggested risk ordering if anyone attempts it:

1. Full backups of every `/dev/mtd*` first (prerequisite).
2. Start with the **low-risk `/home` JFFS2** image (`hdupdate.stz`, `mtdblock/3`) — not
   the boot bank, so the system still boots and can be re-flashed from a shell.
3. Only later, with a **proven** recovery path and stable power, touch **NOR bank 0**
   (`hdupdate0.stz`): preserve the bootloader, swap only the payload, and reverse-
   engineer any bootloader checksum first.

The reversible disk-launch method in `root-shell.md` gets you a shell and your own
services **without any of this flash risk**, which is why it is the recommended path.
