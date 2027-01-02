# RFC: a background mode on the other side while dual watch runs

## Request

Allow a `MOD_F_MODE` app (for example APRS) to keep running on the **inactive**
side while the active side is an ordinary channel or VFO. In the typical
configuration:

- side A: channel or VFO for voice/other use (active side);
- side B: a channel or VFO whose `MODULATION` is `APRS`;
- `WATCH MODE = DUAL WATCH`.

The APRS app on side B should keep:

- its automatic beacon timer (when `BEACON` is on);
- receiving APRS messages, acknowledgements and alerts, with `APP_Notify()` and
  `APP_ModeSay()` as it does when it is the active side's mode;
- the same app RAM, settings and pending inbox semantics.

Today this does not happen: only the **active** side's mode is ever started,
and a running mode pauses dual watch.

## Current behaviour in the core

- `mode_tick()` (`src/app/app.c`) uses `uint16_t want = s_mode[s_active]` and
  requires `!s_dw_runs && !s_peek`; so a mode on side B is ignored while side A
  is active.
- `s_dw_runs` / `dw_tick()` explicitly include `s_mode[s_active]` in the
  conditions that pause dual watch, and `DW_Hang`/peeks swap `gVfo` to the
  other side only for the 300/200 ms dual-watch slices
  (`src/radio/dualwatch.c`). Those slices are shorter than an APRS Bell 202
  frame (about 240 ms of flags before a 50-500 byte frame), and `s_peek` pauses
  or swaps the app's view of `gVfo`/`APP_Vfo()`.
- `mode_tick()` stops a mode when the active VFO frequency changes
  (`s_mode_freq`), and only one `APP_Background` slot exists. The core has no
  API for an app to be told which side/frequency it owns while another side is
  active.

## Proposed behaviour

1. **One receiver, time-sliced.** When dual watch is enabled and the other
   side has a mode while the active side has none, alternate the receiver:
   - normal active side slice (as today);
   - a longer "mode slice" on the other side, long enough for the FSK preamble
     and frame (for example a configurable 1-2 s dwell, or until carrier end,
     with the same settle delay `DW_SETTLE_MS` after retuning);
   - immediately re-arm the mode's receiver (`FSKRX_Start`/`SetSync`) after each
     slice and pause/resume around active-side TX/PTT, scan, key entry and menu
     timeouts.
2. **Mode API contract.** The core runs `vm_tick(true)` for the mode while the
   receiver and `gVfo` are tuned to the mode's side, and `vm_tick(false)` before
   switching back to the active side or when the mode must let go. `APP_Vfo()`
   and any side/frequency access from the mode must report the mode side during
   the slice, not the active side. `APP_ModeSay()`/`APP_Notify()` continue to
   target the main screen and the news icon.
3. **Beacon on the other side.** A beacon due in the mode slice may key TX on
   the mode side (`APP_OwnSide()` semantics); after `RADIO_EndTx()`, restore the
   active side after `DW_AFTER_TX_MS` and resume time slicing. If a beacon must
   not interrupt active-side voice, it can be deferred until the next mode
   slice (open design question below).
4. **App open/close and switching sides.** Opening the APRS app while its side
   is background ends/preserves the mode as today; switching the active side
   with `AB` makes that mode the active mode and the old side the time-sliced
   one. Pending inbox RAM and `APP_Background` semantics must stay valid.
5. **No change when dual watch is off.** Without dual watch the other side is
   not listened to; the single-side/active-mode behaviour stays as today.
   Enabling dual watch with a mode on the other side should be explicit (or
   documented), not silently degrade the active side.

## Test plan

- `tests/mode_emu.mjs`: add an APRS/NXDN mode on side B, channel/VFO on side A,
  dual watch on; assert the mode runs on B while A remains usable, its
  beacon/timers advance, and messages/notes/notifications arrive.
- Existing mode tests: active side mode, stops for another app, returns after
  3 s, kept across restart, safe mode, FM stop, dual-watch pause message.
- Dual-watch tests: active-side signal still wins, `DW_AFTER_MS`/`DW_HANG_MS`
  preserved, no starvation when the mode side has no carrier, TX/PTT on A does
  not collide with mode TX.
- Radio bench: A voice/APRS decode while B APRS receives a message and sends an
  ACK; B automatic beacon fires while A is idle; `APP_Notify()`/LED works.

## Open questions

1. Should the mode slice be fixed (e.g. 1 s every 3 s), run until a frame ends,
   or use a lower duty cycle when only beaconing?
2. Should an automatic beacon on the inactive side be allowed to interrupt the
   active side's receive audio, or deferred until a quiet moment / next slice?
3. Should enabling dual watch automatically start an inactive-side mode, or
   require `WATCH MODE = DUAL WATCH` explicitly (current setting)?
4. Which app RAM/notification budget applies when the mode side is background
   while another screen is active (one `APP_Background` slot, `APP_Notify`)?
