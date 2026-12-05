# App API: compatibility contract and roadmap

In `docs/` since 2026-12-04. Updated for **v1.0.21** (`API_COUNT` 208); branch `buff` has moved past it - 209 with
`SYS_Feature`, unreleased - see the progress log in section 14. Re-checked on 2026-12-03 against the uploaded
`Open-UV5R-Mini-main` tree: it is still 1.0.21 with 208 `fn` lines, 22 `gap` lines and 412 bytes of `var`, so the numbers in
sections 1 and 2 stand. What the re-check changed is marked "(re-checked)". The first version was written against 1.0.15 plus the p3 CW
patch. Facts about the code are from `src/module/modules.def`, `tools/mkapi.py`, `src/module/module.ld`, the loader and
`docs/MAKE-APPS.md` as shipped in the 1.0.21 tree. Everything under "Proposed" is untested design.

## 1. What already protects installed apps

| Rule | Where |
| --- | --- |
| `fn` and `var` lines are numbered by position. New ones go at the end, never moved or removed. | `src/module/modules.def` header |
| An app loads when `api_major == API_MAJOR` and `api_count <= API_COUNT`. | `loader.c`, `updater.c`, `shelf.c` |
| `major` is raised only when an argument or a shared struct (`Vfo_t`, `AppDef_t`, `Channel_t`, `BtLeStats_t`) changes. | `modules.def` header |
| Functions are 4-byte jumps at `0x01E06080`; variables sit at `0x14000`. | `tools/mkapi.py` |
| `fn NAME=TARGET` renames what the system calls a function without moving its slot (for example `malloc=APP_Malloc`). | `mkapi.py` |
| A module that leaves the build keeps its place as a `gap` line; its id is never reused. | `modules.def` |
| An app's version must rise when its source changes. | `appver.txt`, `make check` |

**Track record, 1.0.15 to 1.0.21** (compared the two `modules.def` files):

- Functions went from 174 to 208. The first 174 names are identical and in the same order once `=TARGET` is stripped.
- Variables went from 404 to 412 bytes: two were added at the end, and no existing one moved or changed size.
- `major` is still 1.
- Most built-in apps left the system image for the apps repo, each leaving a `gap` line so its neighbours stayed put.

So the contract has held through a large restructuring. The risk is that it is held by discipline, not by a check.

## 2. Budget

| Resource | Capacity | Used (1.0.21) | Left |
| --- | --- | --- | --- |
| Function slots | 480 | 208 | 272 |
| Variable bytes | 512 | 412 | 100 |
| App ids | 39 at most for built-in and BUTTON MAP; 30-39 and 64-95 for external-flash apps | | check per release |
| Shared app RAM | 1,536 bytes, zeroed on each open | | |

34 functions were added in six releases, about six a release, so slots are not the constraint. Variables are: `gVfo`
reserves 64 bytes and `gBtLe` 192, and each new variable costs 4 or more. Rule: **new capabilities are functions, not
variables**, and a struct is never exported when an accessor will do.

## 3. Gaps in the current scheme

1. **Every app is stamped with the system's total, not what it uses.** `module.ld` still writes `SHORT(API_COUNT)` into
   each module header. An app built against 1.0.21 says "needs 208 entries" and a system with 200 refuses it, even if it
   calls nothing from the last eight. The page already builds apps for the radio's own interface (`MAKE-APPS.md`: "builds
   against the newest version whose interface the radio has"), which avoids this for apps built there. (re-checked) `MAKE-APPS.md`
   line 271 confirms the page's app maker builds against the newest interface the radio has. I still haven't checked how
   apps from the apps repo are built; if they are built once against the newest system, they have the problem.
   (Now built: `tools/modstamp.py` writes the highest entry the module uses, variables included, and the built modules
   come out at 125, 174, 183 and 208 instead of the total. `tests/stamp_host.py`. The apps repo's builds are checked
   too: `tests/oldapps_emu.mjs` builds all 42 and runs each on this system. Section 14.)
2. **Nothing enforces the append-only rule.** `mkapi.py --check` checks that generated files are current, and
   `appver.txt` checks versions. I found no check that a `fn` line was not moved or removed. (re-checked) One struct is
   guarded: `src/module/shelf.c` has a `_Static_assert` on `sizeof(AppDef_t)` and the offset of `ptt_stays`. `Vfo_t`,
   `Channel_t` and `BtLeStats_t` have no such assert, and there is no baseline file or `SYS_Feature`, so this gap is open.
   (Now closed: the baseline and `abi.h` are in the tree, `SYS_Feature` is slot 209, and `tests/api_baseline_host.py`
   and `tests/abi_host.py` fail on a moved line or a reordered field. Section 14.)
3. **Doc drift.** `MAKE-APPS.md` still says "there is no `malloc`" (line 131), but `modules.def` exports
   `malloc=APP_Malloc` (`tests/heap_host.c` exists). Small, but it is what third-party authors read. (re-checked: still
   there; fixed in phase 0: `MAKE-APPS.md` names `APP_Malloc` and `free`.)

## 4. Proposed: tooling first (no firmware behaviour change)

1. **API baseline.** Commit `tools/api.baseline`: the released `fn` names (the module-visible `NAME`, before any `=`)
   and `var` names with sizes, in order. `mkapi.py --check` fails if a baseline entry is moved, renamed, resized or
   missing. A release appends to the baseline.
2. **ABI snapshot.** A generated header with `_Static_assert` on `sizeof` and `offsetof` of every struct an app can see,
   and `sizeof(Vfo_t) <= 64` against `var gVfo 64`.
3. **Minimum-API stamping.** After linking a module, find the highest function index it actually references and write that
   into `api_count` instead of `API_COUNT`. Built: `tools/modstamp.py` reads the object files' symbols and patches the
   header after the link, and `api.baseline` records the function count at which each variable appeared so a variable
   counts too. Effect: an app that uses only older functions keeps installing on older systems.
4. **Old apps on the new system.** Extend what exists. `tests/userapp_host.mjs --emu` already puts an example app into the
   built image in the emulator, and `tests/repos_host.mjs` covers repository apps. Keep the last released binary of every
   app from the apps repo and run each against the new system: it starts, draws a first frame and leaves on EXIT.
5. **Prototype hash (optional).** Hash each exported function's declaration; fail when one changes.

Exit criteria: all of these run in `make check` or CI, and a deliberate reorder of two `fn` lines makes them fail.

## 5. Proposed: runtime feature discovery

Add one function at the end:

```c
const void *SYS_Feature(uint16_t id, uint16_t min_rev);   /* NULL if this system doesn't have it */
```

It returns a pointer to a table of function pointers whose first field is its own size. New capabilities then live in
tables, not in one slot per function, and an app can run on an older system with the feature off instead of being
refused at install. Tables are part of the ABI once shipped, so they are append-only too: size field first, new members at
the end. `APP_NEEDS` stays for apps that cannot work without something.

## 6. Proposed: what to add, in tiers

