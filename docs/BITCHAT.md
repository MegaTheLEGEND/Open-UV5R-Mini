# BITCHAT

An app ([C++, several files](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/tree/main/bitchat) since 3.1, which changed nothing else; installed from the Apps page) that joins the
[Bitchat](https://github.com/permissionlesstech/bitchat) mesh over Bluetooth LE, by itself: the public chat, and private ones. Radios with the app and phones with Bitchat find each
other; no phone has to be there, and a phone doesn't control anything. The public chat has been used with
a phone (2.1); **the private chats (3.0) were never on a radio or with the real phone app.** It needs
system 1.0.7 (2.5: 1.0.6) and, up to 1.0.7, 16 KB of the main flash in one piece; later systems keep it in the external flash.

| Works | Does not |
| --- | --- |
| Finds others and connects, and is found: up to three links at once | More links than three. In a crowd, four radios linked to each other have no place for a fifth |
| Passes on what it gets, of every kind, to its other links (ttl one less, each packet once) | Sync (what was said before it came), routes |
| The public chat: read, write (60 characters) | Groups, pictures and voice (a private picture is at least announced) |
| Private chats, encrypted end to end (Noise XX), also through others: six at once, with the marks of what came and was read | Mail kept for people who are away (couriers), the board, bridges, the internet (Nostr), payments |
| Fingerprints of both keys, to compare | Verifying by QR code, vouching, favourites |
| Your name for others, who is here; answers a ping | Packets in fragments that are over 700 bytes together (it passes them on) |
| Signs what it sends (Ed25519), checks what it reads | Checking what it only passes on |
| Long messages that came compressed, up to 160 characters shown | Letters the font doesn't have: they show as `?` |

Keys: 1 or MENU write to all, 2 who is here (there UP, DOWN and MENU: a private chat with that person), 3 the radio's name (Bluetooth and TEXT use it too), 0 clear, UP and DOWN older ones. The bottom line says how many
links there are and how many people are known. In a private chat 1 or MENU writes, 2 shows the fingerprints: what the phone shows of the radio must be OURS, and THEIRS what the phone calls its own.
The chat's list has everything: `*ANN:` is private from ANN, `>ANN:` private to ANN, and its end says how far it is: `~` waits, `-` sent, `+` came, `++` read,
`!` nobody answered. A message that comes is "read" when its line is on the screen's list, not while the radio only beeps.
Since 2.4 the app goes on after EXIT: the top bar shows Bluetooth's sign, a
message wakes the screen, blinks, beeps and puts an envelope in the bar until the app is opened again (9: EXIT ends it instead). It waits while BLE SCAN, BT SERIAL or
another Bluetooth app is open or the FM radio plays; the remote control's link goes on beside it (2.5). SUB-GHZ, AES TEXT and updates take its RAM: it starts anew after them, its messages gone.
Bitchat must be open on a phone: iOS does not look
for new devices in the background the same way.

Every time the app starts it makes new keys, so others see a new person and private chats begin anew. Nothing is stored. The radio has no clock: it starts at a date in
the app and takes the latest time anybody announces, signed. Radios alone need no right time; phones don't take old packets, so the radio says who it is
again when it learns the time.

## The protocol, as far as it is used

Worked out from the iOS app's source (public domain, Unlicense). Nothing is taken from the Android app (GPL-3.0).

| What | Value |
| --- | --- |
| Service, characteristic | `F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C`, `A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D` (write, write without response, notify) |
| Packet | version 1, type, ttl 7, time (ms since 1970, 8 bytes), flags, payload length (2), sender (8), [recipient (8)], payload, [signature (64)]; big endian. Version 2 has a 4 byte length and may have a route |
| Flags | 1 recipient, 2 signature, 4 compressed (the original length first, then raw deflate), 8 route, 16 answer to a sync request |
| Types | 1 announce, 2 public message, 3 leave; for us only: 10 handshake, 11 encrypted, 26 ping (27 pong); 20 a fragment; others are passed on and ignored |
| Fragment | id (8), number (2), how many (2), the type, then a piece of the whole packet |
| Announce | type, length, value: 1 name, 2 Noise public key (32), 3 Ed25519 public key (32) |
| Sender | the first 8 bytes of the SHA-256 of the Noise public key |
| Signed | the packet with ttl 0, without signature and its flag, padded to the next 256 bytes with the count of bytes added |

The phone builds the packet again to check it, and compresses payloads of 100 bytes and more while doing so. Ours stay below
that, or the signature would not fit.

## Private chats

| What | How |
| --- | --- |
| Agreeing on keys | `Noise_XX_25519_ChaChaPoly_SHA256`, empty prologue and payloads, messages of 32, 96 and 64 bytes in packets of type 10. The other's static key must fit its id |
| Both begin at once | the one with the lower id goes on, the other answers it |
| A new beginning from somebody we have a chat with | taken; the old keys are good until it is done. Ours that weren't answered are said again |
| Something encrypted comes, no keys | we begin |
| Nobody answers | given up after 10 s (20 s when they began), begun again, three times in all. At most ten a minute |
| Encrypted (type 11) | a counter (4 bytes, big endian), then ChaCha20-Poly1305 with it as the nonce, nothing beside it. A counter that came already, or is more than 32 behind, is refused |
| Inside | a kind, then: 1 a message (type, length, value: 0 its id, a UUID; 1 the text), 2 read and 3 came (the id), 20 a file, others ignored |
| On the air | filled up to 256 bytes where that is one piece, as the phones do, so the length says nothing. The public things are who, to whom and when |

The curve multiplications take some tenths of a second each, a handshake four of them. They are in the system ([`driver/crypt.c`](../src/driver/crypt.c): SHA-256, SHA-512,
HMAC, Ed25519, X25519, ChaCha20-Poly1305, for any app) because the app had no room left. X25519 takes the same steps whatever the key; the signing does not.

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
on byte for byte, the same phone both ways, ones that don't answer, six radios. Private chats are held against a Noise of the test's own on node's cryptography
(`tests/noise_ref.mjs`): either begins, both do, a forgotten chat, receipts, replays, rubbish, wrong keys, fragments, through another radio. `node tests/crypt_host.mjs` has the
cryptography against node and the RFCs. `ONLY=bitchat` and `ONLY=crypt node tests/userapp_host.mjs --emu` build it as the page does, put it into the
built image in the emulator and compare what the system's cryptography gives there with node's. `python emu/bt_ours.py --isa ../pi32v2-isa --quiet --mesh` runs JieLi's code through a start with all roles, a connection
and calling it off. None of them shows that the real controller holds several links, or that a real phone connects or agrees.
