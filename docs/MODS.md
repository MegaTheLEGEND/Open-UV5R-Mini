# Mods from other firmwares

What people have added to the UV-5R family and to the BK4819 radios (the Quansheng UV-K5 and UV-K1 run the same radio
chip), and where each stands here. Every app has its own `ENABLE_APP_*` switch in `features.mk`
([BUILDING.md](BUILDING.md)). The full list of F4HWN Fusion's features is in [K5-FEATURES.md](K5-FEATURES.md); this
page lists the mods outside it and what was added for them. Read 2026-11-28; ideas only, no code copied.

## Where the mods come from

| Source | What it adds |
| --- | --- |
| [F4HWN Fusion](https://github.com/armel/uv-k1-k5v3-firmware-custom) (UV-K5, UV-K1) | the apps in K5-FEATURES section 7: spectrum, fox hunt, beacon, APRS, CW, games… |
| [kamilsss655's firmware](https://github.com/kamilsss655/uv-k5-firmware-custom) (UV-K5, on egzumer's) | spectrum channel scan, spectrum to VFO, a messenger (joaquimorg's) with ChaCha20 encryption and a hopping mesh (NUNU), an AM AGC fix, a receive offset for upconverters, configurable squelch tail tones, VOX delay |
| OneOfEleven's mods (in egzumer's and the forks) | AM fix, long-press functions, fast scan, channel name editing, scan-list shortcuts, battery percentage, mic bar, S-meter |
| fagci's mods | the spectrum analyser, SSB demodulation |
| Baofeng UV-5R (stock) | frequency copy (catch a nearby radio's frequency and tone) |

## Status here

| Mod | Here | Switch |
| --- | --- | --- |
| Spectrum analyser | have (on a radio) | `ENABLE_APP_SPECTRUM` |
| Spectrum to VFO (PTT tunes the peak) | have (`ptt_tunes`) | `ENABLE_APP_SPECTRUM` |
| Fox hunt / signal meter | have (on a radio) | `ENABLE_APP_METER` |
| Frequency copy | **new 2026-11-28**, not tried on a radio | `ENABLE_APP_FCOPY` |
| Morse decoder, live on the main screen | **new 2026-11-28**, not tried on a radio: the carrier keying (RSSI) only; tone keying reads REG_64, unproven | `ENABLE_CW_DECODE` |
| Morse app: read, send, practice | **new 2026-11-28**, not tried on a radio | `ENABLE_APP_MORSE` |
| Beacon: Morse ID, timed | **new 2026-11-28**, not tried on a radio | an app of UV-5R-Mini-Apps |
| Games: Breakout | **new 2026-11-28** | an app of UV-5R-Mini-Apps |
| Waterfall | **new 2026-11-28** | `ENABLE_APP_WATERFALL` |
| Games: Snake | have | `ENABLE_APP_SNAKE` |
| FM broadcast radio, RDS | have (on a radio) | `ENABLE_APP_FM` |
| APRS beacon and receive | partial | `ENABLE_APP_APRS` |
| Channel book | have | `ENABLE_APP_CHANNELS` |
| Messenger (text over FSK), encryption, mesh | todo: needs an FSK transmitter in `bk4819.c` and an FSK receiver that works on a radio (`src/radio/fskrx.c` is unproven). With both, our own protocol, not joaquimorg's | – |
| AirCopy / BEAM (channels radio to radio) | todo: the same FSK link | – |
| Receive offset for upconverters | todo: a setting added to the receive frequency, never to transmit | – |
| SSB | todo (K5-FEATURES 1.9) | – |
| AM AGC fix | todo (K5-FEATURES 1.10) | – |
| Squelch tail tones, VOX delay | partial: tail elimination as stock; VOX delay todo | – |
| POCSAG; SSTV | todo: receive audio does not reach the MCU on this board (RE-NOTES), so decoders need the BK4819's own modems or levels (as the Morse decoder uses) | – |

## Next

1. An FSK transmitter in `src/driver/bk4819.c` (the BK4819's FSK registers 0x58-0x5F, as the UV-K5 messenger uses
   them), then prove `fskrx.c` on two radios. That unlocks the messenger, AirCopy and APRS receive.
2. The receive offset for upconverters (small, settings only).
3. Tetris and Minesweeper on the same game board as Snake and Breakout.
