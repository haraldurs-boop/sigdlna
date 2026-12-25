# Getting a root shell on a stock EM8623 player (reversible, authenticated)

This describes how to obtain a root shell **on a player you physically own**, using
only the internal disk — **no flashing, fully reversible**. It needs physical access
to the rear USB-B port. See `hardware-em8623.md` for the boot/exec path this relies on.

> Dual-use note: this is ordinary "rooting your own device" for preservation/repair,
> like the Networked Media Tank / Popcorn Hour scene. It requires physical possession.
> It does **not** include any credentials, and it ends in an **authenticated** service,
> not an open backdoor. Do not apply it to hardware you do not own.

## Mechanism
At boot, `/home/admin` runs `/mnt/hd0/saro_sys/hdplayer.sta` (a bFLT binary) from the
disk. The disk is plain NTFS, writable from any PC over the rear USB-B bridge. So:

1. Keep a copy of the real player, then put our own bFLT at that path which starts a
   telnet daemon and then execs the real player. BusyBox on the device already provides
   `telnetd`, `login`, `mount`, etc.
2. Because the root filesystem is a RAM ramdisk that resets each boot, a small boot
   script (run by the launcher) re-creates the account/securetty and starts the daemon
   on every boot.

## Steps (on your PC, with the disk mounted over USB-B)
1. **Back up the real player** first (so the box still works if you revert):
   `cp /mnt/<disk>/saro_sys/hdplayer.stz  /mnt/<disk>/saro_sys/hdplayer.real.stz`
2. Place a tiny bFLT **launcher** at `saro_sys/hdplayer.sta` that does
   `execve("/bin/sh", {"sh","/mnt/hd0/saro_sys/boot.sh"})`. (Build with the same
   freestanding `arm-none-eabi` + `elf2flt` recipe as `sigdlna`; a ~250-byte stub.)
3. Place `saro_sys/boot.sh` (below).
4. Unmount cleanly (clears the NTFS dirty bit), reconnect the disk to the player, boot,
   then `telnet <player-ip>` and log in as `root`.

## `boot.sh` (authenticated — generate your OWN password)
Generate an MD5-crypt hash on your PC and paste **your** hash where shown (do **not**
reuse anyone else's):

```
openssl passwd -1 'choose-a-password'      # prints $1$....  (µClibc crypt accepts $1$)
```

```sh
#!/bin/sh
BB=/bin/busybox
P=/mnt/hd0/saro_sys
# pseudo-terminals + allow root login on ptys (BusyBox login checks /etc/securetty)
$BB mount -t devpts devpts /dev/pts 2>/dev/null
for n in 0 1 2 3 4 5 6 7 8 9; do echo "pts/$n" >> /etc/securetty; done
# set the root password in the (RAM) /etc/shadow  -- PUT YOUR OWN $1$ HASH HERE
echo 'root:$1$REPLACE_WITH_YOUR_OWN_HASH:10933:0:99999:7:::' > /tmp/s
$BB grep -v '^root:' /etc/shadow >> /tmp/s; $BB cat /tmp/s > /etc/shadow; $BB rm -f /tmp/s
# authenticated telnet (BusyBox telnetd here is standalone-only; it binds the port)
/usr/sbin/telnetd -p 23 -l /bin/login </dev/null >/dev/null 2>&1 &
# (optional) start your own services here, e.g. the sigdlna media server:
# $BB chmod 755 "$P/dlna.bflt"; "$P/dlna.bflt" </dev/null >/dev/null 2>&1 &
# finally launch the real player
$BB chmod 755 "$P/hdplayer.real.stz"
exec "$P/hdplayer.real.stz" "$@"
```

Notes:
* The stock firmware also has an FTP account (`saro`, uid 0) that ships with an **empty
  password** — a root-equivalent backdoor. If you expose the device, close it: give
  `saro` your password hash in `/etc/passwd` (rebuilt in `boot.sh` the same way), or
  remove the account.
* BusyBox `telnetd` here works **standalone only** (inetd mode fails to bind). Telnet is
  plaintext — use it only on a trusted/isolated LAN.

## Revert
Restore the original player and remove the hook:
`cp /mnt/<disk>/saro_sys/hdplayer.real.stz /mnt/<disk>/saro_sys/hdplayer.sta`
(and delete `boot.sh`). Clean-unmount, reboot — back to stock.
