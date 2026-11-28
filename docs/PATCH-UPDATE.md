# Patch updates over the cable (plan)

Design only: nothing here is written yet. The aim is to update our firmware while the radio runs, in seconds, over
the same cable and 115200 link as the remote control and CHIRP, without PTT-A + `=` and without sending the whole
image. The full cable update stays as it is, for the first install, for going back to stock and for repair.

## What was measured

Four real builds of this branch, plus small edits to the last one (PC, 2026-11-28):

| Change | Image | 4 KB sectors that differ | Patch (compressed) | Sending it at 115200 (estimate) |
| --- | --- | --- | --- | --- |
| One number | 214,504 B | 1 of 53 | 0.3 KB | under 0.1 s |
| One line of text, same length | 214,504 B | 52 of 53 | 1.9 KB | 0.2 s |
| One extra call | 214,536 B | 53 of 53 | 4.9 KB | 0.5 s |
| `d8d2188` → `b624eeb` (fast scan, DW) | 211,496 B | 52 of 52 | 13.1 KB | 1.2 s |
| `b624eeb` → `776afd2` (seven features) | 214,520 B | 53 of 53 | 16.1 KB | 1.5 s |
| `18d5b80` → `776afd2` (three updates at once) | 214,520 B | 53 of 53 | 24.3 KB | 2.2 s |
| Whole image, compressed | 214,520 B | | 149 KB | 13.5 s |

The sizes are zlib's; the radio's own small unpacker will do somewhat worse. For comparison, a full update took about
10 minutes on a radio at 9600 (UPDATE-MODE.md).

What this says: **sending is cheap, but nearly every sector still changes.** One added call moves everything after it.
So sending only the changed sectors saves nothing; a patch must say "copy this from the old build, with these
differences" (as bsdiff does), and the radio must rewrite most of its image anyway. Erasing and writing 53 sectors
should take a few seconds (to be measured).

## How it works

1. The web page or PC tool asks the radio which build it runs: kind (NRF or NRFB), core version, build CRC.
2. It makes the patch from that exact build to the new one. If it doesn't have the old build, it sends the whole new
   body instead, compressed (about 15 s).
3. The radio, still running normally, **builds the new body in the free half of the app slot**, reading the old one
   from flash and the patch from the cable. Nothing in use is touched.
4. It reads the copy back and checks its CRC. If wrong, the copy is dropped and the radio carries on as before.
5. The user confirms on the radio (MENU); the battery must be good. A "ready" record is written and the radio
   restarts.
6. A small **core**, which is never patched, copies the new body over the old one, checks it, marks it done, and
   starts it.

If the power goes during step 6, the checked copy is still there: the core sees the body's CRC is wrong and copies
again from the start. No journal is needed.

```
flash 0x3100  +---------------------+  app.bin (490,240 B)
              | core (~24 KB)       |  never patched; start, cable update mode, UART, flash, copier
              +---------------------+
              | body (up to 228 KB) |  radio, screens, apps; runs from here
              +---------------------+
              | new body            |  built and checked here, then copied up
              +---------------------+
              | records (2 sectors) |  "ready", "done", CRCs
0x7AC00       +---------------------+
```

The body is linked for one address, so it can't simply run from the second half; that is why there is a copy step.

## The core

| In the core | Why |
| --- | --- |
| `start.S`, the PTT-A + `=` check and the whole update mode | a broken body can never take the full update away |
| UART, flash and keypad drivers, a one-line screen message | to copy, and to say what is wrong |
| The body check at power-on and the copier (from RAM) | recovery from a power cut |
| A "send me a body" mode at 115200 when neither copy is good | repair without the full update |

The core starts the body through a fixed header: magic, kind, core interface version, length, CRC, entry address. The
body has its own copies of the drivers it needs, and the core's RAM is handed over, so the two share nothing but that
header and the hand-over record. A change to the core needs a full update; a patch for another core version is refused.

Checking 200 KB at every power-on must not be felt: measure it, and if it is slow check in full only after a patch or
a crash restart (`src/driver/crash.c`).

A new body that starts but crashes: after two crash restarts in a row, the core stops and offers the cable. There is
no old body to go back to, so the recovery is to send one. (Keeping the old body too needs a third copy; see below.)

## The question that decides the plan

