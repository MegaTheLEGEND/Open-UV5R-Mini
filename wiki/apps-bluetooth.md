# Bluetooth apps

These live under MENU then BLUETOOTH. The menu's BLUETOOTH item, the pairing steps and CHIRP from the PC are on [Bluetooth](bluetooth.md).

## BLE SCAN

Bluetooth LE devices advertising nearby, strongest first, with their name or address, the signal, and a guess at what they are. Receive only. `MENU` shows one device in full.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | pick |
| `MENU` | details, and back |
| `1` | active or passive scanning |
| `0` | clear the list |
| `EXIT` | back |

It needs a Bluetooth backend that can scan. The open build's backend advertises and connects, so on some builds it says that scanning is not there.

## BT BEACON

The radio's own BLE beacon, one at a time, non-connectable: a name, an iBeacon with ranging for "find my device" apps, or an Eddystone URL. Phones see it in any BLE scanner. Advertising stops when the app is left.

| Key | What it does |
| --- | --- |
| `1` | the radio's name |
| `2` | iBeacon |
| `3` | the URL |
| `MENU` | start and stop |
| `UP` and `DOWN` | the advertising interval |
| `EXIT` | back |

## BT SERIAL

A small terminal on the Bluetooth serial link (the Nordic UART service). It shows what the phone or PC sends and can send a few lines back. Remote control and app installs over Bluetooth need this one.

| Key | What it does |
| --- | --- |
| `MENU` | type a line, with keypad letters and `#` for digits; `MENU` sends it |
| `1` | send `PING` |
| `2` | send the selected side's frequency |
| `5` | pairing mode, and the passkey shows here |
| `0` | clear the screen |
| `9` | REMOTE: keep the link after `EXIT` for the remote control; `9` again turns it off |
| `EXIT` | back |

Lines starting with `!` are the remote control's commands and are answered over the link.

## BT CHIRP

CHIRP programming over Bluetooth, the same protocol as the cable. While it is open the radio advertises under its own name.

1. Start `tools/ble_serial.py` on the PC; it offers the link as a TCP port.
2. In CHIRP, Radio, then Download or Upload, port `Custom...`, `socket://localhost:5005`, radio Baofeng UV-5R Mini.
3. Each download or upload is one session; the app stays open for the next one. After an upload the radio loads the new channels at once.
4. `5` puts the radio in pairing mode, `EXIT` closes the link.

## BT INFO

What the linked Bluetooth backend can do, whether a link is up, the radio's own address if the backend knows it, and the first bytes of the firmware's Bluetooth info area, read only and raw. It refreshes every second and any key goes back.

## FIND HUB

The radio as a tracker in Google's Find Hub network: it sends the network's BLE frame with a key of yours, and Android phones that hear it report where. End to end encrypted for you, and the secret never reaches the radio.

| Key | What it does |
| --- | --- |
| `0` to `9` | the 40 digit key; after `*`, `1` to `6` are A to F |
| `DOWN` | take one digit back |
| `MENU` | keep the key, then turn the tracker on and off |
| `EXIT` | back |

The key is made on a PC with the advertisement key of GoogleFindMyTools, which also registers the tracker with your Google account. It is kept in the external flash, not in the settings log. The frame is sent at intervals, because with Bluetooth on the processor runs at 160 MHz and cannot rest. The BLE address stays the same on purpose, as the specification asks, so a phone that is not yours can see that a tracker travels with it. It is not a Fast Pair device, so Google's own app does not list it. Experimental, and not tried on a radio yet.

## BITCHAT

The [Bitchat](https://github.com/permissionlesstech/bitchat) mesh over Bluetooth, by itself: radios with the app and phones with Bitchat find each other, share a public chat, and can have private ones. The radio passes on what it hears, so two radios out of range of each other still talk through a third. Up to three links at once.

| Key | What it does |
| --- | --- |
| `1` or `MENU` | write to everyone |
| `2` | who is here; there `UP`, `DOWN` and `MENU` open a private chat with that person |
| `3` | the radio's name, which Bluetooth and TEXT use too |
| `9` | stay on after `EXIT`, or not |
| `0` | clear |
| `UP` and `DOWN` | older messages |
| `*` | the marks: whose message is private, and how far it got |

A private chat has the same keys, and `2` there shows the fingerprints of both keys to compare with the phone. The list marks a message from ANN as `*ANN:`, one to ANN as `>ANN:`, and ends with `~` for waiting, `-` sent, `+` came, `++` read, or `!` for no answer.

Since 2.4 the app goes on after `EXIT`: the top bar shows Bluetooth's sign, and a message wakes the screen, blinks, beeps and puts an envelope in the bar until the app is opened. `9` makes `EXIT` end it instead. It waits while another Bluetooth app is open or the FM radio plays; the remote control's link stays up beside it. SUB-GHZ, AES TEXT and updates take its RAM, so it starts again after them with its messages gone. Every start makes new keys, so others see a new person, and nothing is stored. The phone app has to be open. The public chat has been used with a phone; the private chats have not been tried with the real phone app.

The mesh protocol, as far as the app uses it, is in [BITCHAT.md](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/BITCHAT.md).

## AUDIO LINK

Sends what the radio hears to your phone over the Bluetooth link, where the Remote page plays it with its Listen button. Analog sound comes from the receive-audio wire while the main screen has the squelch open; while a digital mode runs, only the decoded voice goes out. About 4.4 KB/s, phone-call quality. Bluetooth headphones cannot play it, because the radio only does Bluetooth LE.

| Key | What it does |
| --- | --- |
| `MENU` | on and off |
| `EXIT` | back, and the sending goes on |

It needs a system with AUDIO LINK and the receive-audio wire.

## BLE SPAM

> Warning: it interferes with other people's phones. Own devices only. Flooding other people's phones is interference with a radio service and is illegal in most countries, and a phone at the other end of a street is not yours to test on.

Advertises, over and over, the frames phones react to as if a device of theirs were nearby: Apple's pairing and nearby-action pop-ups, Google's Fast Pair, Samsung's EasySetup, Microsoft's Swift Pair, and a name flood that fills a Bluetooth settings list. The payloads are the same as Flipper Zero's BLE Spam.

| Key | What it does |
| --- | --- |
| `1` to `8` | the kind of frame; `0` or `9` picks one at random each time |
| `MENU` | start and stop |
| `UP` and `DOWN` | the advertising interval |
| `EXIT` | back |

The screen says whether the radio's controller took each frame (`ADV OK`, `ADV ?` or `ADV ERR`) and how long a new address took, because a phone ignores an address it has just seen and a new one is most of why the frame works. `MENU` gives the radio's own Bluetooth link back, which the app needs to change address each time. Own devices only.
