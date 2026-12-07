# Digital and text apps

## APRS

Positions, stations heard and messages. While it is open, the selected side listens on the region's APRS frequency (144.390 MHz in the US, 144.800 in Europe, 145.175 in Australia), the VFO is put back when it closes, and nothing is saved meanwhile.

The list shows the stations heard, newest first: call, kind and distance when both positions are known. The line under the title says how far the receiver gets: sync words found, good frames, bad checksums.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | pick a station |
| `MENU` | that station's details |
| `1` | send our position report now |
| `2` | messages |
| `0` | the other receive mode |
| `*` | settings |
| `EXIT` | back |

**Beacon.** `1` sends our position report at once. With BEACON set it is also sent every 10, 20 or 30 minutes while the app is open. Timed beacons and acknowledgements wait until nobody else is on the channel.

Settings (`*`): the call sign, typed with the keypad letters, the SSID, the icon, latitude and longitude typed as DDMM.m with `*` flipping north and south or east and west, the beacon time, and the receive mode. They are kept with the radio's settings.

**Messages (`2`).** Who to, the text, SEND, and the last messages to us. A message to us opens by itself unless something is being typed or set, and `MENU` answers it. Numbered messages to us are acknowledged; ours carry a number, and the screen says when the other station has it. They are kept while the radio is on.

**As a mode.** Set MODULATION to APRS and the main screen decodes APRS on its frequency in the background, with the sound off. A station heard shows on the bottom line for 8 seconds with its call, distance and direction; a message to us shows the envelope and is acknowledged; the timed beacon goes out from there too. The list and the messages are in the app when it is opened.

It needs system 1.0.18 or newer, and it is experimental: the receive side has not been tried against a real APRS station on a radio.

## MORSE

The on-radio CW keyer, receiver and tuning controls, in CW RADIO. It opens with the receiver on, and PTT-A and PTT-B are the iambic paddles.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | tune |
| `4` and `6` | the speed, in words a minute |
| `2` | local practice, with no transmission |
| `3` | receive only |
| `*` | the waterfall, receive only; tuning goes back to CW |
| `EXIT` | leave |

It needs a system with RF revision 2. The keyer has separate receive and transmit frequencies and answers a paddle at once, which is the 1.5 version.

## CW BEACON

Sends a line of Morse on the selected side, once or every 1 to 30 minutes. `EXIT` stops the sending first and leaves on the next press.

| Key | What it does |
| --- | --- |
| `MENU` | edit the text, typed on the keypad |
| `1` | send now |
| `2` | repeat on or off |
| `*` and `#` | the interval, 1 to 30 minutes |
| `UP` and `DOWN` | the speed, 5 to 30 words a minute |
| any key | stops a transmission |
| `EXIT` | leave |

## TEXT

Text messages on the selected side's frequency, to and from other radios while the app is open. There are two kinds of packet, and `*` chooses: the UV-5R Mini mod by jakegarrett13-afk, up to 50 characters and answered by the other radio, and the messenger of piotr022's UV_K5_playground, 72 bytes with no answer. Each message starts with the radio's name and a colon (`3` turns that off). The first message after a minute without a packet calls the other radios first, with a DTMF code that opens TEXT on them (`4` turns that off).

| Key | What it does |
| --- | --- |
| `1` | write, with keypad letters and `#` for digits; on a message, answer it |
| `2` | ready messages |
| `3` | the radio's name in front, or not |
| `4` | call the others' radios first, or not |
| `UP` and `DOWN`, `MENU` | pick a message and read it |
| `*` | the packet kind: 5RM or UV-K5 |
| `0` | clear the list |
| `EXIT` | stop sending, then leave |

In the list `<` is received, `>` is sending or sent, `=` was delivered and `!` was not. The bottom line counts sync words and good and bad packets. The seven newest messages are kept while the app is open. Not tried on a radio yet.

## AES TEXT

> Warning: research mode only. Do not use it without a dummy load. The radio's rules forbid encrypted traffic on the air, and the interface has not been reviewed.

Encrypted text in servers and channels, with the processor's AES hardware, laid out like Discord. A password of 8 to 16 characters is a server, and everyone who types it is in it. Each server has channels 0 to 9. The radio follows every server it joined, all on the selected side's frequency and at the same speed.

| Key | What it does |
| --- | --- |
| `1` | write; on a message, answer |
| `3` | speed, power, carrier and name |
| `4` | ask for the messages we missed |
| `UP` and `DOWN`, `MENU` | read |
| `*` | the channel with the newest unread message |
| `0` | clear, or leave a server in the server list |
| `EXIT` | back |

Messages are up to 64 characters plus the name, in one to five packets. Answers come after a random wait, when the channel is quiet. Server names and keys are kept in the external flash unencrypted, never the password. Leaving a server wipes its key.

## MDC ID

Shows the MDC1200 unit number a radio sends with PTT, the numbers as the RT-880 and UV-K5 firmwares know them. Receive only, and it beeps when a number arrives.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | tune |
| `#` | clear the list |
| `EXIT` | leave |

## SUB-GHZ

Records the on and off pulses of cheap remote controls (doorbells, plug sockets, gates) and finds their code: PT2262 and EV1527, which Flipper Zero calls Princeton. Receive only. Nothing is written to flash; the capture lives in a buffer that the cable monitor can hand to a PC as a Flipper `.sub` file with `tools/subget.py`.

| Key | What it does |
| --- | --- |
| `1` | capture for 3 seconds; press the remote meanwhile |
| `5` | find: hold the remote and it sweeps 500 kHz each way, then tunes to the strongest |
| `UP` and `DOWN` | 25 kHz |
| `0` | the next preset frequency: 433.92, 315, 433.42, 434.42, 390, 418 MHz |
| `EXIT` | back |

While it is open the side listens in AM, so the remote's buzz can be heard. On a radio it has seen a remote and found its frequency, but the chip's signal strength follows the pulses too slowly to decode a 265 microsecond code, so decoding needs an SDR. Experimental.
