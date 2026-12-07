# Apps

An app is a small program that takes over the screen. Four are built into the radio; every other one is
installed from [the Apps page](../remote.html#apps) over the cable or Bluetooth, without flashing again.

## Built in

| App | What it does | Keys |
| --- | --- | --- |
| FM RADIO | Broadcast radio from 64 to 108 MHz, with presets, RDS and seek | `UP` and `DOWN` 100 kHz, digits a frequency, `=` seek, `*` and `#` volume |
| WEATHER | The NOAA and Canadian weather channels; finds the strongest when it opens | normal tuning keys |
| HEARD | What you received last: where, for how long and how long ago. Pick one to go there | `UP` and `DOWN` |
| SYSTEM INFO | Battery, calibration, flash, channels and uptime. Opens from ABOUT with `1` | |

![The channel book](img/app_channels.png)

The radio's own screens from before apps moved out of the build, such as CHANNELS and SPECTRUM, are now
installed from the Apps page like the rest.

## Installable

These come from [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps). The Apps page knows
which ones your radio can run and which it already has.

### Listen

| App | What it does | Notes |
| --- | --- | --- |
| MARINE | The marine channels, ship and coast side | Receive only |
| APRS | Sends your position, lists the stations it hears, sends and reads messages | [[exp]] |
| SUB-GHZ | Listens for 315 and 433 MHz remotes and reads their codes | [[exp]] |

### Tools

| App | What it does |
| --- | --- |
| SPECTRUM | The band around your frequency as bars, with the peak marked |
| SIGNAL METER | Level, S-units, peak and history for fox hunting, with a tick that speeds up |
| WATERFALL | The band over time as colours; put the marker on a signal and tune there |
| FREQ LIST | Calling frequencies, APRS, the ISS, marine, air and licence-free channels |
| ANTENNA | How long to cut a wire for a frequency, in centimetres and inches |
| TIMER | Stopwatch and countdown; the countdown can repeat for the ten-minute ID |
| HAM REF | Phonetic alphabet, Q codes, RST and Morse to look up |
| FREQ COPY | Finds a nearby transmitting radio's frequency and tone, then saves both |
| CALC | A calculator on the keypad |
| METRONOME | A steady click, for practice |

### Digital and text

| App | What it does | Notes |
| --- | --- | --- |
| MORSE | Reads Morse off the air, sends what you type, and gives practice groups | |
| CW BEACON | Sends a line of Morse once, or every 1 to 30 minutes | |
| TEXT | Text messages to other radios running this app | [[exp]] |
| BITCHAT | A chat over Bluetooth, public or private, with or without a phone nearby | |
| TONECALL | Sends a call tone | |
| MDC ID | Sends and reads MDC1200 numbers | |
| AES TEXT | Text with AES, for a dummy load only | [[exp]] research |
| P25 | Receives P25 Phase 1 voice | Needs a wire inside the radio |
| NXDN | Receives NXDN48 and NXDN96 voice | Needs a wire inside the radio |
| P25 FM | Receives C4FM | Needs a wire inside the radio |

### Games

| App | What it does |
| --- | --- |
| SNAKE | Eat, grow, don't bite yourself |
| BREAKOUT | Bricks, a ball and a paddle |
| DODGE | Stay out of the way of the red, catch the green; it keeps getting faster |
| REFLEX | Wait for green, hit a key. Keeps your best time and your average |
| MINES | Minesweeper on the keypad |

### Bluetooth

| App | What it does |
| --- | --- |
| BLE SCAN | Bluetooth LE devices around you, strongest first. `MENU` details, `1` active or passive, `0` clears |
| BT BEACON | Makes the radio a beacon: its name, an iBeacon or a web address |
| BT SERIAL | A terminal over the Bluetooth serial link. Remote control and updates over Bluetooth need it |
| BT CHIRP | Programs the radio with CHIRP without the cable |
| BT INFO | The radio's Bluetooth address and what the chip can do |
| FIND HUB | A tracker signal that Android phones nearby report [[exp]] |

![The FM radio with RDS](img/app_fm_rds.png)

## How apps behave

- **One at a time, plus the background.** Most apps take the screen. BITCHAT keeps running behind
  another app and puts an envelope in the top bar when a message comes in.
- **A call comes first.** With receive priority on, a call on the VFO plays while an app is open, the
  app's top bar turns green with the side and what was heard, and the app carries on afterwards. PTT
  answers there.
- **Apps can offer a mode.** An installed app can add itself to MODULATION, and the main screen then
  runs that mode without the app open.
- **Apps are modules.** Each app sits in the external flash and runs from a slot of the main flash, so
  one can be added, updated or deleted on its own. The task manager lists what is installed.
- **Help.** Hold the flashlight key in any app to see that app's keys.

[Updates](updates.md) explains how to install and remove them.
