# Goal: convert the app API to the compatibility plan, and prove it with tests

For an AI agent working in the Open-UV5R-Mini repository (v1.0.21 tree). Read `AGENTS.md` and `APP-API-PLAN.md` first. The plan is
the design; this file is the job. If they disagree, the plan wins on design and `AGENTS.md` wins on rules.

In this tree the interface has moved past 1.0.21: branch `buff` is at 209 functions (`SYS_Feature`), unreleased, so the
starting-facts table below is the 1.0.21 release's and the difference is the work itself (`docs/APP-API-PLAN.md`,
section 14).

## 1. The goal in one paragraph

Turn the app interface from "held by discipline" into "held by checks", then add the new capabilities the plan describes, without
breaking one installed app. Prove each step with tests you write yourself. A step is done when its tests fail on the tree before
your change (or on a deliberately broken copy) and pass after it. Finish by converting the p3 CW paddle build onto the new
interface and passing the ported versions of its own tests.

## 2. Rules you must not break

These come from `AGENTS.md` and are not negotiable.

1. Never flash anything to a radio, and never write that a build is safe to flash or "works on a radio". Say what ran: on the PC,
   in the emulator, or not at all. Only a person ticks a box in `testing.md`.
2. Never commit Baofeng code or anything derived from it (`firmware/` and `build/` stay out of git).
3. Never cross NRF and NRFB. Never erase `PRCT` or `VM`. Never touch `src/core/` or `src/update/` unless the task names it, and keep
   `tests/flasher_guard.py` passing.
4. Transmit stays limited to the amateur bands. Do not widen it, even for a test.
5. The API is append-only: new `fn` and `var` lines go at the end of their list; never move, rename, remove or resize one. A rename
   uses `fn NAME=TARGET`. A removed module leaves a `gap` line. If an argument or a shared struct (`Vfo_t`, `AppDef_t`, `Channel_t`,
   `BtLeStats_t`) must change, **stop**: that is a major bump and needs the owner (plan section 8).
6. Raise an app's version when its source changes (`src/module/modules.def`, then `python tools/mkapi.py`), and add its news line in
   `web/lib/appinfo.js`.
7. Small commits, one subject each, messages like `area: what changed`. Work on a branch.

## 3. Starting facts (check them first, then record the result)

Run these and write the numbers into your first report. If any differ, the tree is not the one this goal was written for: stop and
say so.

