# BITCHAT

An extra app ([`web/extra/bitchat.c`](../web/extra/bitchat.c), installed from the Apps page) that joins the public chat of
[Bitchat](https://github.com/permissionlesstech/bitchat) over Bluetooth LE, through one phone in range. **Never on a radio, and
never with the real phone app.** It needs a system newer than 1.0.3 and 16 KB in one piece; the page says what to delete.

| Works | Does not |
| --- | --- |
| The public chat: read, write (60 characters) | Private messages (the Noise protocol), groups, pictures, voice |
| Your name for others, who is here | Messages over about 470 bytes, which the phone sends in fragments |
| Signs what it sends (Ed25519), checks what it reads | Passing messages on: the radio has one link, and the phone connects to it |
| Long messages the phone compressed, up to 160 characters shown | Letters the font doesn't have: they show as `?` |

Keys: 1 or MENU write, 2 who is here, 3 the radio's name (Bluetooth and TEXT use it too), 0 clear, UP and DOWN older ones. Bitchat must be open on the phone: iOS does
not look for a new device in the background the same way.

Every time the app opens it makes new keys, so others see a new person. Nothing is stored. The radio has no clock: it takes the
time from the first signed announcement it gets, and says nothing before that.

## The protocol, as far as it is used

Worked out from the iOS app's source (public domain, Unlicense). Nothing is taken from the Android app (GPL-3.0).

| What | Value |
| --- | --- |
| Service, characteristic | `F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C`, `A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D` (write, write without response, notify) |
| Packet | version 1, type, ttl 7, time (ms since 1970, 8 bytes), flags, payload length (2), sender (8), [recipient (8)], payload, [signature (64)]; big endian. Version 2 has a 4 byte length and may have a route |
| Flags | 1 recipient, 2 signature, 4 compressed (the original length first, then raw deflate), 8 route, 16 answer to a sync request |
| Types | 1 announce, 2 public message, 3 leave; others are ignored |
| Announce | type, length, value: 1 name, 2 Noise public key (32), 3 Ed25519 public key (32) |
| Sender | the first 8 bytes of the SHA-256 of the Noise public key |
| Signed | the packet with ttl 0, without signature and its flag, padded to the next 256 bytes with the count of bytes added |

The phone builds the packet again to check it, and compresses payloads of 100 bytes and more while doing so. Ours stay below
that, or the signature would not fit. The Noise key is 32 random bytes: there is nothing behind it, so a private message to the
radio gets no answer.

## How it is built in

The system's own server has one small service with a 23 byte MTU ([BLUETOOTH.md](BLUETOOTH.md)). `gBtRaw` ([`bt.h`](../src/bt/bt.h))
lets an app take its place: the app gets the ACL packets as they come, sends its own with `BT_AclSend`, and may set the
advertising data and one byte of the address (so that a phone doesn't mix it up with the serial link's services it remembers).
BITCHAT has its own L2CAP and ATT server with an MTU of 517.

## Tests

`node tests/bitchat_host.mjs` plays the phone: discovery as iOS and Android do it, packets made and checked with node's Ed25519,
SHA-256 and zlib, refused ones, noise. `ONLY=bitchat node tests/userapp_host.mjs --emu` builds it as the page does, puts it into the
built image in the emulator and compares a signature with node's. Neither shows that a real phone connects or agrees.