| Tier | Capability | Sketch | Notes |
| --- | --- | --- | --- |
| 1 | App storage | `APP_Load(key, buf, len)` / `APP_Save(...)`, per app, journaled by the core | **Built** as `StorageFeature_t` at `SYS_FEATURE_STORE` (6), `src/app/appdata.c`: 256 bytes per app, two 4 KB sectors as a sequence/CRC ring, newest valid record, at most one save every 5 s for each app (kept in `.ram2`, keyed by its id and cleared at power-on). It is a feature table, not a new function slot, so `API_COUNT` stays 209; a system without it answers NULL and the app runs without storage |
| 1 | Input claim | `INPUT_Ptt()` debounced bitmask; `INPUT_Claim(mask)` / release, auto-released on app leave and power-off | Needed by anything that treats PTT as a key. **Built** as `InputFeature_t` behind `SYS_Feature(1)` (`src/app/input.h`): `down()`, `edges()`, `claim()`, `release()` - one table, not one slot per call |
| 2 | Serial session | `SERIAL_Claim()`, `Read`, `Write`, `Release`, refused while `PROGRAM_Busy()` or an update runs. **Built** as `SerialFeature_t` behind `SYS_Feature(2)` (`src/app/serial.c`): the programming path feeds the app only what is not a hello, and a hello ends the claim | Must never starve the programming path |
| 2 | Guarded RF | `RF_Request(freq, power, mode, max_ms)` returns a handle; `RF_Key(h, on)`. The core runs the refusal checks, owns PA sequencing and forces PA off on leave, power-off, TOT or low battery | `FMTX_*` is already exported, so there are two RF paths to cover. Add an `APP_RF "..."` card flag like `APP_MOD`. Needs a `RF_Prepare(h)` (PA-off retune during the gap before a mark, so a following `RF_Key` is fast), or the core does it on its own. The refusal checks are core state and must be listed: programming, updating, serial activity, TX already active, busy channel, key lock, low battery, band and calibrated power |
| 2 | Real-time session | While a claim or RF session is open the core keeps the loop at `APP_TICK_MIN_MS` (2 ms), holds `gSystemRest` off, defers slow work (display, Bluetooth, serial parsing) and delivers input as timestamped edges | **Built** for foreground `APP_RF` (`S_SESSION`, `RF_SessionActive`, `RF_ServiceDue`, `main.c`/`app.c`): display 20 ms, Bluetooth 10 ms, serial 5 ms. Section 12's 5 ms contact filtering and about 16 ms service remain requested targets, not measurements |
| 2 | Receive overlay | Part of the RF session: a volatile receive mode (for example USB with a 700 Hz beat, squelch open) that leaves `gVfo` unchanged. The core stops scan, dual watch, call takeover and key beeps from overwriting it, and ends it on leave | **Built:** `RADIO_Overlay` tunes 700 Hz beside `gVfo`, saves/restores monitor, and `app.c` skips scan/dual-watch/call; `RF_Overlay(1)` is accepted |
| 2 | Sidetone | `AUDIO_*` plus a cancel that returns in under a millisecond, or a `sidetone` option on `RF_Key` | `FMRX_Beep`, `FMRX_BeepTick` and `FMRX_BeepCancel` are not exported; only `FMRX_BeepPrepare` is |
| 2 | Input read | Extend the tier 1 claim: `INPUT_Read()` returns a bitmask of every key (keypad, direct keys, PTT-A, PTT-B) and edges with timestamps; the power switch is never given | Today an app is only called with `key()` for keypad codes. Section 13 |
| 2 | Pins and analog | A core-owned broker: `PIN_Claim(id, mode)`, `PIN_Read`, `PIN_Write`, `PIN_Release`, and `ANALOG_Read` / `ANALOG_Stream`, over a table of pins the core says are free. Auto-restored on leave, power-off and crash | Only PC6 is known to be free today. Section 13 |
| 2 | Performance hint | `SYS_Perf(level)` in a feature table, core-owned, restored on leave; never a raw clock setting | Section 13 |
| 3 | Raw hardware | Already exported: `BK4819_ReadRegister`, `BK4819_WriteRegister`, `SYSTEM_DelayUs`, `SYSTEM_Raw` | Can't be withdrawn without breaking apps, so freeze, document as unsupported, and defend in the core (section 7). Also exported and in the same class (re-checked): `SYSTEM_WatchdogClear`, `SYSTEM_SetTicksPerSec`, `EXTFLASH_Program`, `WIRE_*`, `ll_hci_*` and `le_hci_send_acl_packet` |
| Never | Flash erase and write, loader and updater, calibration writes, watchdog control, hand-over, `PRCT` and `VM` | `EXTFLASH_Program` and `SYSTEM_WatchdogClear` are already exported, so "never" is not true of the v1 table: see section 13 | AGENTS.md rule 6 |

Already there and worth documenting as tier 0: a heap (`malloc`), `AUDIO_*`, `RADIO_Beep`, `RADIO_TxTone`, `TASKS_*`.

## 7. Proposed: core safety nets that don't depend on API breadth

Raw register access and `FMTX_*` are in the v1 list, so protection belongs in the core. (re-checked) Reading the 1.0.21
source, here is what holds today:

