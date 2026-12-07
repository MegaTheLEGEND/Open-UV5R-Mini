# Listening apps

Receive only, except where a key says otherwise. The two built-in ones, FM RADIO and WEATHER, are described on [Apps](apps.md).

## MARINE

The VHF marine channels of the ITU Radio Regulations, appendix 18. Channel *n* is 156.050 MHz plus 50 kHz a channel from 1 to 28, or 156.025 MHz plus 50 kHz from 60 to 88: that is the ship's side. On the duplex channels the coast station is 4.6 MHz higher. The audio stays on, as the channels are busy with traffic.

| Key | What it does |
| --- | --- |
| two digits | a channel |
| `UP` and `DOWN` | the next channel |
| `*` | channel 16 |
| `=` | ship or coast side |
| `EXIT` | back |

PTT leaves the app and transmits on the selected side as usual. Receive only: it never transmits on a marine channel by itself.

## GLASS

Hundreds of MHz on one screen, after Looking Glass on the PortaPack. Each column keeps the strongest signal seen in its part of the band, so a short transmission stays visible. The seven bands are 18 to 660 MHz, 108 to 174, the 2 m band, 1.25 m, 400 to 470, 70 cm and 840 to 1300 MHz. Receive only.

| Key | What it does |
| --- | --- |
| `1` to `7` | the band |
| `UP` and `DOWN` | move the cursor |
| `*` | the strongest part of the band |
| `MENU` | tune the VFO there and go back |
| `#` | start again |
| `EXIT` | back |

## SAT

FM satellites with the Doppler shift followed through the pass, after the Doppler firmware for the UV-K5. It steps the receive frequency as the pass goes on, so the signal stays tuned.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | the satellite |
| `#` and `*` | the highest angle of the pass, in 5 degree steps |
| `MENU` | it rises now: start or stop following |
| `1` and `3` | it rose 5 seconds earlier or later |
| `EXIT` | stop, then leave |

Receive only. Nothing is saved: the satellite and the pass start are set each time.

## P25

P25 Phase 1 from the receive-audio wire and the decoded voice on the speaker, with the talkgroup and who talks on the screen. Encrypted calls are marked and stay silent.

| Key | What it does |
| --- | --- |
| `MENU` | listen on this frequency until `MENU` again |
| `UP` and `DOWN` | tune, the next channel or step; listening goes on there |
| `1` | scan the sites' control channels, or what was found |
| `2` | sweep 5 MHz up from here |
| `3` | follow the calls on the strongest control channel found |
| `*` | flip the levels, for a signal that decodes nothing |
| `EXIT` | stop the scan, then leave |

Needs the wire from the receiver's audio output to the processor. MODULATION can be P25, and the main screen then plays P25 voice on its frequency. Whether the voice has been heard on a radio is in [testing.md](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/testing.md).

## NXDN

NXDN48 and NXDN96 from the receive-audio wire, with the voice on the speaker. It finds control channels, shows the site and its calls, and follows each call to its traffic channel.

| Key | What it does |
| --- | --- |
| `MENU` | listen on this frequency until `MENU` again |
| `UP` and `DOWN` | tune, the next channel or step |
| `1` | scan the memory channels round and round |
| `2` | sweep 450 to 470 MHz |
| `3` | follow the strongest control channel the scan found |
| `9` | switch NXDN48 and NXDN96 |
| `*` | turn the levels upside down |
| `EXIT` | stop the scan, then leave |

Needs the wire. MODULATION can be NXDN48 or NXDN96. The old NXDN48 app has to be deleted before this one is installed, as it is the same app with a new name.

## DMR

DMR from the receive-audio wire: both time slots, the colour code, who talks to which talkgroup and the name they send, with the voice on the speaker. It also reads text messages and follows the calls of Tier III, Capacity Plus and Connect Plus trunked systems. Encrypted calls and data are marked and stay unread.

| Key | What it does |
| --- | --- |
| `MENU` | listen on this frequency until `MENU` again |
| `UP` and `DOWN` | tune, the next channel or step |
| `1` | scan the memory channels, staying where someone talks |
| `2` | which slot to hear: either, 1 or 2 |
| `3` | follow a trunked system from this frequency, its control or rest channel |
| `4` | the text messages; `UP` and `DOWN` go older and newer |
| `EXIT` | back out a page, stop listening, then leave |

Following a trunked system needs the site's frequencies in the memory channels, because the app finds a channel number's frequency by listening for the call. The app was tried on a radio against a real DMR signal at 464.7625 MHz; following a trunked system was tried on a PC only. A weak signal can leave voice frames undecoded, and a bad embedded signal no longer drops a call.

## PAGER

POCSAG at 512, 1200 and 2400 bits a second and FLEX at 1600, 3200 and 6400, receive only.

| Key | What it does |
| --- | --- |
| `MENU` | listen on this frequency, and again to stop |
| `UP` and `DOWN` | tune when stopped, or the page |
| `1`, `2`, `3` | both protocols, POCSAG only, FLEX only |
| `4` and `6` | older and newer page |
| `7` | the chip modem's rate: 512, 1200, 2400 |
| `#` | clear the pages |
| `EXIT` | stop, then leave |

POCSAG can use the radio chip's own FSK modem, so it needs no wire; FLEX and the 2 and 4 level rates need the wire. MODULATION can be POCSAG or FLEX. Experimental: the chip path has been tried on a radio, but no real page has been heard through it yet.

## MPT 1327

A first look at MPT 1327, a trunked system, through the radio chip's own modem, so no wire is needed. Tune the main screen to the system's control channel, open the app and press `MENU`. It shows whether codewords come through, the system's number and the last messages. Receive only, and a test app: version 0.1.
