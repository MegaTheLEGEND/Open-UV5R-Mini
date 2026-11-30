# BITCHAT

An extra app ([`web/extra/bitchat.c`](../web/extra/bitchat.c), installed from the Apps page) that joins the public chat of the
[Bitchat](https://github.com/permissionlesstech/bitchat) mesh over Bluetooth LE, by itself. Radios with the app and phones with Bitchat find each
other; no phone has to be there, and a phone doesn't control anything. **Never on a radio, and never with the real phone app.** It needs
a system newer than 1.0.5 (2.5: one with `BT_Raw`; 2.4: one with background apps; 2.1: 1.0.5) and 16 KB in one piece; the page says what to delete.

| Works | Does not |
| --- | --- |
| Finds others and connects, and is found: up to three links at once | More links than three. In a crowd, four radios linked to each other have no place for a fifth |
| Passes on what it gets, of every kind, to its other links (ttl one less, each packet once) | Sync (what was said before it came), routes |
| The public chat: read, write (60 characters) | Private messages to the radio (the Noise protocol), groups, pictures, voice |
| Your name for others, who is here | Reading messages over about 470 bytes, which phones send in fragments (it passes them on) |
| Signs what it sends (Ed25519), checks what it reads | Checking what it only passes on |
| Long messages that came compressed, up to 160 characters shown | Letters the font doesn't have: they show as `?` |

Keys: 1 or MENU write, 2 who is here, 3 the radio's name (Bluetooth and TEXT use it too), 0 clear, UP and DOWN older ones. The bottom line says how many
links there are and how many people are known. Since 2.4 the app goes on after EXIT: the top bar shows Bluetooth's sign, a
message wakes the screen, blinks, beeps and puts an envelope in the bar until the app is opened again (9: EXIT ends it instead). It waits while BLE SCAN, BT SERIAL or
another Bluetooth app is open or the FM radio plays; the remote control's link goes on beside it (2.5). SUB-GHZ, AES TEXT and updates take its RAM: it starts anew after them, its messages gone.
Bitchat must be open on a phone: iOS does not look
for new devices in the background the same way.

Every time the app starts it makes new keys, so others see a new person. Nothing is stored. The radio has no clock: it starts at a date in
the app and takes the latest time anybody announces, signed. Radios alone need no right time; phones don't take old packets, so the radio says who it is
again when it learns the time.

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

## The links

| What | How |
| --- | --- |
| Being found | connectable advertising with the service's UUID, and `FF FF 'U' 'V'` as maker's data: this is a radio |
| Looking | all the time with no link; else 4 s in 16. At most two of the three links are ones the radio made |
| Connecting | 45 ms, 4 s timeout; MTU 517; the service, characteristic and its descriptor by UUID; then told by notifications, says with writes without response |
| Who connected to us | its requests as before; it is asked for 30 to 50 ms |
| 15 s without being ready | dropped, not tried for two minutes. A connection that doesn't come in 6 s is called off |
| The same one twice (an announce with ttl 7 on two links) | the radio takes back the link it made. Between two radios the one with the lower id does |
| Gone without a word | off the list after two minutes without a link, a message or an announcement (a phone doesn't announce itself again while linked) |
| A message comes | the screen comes on, asleep or dark, the green LED blinks three times fast, a beep (2.2; needs the system after 1.0.5) |

## How it is built in

The system's own server has one small service with a 23 byte MTU ([BLUETOOTH.md](BLUETOOTH.md)). `gBtRaw` ([`bt.h`](../src/bt/bt.h))
lets an app take its place: the app gets the ACL packets and the controller's events (`evt`), sends with `le_hci_send_acl_packet`, connects with
`ll_hci_create_conn` and ends links with `ll_hci_disconnect`. With `evt` set, the controller starts with all LE roles and four
places (links, advertising, looking); without, as before. The links' buffers (9.5 KB) are in the Bluetooth heap.
`ll_hci_create_conn` takes the interval, latency and timeout (2 bytes each) and the peer's address type and address, least significant byte first (seen in the linked library; `ble_api.h` of
JieLi's SDK has the same fields).

## Tests

`node tests/bitchat_host.mjs` plays a phone (discovery as iOS and Android do it, packets made and checked with node's Ed25519,
SHA-256 and zlib, refused ones, noise) and then the air between several radios and phones: two radios alone, three in a row with a phone beyond, what is passed
on byte for byte, the same phone both ways, ones that don't answer, six radios. `ONLY=bitchat node tests/userapp_host.mjs --emu` builds it as the page does, puts it into the
built image in the emulator and compares a signature with node's. `python emu/bt_ours.py --isa ../pi32v2-isa --quiet --mesh` runs JieLi's code through a start with all roles, a connection
and calling it off. None of them shows that the real controller holds several links, or that a real phone connects or agrees.