| Net | Today | Evidence |
| --- | --- | --- |
| Power switch ends TX and runs the app's `leave` | Holds | `app.c`: after 0.2 s of switch off, `RADIO_EndTx()` then `app_leave(a)` |
| Leaving an app by EXIT or PTT ends TX | **Not by the core.** `app_leave` only calls the app's own `leave()`, then frees its memory. It does not call `RADIO_EndTx()`, `FMTX_Close()` or release anything | `app.c` `app_leave`; `loader.c` `leave_slot` and `APP_Evicted` only end the background app and the news slot |
| Per-app-session TX ceiling | **Missing.** The only ceiling is the user's TX TIMEOUT setting, enforced in `TOT_AppTick` (`app/tot.c`, called from APP_Tick), which looks at `RADIO_State() == RADIO_TX` and does nothing when the setting is 0 | `app/tot.c` `TOT_AppTick` |
| TX ceiling for the FM transmitter | **Missing.** `FMTX_*` does not go through `RADIO_TX`, so `TOT_AppTick` never sees it. `FMTX_Close` turns it off, but only if something calls it | `fmtx.c`; `fmradio.c` calls it itself |
| PA-off watchdog independent of the app's tick | **Not found** | no code in `src/app` or `src/module` |
| Restart if an app function does not return | **Likely holds, timeout unknown.** The system clears the watchdog only inside its wait loops (`SYSTEM_WaitUntil`, `SYSTEM_DelayMs`, the rest loop in `system.c`), so a tick that never returns stops the clears and the radio restarts. The timeout is not set in this tree (the bootloader's setting is used). **Gap:** `SYSTEM_WatchdogClear` is exported (slot 102), so an app that loops while calling it defeats the restart. Section 6 lists "watchdog control" under Never, so this export contradicts it | `system.c`; `main.c`; `modules.def`; `MAKE-APPS.md` line 68 |

So of the four nets this section asked for, one holds, one is partial and two are missing (and the restart has a hole).
Since 2026-12-04 the first three are in the core (`src/app/apptx.c`, `APPTX_End`, `APPTX_Guard`, the ceiling), and the
table above is the state the work started from; the watchdog timeout is still unmeasured (section 14, decisions 3).
Proposed order:

1. In `app_leave`, after the app's `leave()`: end TX if the radio is transmitting, close FMTX if open, and (later) release
   input and serial claims. This is core code, adds no API, and fixes the most likely failure, an app whose `leave` is wrong.
2. A TX session ceiling that applies even when TOT is 0, and that also covers FMTX.
3. A PA-off check run from the core's tick, so a hung app cannot leave the PA keyed. Needs the watchdog question
   answered first: if the bootloader watchdog does reset a hung app, the PA must be off by the time the system comes back.
4. Document the watchdog timeout in `MAKE-APPS.md`, once it is measured. Freeze `SYSTEM_WatchdogClear` as unsupported in the
   same note as the raw-hardware tier, and have the core call it itself for any bounded wait it offers (the CW build in
   section 12 does this inside its keying waits), so an app never needs it.

These come before the guarded RF API in section 6, because they protect the paths already exported.

## 8. If a major bump is ever needed

Avoid it. Apps now live mostly in the external flash and the apps repo, so a `major 2` would strand far more installed
code than it would have at 1.0.15. The jump table region is fixed (`0x01E06080`, room for 480), so a second table needs a
new region and probably a layout change, which today means one full cable flash. If it must happen:

1. The loader accepts a set of majors and keeps the v1 table frozen alongside the new one.
2. Ship one release with both, so apps can be rebuilt before v1 is dropped.
3. Announce it on the Apps page before it ships.

## 9. Roadmap

| Phase | Work | Done when |
| --- | --- | --- |
| 0 | Fix `MAKE-APPS.md` on `malloc`; decide what to do about p3 (below); close the two missing safety nets in section 7 (end TX and FMTX in `app_leave`, session ceiling) | Docs match `modules.def`; leaving an app mid-TX ends TX in a test |
| 1 | Section 4 tooling | Reordering a `fn` line fails CI; old-apps test runs green |
| 2 | `SYS_Feature`, app storage, input claim | One example app uses all three and installs on a system that has `SYS_Feature` but lacks those features, running with them off (section 14: a system without `SYS_Feature` cannot take it). All three exist: the feature, the input claim and app storage (decisions 1), and `web/examples/keys.c` uses them |
| 3 | Serial session | A serial-tool example app. The serial interlock that blocks TX while the cable is active stays a core refusal check, separate from the session API (section 12). Built: `web/examples/serial.c`, `tests/serial_session_host.c`, `tests/serial_emu.mjs` (section 14) |
| 3b | Input read, pin and analog broker, performance hint (section 13) | An example app reads PTT-A and a key mask, reads one analog pin and drives one free pin, and a deliberate request for a protected pin is refused |
| 4 | Real-time session, receive overlay, sidetone, guarded RF covering CW and FM transmit | A third-party-style CW app builds from the site's app maker with no core changes after this phase, and meets the section 12 timing budget on a dummy load. Session/overlay/PA-off are built; the timing budget and p3 port remain bench/zip gated |
| 5 | Update `MAKE-APPS.md`: tier table, `APP_RF`, `APP_NEEDS`, the compatibility rules, example apps | A new contributor can add an API entry using only the docs |

Each phase only appends to the API.

**What p3 needs for 1.0.21.** The p3 patch was made against 1.0.15 and does not apply to this tree. A dry run
fails many hunks, and the old MORSE app source that p3 modifies is no longer here: MORSE is an app of the apps repo now.
So porting means: rebase the core changes (`radio.c`, `app.c`, `keyer.c`, `paddle.c`, `serialguard.c`) onto 1.0.21,
append the `PADDLE_*` functions after slot 208, and move the MORSE changes into the apps repo with an `APP_NEEDS` for
them. I did not attempt the port.

## 10. Checklist for any change that touches the API

- [ ] New `fn` or `var` lines are at the end of their list.
- [ ] No existing line moved, renamed or removed. To rename what the system calls a function, use `NAME=TARGET`.
- [ ] No argument, return type or shared struct changed. If one must, stop: this is a major bump (section 8).
- [ ] A module that leaves the build leaves a `gap` line, and its id is never reused.
- [ ] `api.baseline` and the ABI header updated by the tool, not by hand.
- [ ] Apps that use the new function have their version raised and list the right `APP_NEEDS`.
- [ ] The old-apps test passes.
- [ ] A new variable is justified over an accessor, and the 512-byte budget is updated in this file.
- [ ] Anything that can transmit goes through the core's refusal checks.

## 11. Open questions

- ~~Where should per-app storage live (internal flash, the external flash, a reserved sector) and how many bytes per app?~~ **Answered 2026-12-04 (decision E):** the shelf cache, 256 bytes per app, two 4 KB sectors as a CRC/sequence ring, at most one save every 5 s. No export/data path exists in major 1; see `docs/APP-API-DECISIONS.md` section 1.
- Do external-flash apps (ids 64+) get the same API and the same RF rules as built-in ones?
- Should the site's app maker require a warning tick for an RF-flagged app, as it does for `APP_MOD`?
- Is "unsupported but frozen" acceptable for raw BK4819 access and `FMTX_*`, or should the next major remove them?
- Which pins are free and reachable? Only PC6 has been measured (a soldered wire; the owner's board). The K1 jack and the
  Bluetooth radio may be the only practical expansion ports (section 13). Does the project want to publish a measured pin table?
- Who feeds the bootloader watchdog while an app runs, and with what timeout? Section 7 depends on the answer.
- Should the TX session ceiling be fixed in the core, or follow the user's TX TIMEOUT setting when that is not 0?
- Per-app storage (section 6, tier 1) must fit the wear policy the shelf cache already follows (writes go round the cache,
  "minimize flash wear as much as possible"). Does app storage get its own wear-levelled region, or reuse the shelf's?
- Should p3's CW be ported to 1.0.21 as core changes plus an apps-repo MORSE update, or redone on the guarded RF API
  once that exists? Section 12 suggests the second, with a short core step first (real-time session, receive overlay).
- Who decides the allowed band for an RF app: the app's `APP_RF` flag, with the core clamping to what the hardware and
  calibration allow? The CW build hard-codes 144 to under 146 MHz and calibrated LOW power.
- Should `SYSTEM_WatchdogClear` stay exported?

## 12. Case study: the p3 CW paddle build (1.0.15-p3, build 20ed434)

Question: does this plan let an app do what that build does, even by a different route? Source: `source.patch` and the
two bench documents in `uv5r-mini-cw-1_0_15-p3-sean.zip`. I read the patch; I did not build or run it, and its own
`BENCH-TEST.md` says the RF timing is requested but unmeasured on hardware.

**What it does.** PTT-A and PTT-B become dit and dah paddles with an iambic keyer (`keyer.c`, pure logic). In QSK the radio
keys a low-power carrier (144 to under 146 MHz, calibrated LOW), listens for a CW beat between elements, and plays a local
sidetone. It adds five exported functions (`PADDLE_Open`, `Close`, `Active`, `Key`, `Draw`, slots 175 to 179), all
appended, so it respects the append-only rule. The paddle logic itself (`paddle.c`, `keyer.c`, `serialguard.c`) lives in
the core, and MORSE only calls the five functions.

**What the plan already covers**

| Need in the build | Plan section |
| --- | --- |
| Take PTT-A and PTT-B away from voice PTT, release them on leave, no stuck PTT after EXIT | Tier 1 input claim |
| Keyer logic | Needs no API; it can live in the app (MORSE, in the apps repo) |
| Refuse TX while programming, updating or the cable is active; busy channel; low battery; key lock | Tier 2 guarded RF: the core's refusal checks |
| End TX and silence on leave and on power-off (`PADDLE_Close`, then `RADIO_EndTx`) | Section 7, once `app_leave` is fixed |
| 60 s session ceiling, shortened by the TX TIMEOUT setting (`APP_PaddleTxLimitMs`) | Section 7 missing net: the per-session ceiling |
| Install only where the functions exist | `APP_NEEDS`, and `SYS_Feature` for apps that can run without it |

**What the plan did not cover, now added to section 6**

1. **Real-time service.** The build samples contacts every 5 ms, services the keyer about every 16 ms, and while a session is
   open it skips display, Bluetooth and serial work and keeps the loop awake. A 40 WPM dit is 30 ms. Today's loop can run at
   2 ms (`APP_TICK_MIN_MS`) but drops to 20 ms when resting, and the "don't wait" rule asks apps for under 20 ms per call.
2. **Edge input, not polling.** Keying waits of 4 to 10 ms happen inside the radio code, so the build polls contacts from
   inside those waits (`APP_ContactPoll`, app.c's weak function). `INPUT_Ptt()` as sketched would miss edges during `RF_Key`. The claim should return
   timestamped edges captured by the core.
3. **Receive overlay.** `RADIO_CwReceive` sets a temporary USB/700 Hz receive with the squelch open and `gVfo` unchanged, and
   `app.c` stops scan, dual watch, call takeover and key beeps from overwriting it. Busy-channel lockout then has to read the
   chip's carrier indication, because the squelch is open on purpose.
4. **Sidetone cancel** (`FMRX_BeepCancel`): not exported today.
5. **Prepare in the gap**: the PA-off retune before the next mark, so keying down and up stays within the 10 ms budget.

**What it cannot do today.** With only the 1.0.21 exports an app can write BK4819 registers and read `SYSTEM_Raw`, but it has no
way to read PTT-A and PTT-B (`KEYBOARD_IsPtt*` are not exported) and the core still turns them into voice PTT, so the answer
is no until tier 1 exists. Even then, keying through raw registers would skip the refusal checks above, which is why the plan
routes it through the guarded RF API instead. (Tier 1 is in as of 2026-12-04: the input feature hands an app both PTTs as
levels and timestamped edges, and claiming them takes them out of voice PTT. The RF and real-time halves are still open.)

**Verdict.** Yes, with three additions: the real-time session, the receive overlay, and sidetone cancel and prepare. All can be
added as functions at the end of the table; none needs a variable or a major bump. Smallest core change: fix `app_leave` and the
session ceiling (section 7), then add the claim with edges, the real-time session and the RF session with its overlay, and move
`paddle.c`, `keyer.c` and the MORSE changes into the apps repo. The serial interlock (`serialguard.c`, `cable_note`,
`APP_PaddleTxBlock`) stays in the core as one more refusal check.

**Worth borrowing from the build:** it has its own host tests (`keyer_host`, `paddle_host`, `radio_host`, `serialguard_host`, a
paddle emulator test) and a package checker (`check_cw_package.py`). These can become the acceptance tests for phases 3 and 4.

## 13. Hardware access: buttons, analog and digital pins, an I/O extender, clock, Bluetooth

Question: can an app read any button, read any analog pin, set digital pins, use an I/O extender, change the clock, send
Bluetooth packets directly? Re-checked against the 1.0.21 source on 2026-12-03.

**What exists today**

| Area | Exported to apps now | Not exported |
| --- | --- | --- |
| Buttons | `key()` calls for keypad codes; every key and both PTTs through the input feature (`down`, `edges`, `claim`) | `KEYBOARD_*`, raw rows and columns |
| Analog | `BATTERY_Raw`, `BATTERY_Millivolts`, `WIRE_*` (24 kHz sampling of PC6, for the receive-audio wire) | `ADC_Read`, `ADC_Sum`, any other channel |
| Digital pins | none | `GPIO_*`; no I2C driver exists; SPI1 is the LCD and the external flash |
| Clock | `SYSTEM_SetTicksPerSec` (tells the timer what rate it measured; it does not change the clock) | `FMRX_ClockFast`, `clock_set` |
| Bluetooth | `BT_Send`, `BT_AclSend` (27-byte packets), `BT_Raw` with `gBtRaw` (own GATT server, HCI event hook), `le_hci_send_acl_packet`, `ll_hci_create_conn`, `BT_LeAdvStart` (31 bytes), `BT_LeScanStart` | Raw HCI commands, link-layer packets, Bluetooth Classic |

**Buttons: yes.** Extend the tier 1 claim so `INPUT_Read()` covers every key and PTT-A and PTT-B, with timestamped edges (section
12). The power switch (PB11) stays with the core. (Done as the input table: `down()`, `edges()`, `claim()`, `release()`.)

**Analog: yes, through a broker, not raw `ADC_Read`.** The converter is shared by the battery (PB3), the mic level for VOX
(PA1) and the 24 kHz wire sample on PC6, and `ADC_Sum` pauses the wire to take its own reading. An app polling in its tick
missed 14 % of samples (RE-NOTES), so a steady stream needs a timer interrupt in the core. `ANALOG_Read(id)` for one-off
values and `ANALOG_Stream(id, rate, ring)` for rates, over an allowlist, generalise what `WIRE_*` already does for one pin.

**Digital pins: yes, only on a table of free pins, and the table is nearly empty.** Every pin the firmware uses is on the
board map; some are dangerous to touch: PB10 (power hold, high keeps the radio on), PB11 (power switch), PA4 and PA12 (PTT), PA3
(external flash select), the BK4819 bus (PA10, PC0, PC1), the LCD and the keypad. The broker must refuse these. Of the rest, RE-NOTES
measured PC6 as free, PA5 and PA0 as wired to something, and does not know which pads reach other pins. Rules for the broker:
a pin is claimed by one app, starts as an input without pulls, and goes back to that state on leave, power-off and crash
(`IO_BootGuard` in `app/io.c`, called by `APP_Init`, does this for PC6). An app's `APP_MOD` card flag says what to solder.

**I/O extender: it can work, but not by wiring one to the radio's pins.** There is no I2C driver and no spare bus pins. Three
routes, in order of how soon they work:
1. **Bluetooth (works today).** An extender with a BLE radio (an ESP32 or a nRF board) talks to an app through `BT_Raw`,
   `BT_AclSend`, scan and advertise. This needs no core change, only documentation and an example.
2. **The K1 jack (after tier 2 serial session).** The jack is a UART; a small bridge board turns it into I2C or SPI. The serial
   session must be refused while programming or updating, as already planned.
3. **A soldered pad (needs section 13 broker).** PC6 as an input or analog pin, which is what the receive-audio wire already
   does. Bit-banged I2C needs two free pins, which are not known to exist.

**Clock speed: no raw access.** The system timer assumes 24 MHz (`T2_TICKS_PER_SEC` 375000, from 24 MHz / 64), the delay loops
(`SYSTEM_DelayUs`, used by the BK4819 bus and by apps) are calibrated to it, the UART baud and the flash controller follow it,
and `clock_set` reprograms the flash controller's baud while the code runs from flash. The FM radio already changes the clock
and puts it back, then corrects the timer with `SYSTEM_SetTicksPerSec`. So: no `SET_CLOCK` function. Offer a `SYS_Perf(level)`
hint in a feature table: the core picks from fixed, tested levels, refuses it during a Bluetooth link, programming or an update,
fixes the timer and delays itself, and restores the clock on leave and power-off. Freeze `SYSTEM_SetTicksPerSec` as unsupported:
an app that calls it with a wrong value breaks timekeeping for everything.

**Bluetooth: mostly there.** An app can already run its own GATT server, send ACL packets, advertise and scan, and make a
connection (BitChat is built on it). What is missing is only raw HCI command passthrough and link-layer control, and I would not
add them: Bluetooth also carries the phone programming and update paths, so the core keeps command-level control. Document the
limits that exist (27 bytes per ACL packet, 31 bytes of advertising data, the `acl` hook runs inside the controller's call so it
may only store the packet).

**Which tier.** The broker, `INPUT_Read` and `SYS_Perf` sit in tier 2 (section 6): all are functions appended to the table, or
members of a feature table behind `SYS_Feature`, so slots (272 left) and variables (100 bytes left) are not a problem.

**The v1 table already breaks the "never" list.** `EXTFLASH_Program` and `SYSTEM_WatchdogClear` are exported today, and the
external flash holds channel memory. Treat them like section 7 treats raw registers: freeze, document as unsupported, and
have the core limit `EXTFLASH_Program` to a range an app may write if that can be done without changing the argument list.

## 14. Progress log

**2026-12-04, Phases 0 and 1 (as reported by the agent; I have not seen the tree or run anything).** On the branch `buff`, not
committed. PC tests only.

| Item | Reported result |
| --- | --- |
| Starting facts | All matched section 1 and 2 (208 `fn`, 22 `gap`, 412 bytes, major 1) |
| `MAKE-APPS.md` | `malloc` claim fixed; 174 of 208 exported functions are not named in it at all (a gap, not a falsehood) |
| `app_leave` | New `apptx.c`: `APPTX_End()` ends TX and closes FMTX after the app's `leave()`, also on eviction |
| TX ceiling | 15 s x TOT for TOT 1 to 3, else 60 s, counting radio TX and FMTX keyed time; lowers the old 60 to 180 s for TOT 4 to 12 |
| PA-off check | `APPTX_Guard()` each tick; cannot help an app that never returns |
| `tools/api.baseline` | 254 entries (major, 208 `fn`, 18 `var`, 27 app slots); `mkapi.py --release` writes it, `--check` enforces it |
| ABI header | `abi.h` generated, `_Static_assert` on 10 shared structs, included by `shelf.c` |
| Minimum stamping | `tools/modstamp.py` reads object-file symbols and patches `api_count` in the `.bin` header |
| Tests | 61 `ok` lines in `make check`; every mutation listed in the goal fails as intended |
| Not run | Real link and stamping, old-apps emulator test, `leave_emu.mjs`: no toolchain |

Open points from reviewing the report, now also in `APP-API-AGENT-GOAL.md` section 9:

1. **Stamping counts functions only.** Variables added later (two were added at the end between 1.0.15 and 1.0.21) are not
   in `api_count`. An app that uses a newer variable but only older functions would now stamp low and install on a system that
   lacks the variable. Fix: record in `api.baseline` the function count at which each variable appeared, and stamp the larger
   of the two. Unresolved or unknown symbols must stamp the full `API_COUNT`, never a lower number.
2. **The ceiling may reach ordinary voice PTT.** "Lowers the old 60 to 180 s" suggests it, because only the TX TIMEOUT path (`TOT_AppTick`)
   is voice. The ceiling should apply to app-owned TX and FMTX only, and leave normal PTT, tail, DTMF and repeater behaviour as
   before.
3. **`APPTX_Guard` must not cut core-owned or background transmissions** (call tone, DTMF sequence, tail, an app in the background).
4. **`abi.h` was checked with `gcc -m32` on the host.** The real pi32v2 build has not compiled it yet; a target layout difference
   would show up only then.
5. **Checks `AGENTS.md` asks for after touching `app.c` were not run** (`radio_host.py`, `bg_emu`, `call_emu`, `keys_emu`, `mode_emu`),
   because the emulator needs the toolchain.
6. **Nothing committed**, and the plan itself was not in the tree: commit it to `docs/` so the next run can read it.

Next: give the agent the toolchain (pi32v2-isa and pi32v2-llvm) so the emulator tests and a real link can run, the p3 zip, and
answers to the decisions in `docs/APP-API-DECISIONS.md`. Then Phase 2 (feature discovery and input claim).

**2026-12-04, Phase 2 hardening (as reported by the agent; not verified by me).** Commits `087fcf2`, `c899f8a`, `a53b163` on `buff`,
nothing pushed.

| Item | Reported result |
| --- | --- |
| Input claim | Owned by the open app; `INPUT_Open(owner)` / `INPUT_Reset(owner)`; a background app can neither claim, release nor read; leaving into the background gives contacts back; edges are numbered so a new app never sees the key that opened it |
| PTT proof | `emu/boot_chain.py` got `PTT a|b|ab|-`; `tests/input_emu.mjs` shows an unclaimed UP reaches the app as key and edge, a claimed MENU as edge only, claimed PTT-A and PTT-B are counted without leaving the app, EXIT still leaves |
| Real build | `make TOOLCHAIN=... -j8` exits 0, 24 modules, stamps `125` x3, `174` x19, `183`, `208`, major 1 |
| Checks | `make check` 166 ok; `keys_emu`, `call_emu`, `mode_emu`, `bg_emu` pass |
| Known failure | `tests/userapp_host.mjs` exits 1 with 30 FAILs in the external apps checkout's card data; said to be pre-existing, not yet shown on the commit before Phase 0 |
| Open at that phase | App storage (owner decision); `oldapps_emu.mjs` (written in the later row below); optional imports not built |

**What "optional imports" can and cannot do.** An app that calls `SYS_Feature` is stamped with that function's slot, so a system
that lacks `SYS_Feature` refuses it. That cannot be fixed without changing the loader on those older systems. So the Phase 2 exit
criterion in section 9 means: the app installs on a system that has `SYS_Feature` but lacks one feature, and runs with it off.
Everything added after `SYS_Feature` can then be optional through tables. Apps that must run on a pre-`SYS_Feature` system must not
call it. This is a limit to document, not a gap to close.

**2026-12-04, the same tree, verified here (this is what `make check` and the builds say now).** Everything in the table above was
reported by the agent; these were run again after the work below, on the same commits plus the follow-up:

| Item | Verified now |
| --- | --- |
| `make check` | 185 `ok` lines, no FAIL: the baseline (a table's id, revision, members, size and every field in order, with its shrink, removal, reorder and revision cases), ABI (every field's offset, and a swap of two members of the input structs), stamp, doc, leave, input, feature and feature-off tests, then the whole system compiled four ways, the feature-off variant included |
| Real link | `make TOOLCHAIN=... -j8`: exit 0, 24 modules, stamps `125` x3 (HEARD, SYSINFO, WEATHER), `174` x19, `183` (TASK MANAGER), `208` (FM RADIO); no module in the image calls `SYS_Feature` yet, so none stamps 209 (the page-built KEYS example does); major 1 |
| `oldapps_emu.mjs` | now written: 42 apps of the apps repo built with the page's toolchain, ten at a time on the shelf, each opened from BUTTON MAP onto its own screen, drawing a first frame and left on EXIT; 126 `ok`, exit 0 |
| The phase 2 exit above | `ENABLE_INPUT=0` builds the system without the feature (`src/app/input.c` left out, `SYS_Feature` there answering NULL): `featureoff_host.py` (in `make check`), `stamp_host.py` (an app stamped 209 installs on a system at 209 and is refused at 208), and `featureoff_emu.mjs`, where KEYS installs, draws NO FEATURE, takes keys through `key()` only and gives PTT back to the radio |
| The leave net | `leave_emu.mjs`: CW BEACON puts the chip in transmit (register 0x52) and EXIT leaves with the radio receiving; `leave_host.py` covers the state level (leave, a `leave()` that does nothing, eviction, the power switch) |
| Status after owner decisions | All thirteen decisions are recorded in `docs/APP-API-DECISIONS.md` section 10; the only external blocker left is the bench measurements. The PA-off write, foreground `APP_RF` session, USB/700 Hz overlay and the owner's p3 CW build (2026-12-05) are implemented; app storage has no code path (documented, not exported); phase 4's guarded RF, example, cleanup and CW are shipped |

**2026-12-04, Phase 3: the serial session (as reported by the agent; run here).** On `buff`, not pushed.

| Item | Where | What it does |
| --- | --- | --- |
| The table | `src/app/serial.h`, `src/app/serial.c` | `SerialFeature_t` at `SYS_FEATURE_SERIAL` (2): `claim()`, `read(out, max)`, `write(data, len)`, `release()`, size 20, revision 1; `api.baseline` records `table SYS_FEATURE_SERIAL 2 1 4 20 size rev claim read write release` |
| Refusals | `SERIAL_Claim`, `SERIAL_Write` | no app open or it is in the background, already claimed, no cable path (`PROGRAM_Ready`), `UPD_Busy()`, `REMSET_Busy()`, `PROGRAM_Busy()`: false; a write checks the same three busy ones again. Nothing more to the flash |
| Programming first | `app/program.c` | `PROGRAM_PollBytes` feeds the app only bytes that are not the CHIRP hello; a hello calls `SERIAL_LinkTaken()` before the session, and `app.c` ends a claim when an update or a picture has the link |
| The app's, one at a time | `app.c`, `app/serial.c` | `SERIAL_Open` on open, `SERIAL_Reset` on leave/eviction/power-off, `SERIAL_Foreground` for a background app; only the app it is open for ends its claim |
| The example | `web/examples/serial.c` | reads and writes the cable, MENU sends a line, `NO SESSION` when programming has it; on the page as SERIAL |
| Tests | `tests/serial_session_host.c` (+ `.py`, in `make check`), `tests/serial_emu.mjs` | the host test: 39 cases (refusals including no cable path and the picture, claim/release, feed/drop, ring, a background tick, owner, 47 `ok` lines); the emulator: SERIAL opened from BUTTON MAP, 4 bytes in, `SERIAL OK` out, EXIT leaves, a CHIRP hello over an open session draws PROGRAMMING and takes the app away, and an `F` after it is answered (16 `ok`) |
| Re-run | `uart_host.py`, `chirp_host.py`, `cable_bridge_host.py` | all pass (cable_bridge needs pyserial; chirp_host needs a CHIRP checkout and `USERPROFILE`) |
| Checks | `make check`, `make TOOLCHAIN=...` | 234 `ok` at that phase (the current count is 537); the real build exit 0, 24 modules, stamps unchanged (no module calls the new table yet) |
| Not done | a session on a radio | a person has to try it over the cable |

**Phase 3b — pins, analog and the clock (2026-12-04, built).** `IoFeature_t` and `PerfFeature_t` behind
`SYS_Feature(SYS_FEATURE_IO, 1)` and `SYS_Feature(SYS_FEATURE_PERF, 1)`: `src/app/io.c`, an allow table with PC6 in it
and nothing else, the wire (24000 Hz, the app's ring filled in the interrupt, `WIRE_Filled` accounting unchanged),
and two fixed clock levels with the tick rate set and restored. The module's bss is 15 bytes (one flags byte, the
owner and the ring): the image was at the RAM's edge, so the state is packed rather than readable. app.c opens and
resets it beside the serial session (open, leave, eviction, the call, the sleep, resume) and gives a background app's
tick nothing. `tests/io_host.c` (in `make check`) is table-driven over all 64 pin ids: one allowed pin and PC6, refused
pins never configured, claim/read/write/release, the background tick, the analog stream and its refusals and wrap, the battery channel is refused (it stays behind `BATTERY_*`), the clock's refusals and restore, another app's reset, the link takeover (`IO_LinkTaken`, called from both programming
paths: app.c's monitor branch and `PROGRAM`'s own start) and the mutation (PB10 in the allow table fails it). The
goal's pause/fill accounting is now host-tested: `tests/analog_host.c` (in `make check`, via its `.py`) compiles the
real `src/driver/wire.c` with the timer and ADC registers replaced by host words (`WIRE_HOST_TEST`) and drives the
production `WIRE_Pause`/`WIRE_Resume`; it measures 240 missed samples for a 10 ms pause, checks every filled sample
that reaches the tap is the last one, checks a complete 768-sample fill, and checks the 100 ms cap. `tests/adc_host.c` (also in `make check`) executes the production `ADC_Sum` with the polled ADC as host words and the wire stubbed, so removing or reversing its pause/resume is visible. The boot-time restore is counted in `make check`: `tests/io_host.c` calls the production `IO_BootGuard` (in `app/io.c`, called by `APP_Init`) and asserts PC6's DIR, PU, PD and DIE are input/no-pull/no-digital before any app is open; `tests/io_host.py` also asserts that call site is inside `APP_Init`. The real image's `APP_Init` sequence is checked separately in `emu/boot_chain.py` (Level B, outside `make check`; its input is named in the test-limitation line). No separate perf test ships: `tests/io_host.c` exercises both clock
levels, their refusals and the restore, while the timer rate and the delay-loop constant are radio measurements (Level C), not a host fact. Level 1 is gated: the tick rate under the fast clock is arithmetic, not a measurement, so the
shipped build refuses it and `PERF_FAST_MEASURED` turns it on after a radio measurement; the test builds both. The
members are `pin_claim`/`pin_read`/`pin_write`/`pin_release`/`analog_stream`/`analog_read`/`analog_stop` and
`set`/`level` rather than the goal's `PIN_*`/`ANALOG_*`/`SYS_Perf` names: one table, two revisions, is the design. The pin example is `web/examples/pin.c`: it samples PC6 through `SYS_FEATURE_IO`, MENU switches the pad to a driven output, and EXIT releases it; a refused wire stream says `NO WIRE`, not a fake sample. `tests/pin_example_host.mjs` builds it through the page's own app maker and checks its hardware-mod card, while `tests/pin_host.c` executes its enter/key/tick/leave against a stand-in IO table and screen, including output low, the return to the wire and the refused stream.

| Checks | `make check`, `make TOOLCHAIN=...` | 298 `ok` at that phase (the current count is 537); the real build exit 0, 24 modules; `input_emu`, `leave_emu` and `serial_emu` pass |
| Not done | a radio and the screen/P25 boxes | PC6's output level and the wire's stream need a person at the pin; the boot guard is counted through `tests/io_host.c`; the emulator check is Level B and needs the input in the test limitation line; the timer rate and delay-loop constant are radio measurements; `testing.md` has the boxes |

**Phase 4 — guarded RF and sidetone (2026-12-04, built; session and overlay added later the same day; the p3 port is not).**
`RfFeature_t` behind `SYS_Feature(SYS_FEATURE_RF, 1)` (id 5): `src/app/rf.c`/`rf.h`, with request/prepare/key/release,
session, overlay, sidetone, cancel and `why()`. The app surface has no register, pin or timing symbol. The capability
is the marker `"RF"` in `ModHead_t.modes` (offset 44), written by `web/lib/userapp.js` for a source with
`#define APP_RF "..."` and no modes; `MODULES_RfAllowed` is the one predicate, and a predicate-mutation test proves
the gate. `RADIO_TxRefusal` was refactored to `tx_refusal(freq)` with `RADIO_TxRefusalAt`; `RADIO_BeepCancel` is the
sidetone cancel (`FMRX_BeepCancel` is internal here, not an exported app symbol): it ends the BK4819 countdown through
`beep_end()` and the MCU-DAC beep through `FMRX_BeepCancel()`. The state is 28 bytes (`.ram2.rf`, zeroed by
`RF_Init()` because `.ram2` is not cleared at start-up); `.bss` is 0xd910 after the TOT response (0xd908 at
`c42b24f` and in phase 4; 2 bytes more), `.ram2` holds 0x879c bytes of its 0x88F0, 340 left; the target image links (24 modules, no
overflow). app.c opens/resets/forwards the RF session beside IO, `RF_Tick`
runs with `APPTX_Guard`, and `RF_LinkTaken` is called on both programming paths (app.c's monitor branch and
`PROGRAM`'s start). `APP_TxRefusal` in app.c (an enum, so no wording is parsed) is the core gate every request and key also consults:
updating, a busy channel (busy-lock, the squelch or the chip's carrier), low battery, key lock and cable activity;
`RF_Tick` closes a session that loses one of those while keyed, notices an externally ended TX (APPTX's ceiling; the TOT response closes its session itself),
and ends a prepared session that is never keyed at its `max_ms` deadline. `FMTX_*` and raw `RADIO_StartTx` stay v1 paths: APP_RF does not gate them, and in this build's
`APP_FMTX_ENABLE=0` APPTX does not track FMTX either; gating them behind APP_RF would break FM RADIO, so the ownership
question is in DECISIONS 9.6, not silently changed. `tests/rf_host.py` (in `make check`, the goal's refusal-table shape) proves: the grant; every refusal (no app, not APP_RF, power,
mode, time, band, core busy, IO held, already keyed, a second request, busy channel, low battery, key lock, cable
activity); prepare/key; the deadline back to receive; a session that loses its permission while keyed; link takeover;
another app's reset not ending it; leave/evict/power restore; overlay on/off, its transmit refusal and reset cleanup;
sidetone and cancel; session on/off, the 5 ms serial service due, and refusal while programming. It also checks the page's marker offset against `offsetof(ModHead_t, modes)`, that the loader reads the
same three bytes and that the page refuses APP_RF with APP_MODE/APP_MODES, that `RF_Init` clears the uninitialised
`.ram2`, that `APP_TxRefusal`'s enum gates request/key/tick, that `RF_LinkTaken` is inside its `if` on both programming
paths, and that `RADIO_BeepCancel` reaches both the BK4819 and the DAC cancel. Fails-first (mutations on copies of rf.c): the APP_RF predicate removed gives `FAIL undeclared RF: refused`;
the `APP_TxRefusal` gate removed gives `FAIL busy channel: refused`. Both fail the test, as they must. `tests/rf_example_host.mjs` (in `make check`, and it fails if `build/site` is absent) runs the page builder itself and asserts the
built header's `"RF\0"` at offset 44 and the card's RF flag; it does not cover refusals. The state's
28-byte size is pinned by `_Static_assert` in rf.c; `RF_RAMP_DOWN_MS`/`RF_DEAD_MS`/`RF_SETTLE_MS` are 4/1/5 ms and
`RF_GAP_MS` is their 10 ms sum. A rekey before that gap is refused with `RADIO HELD`; the stub-clock case drives
`gAppsUptimeMs` from 100000 to 100009 and at 100010, so the requested timing is host-tested, not measured on a radio.

| Checks | `make check`, `make TOOLCHAIN=...` | 537 `ok` after the session/overlay follow-up; the real build exit 0, 24 modules, no overflow; `.bss` 0xd910 (0xd908 at `c42b24f`); `.ram2` 0x87b4 of 0x88F0 (316 left) |
| Cleanup coverage | `tests/rf_host.c`, `tests/rf_cleanup_host.c`, `tests/input_host.c`, `tests/leave_host.c` in `make check` | the RF/input end that `app_leave`/`APP_Evicted` perform for EXIT, eviction and power-off, an APPTX ceiling, the real `TOT_AppTick` path (`TOT_Tick` timeout and `TOT_Response`: state, reason, beep, RF close, PTT claim; the host executes the production `TOT_Refusal`/`TOT_RefusalText`/`TOT_BottomLine` in `app/tot.c`, the exported `APP_TxRefused` moved there, and asserts the rendered `TX TIME OUT` and `COLOR_TX` screen fields), low battery, an app that stopped using the session while the core still ran (a truly hung tick needs the watchdog, DECISIONS 9.7), and a prepared-but-never-keyed deadline all end in receive (through `RADIO_Apply`), PA off, both `gVfo` fields back and the PTT claim released; the held-PTT case proves the claim bit free immediately, then the `s_mute` hold until let go after the app leaves; `rf_cleanup_host.py` also asserts all four app.c sequences (`app_leave`, `APP_Evicted`, sleep, a call) call `INPUT_Reset` before `RF_Reset`; its one TOT source check is only the `APP_Tick` call-site wiring, not behaviour; the `main_view` display call site itself is not host-executed, only the production reader it calls; the overlay-off case leaves the monitor alone |
| Not done | the bench measurements are external; app storage remains design-only because no `APP_Load`/`APP_Save` export exists; the CW path has not been on a radio | the PA-off write, session, overlay and CW are in the tree; the owner decisions are recorded in `docs/APP-API-DECISIONS.md` section 10; the 4/1/5 ms and 5/16 ms figures remain requested, not measured |

**Phase 4, 2026-12-05: the p3 CW build, ported (as reported by the agent; run here).** On `buff`, not pushed. The
owner supplied `uv5r-mini-cw-1_0_15-p3-sean.zip`; `source.patch` was read, not applied (it does not apply to 1.0.21).
`radio/radio.c` gained `RADIO_CwPrepare`/`RADIO_CwKeyTx` (the 4 ms ramp, 1 ms dead time, 5 ms settle, the PA gate and
the bias), `app/rf.c` `RF_MODE_CW` (RF table revision 2), `app/serialguard.c` the cable qualification, and the MORSE app
(in UV-5R-Mini-Apps, version 1.3) the CW RADIO screen and the keyer; the five `PADDLE_*` functions are gone: the app
uses `SYS_FEATURE_INPUT` and `SYS_FEATURE_RF`.

| p3 test | Here | Result |
| --- | --- | --- |
| `keyer_host.c/.py` | `tests/cw_keyer_host.c/.py`, the app's `keyer.c` | 1224 checks, pass |
| `paddle_host.c/.py` | `tests/cw_app_host.c/.py`, the app's `cw.c` with the RF table as a recording stand-in that follows the real rules (the sidetone only while the CW path is prepared or keyed, a success clears `why()`) | 78 checks, pass (the 128x128 drawing previews are not ported: the screen drawing is checked through the panel calls the test stores, and there is no image output) |
| `serialguard_host.c/.py` | `tests/serialguard_host.c/.py` | 537 checks, pass |
| the CW parts of `radio_host.c` | the CW block in `tests/radio_host.c` (both TX builds): the refusal matrix (airband, calibrated amateur, erased endpoint, zero entry, absent calibration, RX-only, the split TX frequency), prepare/key/unkey timing, the prepared sidetone, the overlay's 700 Hz, the session between marks and `RADIO_EndTx`, a mark across the timer's wrap, the stopped timer | pass |
| the seam, which neither layer test can see | `tests/cw_chain_host.py` (in `make check`): the real `app/rf.c` over the real `radio/radio.c` and radio_host's stand-in drivers, one run through both (grant, prepare, sidetone before the mark, the mark's REG_30 gate and REG_36 bias, the gap's PA off, the next mark, release ending the core's session, the channel back), and the core's CW refusal text reaching `why()` | pass |
| p3's 60 s run timeout | not ported: an idle grant ends at its own 60 s deadline (`RF_Tick` → `TIMEOUT`) and APPTX's ceiling ends a continuous carrier, so a run of short marks has no separate limit; p3 stopped the run and asked for release (`TIME OUT: RELEASE`) | recorded here, deliberate |
| `program_busy_host.py` | not ported as its own file: the guard's rules are `tests/serialguard_host.c` (537 checks), `PROGRAM_Busy`'s own path is `tests/serial_session_host.py`, and the reasons it produces reach the app in the `SERIAL WAIT` cases of `tests/rf_host.py` (pass) | — |
| `paddle_emu.mjs` | `tests/cw_emu.mjs`: MORSE → 5 → CW RADIO → EXIT in the built image in the emulator (the image's `APP_RF` marker, title, paddles, speed, back to MORSE, out) | pass; the p3 emulator's own `#sim-input` / `--sim-raw-clock` contact simulation is not in this tree, so the per-element trace lives in `tests/cw_app_host.py` instead |
| `cw_package_host.py`, `tools/check_cw_package.py` | not ported: they verify the p3 zip's own file list and hashes, which are not in this tree | reason: nothing of the zip ships |
| p3's 60 s run timeout | not ported (see the row above): the grant's deadline and APPTX's ceiling are the limits that remain | deliberate |

`make check`: 613 `ok`, no FAIL (the CW host tests count by case: 78, 1224, 537, and the chain test's failures only).
`make TOOLCHAIN=...`: exit 0, 24 modules, 330592 bytes of image; `.data` 0x2EC and `.bss` 0xDD10 with `__bss_end`
0x22000, the region's end: the RAM region is exactly full (4 bytes of it are `.bss`'s alignment gap, so the next
static byte fails every build), and `.ram2` 0x88EC of 0x88F0, so four bytes are left there: the CW state
(12), the poll hook (4) and the serial guard (16, packed) had to move into `.ram2`, and the guard was packed from 20
to 16 bytes to fit. Any further `.ram2` work needs something moved out first. `ENABLE_DEBUGGING=1` (both `ufw` and
`ufw-nrfb`): it was 428 bytes over once the CW port was in (`.data` overflowed; the debug aid is 576 bytes larger
than release), so `src/radio/rds.c`'s two sine tables, which sat in `.data.rds_tab` as 1024 bytes of load image that
`RDS_Reset` overwrites at every start, are `.bss` now. The system's flash then has 1172 bytes free in release and 596
in the debug build (measured at `__image_end`); both variants link and their `.ufw` checks pass (`ALL OK`).

**Owner decisions, recorded 2026-12-04.** All thirteen are in `docs/APP-API-DECISIONS.md` section 10. The policy blockers are closed.

**Follow-up implementation, 2026-12-04.** The tree now carries the non-external decisions:

| Decision | Where | Evidence |
| --- | --- | --- |
| PA off before any app | `src/driver/bk4819.c`, `BK4819_Init` | `BK4819_SetPa(0, 0)` writes REG_36 `0x007F` immediately after the SPI GPIO setup and before the rest of init; the real image links; no watchdog timeout is claimed |
| Foreground `APP_RF` session | `src/app/rf.c`, `rf.h`, `src/main.c`, `src/app/app.c` | `RF_Session(true)` opens `S_SESSION`; the main loop keeps `APP_TICK_MIN_MS` and clears `gSystemRest`; `RF_ServiceDue` defers display 20 ms, Bluetooth 10 ms and serial 5 ms. These are the requested figures, not measurements |
| USB/700 Hz overlay | `src/radio/radio.c`, `radio.h`, `src/app/rf.c`, `app.c` | `RF_Overlay(1)` calls `RADIO_Overlay(true)`: USB demodulation, a 7000 (10 Hz) tuning offset beside `gVfo`, monitor saved/restored, key beeps suppressed, and scan/dual-watch/call ticks skipped; reset/leave clear it |
| Storage E | `src/app/appdata.c`, `appdata.h`, `src/module/shelf.c` | 256 bytes per app, two 4 KB sectors as a sequence/CRC ring, newest valid record, one save per 5 s for each app (kept in `.ram2`, keyed by its id and cleared at power-on), no background writes; `StorageFeature_t` at `SYS_FEATURE_STORE`, so no new function slot and `API_COUNT` stays 209; `tests/appdata_host.py` and `node tests/appdata_emu.mjs` |
| Unchanged safety policy | `src/app/io.c`, `src/app/rf.c`, `features.mk`, `src/module/modules.h` | `API_MAJOR` 1, `API_COUNT` 209, `ENABLE_APP_FMTX=0`, `IO_ALLOWED` PC6 only, `PERF_FAST_MEASURED=0`, `FMTX_*`/`RADIO_StartTx` still frozen |

`make check` exits 0 with 537 `ok` and no FAIL; the target build exits 0 with `.bss` 0xd910 and `.ram2` 0x87b4 of 0x88F0. `python emu/boot_chain.py --isa ../pi32v2-isa` still passes; an experimental PA-register assertion was removed because the normal (non-`--serve`) boot path does not install the BK4819 observer.

| Still external | Exact input |
| --- | --- |
| p3 CW port | `uv5r-mini-cw-1_0_15-p3-sean.zip` (`source.patch` and its two bench documents) |
| Bench measurements | watchdog timeout and reset/PA-off behavior; one dummy-load RF key/unkey for the provisional 4/1/5 ms; Timer 2 rate and delay-loop constant; any free pin beyond PC6 |

Test limitation: `emu/boot_chain.py` needs `../pi32v2-isa` and a freshly linked `build/fw/firmware.elf`; it is outside `make check`, while the host `IO_BootGuard` and `APP_Init` call-site assertions are counted.


**Phase 5 — docs, compatibility and a new contributor (2026-12-04, built).** `docs/MAKE-APPS.md` now names the 31
supported exports in its tables and lists the other 178 as **frozen**: still exported so installed apps keep working,
with no promise for new apps. `tests/api_doc_host.py` (in `make check`) proves every one of the 209 exports is named
before the frozen list or in it, and that the frozen list contains no non-export. `tests/api_scratch_host.py` runs the real `mkapi.py --check`
and follows the doc's own "Adding an API entry" route in a scratch copy of `modules.def`: appending `fn ZZZ_SCRATCH` passes
`tools/mkapi.py --api-baseline-check` and reports "release step", while inserting it before an existing entry fails
with "moved, renamed or removed". Neither test writes `modules.def` or `api.baseline`. The doc states that the jump
table is append-only, the release command, and the variable rule. `make check` has 537 `ok`.

Fails-first runs recorded for the new checks (each is a copy or a temporary edit, put back before the suite):

```
# build/site/toolchain/llvm.wasm.gz renamed: make check exits 2 instead of skipping the marker
FAIL: the page toolchain is not built (build/site/toolchain/llvm.wasm.gz); build/site is required for the RF marker check

# src/app/rf.c with the TX-offset restore removed: every cleanup case fails
FAIL EXIT/leave: receive, PA off, both VFO fields back
FAIL eviction: receive, PA off, both VFO fields back
FAIL power-off: receive, PA off, both VFO fields back

# scratch modules.def with fn ZZZ_SCRATCH inserted before the last entry
api.baseline: fn 208 is ZZZ_SCRATCH where the baseline has SYS_Feature: moved, renamed or removed
```

**App storage — the last non-external decision (2026-12-05, built).** Decisions 1 and 10 chose E: the shelf's cache,
256 bytes per app, two 4 KB sectors as a sequence/CRC ring, at most one save every 5 s for each app, removed with the app. It ships
as `StorageFeature_t` (`load`, `save`) at `SYS_FEATURE_STORE` (6) in `src/app/appdata.h`/`.c`, not as new function
slots: `API_COUNT` stays 209, and an app that calls `SYS_Feature` is stamped 209 whether the system has the feature or
not. The shelf reserves the two sectors after an app's image (`SHELF_DATA`, `src/module/shelf.c`), refuses them for an
app put there by an older system (install it again), and erases them with the app; the head still reads when the
sectors are absent, so a shelf written before this build is not lost. A save writes the sector that does not hold the
newest valid record, so a power cut leaves the one before it; a background tick and a second save inside 5 s are
refused. The 5 s is **per app**: a table in `.ram2` keyed by the app's id holds each app's deadline (4 bytes a place,
whole seconds), cleared when the power goes, so one app's save does not spend another's, and leaving and reopening an
app does not reset its own. Only an app of the shelf has the sectors; a built-in app gets 0 from both calls.
The example `web/examples/keys.c` keeps its opening count (`KEPT`), and `NO STORE` on a system without the table.
Tests: `tests/appdata_host.py` (32 `ok`, in `make check`) and `node tests/appdata_emu.mjs` (KEYS on the built image:
record 1 after its first leave, record 2 after a restart and another leave, both sectors blank after the app is removed).
Fails-first: making every app match the first table place (the old session-global rule) makes the new assertion
fail — `FAIL another app saves right after A: its own 5 s` — and it passes with the id key. `s_data` is 276 bytes
(`llvm-objdump -t`: 0x114), `.ram2` 35012 of 35056 bytes (44 left), and `.bss` stays 0xd910.
`make check` now has 575 `ok`, no FAIL; `make ufw` and `make ufw-nrfb` both pass `ufwcheck` (`ALL OK`);
`python emu/boot_chain.py --isa ../pi32v2-isa --ticks 3` and `node tests/shelf_emu.mjs` pass.
