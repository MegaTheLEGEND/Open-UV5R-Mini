# App API: decisions the owner has to make

The app interface is being turned from "held by discipline" into "held by checks" (see `CLAUDE.md`/`AGENTS.md`,
`docs/MAKE-APPS.md`, and the goal file the work follows). Most of it is mechanical. These are the places where a
decision is the owner's, not the code's. Nothing here is decided by writing it down: each one says what is done until
then, and what the options are.

## 1. Where an app's own settings go, and how many bytes (open)

`APP_Load` / `APP_Save`, per app, were planned and are not written: where the bytes live and how many each app may
keep is the owner's call.

| Option | Room | Wear | Notes |
| --- | --- | --- | --- |
| A. `VM` (the stock settings area, `0x94000`–`0xFE000`) | ~400 KB, shared with every setting | 4 KB sectors, the same as the shelf | Never erased by us; a new key in it must not collide with a stock one, and a power cut in the middle must not lose the radio's settings |
| B. `PRCT` | no | — | **No**: protected, calibration. Rule 6 of `AGENTS.md` forbids it |
| C. The external flash's `STORE_LO` block (0xA800, `STORE_Put`) | a few sectors today | 4 KB sectors | Its own area, away from channels; `STORE_Put` is one value at a time and has no journal |
| D. A part of the app's own RAM kept while the radio is on | 0 | none | Nothing survives a power cycle; the apps that need that already have it (`APP_Background`, `gFindHub`) |
| E. The shelf's cache area (the external flash, per app) | the app's own sectors | 4 KB sectors, as the copies | The cache writes go round so that no sector wears first ("minimize flash wear", Sean 2026-12-03); app data would follow the same rule |

Recommendation: **C or E, per app, 256 bytes at most**, written only when the app asks and not more than once every
few seconds, with the shelf's wear rule (a ring over two sectors per app). Not started until the owner picks one.

## 2. Who decides the band an app may transmit on (open)

The core keeps every refusal check and the amateur-band limit (rule 5 of `AGENTS.md`). The plan's `APP_RF` card flag
would let an app *narrow* that, never widen it. Until the owner says otherwise: hard-coded in the core, the flag only
narrows. `RF_Request`/`RF_Key` are written and enforce it.

## 3. The watchdog timeout (open, not measured)

The plan wants a PA-off check that a hung app cannot get round. What is done today (`app/apptx.c`, `APPTX_Guard`) is
called from the system's tick, so it covers an app that ends a transmission without `RADIO_EndTx`, but not one that
never returns from its own `tick()`. How long the watchdog then takes, and whether that is short enough, is **not
measured**; nobody should write a number for it until it is.

## 4. Which pins an app may have (open)

Only **PC6** is measured free (`docs/RE-NOTES.md`). The allow table is written and holds PC6 alone
(`src/app/io.c`, `SYS_FEATURE_IO`); every other pin stays refused, and a person has to measure a pin before it is
added. `EXTFLASH_Program` is not limited to an app range: the flash has no per-app region the core could check against,
so it stays an unguarded export (as the goal allows when no argument-preserving range exists), and `MAKE-APPS.md`
says so.

## 5. Whether `SYSTEM_WatchdogClear` stays exported (open)

It is in the table today. The plan lists it as frozen and unsupported: there for the apps built with it, not to be
used by new ones, and not removed (removing an entry is a major bump). If the owner wants it gone from the *table*,
that is a major bump and a decision here first.

## 6. Two readings taken while doing the work (settled 2026-12-04)

- **The TX ceiling** (`app/apptx.c`): the app's own transmissions only. 15 s × TX TIMEOUT while TX TIMEOUT is 1–3,
  otherwise 60 s (`APPTX_CEILING_MS`). The first version counted every keyed transmission, and that cut the radio's
  own voice PTT at 60 s with TX TIMEOUT 4–12, where 60–180 s is the setting's promise; `app.c` now says whether what
  is keyed is the app's (`s_app || s_bg`, and not PTT, the tail or the PTT-ID code), so PTT, DTMF, the tail and a
  call tone are the TX TIMEOUT's business alone, as before.