| Fact | Expected | How to check |
| --- | --- | --- |
| Version | 1.0.21 | `grep 1.0.21 src/app/version.h` |
| `API_MAJOR`, `API_COUNT` | 1, 208 | `src/module/modules.h` |
| `fn` lines, `gap` lines | 208, 22 | `grep -c '^fn' src/module/modules.def`, same for `gap` |
| `var` bytes | 412 of 512 | sum the sizes of the `var` lines |
| Jump table | `0x01E06080`, room for 480 | `tools/mkapi.py` |
| Loader rule | `api_major == API_MAJOR && api_count <= API_COUNT` | `src/module/loader.c`, `shelf.c` |
| Modules stamped with | `SHORT(API_COUNT)` (the system's total) | `src/module/module.ld` |
| Leaving an app | `app_leave` calls only the app's own `leave()` | `src/app/app.c` |
| `make check` | passes | run it |

## 4. How to test: three levels, and say which ran

- **Level A, host only (always runs).** Plain `gcc`, Python 3, Node. Must work with no pi32v2 toolchain. Every new test has a
  Level A part. Style: `tests/<thing>_host.py` or `_host.c`, printing `ok` / `FAIL` lines and exiting non-zero on failure, like
  `tests/userapp_host.mjs` and `tests/radio_host.py`.
- **Level B, emulator.** `node tests/<thing>_emu.mjs`, using the built image (`build/site`, `../pi32v2-isa`). Run these when the
  toolchain is there. If it is not, say "not run: no toolchain" and do not guess.
- **Level C, a radio.** You never run these. Write the steps as unticked boxes in `testing.md` for a person.

Every phase gate below needs: (1) a test that fails first, shown in your report (paste the failing line), (2) the same test
passing, (3) `make check` passing, (4) the checks `AGENTS.md` lists for the files you touched, (5) the previous phases' tests
still passing.

**Mutation rule.** For every guard you add (baseline, ABI, claim cleanup, pin refusal), add a test that breaks the thing on a
temporary copy and expects the guard to fail. A guard with no failing case is not tested.

Add every new test to the "Checks before you commit" list in `AGENTS.md`, and add the cheap ones to `make check` or a `make test`
target.

## 5. Phases

Do them in order. Each phase only appends to the API. Stop at the end of a phase if a gate fails and you cannot fix it.

### Phase 0: docs match the code; close the two missing safety nets

Work:
1. `docs/MAKE-APPS.md` line 131 says "no `malloc`". Fix it (`malloc=APP_Malloc` is exported). Check the rest of that file's function
   table against `modules.def` and list every difference you find in the report.
2. `app_leave` in `src/app/app.c`: after the app's `leave()`, end TX if transmitting (`RADIO_EndTx`), close the FM transmitter if
   open (`FMTX_Close`), and clear anything the app holds in the core. No new API.
3. A TX session ceiling that applies even when the TX TIMEOUT setting is 0, and that also covers `FMTX_*`. Use the CW build's rule
   as the model: 60 s, or `15 s x TOT` when TOT is under 4. If that is not what the owner wants, put the number in one named
   constant.
4. A PA-off check run from the core's tick, so a hung app cannot leave the PA keyed. Do not change the watchdog.

Tests to build (Level A, with emulator checks where noted):
- `tests/leave_host.c`: stub the radio and FMTX layers as `tests/radio_host.c` does. For an app that opens, transmits, and then
  (a) leaves normally, (b) leaves with a `leave()` that does nothing, (c) is evicted, (d) sees the power switch: assert TX is off,
  FMTX is closed and the PA is off after each.
- Ceiling: with TOT = 0, 1, 3 and 8, a held TX ends at the expected time on the stub clock, for both `RADIO_TX` and FMTX.
- Doc check: `tests/api_doc_host.py` fails if `MAKE-APPS.md` says "no `malloc`" while `modules.def` exports it. Extend it to flag any
  exported function the doc calls missing.
- Level B: `node tests/leave_emu.mjs` opens an app that keys and presses EXIT in the emulator, then reads the TX state.

Done when: leaving an app mid-TX ends TX in the test; `app_leave` change reviewed against `power_tick`'s existing order.

Do not claim the watchdog timeout. If you want to document it, write "not measured" and open a question.

### Phase 1: the API is held by checks

Work (plan section 4, no firmware behaviour change):
1. `tools/api.baseline`: the released `fn` names (the module-visible name, before any `=`) and `var` names with sizes, in order,
   plus `major`. Generate it with the tool, from the 1.0.21 `modules.def`.
2. `tools/mkapi.py --check` fails if a baseline entry is moved, renamed, resized, removed, or if `major` changed, and passes when
   lines are only appended. `python tools/mkapi.py --release` (or equivalent) appends to the baseline; nothing else may write it.
3. ABI header, generated by the tool: `_Static_assert` on `sizeof` and `offsetof` of every struct an app can see (`Vfo_t`,
   `AppDef_t`, `Channel_t`, `BtLeStats_t`, `BtRaw_t` and the rest the tool finds in `modules.def`'s shared types), and
   `sizeof(Vfo_t) <= 64` against `var gVfo 64`. Keep the existing `AppDef_t` assert in `shelf.c`.
4. Minimum-API stamping: after linking a module, find the highest function index it references and write that as its `api_count`
   instead of `API_COUNT`. Find the references from the relocations or the linker map; say which you used and why.
5. Old apps on the new system: keep the last released binary of every app of the apps repo (clone `UV5R_APPS` or the sibling
   directory) and run each against the new system in the emulator: it opens, draws a first frame, and leaves on EXIT.
6. Optional: a prototype hash of each exported function's declaration that fails when one changes.

Tests to build (Level A unless noted):
- `tests/api_baseline_host.py` works on temporary copies of `modules.def`:
  | Mutation | Expected |
  | --- | --- |
  | swap two `fn` lines | `--check` fails, names both |
  | rename one `fn` without `=` | fails |
  | remove one `fn` | fails |
  | change a `var` size | fails |
  | change `major` | fails |
  | append one `fn` at the end | passes, and the tool says the baseline needs a release step |
  | replace a removed module's line with a `gap` | passes |
  | reuse a gap's id for a new module | fails |
  The unmodified tree must pass.
- `tests/abi_host.py`: compile the ABI header with `gcc -fsyntax-only`; then, on a copy, add a field to each shared struct in turn
  and expect the compile to fail for each one.
- `tests/stamp_host.py`: build two tiny test modules, one calling function 10 and one calling function 207. Expect `api_count`
  11 and 208. Then build a fake system with `API_COUNT` 200 and expect the loader logic to accept the first and refuse the
  second. Use the loader's real check in `loader.c` (compile it against stubs) rather than re-writing it.
- Level B: `node tests/oldapps_emu.mjs`, one `ok` / `FAIL` per app, as `tests/userapp_host.mjs --emu` does.
- Add `mkapi.py --check` and the new host tests to `make check`.

Done when (from the plan's exit criteria): all of the above run in `make check` or CI, and a deliberate reorder of two `fn` lines
makes them fail.

### Phase 2: feature discovery, input read, app storage

Work:
1. Append `SYS_Feature(uint16_t id, uint16_t min_rev)` at the end of the function list. It returns a pointer to a table of function
   pointers whose first field is its own size, or NULL. Tables are append-only too: size first, new members at the end.
2. Input: `INPUT_Read()` (mask of every key, PTT-A and PTT-B, timestamped edges; never the power switch), `INPUT_Claim(mask)` and
   release, auto-released on leave, power-off and crash. While a claim is open, claimed contacts do not become voice PTT, and a held
   contact does not become PTT after EXIT. Put these in a feature table behind `SYS_Feature`.
3. App storage (`APP_Load` / `APP_Save`, per app, journaled by the core): **decided E** (shelf cache, 256 bytes per app, two
   4 KB sectors as a sequence/CRC ring, at most one save every 5 s). **Built** (2026-12-05): `src/app/appdata.c` and
   `appdata.h` expose `StorageFeature_t` at `SYS_FEATURE_STORE` (6), `load`/`save`, and `src/module/shelf.c` reserves and
   erases the two sectors with the app. It is a feature table, not a new function slot, so `API_COUNT` stays 209; a
   system without it answers NULL and the app runs without storage. Tests: `tests/appdata_host.py` (in `make check`)
   and `node tests/appdata_emu.mjs`.
4. An example app (in `web/examples`) that uses `SYS_Feature`, the input claim, and (once decided) storage, and still installs and
   runs on a system without them.

Tests to build:
- `tests/feature_host.c`: `SYS_Feature` returns NULL for an unknown id, NULL when `min_rev` is above what exists, and a table with
  a correct size field otherwise; a table's size field never shrinks across the baseline (add tables to `api.baseline`).
- `tests/input_host.c`: claim PTT-A: a press produces edges with increasing timestamps and does not reach the voice PTT handler;
  release on leave, on eviction, on power-off; a contact held during EXIT is not PTT afterwards; the power switch bit is never
  returned; two apps cannot claim the same contact.
- Older-system test: build the example app against the new system, then run the loader check against `API_COUNT` of the previous
  release. Expect it installs (feature off) because the stamping from phase 1 recorded only what it calls.
- Level B: `node tests/input_emu.mjs`, claiming a key in the emulator and checking the edges.

### Phase 3: serial session

Work: `SERIAL_Claim`, `Read`, `Write`, `Release`, refused while programming or an update runs; it must never starve the programming
path. **Built** (2026-12-04): `SerialFeature_t` behind `SYS_Feature(SYS_FEATURE_SERIAL, 1)`, `src/app/serial.c`,
`web/examples/serial.c`, `tests/serial_session_host.c`, `tests/serial_emu.mjs`; see `docs/APP-API-PLAN.md` section 14. The serial interlock that blocks TX while the cable is active stays a **core refusal check**, separate from this API.

Tests: `tests/serial_session_host.c` (refused during `PROGRAM_Busy` and update; auto-release on leave; programming still gets bytes
while a session is open and idle), re-run `tests/uart_host.py`, `tests/chirp_host.py` if a CHIRP checkout exists, and
`tests/cable_bridge_host.py`. Example app: a serial tool.

### Phase 3b: pins, analog, performance hint (plan section 13)

**Built for PC6 and the wire (2026-12-04)**: `IoFeature_t` (`SYS_FEATURE_IO`, id 3) and `PerfFeature_t` (`SYS_FEATURE_PERF`,
id 4) in `src/app/io.c`, `tests/io_host.c`/`.py` in `make check`, the allow table holding PC6 only, and the mutation in
that test. Pins other than PC6 stay refused until a person measures them; the analog stream is the wire at 24 kHz.

Work:
1. A core-owned broker: `PIN_Claim(id, mode)`, `PIN_Read`, `PIN_Write`, `PIN_Release`, `ANALOG_Read(id)`, `ANALOG_Stream(id, rate,
   ring)`, over a table of pins that the core says are free. **Start with only PC6**, the one pin measured free (`docs/RE-NOTES.md`).
   Everything else is refused until a person measures it.
2. Pins that must always be refused: PB10 (power hold), PB11 (power switch), PA4 and PA12 (PTT), PA3 (external flash select), the
   BK4819 bus (PA10, PC0, PC1), the LCD, the keypad, and every pin in `src/board.h` that is not in the allow table.
3. A claimed pin starts as an input with no pulls and goes back to that state on leave, power-off and crash (what `IO_BootGuard` in app/io.c does).
4. `SYS_Perf(level)` in a feature table: fixed tested levels only, refused during a Bluetooth link, programming or an update, the
   core fixes the timer and delays itself, and the clock is restored on leave and power-off. No raw clock function.
5. Document `SYSTEM_SetTicksPerSec`, `SYSTEM_WatchdogClear`, `EXTFLASH_Program`, `WIRE_*`, `ll_hci_*`, `le_hci_send_acl_packet` as
   frozen and unsupported. Do not remove them. If `EXTFLASH_Program` can be limited to an app range without changing its
   arguments, do that and test it; otherwise leave it and record why.

Tests:
- `tests/pin_host.c`, table-driven: for every `PIN_*` in `board.h` and every port bit, claiming it is refused unless it is in the
  allow table; claiming PC6 works; a claimed pin returns to input/no-pull after leave, eviction, power-off and a simulated crash.
- Mutation: add PB10 to the allow table on a copy and expect the test to fail.
- `tests/analog_host.c`: a stream never drops a sample when `ADC_Sum` pauses it (the existing wire logic fills the gap; assert the
  filled count equals the missed count), refusing a channel that is not on the list, and the battery channel readable only through
  the existing battery functions.
- `tests/io_host.c`: the clock is refused during a link, programming and an update; restored on leave and power-off. The timer
  rate and the delay-loop constant are radio measurements, not host facts.
- Re-run `python emu/boot_chain.py --isa ../pi32v2-isa` (AGENTS.md asks for it after wire or ADC changes). Real sampling quality is
  a Level C check: add boxes to `testing.md`.

### Phase 4: real-time session, receive overlay, sidetone, guarded RF; port the p3 CW build

Work (plan sections 6, 7 and 12):
1. Real-time session: while a claim or RF session is open the core keeps the loop at `APP_TICK_MIN_MS`, holds `gSystemRest` off,
   defers display, Bluetooth and serial parsing, and delivers input as timestamped edges captured by the core, including during
   bounded RF waits.
2. Receive overlay as part of the RF session: a volatile mode (for example USB with a 700 Hz beat, squelch open) that leaves `gVfo`
   unchanged; scan, dual watch, call takeover and key beeps may not overwrite it; it ends on leave.
3. Sidetone with a cancel that returns in under a millisecond (`FMRX_BeepCancel` is the CW build's version).
4. Guarded RF: `RF_Request(freq, power, mode, max_ms)` returns a handle; `RF_Prepare(h)` (PA-off retune in the gap); `RF_Key(h, on)`.
   The core runs every refusal check (programming, updating, serial activity, TX already active, busy channel using the chip's
   carrier indication, key lock, low battery, band, calibrated power), owns PA sequencing, and forces PA off on leave, power-off,
   session ceiling, TOT or low battery. `FMTX_*` goes through the same checks. Add the `APP_RF "..."` card flag, shown like `APP_MOD`.
   Open question to ask the owner: who decides the allowed band. Until answered, hard-code the amateur-band limit in the core
   and have the app's flag only narrow it.
5. Port the p3 build. Input: `source.patch` and the two bench documents from `uv5r-mini-cw-1_0_15-p3-sean.zip` (the owner supplies
   them). Do not apply the patch to 1.0.21 (it does not apply). Move `paddle.c` and `keyer.c` into the MORSE app in the apps repo,
   keep `serialguard.c` in the core as one refusal check, and drop the five `PADDLE_*` functions in favour of the new API. The
   apps repo gets an `APP_NEEDS` for what MORSE now uses, and a raised `APP_VERSION`.

Tests to build:
- Port the p3 tests, one for one, and run them against the new code: `keyer_host.c/.py`, `paddle_host.c/.py`, `paddle_emu.mjs`,
  `serialguard_host.c/.py`, the CW parts of `radio_host.c`, `program_busy_host.py`, `cw_package_host.py` and
  `tools/check_cw_package.py`. Keep a table in your report: each p3 test, the new test that replaces it, and whether it passes. A p3
  test you drop needs a written reason.
- `tests/rf_host.c`, table-driven: every refusal reason above, one case each, asserts no RF and the right message; then the one
  case where all checks pass.
- `tests/rf_cleanup_host.c`: an RF session left by EXIT, eviction, power-off, ceiling, the real TOT module, low battery
  and an app that stopped using the session each ends with PA off and the receive overlay gone; a claim on PTT is
  released. A tick that never returns needs the watchdog (DECISIONS 3).
- Timing: with a stub clock, check the requested waits against the CW build's budget (4 ms ramp down, 1 ms dead time, 5 ms RX
  settle, so 10 ms plus overhead) and that contacts are sampled during each wait. These are requested times only: say so.
- Mutation: remove one refusal check on a copy and expect the table test to fail.
- Third-party check: build a minimal CW example app with the site's app maker (`node tests/userapp_host.mjs` style) and no core
  changes beyond this phase.
- Hardware boxes in `testing.md`, unticked: the bench list from `BENCH-TEST.md`. Do not tick any.

### Phase 5: docs and release hygiene

Work: update `docs/MAKE-APPS.md` (tier table, `APP_RF`, `APP_NEEDS`, compatibility rules, example apps), `docs/ROADMAP.md` rows,
`docs/RE-NOTES.md` findings, `testing.md`, `web/lib/news.js`, and fold your results into `APP-API-PLAN.md` (update the budget table
and the checklist in section 10 to match what is now enforced).

Test: `tests/api_doc_host.py` checks every function in `modules.def` is either documented in `MAKE-APPS.md` or listed as frozen.
The final test: "a new contributor can add an API entry using only the docs": follow `MAKE-APPS.md` literally in a scratch copy to
add a trivial function, and show `make check` passes; then break the order and show it fails.

## 6. Stop and ask when

- An argument or a shared struct would change (major bump), or a function would be removed.
- A decision the plan leaves open: app storage location and size, the allowed RF band policy, the watchdog timeout, which pins
  are free, whether `SYSTEM_WatchdogClear` stays exported. All thirteen are now recorded in `docs/APP-API-DECISIONS.md`
  section 10; stop only if a new decision opens.
- A test can only pass by loosening a safety check.
- You would need to flash a radio, run on a radio, or change the core or update mode.
- The tree is not the one in section 3.

## 7. What your final report must contain

1. The starting-facts table with what you found.
2. For each phase: what changed (files), the tests you added (name, level, what it asserts), the failing output before, the
   passing output after, and any test that could not run and why.
3. The mutation results table (what you broke, what failed).
4. The p3 table: each old test, its replacement, pass or fail.
5. The final API numbers: `fn` count, `gap` count, `var` bytes, `api.baseline` length, slots left.
6. Open decisions for the owner, and unticked boxes added to `testing.md`.
7. One line stating plainly that nothing was run on a radio.

## 8. Definition of done

- `make check` passes and includes the baseline, ABI and doc checks.
- All Level A tests pass. Level B tests pass, or each is marked "not run" with the reason.
- A deliberate reorder of two `fn` lines, a changed struct, a removed refusal check and a pin outside the allow table each make a
  test fail.
- Every app of the apps repo from the last release still opens in the emulator on the new system.
- The p3 CW behaviour is covered by ported tests on the new API, with the old `PADDLE_*` functions gone from the new table.
- No existing `fn` or `var` line moved, renamed, resized or removed; `API_MAJOR` is still 1.
- The docs match `modules.def`, and nothing in the report claims a radio test.

## 9. Follow-up for the next run (after Phases 0 and 1 were reported done)

Do these before Phase 2. They come from a review of the Phase 0 and 1 report; each needs a test that fails first.

1. **Commit** the work in small commits (one subject each), and add `APP-API-PLAN.md` to `docs/` so you can read it.
2. **Stamping must count variables.** Extend `api.baseline` so each `var` records the function count of the release in which it
   first appeared (for the 18 existing variables, work it out from git history and the 1.0.15 `modules.def`: two variables were added at the end between 1.0.15 and 1.0.21; say how you decided). `modstamp.py` stamps the larger of the highest
   function index and the highest variable requirement. Any symbol it cannot resolve stamps the full `API_COUNT`. Tests: a module
   that uses only function 10 and the newest variable stamps the variable's count, not 11; a module with an unresolvable symbol
   stamps 208; an `fn NAME=TARGET` rename (`malloc=APP_Malloc`) resolves under both names.
3. **Narrow the TX ceiling.** It applies to app-owned TX and FMTX only. Test with the stub radio: voice PTT with TOT 0, 4 and 12,
   a DTMF sequence, a repeater tail and a call tone are unchanged from before your change (compare against the old behaviour in
   the same test, not from memory). If the 60 to 180 s change was intentional, undo it and record the decision instead.
4. **`APPTX_Guard` test cases:** a core-owned transmission (voice, DTMF, tail, beacon) and a background app's transmission are not
   cut; a transmission that ended without `RADIO_EndTx` is.
5. **Run what can run, say what cannot.** Re-run `python tests/radio_host.py` and every check in `AGENTS.md` for `app.c`. List
   `bg_emu`, `call_emu`, `keys_emu` and `mode_emu` as "not run: no toolchain" if so. If a toolchain is available, build, run
   `modstamp.py` on the real objects, and check the built image still compiles `abi.h`.
6. **Report the old-app list** you would run in `oldapps_emu.mjs` (names and versions from the apps repo), even if it cannot run.

Then start Phase 2, except app storage, which waits for the owner.

## 10. Follow-up after Phase 2 hardening

Do these before Phase 3.

1. **Write `tests/oldapps_emu.mjs` now.** The toolchain exists, so this Phase 1 exit criterion can run. Feed it the 42 apps of the
   apps repo's last release (AES TEXT 2.4 through WATERFALL 1.3, as listed in your report), each on the new built image: it opens,
   draws a first frame and leaves on EXIT. One `ok` / `FAIL` per app. Add it to the "Checks before you commit" list.
2. **Show the 30 `userapp_host.mjs` FAILs are pre-existing.** Check out the commit before your Phase 0 change, run the same command
   against the same apps checkout, and compare the FAIL lines one for one. Paste both outputs. If any FAIL is new, fix it. If they
   are identical, add a one-line note to `docs/APP-API-DECISIONS.md` and ask the owner whether the apps repo's card data should be
   repaired (it feeds the old-apps test).
3. **Confirm items 2 to 4 of section 9.** Say for each (variables in stamping, TX ceiling limited to app-owned TX, `APPTX_Guard`
   cases) whether it is done, with the commit and the test name, or do it now. The last report did not mention them. For the
   stamps `125 x3, 174 x19, 183, 208`: say which apps stamped `125` and `183`, and which variable (if any) raised each.
4. **Reword the Phase 2 criterion** as in `APP-API-PLAN.md` section 14: an app that calls `SYS_Feature` installs on a system that
   has `SYS_Feature` but lacks a feature, and runs with it off. Add that test with a fake system (the loader's real rule against a
   table that does not have the member) and a second case showing a system without `SYS_Feature` refuses the app, as it must.
5. **Add the input hardware boxes to `testing.md`** if not there: claimed PTT-A and PTT-B on a bench radio, EXIT leaves, PTT is
   voice again after leave, the power switch still turns the radio off. Unticked.

Then Phase 3 (serial session), leaving app storage for the owner.

## 11. Owner decisions and current status (2026-12-04)

The owner's thirteen decisions are recorded in `docs/APP-API-DECISIONS.md`, section 10. They close the policy
questions that used to say "open"; they do not pretend that every follow-up implementation exists.

**Decided:** app storage in the shelf cache (E, 256 bytes per app, a two-sector CRC ring and a 5 s save floor); the p3
port uses only the owner's zip; the real-time session is foreground-`APP_RF` only with 20/10/5 ms deferrals and a 5 ms
edge-to-tick budget; the receive overlay is USB/700 Hz with `gVfo` unchanged and scan/dual-watch/call/key beeps
suppressed and restored; raw FMTX and `RADIO_StartTx` stay frozen and unsupported in API major 1; the watchdog timeout
stays unmeasured and no number is invented; the PA must be off by hardware default at reset/power-on and is asserted
off before `APP_Init`; RF power is channel-power-only; the core owns the amateur band and an app may only narrow it;
PC6 is the only extra allowed pin; RF timing is the provisional 4/1/5 ms with a 20 ms bounded wait; the fast clock
stays refused until the Timer 2 rate and delay-loop constant are measured; and `SYSTEM_WatchdogClear` stays exported,
frozen and unsupported. The existing 28-byte RF state is reused; no new `.bss` budget is created.

**Shipped and green:** Phases 0-3b and 5, the guarded RF surface, RF cleanup, FMTX/`RADIO_StartTx` freeze, the RF and
pin examples, the Level A gate (537 `ok`), the Level B old-apps run, and the measured `.bss` 0xd910 / `.ram2`
0x87b4 (316 bytes left).

**Ported, 2026-12-05:** the owner supplied `uv5r-mini-cw-1_0_15-p3-sean.zip` and phase 4 item 5 is in the tree: the
core's CW keying (`RADIO_CwPrepare`/`RADIO_CwKeyTx`), `RF_MODE_CW` as revision 2 of the RF table,
`src/app/serialguard.c`, and the MORSE app's CW RADIO screen and keyer in UV-5R-Mini-Apps (version 1.3). The ported
tests and the exact p3-test mapping are in `docs/APP-API-PLAN.md`; nothing has been on a radio yet.

**Still blocked, not by code:** the bench needs the watchdog timeout and reset/PA-off behavior, one dummy-load RF
key/unkey for the provisional 4/1/5 ms, the Timer 2 rate and delay-loop constant, and any free pin beyond PC6 before
it can enter the allow table. No number is substituted for any of these.

**Implemented from the decisions (2026-12-04):**

- **PA-off default:** `BK4819_Init` writes `BK4819_SetPa(0, 0)` (REG_36 `0x007F`) before `APP_Init` can open an app.
  The target build links and `emu/boot_chain.py` still passes; the bootloader watchdog timeout stays unmeasured.
- **Real-time session:** foreground `APP_RF` only. `RF_Session(true)` now opens `S_SESSION`; `main.c` keeps
  `APP_TICK_MIN_MS` and clears `gSystemRest`, and `APP_Tick` defers Bluetooth to 10 ms, serial parsing to 5 ms and
  the main display to 20 ms through `RF_ServiceDue`. Programming, an update or the picture taking the link is refused
  (`CORE HAS RADIO`), and `RF_SessionActive` stops deferring while one of them runs. These are the requested figures,
  not measurements; the 5 ms edge-to-tick and 16 ms service budget are stated as a design target.
- **Receive overlay:** `RADIO_Overlay(true)` is USB with a 700 Hz beat and squelch open; `RADIO_Apply` tunes
  `gVfo.freq + 7000` (10 Hz units) without changing `gVfo`, and saves/restores the user's monitor state. `RF_Overlay(1)`
  is accepted, key beeps are suppressed, and `APP_Tick` skips scan, dual watch and call takeover while it is on.
  `RF_Reset`/leave clear it and restore receive.
- **Storage design:** the E shelf-cache decision (256 bytes per app, two 4 KB sectors as a CRC/sequence ring, no more
  than one save every 5 s) is recorded in `docs/APP-API-DECISIONS.md` section 1. There is no `APP_Load`/`APP_Save`
  export or storage code path in this tree, so none was invented; adding one would change `API_COUNT`, which is
  frozen at 209.
- **Unchanged safety policy:** channel-power-only, the core-owned amateur band with app narrowing only, PC6 as the
  only extra allowed pin, the fast clock refused with `PERF_FAST_MEASURED=0`, and `ENABLE_APP_FMTX=0` with `FMTX_*`
  and `RADIO_StartTx` frozen. `API_MAJOR` is 1 and `API_COUNT` is 209.

**Unchanged:** `API_MAJOR` is still 1 and the 209-function table is append-only; no export was moved, renamed, removed
or resized by this decision record.