**Does stock's bootloader check the app's CRC before it starts it?** The app area head and the `app.bin` entry hold
CRC16s over the whole slot ([FIRMWARE.md](FIRMWARE.md#checksums)), and a patch changes the slot. Not known today.

| Answer | What we do |
| --- | --- |
| It doesn't check | the plan as above |
| It checks the `app.bin` entry's length | make that entry cover only the core, if the bootloader, loader and key check allow it; the body sits after it, still inside the slot |
| It checks the whole slot, and the entry can't be shortened | a power cut during the copy means a radio that won't start: **don't do this plan**, use the in-between option below |

Never rewrite the sector at flash 0x3000 (the head) in the field: a power cut there leaves no app at all.

How to find out: read the bootloader's app check in the emulator, then on a radio with the rescue wires on, change
one padding byte at the end of the slot and see if it starts. Sean would do that write; it needs a full backup first.

**In between, with no risk from the copy:** keep the full update but make it quick: start it from the page (a command
on the 115200 link instead of PTT-A + `=`), at the loader's fastest reliable rate. Not a patch, but no keys to hold.

## The cable commands

On the monitor's link (`src/app/monitor.c`), in CRC-checked binary frames; lost frames are sent again.

| Command | Answer |
| --- | --- |
| `!pu info` | kind, core version, body CRC and length, free space, battery |
| begin: old CRC, new CRC, new length, patch length, kind, core version | ok or the reason why not |
| data: offset, up to 256 bytes, CRC16 | next offset wanted |
| end | CRC of the copy as read back |
| apply | asks on the radio's screen |
| abort | copy dropped |

The radio stops transmitting and leaves CHIRP and the picture stream while a patch comes in. Bluetooth can carry the
same frames later. It is a compile switch (`ENABLE_PATCH_UPDATE`), off until proven.

## The patch format

- Header: both CRC32s and lengths, kind, core version.
- A list of "copy n bytes from old offset p and add these differences" and "here are m new bytes".
- The difference bytes are nearly all zero, so a run-length code plus a small-window unpacker (2 KB) does most of the
  work. RAM is short (about 5 KB free in RAM2), so no 32 KB zlib window.
- Output goes out in 256-byte pages, encrypted as the flash layout wants (32-byte blocks, key from the address).

Fixing functions in place (hot patches) and padding functions so they don't move were also looked at: both waste
flash or limit what can change, and the patch above is already small.

## What keeps it safe

| Danger | Guard |
| --- | --- |
| Wrong kind (NRF / NRFB) | in the patch, the core and the body header; refused by the tool and the radio |
| Patch for another build | old CRC must match before the first byte is taken |
| Bad cable | CRC per frame and over the whole copy, read back from flash |
| Power cut while receiving | the running body isn't touched |
| Power cut while copying | the core copies again at the next power-on |
| Flash worn or a write fails | verify each sector, try again, then stop and say so |
| Calibration and settings | the core can write only the body, the copy and the records, all inside the slot; `PRCT` and `VM` are outside its window. Full update rules don't change |
| Body over the limit (228 KB) | `make` fails with the number; use a full update |
| The core itself is damaged | only a full cable update could touch it; last resort is the case-open rescue, as today |

Room: the image is 214.5 KB of 490 KB. With a 24 KB core, the body can grow only about 15 to 25 KB before the copy no longer
fits. After that: keep the copy compressed, or leave features out.

Signing: not planned. Anyone with the cable can already flash the radio.

## Steps

| # | Step | Done when | Size |
| --- | --- | --- | --- |
| 0 | Find out about the CRC check at power-on | the table above has its answer | small, needs the rescue wires |
| 1 | Split the build into core and body, still flashed as one image | host tests and emulator pass, `update_host.py` too; a person has flashed it and used it | large |
| 2 | Patch maker and unpacker, PC only | every pair of the last 20 builds round-trips; sizes next to the table above | medium |
| 3 | Copier in the core | a PC model cuts the power at every erase and page write, and always ends in a good body | medium |
| 4 | Receive path and cable commands | tested against a fake radio with lost, repeated and broken frames | medium |
| 5 | Web page: "Update" when the connected radio runs an older build; PC tool too | `web_*` host tests; old builds kept on the site so patches can be made | medium |
| 6 | On a radio with the rescue wires on | Sean's steps: patch, power off in the middle, wrong patch, cable out | hardware |
| 7 | Over Bluetooth | | later |

Step 1 is a full update like any other. Patches work from then on.

`tools/mkufw.py` and the flasher guard must learn the new layout and check that the core's update mode is there;
they must not be loosened.

## To decide

1. Step 0 first, or the in-between option (start the full update from the page) first? Suggested: step 0.
2. Confirm on the radio each time, or let a debug build apply without asking? Suggested: always ask, except in debug
   builds.
3. Keep every published build on the site so patches can be made from any of them? Suggested: the last 10; older
   ones get the whole body.
