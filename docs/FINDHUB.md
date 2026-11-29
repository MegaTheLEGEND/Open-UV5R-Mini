# FIND HUB: the radio as a Find Hub tracker

MENU → BLUETOOTH → **FIND HUB** (`src/app/findhub.c`). **Experimental and not in a build by default**: add it on
the web page (Apps, or the picker when building), or build with `ENABLE_APP_FINDHUB=1`. The radio
sends the Bluetooth frame of Google's Find Hub network with a key of yours. Android phones that hear it report where they
are, encrypted for you. **Tested on the PC and in the emulator only; never on a radio.**

## What it can't do

| | |
| --- | --- |
| Show up in Google's own Find Hub app | no: that takes a Fast Pair device Google has certified. You look it up with [GoogleFindMyTools](https://github.com/leonboe1/GoogleFindMyTools) on a PC |
| Be added in the app later | not without Google: an uncertified device is refused unless Google has put your account on its allowlist |
| Work with the radio switched off or the battery flat | no |
| Work with no Android phone near | no. In a quiet place Google may also hold a report back until several phones have heard it |
| Ring, or take a key from Google by itself | no, it only sends |
| Hide from others | no, on purpose: the frame is the kind phones warn about when a tracker that isn't theirs travels with them. Only put it on your own things |

Its identifier never changes, so someone who knows it can recognise the radio nearby. A certified tracker changes it.

## Setting it up

You need a PC with Python and Chrome, and a Google account that is used on an Android phone with Find Hub switched on.

1. Get GoogleFindMyTools and follow its README. It is not part of this project, and it signs in to your Google account:
   read what it does first.
2. Run `python main.py` and sign in.
3. At the list of devices press `r` (register a new microcontroller device). It shows an **advertisement key**: 40 digits.
4. On the radio: MENU → BLUETOOTH → FIND HUB.
5. Send the key: connect the radio **with the cable** on the
   [web page](https://megathelegend.github.io/Open-UV5R-Mini/remote.html), Tools, *Find Hub key*. (Not over Bluetooth:
   that needs BT SERIAL open, and the key needs FIND HUB open.) Or type it on the radio, see below.
6. The radio says `ON`, and `SENDING` for 5 seconds each minute.
7. Leave the app. It goes on in the background.
8. To see where the radio is: `python main.py`, pick the device. **Run it at least every 4 days**, or Google stops taking
   reports for it.

Treat the key as private. It is not a password to your account, but it identifies the radio.

## Keys

| Key | |
| --- | --- |
| `0`–`9` | the key's digits |
| `*`, then `1`–`6` | A–F |
| DOWN | take the last one back |
| MENU | keep a whole key; otherwise on / off |
| EXIT | drop what is typed; leave |

Over the link, with the app open: `app key HEX40`, `app on`, `app off`.

## How it works

| | |
| --- | --- |
| Frame | `02 01 06 19 16 AA FE 41`, the 20-byte identifier, `00`: service data for 0xFEAA, type 0x41 (Find Hub Network accessory specification 1.3). Not connectable, a random static address |
| When | 5 s in every 60 s, from 10 s after power-on, also asleep with the screen off. With Bluetooth on the CPU runs at 160 MHz and can't rest, so not all the time |
| Not while | another Bluetooth app, FM RADIO or the FM broadcast receiver is in use, an app or update is being written, or something is heard |
| Kept | in the external flash at `0x9FD0`, behind the settings log ([RE-NOTES](RE-NOTES.md)): switching off doesn't lose it. After two new keys in a row the next one may not last over power-off until the settings have been saved some more times |
| Battery | not measured |

Checked by `node tests/findhub_emu.mjs` (an image built with `ENABLE_APP_FINDHUB=1` in the emulator) and `tests/settings_host.py` (the key stays when
the settings sector is erased).
