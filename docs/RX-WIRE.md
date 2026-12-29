# Receive audio

**Digital voice on the speaker needs the wire mod.** Without it the digital apps show the call details (who, which group) and stay
silent: the radio's sound output is busy listening.

| Input | Hardware | What to expect |
| --- | --- | --- |
| **WIRE** | The wire mod: a wire to PC6, as described below | Call details, and the decoded voice on the speaker. |
| **INTERNAL** (experimental) | Any radio, nothing to solder | SSTV pictures, POCSAG and FLEX pages, call details, and for Listen on the Remote page both analog sound and the decoded voice of a digital app. **No digital voice on the speaker.** |

Each receiver app looks for the wire when it opens and says what it found: `WIRE MOD DETECTED`, or `NO WIRE MOD DETECTED` and
`USING INTERNAL INPUT`. The check is a tone of the radio chip, with the speaker off and nothing transmitted. If the wire is there, it is used, also a weak one.

**MENU > SYSTEM > RX AUDIO** is **AUTO**, which does the above. INTERNAL or WIRE there sets the input by hand. The setting is shared
by the receiver apps and the Remote page's **Listen** button. Stop an active decoder before changing it.

- **SSTV** starts listening when opened. Use **V/M** to cycle through the ISS presets and your VFO.
- **DMR** listens on the selected frequency when you press **MENU**. `NO VOICE` in the title means call details only.
- **Listen** sends analog receiver audio from the main screen when the squelch is open.
  A radio without the FM audio driver offers only the wired path.

Use current apps built with the RX AUDIO headers. Older direct users of `WIRE_Start` always read PC6.
The analog ring used by SSTV follows the selected input. See [measurements and limitations](RE-NOTES.md#internal-receive-audio-2026-12-28).

## Adding the PC6 wire

This modification was tried on one NRF radio in December 2026.

**Your risk.** You open the radio and solder next to two chips. Done wrong, it can stop the radio receiving or working at all.

## What it does

The radio chip (BK4819, marked FD6818 on this radio) puts its received audio out on one leg. That audio reaches the
volume knob and the speaker amplifier. The wire also takes it to the processor's pin 34 (PC6). PC6 is free on this radio: it's the
processor's microphone input, and the radio uses another pin for its microphone. The processor's converter then reads the audio 24 000
times a second.

The AUDIO LINK app under Bluetooth sends that sound to the Remote page.

## You need

- A resistor of about 1 kΩ (anything from 470 Ω to 2.2 kΩ works; a through-hole one on thin wire is easiest to handle).
- Thin enamelled (magnet) wire, a fine soldering iron, flux.
- A magnifier. The pads are small.

## Where

| End | Where it is |
| --- | --- |
| Audio out | The radio chip is the square chip with 32 legs (QFN-32). With its dot at the top left, its audio comes out on the bottom-left corner leg (pin 9, counting from the dot) and goes straight to a small capacitor (the DC block). Solder to the **chip side** of that capacitor, not to the leg. |
| Pin 34 | Next to the processor (AC695N, 48 legs) is an empty footprint for a two-pad part. One of its pads is wired to pin 34. The other pad leads to the microphone bias parts and pin 37: leave that one alone. |

Pin numbers on the processor follow the AC6951C LQFP48 pinout.

## Steps

1. Take the battery off. Open the radio.
2. Find both points with a meter: the capacitor's chip side reads near 0 Ω to leg 9 of the radio chip; the footprint pad reads near
   0 Ω to the processor's pin 34.
3. Solder one end of the resistor to the capacitor's chip side.
4. Run magnet wire from the resistor's other end to the footprint pad. Keep it short and away from the antenna parts.
5. Check with the meter: no short to the pads next to either end.
6. Close the radio, then put the battery on.

## Checking it

Open **P25**: it says `WIRE MOD DETECTED`. Press **MENU**. It listens on the side's frequency. With the cable plugged in, `!app s` from
`tools/radiomon.py` shows the counters. Without the wire, nothing is ever found. With it, the receiver's noise reaches the
processor: the P25 LIVE test app (`tests/p25live_app.c`, `c 24000`) shows readings that swing around 470 of 1023.

## The wire's volume

The wire and the speaker hear the same output of the radio chip. In the digital voice apps (P25, DMR, NXDN, YSF, D-STAR, DPMR, M17) key
**7** turns it down and **8** up, from 1 to 9 (`IN` in the updated apps). 5 is the usual level. Lower leaves less of the signal's own noise
under the voice; too low, and the calls are not read any more. Each app keeps its own level when you leave it. The app's mode on the main
screen uses it too. On the internal input the level is always the highest, and the keys do nothing.

## What changes

- The system keeps PC6 an input without pulls from the start, so the wire's audio is never driven.
- The speaker and the earphone jack are as before.
- The wire is before the speaker's amplifier, so it hears the receiver with the speaker off. The DMR, NXDN and P25 apps turn the
  speaker on only for a decoded voice.
- Without this wire the apps use the internal input, with no digital voice on the speaker.

The facts behind this, with the measurements, are in [RE-NOTES](RE-NOTES.md) (the row "A receive-audio wire to PC6").