- **What the ceiling counts**: keyed time, not broadcast time. An FM broadcast (FM RADIO's transmitter, off by
  default) is not cut after 60 s; the Morse key (`FMTX_Key`) is. That is what the plan asked for ("app-owned TX and
  FMTX only").

## 7. The input claim (settled 2026-12-04, one gap)

`SYS_Feature(SYS_FEATURE_INPUT, 1)` hands an app `InputFeature_t` (`app/input.h`): the keypad and both PTTs as one bit
each, levels, edges with a millisecond count, and claims. The readings taken while doing it:

- **One owner: the open app.** A claim is refused while any of its contacts is claimed, and while no app is open: an
  app claims what it needs when it opens and releases on `leave()`. The core releases everything when the app goes,
  whatever the app did — and `INPUT_Open`/`INPUT_Reset` take the app, so only its own leaving or eviction ends its
  claims: an app evicted in the background no longer clears the contacts of the one in front (the first version had
  `APP_Evicted` clear them, and a second audit found it). An app that goes to the background gives its contacts back
  there: a background app has none, and `app_leave` resets them whatever the background swap did. A background app's
  tick is inside `INPUT_Foreground(false)`, so it cannot claim or release the open app's contacts. An app's edges are
  only the changes since it opened (they are numbered, and the app is told from which number): the first version showed
  a new app the pressed key that opened it, and KEYS counted it.
- **PTT is muted after the app, not after the core.** A PTT held while the app goes stays "not the radio's" until it
  has been let go (`INPUT_Reset`), which is what the plan asked ("a held contact does not become PTT after EXIT").
  Keys are not muted: a key held at EXIT is delivered to what comes next, as any key is.
- **16 edges.** A reader slower than 16 changes loses the oldest ones, never the newest. An app that needs every edge
  reads every tick (10 ms).
- **The power switch is not a contact.** Its bit exists (`INPUT_POWER`) only to be refused, and it is not in
  `INPUT_ALL`. **EXIT is a contact that cannot be claimed**, so an app cannot trap a person in it; a claimed key is
  taken out of the core's own handling (the F prefix and the beeps included), not just out of `key()`.
- **Where it is checked.** `tests/input_host.c` (the table's calls, the core's handling of a claimed key and PTT,
  and whose leave ends a claim), `tests/feature_host.py` (the sizes pinned, and the example compiles against an app's
  real headers), and `node tests/input_emu.mjs`: KEYS on the shelf in the built image, opened with the `=` key — an
  unclaimed UP is drawn as an edge *and* as a key, a claimed MENU as an edge only, EXIT still leaves, and a new
  opening counts from 0. The emulator presses the PTT switches through the port hook `PTT` (PA4 and PA12 held low), so
  the same test holds PTT-A and PTT-B in KEYS (counted, and the radio stays on the app's screen, on receive) and
  PTT-A in HEARD, which claims nothing (the PTT closes the app, as it always did). The held-through-EXIT mute is in
  `tests/input_host.c`: the emulator sees a PTT press and the app, but never a voice transmission to check it against.
- **A system without the feature is a build switch.** `ENABLE_INPUT=0` leaves `src/app/input.c` out of the image and
  leaves `SYS_Feature` there, answering NULL for the input feature (`features.mk`, `src/module/feature.c`). So a system
  that has `SYS_Feature` but lacks a feature exists and is tested: `tests/featureoff_host.py` (in `make check`),
  `tests/stamp_host.py` (an app stamped 209 installs on a system at 209 and the release before `SYS_Feature`, 208,
  refuses it, as it must) and `node tests/featureoff_emu.mjs` (KEYS installs, draws NO FEATURE, takes keys through
  `key()` only, and PTT is the radio's again).
- **The install rule stays the loader's** (`api_major == API_MAJOR && api_count <= API_COUNT`). An app that calls
  `SYS_Feature` is stamped 209, so it installs on a system that has `SYS_Feature` — with a feature it asks for or
  without it — and a system without `SYS_Feature` refuses it. That is plan section 14's reading of the phase 2 exit
  criterion; no `APP_NEEDS`/optional-import rule is built, and none is needed for it. An app that must run on a
  pre-`SYS_Feature` system must not call it.

## Question for the owner: the apps repo's card data

`node tests/userapp_host.mjs` fails 30 cards (`FAIL  APRS: "APRS", Digital`, `FAIL  AUDIO LINK: "Audio link",
Hardware mod`, ...) before and after this work: run on `67669a8` (the commit before the first API commit) and on the
current tree, against the same `../UV-5R-Mini-Apps` checkout, both print the same 30 lines (`diff` of the FAIL lines is
empty). They come from the apps repo's card data against `web/lib/appinfo.js`, not from this work, and they feed the
old-apps test's card checks. Should the apps repo's cards be repaired?

## 8. Guarded RF: the questions phase 4 had to answer (written before it; each now has a shipped default)

These were the open questions before the RF table existed. Phase 4 answered each with the safe default recorded in
section 9; the owner's answer can widen the behaviour later. None blocks the code that ships now:

1. **Power.** May an app ask for a power level at all? The radio has one calibrated power per band (the stock table),
   and no per-app calibration exists. Until the owner says otherwise the default is to refuse any `power` argument
   except "the channel's calibrated power" (the same one `RADIO_TX` uses), so nothing uncalibrated is keyed. Owner
   supplies: the allowed levels and their calibration source, or "channel power only".
2. **Pins.** Does the RF path need any app-selectable pin, or only the BK4819 bus and PA the core already owns? Default:
   no pin is app-selectable; the IO allow table stays PC6 alone. Owner supplies: any pin measured free for RF and its
   direction.
3. **Timing.** The CW build's model is 4 ms ramp down, 1 ms dead time, 5 ms RX settle (10 ms plus overhead). Owner
   supplies: whether those times hold for this board, and the longest bounded wait an app may request.
4. **RAM.** The image has no free bss: phase 3b's 15 bytes overflowed it by 16 before the state was packed. An RF
   session (handle, deadline, overlay, tone) needs a budget. Owner supplies: bytes and where they come from, or
   permission to reuse an existing buffer.
5. **Sidetone.** `FMRX_Beep`, `FMRX_BeepTick` and `FMRX_BeepCancel` are not exported; only `FMRX_BeepPrepare` is
   (`docs/APP-API-PLAN.md`, plan item 2). The goal names `FMRX_BeepCancel` as "the CW build's version", which is in
   the owner's p3 zip, not in this tree. Owner supplies: the p3 zip, or permission to export the beep trio and a
   sub-millisecond cancel implemented here.
6. **Real-time session.** The core would defer display, Bluetooth and serial parsing and hold `gSystemRest` off while
   an app holds the radio. Owner supplies: which services may be deferred and for how long, or "none; keep the loop as
   it is".

## 9. What phase 4 ships, and the two deviations (2026-12-04)

**The RF capability is in the module image, not a flags bit.** `ModHead_t.flags` has no free bit (all eight are
assigned), and you ruled out changing the shared struct or `zero`. So an app declares `#define APP_RF "..."`, and the
page builder writes `R` `F` `0` at offset 44 of the built header (`ModHead_t.modes`, 20 bytes that an app offering no
modes leaves empty; `web/lib/userapp.js`, `putRf`). The core's one predicate is `MODULES_RfAllowed(def)`
(`src/module/loader.c`), which reads exactly those bytes (`!(flags & MOD_F_MODE) && modes[0..1] == "RF"`). Every RF
grant consults it. Consequences: an RF app cannot also use `APP_MODE` or `APP_MODES` (the page builder refuses both,
because the header has one modes area); **external builders must write the marker on
rebuild** (an app built before this has no grant); an app built by the repo's own `modules.mk` would need the same
three bytes written into its header. Nothing in `ModHead_t` changed, `zero` is untouched, `API_MAJOR` is still 1.

**Sidetone cancel naming.** The goal names `FMRX_BeepCancel`, which was not exported in this tree (only
`FMRX_BeepPrepare` was; the CW build's cancel is in the owner's p3 zip). It now exists as an internal function
(`src/platform/jl_sdk/fmrx.c`), and `RADIO_BeepCancel` (`src/radio/radio.c`) calls it together with `beep_end()`, so
neither the BK4819 countdown/tone nor the MCU-DAC beep resumes after the app asks it to stop. That is
the cancel the app sees; no residue, and no BK4819 register escapes.

**What ships refused (the implemented defaults).** `RF_Request` refuses: an app whose image does not declare APP_RF;
any `power` but `RF_POWER_CALIBRATED` (0, the channel's own calibrated power — no per-app calibration exists); any
`mode` but `RF_MODE_AS_IS` (0) and every receive-overlay mode but off; `max_ms` 0 or over `APPTX_CEILING_MS`; a
frequency the radio's TX lock/calibration/path refuses; a core that has the radio (programming, an update, a CHIRP
session, the remote's picture); a radio already keyed; a second request while one holds it; and an app that holds
PC6, the wire or the fast clock (`IO_Conflicting`). `RF_Session(true)` is refused: how long the core may defer the
display, Bluetooth and serial parsing is not measured. `RF_Prepare`, `RF_Key` (key **and** unkey), `RF_Release` and
`RF_Cancel` likewise refuse an app that is not the open, foreground APP_RF app. When the app leaves (including into the
background) `app_leave`/`APP_Evicted` call `RF_Reset`, which closes the session, ends a transmission and puts both VFO
fields back; `RF_Foreground(false)` only gates a background app's own calls while another app ticks, and does not touch
the foreground app's transmission. `RF_Sidetone` refuses while the radio is transmitting, parked or probing, where `RADIO_Beep`
would be silent. Every refusal sets `why()` (the last success sets `"OK"`); nothing is clamped.

**Blocked on the owner - the exact input needed, and why it cannot be decided here:**

1. **p3 CW port.** `uv5r-mini-cw-1_0_15-p3-sean.zip`, containing `source.patch` and the two bench documents. It is not
   in the tree, and the plan forbids reconstructing it from this tree's code. Phase 4's p3 items (the ported
   `keyer`/`paddle`/`serialguard` tests and the MORSE move) therefore do not ship.
2. **Real-time session deferral.** The longest time the core may defer the display, Bluetooth and serial parsing while
   an app holds the radio, and the input latency the app may rely on. Plan section 12 has a 5 ms contact / 16 ms
   service budget from p3, but it is unmeasured on this board. `RF_Session(true)` is refused until then.
3. **Receive overlay.** Which mode (USB, a 700 Hz beat), how the squelch is held open, and what scan, dual watch, call
   takeover and key beeps must do while it is up. `RF_Overlay(mode)` accepts only 0 (off) until then.
4. **Power.** The allowed levels and their calibration source, or "the channel's own calibrated power" (the shipped
   default). `RF_Request` refuses every other `power`.
5. **RF timings on a radio.** 4 ms ramp down, 1 ms dead and 5 ms settle are the p3 build's requested times, not this
   board's measurements. They are now enforced by `RF_Key` through `RF_GAP_MS` (10 ms) and host-tested with a stub
   clock, but only a radio can confirm the PA and the receiver settle that fast. The owner must measure one key/unkey
   on a dummy load (or accept the requested times) before `testing.md`'s timing box can be ticked.
6. **FMTX and raw RADIO_StartTx ownership.** `FMTX_*` and `RADIO_StartTx` are v1 raw exports: apps can still call them
   directly without `APP_RF`, and requiring the marker would break FM RADIO and installed apps. `RADIO_StartTx` is
   covered by the phase-0 APPTX nets while the app reports its TX; raw `FMTX_*` is tracked by APPTX only when
   `APP_FMTX_ENABLE=1`, and this build sets it to 0, so here it is outside both the ownership gate and the ceiling.
   The owner must choose: keep them frozen and unsupported, or make them require `APP_RF` in a later major. Until then
   the docs say so; the code does not silently change them.
7. **A tick that never returns.** A genuinely hung app (one stuck inside `tick()` for ever) also stops the core loop, so
   `RF_Tick` cannot end its RF session or put the PA off; `APPTX_Guard` has the same limit, and DECISIONS 3 leaves the
   watchdog timeout to the owner ("do not change the watchdog" in the goal). The shipped RF deadline covers an app that
   stops using the session while the core still runs; a real hung-tick cleanup needs the owner's watchdog timeout and a
   power-on PA-off rule. No software in this tree can honestly claim the hung case beyond that.
**Shipped without owner input (not blocked):** phase 5's full documentation coverage, with the 31 supported
exports named and the other 178 frozen, and `tests/api_scratch_host.py` walking the doc's append-only route; the RF
example `web/examples/rf.c`, whose page-built marker bytes are asserted at offset 44, with the card RF warning in
`web/lib/ours.js`; and the requested 4/1/5 ms rekey gap, enforced by `RF_Key` and host-tested with `gAppsUptimeMs`.
The apps repo's own card data remains outside this tree, but nothing here blocks it.

**Measured now:** the RF state is 28 bytes (`sizeof` 28; `s_rf` at 0x22458 in `.ram2`, zeroed by `RF_Init`), and
`.bss` is 0xd910 after the TOT response (0xd908 at `c42b24f` and in phase 4: 2 bytes more). `.ram2` is 0x879c of its
0x88F0 (340 bytes left).
