# Text messages

Two apps, both sending text with the BK4819's own FSK modem on the selected side's frequency, while they are open. TEXT can
also [receive while it is closed](#receiving-while-closed). TEXT's 5RM messages have been tried between two NRFB radios with
system 1.0.26. The UV-K5 messages and AES TEXT have not been tried on a radio.

| App | Where | What |
| --- | --- | --- |
| TEXT | an app ([`text/`](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/tree/main/text)) from the Apps page | 5RM messages and the UV-K5 messenger (`*` changes) |
| AES TEXT | an app ([`aestext.c`](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/blob/main/aestext/aestext.c)) from the Apps page | **Research mode only. Do not use it without a dummy load.** Encrypted, in servers and channels |

Messages start with the radio's name (MENU, SYSTEM, RADIO NAME) and a colon. A radio that has none makes one up at its first start,
two words and a number such as WILD MOTH 37. Bluetooth and BITCHAT use the same name.

## Keys

| Key | What |
| --- | --- |
| 1 | write (keypad letters, F for digits, `*` deletes, MENU sends); on a message: answer |
| 2 | TEXT: ready messages |
| 3 | TEXT: the name in front, or not; AES TEXT: speed, power, carrier, name (MENU changes) |
| 4 | AES TEXT: ask the others for the messages we missed |
| UP / DOWN, MENU | pick a message, read it |
| `*` | TEXT: 5RM or UV-K5; AES TEXT: the channel with the newest unread message |
| 0 | clear the list; in AES TEXT's list of servers: leave one |
| EXIT | stop sending, back, leave |
| 4 | TEXT: call the others' radios first, or not (below) |

In the list `<` is received, `>` is sending or sent, `=` was delivered, `!` was not. The bottom line counts sync words found
and good and bad packets. PTT in TEXT is voice on the same frequency.

TEXT keeps its list in the app's 256 bytes of the external flash (app/appdata.c), so it is there when the app is opened
again, also after the radio was off. That is as many of the seven newest as fit: all seven if they are short, at least four
of 50 characters. The list is saved when the app is left: EXIT, the power switch, sleep or a call. If the battery is taken
out or the radio crashes while TEXT is open, what came since it was opened is lost. The system allows one save every 5 s, so
leaving again within 5 s of the last time keeps nothing new. A message still being sent is kept as not delivered (`!`). 0 clears the list in the flash as well. Deleting the app deletes the list. It needs system 1.0.22
or newer. AES TEXT keeps its messages only while it is open.

## Receiving while closed

From TEXT 2.0 on. MENU, CHANNEL, MODULATION: TEXT, for the side the messages come in on. The main screen shows TEXT instead of FM,
and the radio listens for the packets themselves, so the other radio's calling tone (below) is not needed.

| What | How |
| --- | --- |
| A message comes in | a beep, the envelope, and the name and text on the bottom line. The radio sends the reply by itself |
| Where it is | in TEXT's list, the newest seven. Open TEXT before you switch the radio off: until then the messages are only in RAM, and some other apps use that RAM too |
| Which messages | 5RM only, not the UV-K5's |
| Voice | FM as before, both ways, with the receiver 550 Hz low |
| The packets' sound | a short buzz. With RX TONE set it is not heard, and the messages still come in |
| When it stops | while the radio sends or scans, and while an app is open. It starts again within 3 s |
| Dual watch | waits while the mode is on |
| Battery | BAT SAVE is off while the mode is on, and the receiver stays on while the radio sleeps, so the battery is empty sooner |
| The reply can't be sent | the bottom line says why after the message (`NO TX: NOT HAM BAND`, for one), and the sender shows its message as not delivered |

The mode stays on that side after a restart. To turn it off, set MODULATION to AUTO or FM.

Between two NRFB radios with system 1.0.26, RX TONE off and TX TONE 67.0, messages to a closed TEXT were shown as delivered
(2026-12-25). Earlier that day they arrived but were shown as not delivered, with TEXT closed and with it open, until both radios
were switched off and on. The cause is not known. The receiver staying on in sleep, and the line that says why there was no reply,
have been tested in the emulator only.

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
| Key | a password of 8 to 16 characters, the same on all radios; 20,000 turns of AES make the server's key of it, and that the two keys of each channel |
| Text | AES-128 in counter mode; every packet has 5 random bytes of its own (the chip's random number generator) |
| Check | 6 bytes of AES-CMAC over the whole packet, replies too; a packet that does not match is thrown away |
| Message | up to 64 characters and the name, in one to five packets of the 5RM modem |
| Kept | each server's name and key, and the speed and carrier, in the radio's external flash, **not encrypted**: whoever has the radio and a cable can read them. Never the password. Leaving a server wipes its key. Messages are gone when the app is left |

It is laid out like Discord. A password is a server, and everyone who types it is in it.

| What | How |
| --- | --- |
| Servers | up to six at once, joined with JOIN A SERVER. What each is called is only for this radio. The radio follows all of them: a packet is tried with the key of every channel of every server |
| Channels | 0 to 9 in each server. Numbers in brackets are unread messages; a message somewhere else beeps and says where. The newest 40 messages of all channels together are kept while the app is open |
| One frequency | all servers are on the selected side's frequency and at the same speed, as the radio has one receiver. Radios that are to hear each other need the same |
| Names | the radio's, in front of each message and in each answer |
| Answers | everyone who read a message answers after a random wait, when the frequency is quiet. The bottom line shows how many and the last one's name. It is sent again only if nobody answers |
| Missed messages | 4 sends what we have of the open channel (the last seven's numbers, encrypted). The others pass on what is missing, once each, still with the sender's name. A radio that hears another do it drops its own copy |
| Speed | 150, 300, 450 (default), 1200, 2400 or 4800 baud. The chip's receive filter is wider for the last two. One packet takes 2.8 s at 150 and 0.16 s at 4800. All radios must have the same one |
| Power | LOW (default) or HIGH, the radio's two levels; HIGH is the calibrated maximum. A dummy load for both |
| Carrier | 500 ms (default), 1000, 2000 or none before each packet, so that the other radio's receiver and squelch are open |

Which speeds work between two Minis is not known: nothing above 450 baud has been sent on one, and 2400 and 4800 may not fit a
12.5 or 25 kHz channel. To measure the power, put a meter and a dummy load on the antenna and send with HIGH at 150 baud,
which transmits longest.

What it does not do: hide that you are sending, or the sender's byte and the message's number; stop somebody from sending an
old packet again (it shows twice if sixteen messages came in between); protect against a short password being guessed. Nobody
has reviewed it.

## Tests

`python tests/txt_host.py` (packets, AES-CMAC against RFC 4493) and `node tests/text_emu.mjs` (both apps in the built image in
the emulator, AES TEXT built as the Apps page does it, which needs `build/site`), which reads and makes the packets with code of its own and node's AES.

## The calling tone

TEXT 1.2 and AES TEXT 2.1 call before a message when nobody was heard for a minute: a transmission of its own, with the channel's tone, with the
DTMF code `D`, three digits, `D`. The digits are made of the app's name (`app_code` in [`app.c`](../src/app/app.c): for each character
`h = h * 31 + c`, 16 bits, then modulo 1000). A radio that hears it on its main screen (squelch open) opens the app it has with
that name, if PTT doesn't close that app, and closes it again after 30 s without a message or a key. AES TEXT still shows its warning first and waits for
`*`; what comes before that is sent again by the other radio, or 4 gets it. No code goes out for the answer or for another try.

On two NRFB radios with system 1.0.26 (2026-12-25) the five tones were heard, but the other radio read nothing, `DTMF C` or
`DTMF 9`, so TEXT did not open. The cause is not known. The mode above does not depend on the code.
