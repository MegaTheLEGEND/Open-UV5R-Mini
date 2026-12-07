# Tools apps

Measurement, tuning and lookup. HEARD, SYSTEM INFO and TASK MANAGER are built in and described on [Apps](apps.md).

## SPECTRUM

The band around your frequency as bars, with the peak marked. 64 frequencies one step apart are measured in turn, a sweep takes about 0.15 s, and the audio is off meanwhile. The scale follows the noise, so the floor shows as a low line and a signal stands out of it.

| Key | What it does |
| --- | --- |
| digits | a new centre, as on the main screen: six digits, MHz then kHz; `MENU` takes fewer and fills the rest with 0 |
| `UP` and `DOWN` | move the centre a quarter of the span |
| `*` and `#` | a smaller or larger step |
| `=` | stop the sweep and listen on the centre; again to sweep |
| `MENU` | tune the VFO to the marked peak and go back |
| `EXIT` | back |
| PTT | close it and transmit on the centre frequency |

## SPECTRUM2

The UV-K5 spectrum, after fagci's, with the UV-K5's keys so the muscle memory carries over. 16 to 128 columns, the squelch as the trigger level, and the strongest column kept as the peak and heard while it lasts.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | move the band by the move step |
| `1` and `7` | the scan step, through the UV-K5's 15 values from 0.01 kHz to 100 kHz |
| `2` and `8` | the move step |
| `3` and `9` | the top of the scale |
| `4` | the columns: 128, 64, 32 or 16 |
| `5` | tune by number; `*` is the point, `EXIT` deletes a digit, `MENU` takes it |
| `0` | the modulation |
| `6` | the listening filter, wide or narrow |
| F then `UP` | squelch up |
| `*` or F then `DOWN` | squelch down |
| `=` | the still screen, then the info page |
| A/B | skip the peak column |
| `MENU` | tune the VFO to the peak and go back |
| `EXIT` | back |

Two UV-K5 things are not here: the backlight key, which belongs to the system on this radio, and the register menu on the still screen, because the chip's gain is the firmware's own AGC.

## SIGNAL METER

For fox hunting, after F4HWN's Fox Hunt app. It works on the selected side as the main screen does, so the receiver, squelch and audio are as usual, and PTT transmits on what it shows, with the channel's tones and shift. The meter stays open while transmitting. It shows dBm, S-units (S9 is -93 dBm on VHF, 6 dB an S-unit), a bar with the peak held, and a history graph.

| Key | What it does |
| --- | --- |
| V/M | channel mode and VFO mode |
| `UP` and `DOWN` | the next channel, or a frequency step |
| digits | a channel number (3) or a frequency (6, MHz then kHz); `MENU` takes fewer, `EXIT` drops them |
| `*` | the tick sound, faster as the signal gets stronger |
| `#` | clear the peak |
| `EXIT` | back |

## CHANNELS

Your channel list with names, drawn like the menu, with the selected channel's frequency large underneath. It reads the channels as it goes, so a sparse list costs a few reads a key. `MENU` goes to the main screen on that channel.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | move |
| three digits | jump to that channel |
| `MENU` | go to it, in channel mode |
| `EXIT` | back |

## WATERFALL

The band around the VFO over time, newest on top, each level a colour. 64 frequencies one step apart are measured as the spectrum app measures them, so a short transmission leaves a mark that can be read later. Receive only.

| Key | What it does |
| --- | --- |
| `4` and `6` | the marker |
| `UP` and `DOWN` | the centre, a quarter of what is shown |
| `*` and `#` | a smaller or larger step |
| `MENU` | tune the VFO to the marker |
| `EXIT` | back |

## FREQ LIST

Frequencies worth having at hand: calling frequencies, APRS, satellites, marine, air, weather and the licence-free channels. Picking one tunes the VFO there and changes nothing about where transmitting is allowed.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | move |
| `MENU` | tune the VFO there |
| `EXIT` | back |

## ANTENNA

How long an antenna for a frequency is, in wire, coax or free space, in centimetres and inches. Type the frequency and it works it out as a quarter wave with the velocity factor of the medium.

| Key | What it does |
| --- | --- |
| digits | the frequency, MHz then kHz; `MENU` takes it |
| `*` | wire 95%, coax 66%, free space 100% |
| `EXIT` | leave; a first press rubs out the digits |

## TIMER

A stopwatch and a countdown that can start again by itself, for the ten-minute identification. Both keep going while the app is closed: the running one shows in the battery's place, and the radio beeps at zero.

| Key | What it does |
| --- | --- |
| `=` | stopwatch or countdown |
| `MENU` | start and stop |
| `*` | back to the start |
| four digits | the countdown, MMSS |
| `#` | start again at zero, or not |
| `EXIT` | back |

## HAM REF

The phonetic alphabet, Q codes, RST reports and the Morse signs, to look up.

| Key | What it does |
| --- | --- |
| `UP` and `DOWN` | a line |
| `*` and `#` | the section |
| `1` to `4` | the section directly |
| `EXIT` | back |

## FREQ COPY

Hold another radio a metre or two away and key it: this one finds its frequency with the radio chip's counter, then its sub-audio tone, and saves both. A look every 210 ms; three results within 1 kHz count, then the chip's tone scan runs. 16.5 s without a frequency says SCAN FAIL; no tone says SCAN CMP. `F` then `4` opens it from the main screen.

| Key | What it does |
| --- | --- |
| `MENU` | save, also while the tone is still being looked for, then saved without one |
| `UP`, `DOWN` or three digits | the channel to save into, in channel mode |
| `MENU` | then `SAVE?`, and `MENU` again |
| `*` | again |
| `EXIT` | one step back, then out |

## CALC

A calculator with eight digits, as on the PortaPack and the Flipper.

| Key | What it does |
| --- | --- |
| digits | a number |
| `*` | the decimal point |
| `UP` | plus |
| `DOWN` | minus |
| V/M | multiply |
| A/B | divide |
| `MENU` | equals |
| `#` | clear |
| `EXIT` | back, then leave |

## METRONOME

30 to 240 beats a minute, with a stress on the first beat of each bar.

| Key | What it does |
| --- | --- |
| `MENU` | start and stop |
| `UP` and `DOWN` | one beat a minute faster or slower |
| `#` and `*` | ten faster or slower |
| `1` to `9` | how many beats in a bar |
| `0` | tap the speed: tap it twice at the pace you want |
| `EXIT` | leave |

## LEVEL

The signal's lowest, average and highest level, and four readings kept to compare antennas or places, after Level on the PortaPack.

| Key | What it does |
| --- | --- |
| `1` to `4` | keep the average in that place |
| `0` | forget the four |
| `MENU` or `#` | measure again |
| `UP` and `DOWN` | tune |
| `EXIT` | leave |

## TONECALL

Tone bursts for repeaters, after the tone keys of the RT-890 and UV-K5 firmwares: 1000, 1450, 1750 and 2100 Hz, one second each.

| Key | What it does |
| --- | --- |
| `1` to `4` | the tone |
| `MENU` | send it for a second |
| `UP` and `DOWN` | tune |
| `EXIT` | leave; any key stops the tone first |
