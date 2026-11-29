# Text messages

Two apps, both sending text with the BK4819's own FSK modem on the selected side's frequency, while they are open. Neither
has been tried on a radio.

| App | Switch | What |
| --- | --- | --- |
| TEXT | `ENABLE_APP_TEXT` (on) | 5RM messages and the UV-K5 messenger (`*` changes) |
| AES TEXT | `ENABLE_APP_TEXTAES` (off) | **Research mode only. Do not use it without a dummy load.** The same, encrypted |

## Keys

| Key | What |
| --- | --- |
| 1 | write (keypad letters, F for digits, `*` deletes, MENU sends); on a message: answer |
| 2 | TEXT: ready messages |
| 3 | AES TEXT: speed, power, carrier, room, name (MENU changes) |
| 4 | AES TEXT: ask the others for the messages we missed |
| UP / DOWN, MENU | pick a message, read it |
| `*` | TEXT: 5RM or UV-K5 |
| 0 | clear the list |
| EXIT | stop sending, back, leave |

In the list `<` is received, `>` is sending or sent, `=` was delivered, `!` was not. The bottom line counts sync words found
and good and bad packets. The seven newest messages are kept while the app is open; there is no RAM to keep them longer. PTT in
TEXT is voice on the same frequency.

## 5RM messages

The packets of the UV-5R Mini mod by jakegarrett13-afk
([app_text.h](https://github.com/jakegarrett13-afk/UV-5R_MINI_RADIO_MOD/blob/main/fw/native/app_text.h), GPL-3.0). Only its
protocol is used, worked out by reading; the code here is ours. The packet is in [`src/radio/txt.h`](../src/radio/txt.h).

| What | Value |
| --- | --- |
| Modem | FSK, 450 baud, REG_58 `0x0301`, REG_72 4646, sync `30 72 57 6C`, 32 bytes, no CRC of the chip |
| Sent with | deviation 1300 (narrow 1200) in REG_40, REG_2B 5 (no audio filters), no tone, the microphone off |
| Message | up to 50 characters in one or two packets, in one transmission |
| Reply | 250 ms after the last packet, when the frequency is quiet |
| No reply | again after 1.7 to 2.1 s, eight times |
| Receiver | 550 Hz low, and 200 to 800 Hz around that with each try: the mod found two Minis hear each other there |

## UV-K5 messages

The messenger of [UV_K5_playground](https://github.com/piotr022/UV_K5_playground) sends the text, 0 at its end, in the 72
bytes of the stock UV-K5's AirCopy. It has no numbers and no replies, so a message is sent once. That project has no licence, so
nothing of it is used. The modem's values are the stock AirCopy's, from egzumer's firmware (Apache-2.0): 1200 baud, REG_58
`0x00C1`, REG_72 `0x3065`, the chip's CRC and scrambler on. AirCopy never sets the sync word, so it is the one the BK4819
starts up with (`85 CF AB 45`).

## AES TEXT

**Research mode only. Do not use it without a dummy load.** It is there to try out the AES block of the AC695N
([`src/driver/aes.c`](../src/driver/aes.c), registers in [RE-NOTES](RE-NOTES.md)). The app says so first and waits for `*`. It
starts with low power. If the block gives a wrong answer to a known one, the app does nothing.

| What | How |
| --- | --- |
| Key | a passphrase of 8 to 16 characters, the same on both radios; 20,000 turns of AES make two keys of it |
| Text | AES-128 in counter mode; every packet has 5 random bytes of its own (the chip's random number generator) |
| Check | 6 bytes of AES-CMAC over the whole packet, replies too; a packet that does not match is thrown away |
| Message | up to 50 characters in one to three packets of the 5RM modem |
| Kept | nothing: the passphrase and keys are wiped when the app is left |

All radios with the same passphrase, room, frequency and speed are a group.

| What | How |
| --- | --- |
| Rooms | 0 to 9, each with keys of its own made from the passphrase; only the open one is read. Changing it clears the list |
| Names | up to 5 characters in front of each message; `R` and the radio's number until it is set |
| Answers | everyone who read a message answers after a random wait, when the frequency is quiet. The bottom line shows how many and the last one's name. It is sent again only if nobody answers |
| Missed messages | 4 sends what we have (the last seven's numbers, encrypted). The others pass on what is missing, once each, still with the sender's name. A radio that hears another do it drops its own copy |
| Speed | 150, 300, 450 (default), 1200, 2400 or 4800 baud. The chip's receive filter is wider for the last two. One packet takes 2.8 s at 150 and 0.16 s at 4800. All radios must have the same one |
| Power | LOW (default) or HIGH, the radio's two levels; HIGH is the calibrated maximum. A dummy load for both |
| Carrier | 500 ms (default), 1000, 2000 or none before each packet, so that the other radio's receiver and squelch are open |

Which speeds work between two Minis is not known: nothing above 450 baud has been sent on one, and 2400 and 4800 may not fit a
12.5 or 25 kHz channel. To measure the power, put a meter and a dummy load on the antenna and send with HIGH at 150 baud,
which transmits longest.

What it does not do: hide that you are sending, or the sender's byte and the message's number; stop somebody from sending an
old packet again (it shows twice if twelve messages came in between); protect against a short passphrase being guessed. Nobody
has reviewed it.

## Tests

`python tests/txt_host.py` (packets, AES-CMAC against RFC 4493) and `node tests/text_emu.mjs` (both apps in the built image in
the emulator; build with `ENABLE_APP_TEXTAES=1`), which reads and makes the packets with code of its own and node's AES.
