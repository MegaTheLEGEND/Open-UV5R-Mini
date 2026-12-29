# Classic Bluetooth: a small framework in the system, the rest as apps

Status (2026-12-22): the controller is our own (`src/platform/jl_sdk/bt_ctl.c`, [BT-BASEBAND.md](BT-BASEBAND.md)). It was seen working on one radio with a Windows PC by the assistant that wrote it (inquiry, page, PIN pairing, encryption, SPP echo). **No person has confirmed any of it, and nothing was tried with a phone.** The system part is off by
default (`ENABLE_BT_CLASSIC=0`). Merged in PR #198.

## Off by default, a switch on the web builder (2026-12-24)

`ENABLE_BT_CLASSIC=0` is the default. The web builder has a switch for it, and `make ENABLE_BT_CLASSIC=1` builds it in.
The sections below that give the 3 KB packet pools are history. Measured on the NRF debug build, classic on against off:

| What | Cost |
| --- | --- |
| System image | +25,108 bytes (256,020 of 311,296) |
| Main RAM | +1,016 bytes (`__bss_end` 0x21F80 of 0x22000) |
| Bluetooth heap | -8,240 bytes; a resident app (AUDIO LINK) takes a further 12 KB, only while it is loaded |

The classic part of the controller starts at an app's first HCI command. The JieLi packet pools are empty, as our own
controller does not use them: seen on an NRF radio with an ESP32 speaker (pairing and sound), not tried with a phone.

## Why

APRSdroid and PC serial programs need classic Bluetooth serial (SPP). Headphones need classic Bluetooth audio. The controller library
(`btctrler.a`) has classic (BR/EDR), and the build drops it at link time to save space. Written as apps, the profiles cost the system
nothing; the system only has to keep the controller's classic part and let an app drive it.

## Sizes (NRFB debug build, `make ufw-nrfb ENABLE_DEBUGGING=1`)

| Build | `system-nrfb.bin` | Change |
| --- | --- | --- |
| default (`ENABLE_BT_CLASSIC=0`) | 231,032 bytes | none |
| `ENABLE_BT_CLASSIC=1` | 245,260 bytes | +14,228 bytes |

The system area has 311,296 bytes, so 66,036 are left with classic on. (With JieLi's own link manager kept instead of ours the same build was 301,556 bytes: +70,524.) RAM: the classic variables are in the Bluetooth RAM (`btram`): the Bluetooth heap that is left is 27,072 bytes instead of 31,792 (emulator, `emu/bt_ours.py`; the BLE start still reaches step 6 with classic on, using 19,448). The host side of the serial port as an app (`btspp`, below) is 7,652 bytes of code.

## What the system gives (`src/bt/bt.h`, `src/platform/jl_sdk/bt_le.c`)

- `BT_CAP_CLASSIC` in `BT_Caps()`.
- `BT_HciSend(type, packet, len)`: an app sends the controller a standard HCI command (type 1) or ACL packet (type 2). The events and ACL data
  come back in `gBtRaw.evt` and `gBtRaw.acl` as they do for BLE; `gBtRaw.ver = 2` says the app is a classic one.
- JieLi's controller is driven by direct calls, not by HCI packets, in the mode this firmware uses (`config_btctler_hci_standard` 0, as for
  BLE). `BT_HciSend` turns each command into the matching `lmp_hci_*` call (`btctrler/classic/hci_lmp.h`): scan enable, class of device,
  name, simple pairing mode, accept and reject a connection, the link key and PIN negative replies, IO capability reply, user confirmation
  reply and negative reply, authentication, encryption, disconnect. Another command is refused (-1); the IO capability negative reply has
  no call.
- This controller sends no Command Complete for them, so `BT_HciSend` makes one up for the app's command queue. It also makes up the answer to Read
  Buffer Size (339 bytes, 4 buffers) and a Number of Completed Packets for each ACL packet taken. These are guesses (`CLASSIC_ACL_*`).

## What an app has (`src/bt/spp.c`, `btc.c`, `tests/spp_host.py`)

Pure C, no allocation, no calls to the system, tested on the PC with a scripted phone and a scripted controller, also under AddressSanitizer and
UBSan (Linux, WSL).

| File | What | Code |
| --- | --- | --- |
| `spp.c` | L2CAP (signalling, two channels), SDP (one record: the serial port, RFCOMM channel 2), RFCOMM with and without credit flow control | 3.7 KB |
| `btc.c` | The HCI session: set-up, one phone, pairing by numeric comparison (the radio shows six digits, a key confirms), the serial channel only on an authenticated and encrypted link, ACL fragments and the controller's buffers | about 1.5 KB |

Opcodes and event layouts were checked against the Linux kernel's `include/net/bluetooth/hci.h`. The RFCOMM frame check sequence is checked
against two frames seen on real links. No link key is kept: a phone that comes back pairs again.

The first app is `btspp` (the apps repository, branch `btspp` of the scratch checkout, not pushed): it pairs, shows the number, and echoes
what the phone sends on the COM port. It builds with the page's builder (7,652 bytes).

## First try on a radio (2026-12-22, NRF, cable update, Sean's radio)

A system built with `ENABLE_BT_CLASSIC=1` (debug) and the BT SPP app (on the shelf) were put on the radio over the cable. Results:

- The radio started and ran after the update; the app opened and said READY (the controller's start-up with classic did not crash it). BLE
  features were not tried afterwards.
- First finding: the message pump in `bt_le.c` handled only the two LE message types, so the controller's classic commands (opcode messages
  `LMP_HCI_CMD` and the others) were dropped. Fixed: it now handles the three classic ones (`0x400001` to `0x400003`).
- With that, the controller's own log (a tap the debug build had then, `gBtLog`) shows the scan enable arriving (`HCI_WRITE_SCAN_ENABLE` 0, then 3)
  and `link_inquiry_scan_enable`, `page_scan_enable` running, and the name and class of device written into `gbredr_local_dev`.
- **Not discoverable at first.** Two causes, both found by reading the controller's bitcode (`llvm-ar x` on `btctrler.a`, then `clang -x ir -S`):
  1. `acl_tx_pool` and `acl_rx_pool` were empty in `src/firmware.ld` (the BLE build needs none), and the `lbuf_*` functions in `bt_glue.c` were
     stubs that return NULL. The scan setup (`link_inquiry_scan_enable`, `link_page_scan_enable`) allocates 304 bytes with `bt_malloc`
     (`lbuf_alloc`), failed with -12, and so no scan task ever ran. Now: the pools are 1536 bytes each when `ENABLE_BT_CLASSIC=1` (`--defsym=__bt_pool`
     from the Makefile, 0 otherwise) and `lbuf_*` is a small first-fit allocator (`bt_glue.c`, classic only).
  2. With the scans running, the two classic interrupts (27, 28) fire. The counting wrappers used earlier were plain functions registered as
     interrupt vectors and hung the radio (watchdog restart); they are gone, the library's handlers are registered directly.
- **Pairing.** The library's big-number and f1/f2/f3 functions are stubs here, so Secure Simple Pairing cannot work. Classic pairing is the
  legacy kind with a fixed PIN `0000` (`BTC_SSP 0` in `btc.h`; PIN Code Request Reply, opcode 0x040D). The link key of the last pairing is kept in RAM
  and answered to the Link Key Request (0x040B); it is lost when the app ends. On Windows use the PIN option only (the "show a PIN" option makes Windows
  choose its own PIN and the pairing fails).
- **RFCOMM.** With credit based flow control a UIH frame with the P/F bit carries a credit byte after the length that the length does not count.
  The first version read it as data and the frame failed its FCS, so Windows saw a connection that never answered. Fixed in `spp.c`; the credits
  we give back are one frame with no data (`rf_credit`).
- **Result (2026-12-22, NRF, Windows 11 with a USB adapter, seen by Claude, not yet confirmed by a person):** the radio is found as a classic device, pairs
  with PIN 0000, an RFCOMM socket to channel 2 connects in 0.6 s, `hello radio` sent from the PC arrives in the app and comes back (IN 13 OUT 13).
  The debug build keeps a trace of the controller traffic (`gBtTrace`, `bt_trace()` in `bt_le.c`, read with `radiomon.py`).
- In the same run `radio_update.py` answered "Not done: go" once (my extra key press sent to the radio left a stray reply); it needed
  MENU pressed on the radio, which was done over the cable monitor (`!key MENU`).

## What is not known (and why it was not tested)

1. (Answered above: it does, after the pools and `lbuf` fix.) Whether the controller does classic at all in this set-up. The BLE start (`start()` in `bt_le.c`) was made for BLE; classic may need
   more (a Bluetooth address, the radio's power table, the classic task). The emulator has no Bluetooth radio, so only a radio can answer this.
2. Whether the `lmp_hci_*` calls produce the standard events an app expects (Connection Request, IO Capability Request, User Confirmation
   Request, Encryption Change, ...) and what ACL packets look like on the classic side. The made-up Command Complete and Number of Completed
   Packets are the system's guesses.
3. Buffer ownership: classic ACL packets are freed with `lmp_hci_private_free_acl_packet` when `gBtRaw.ver == 2`.
4. A second classic link, SCO (voice), A2DP (headphones) and the sniff modes are not covered. Headphones also need an audio path: an SBC encoder
   in an app, and a way to feed it from the radio's audio. That is the next piece after the serial port works.
5. Pairing keys are kept in RAM only, for the one pairing; the next time the app starts a phone pairs again. An Android phone was not tried.

## How to try it on a radio (a person does this)

1. Build with `make ufw-nrfb TOOLCHAIN=... ENABLE_BT_CLASSIC=1` (or the NRF target) and put it on a radio with `tools/radio_update.py system`,
   the way patches are tried (not a full flash). Whether classic breaks the BLE features should be checked first (BT SERIAL, BITCHAT).
2. Install `btspp` and open it. The screen says READY and PAIRING ON.
3. On a PC, add a Bluetooth device and choose the radio. Compare the six digits, press MENU on the radio.
4. Windows makes a COM port (More Bluetooth options, COM Ports, Incoming). Open it in a terminal program and type: the radio echoes.

A crash at the start of classic would show in the first step; the debug build's `gBtLe.step` says how far the start got.

## CHIRP over classic Bluetooth (BT SPP 0.2, key 2)

`BT_ClassicLink(send, tick)` (bt/bt.h) lends an app's port to the system: `BT_Send` goes to the app's `send`, and the controller's loop calls
`tick` so the app can feed its host stack while a blocking session waits. With key 2 the app hands the port's bytes to
`PROGRAM_BtReceive` and calls `PROGRAM_PollBt` each tick: the same programming session the BLE BT CPS app runs, now on a Windows COM
port. Seen on one radio with a Windows PC (assistant, 2026-12-22): CHIRP's own unchanged UV-5R Mini driver downloaded all 33,344
bytes in 11.4 seconds and showed the channels (`python tests/...` does not cover it; the script was `chirp_bt.py` in the session's
scratch folder). Upload and a phone were not tried.

Linker note: statics for the classic controller go in `.btram.bss` (cleared at every Bluetooth start, `ram_setup`), and buffers the
baseband reads in `.bredr_ctl_bulk` (after `bd_base`: frame pointers are 15-bit offsets from it, so a buffer below `bd_base` fails). A
section name that matches no pattern in `src/firmware.ld` lands after `__btram_bss_end`, on the ACL pool. State that lives in the main
RAM must be cleared at the same start (`BTCTL_Reset`).

## We call out (master): BT SPP key 3

`BTCTL_Page` (HCI Create Connection, 0x0405) pages a device as the master: ID packets in trains A and B, our FHS, a POLL, then the link
runs with our access code and a clock offset of 0. The LMP side sends `host_connection_req` and `setup_complete`. BT SPP key 3 calls the
device whose link key the app holds (it drops a link first). Seen on one radio with a Windows PC (assistant, 2026-12-22): the radio paged
the PC, the PC answered version, features and a role switch request (refused), and Connection Complete reached the app. What this does
not have yet: inquiry (the target address is fixed in the app).

## Secure Simple Pairing (2026-12-23)

`src/bt/ssp.c` is the cryptography (SHA-256, HMAC, P-192 ECDH, and the functions f1, f2, f3 and g), checked by `tests/ssp_host.py` against
Python and, for fixed keys, on the radio itself (the same bytes). `bt_ctl.c` has both roles of the LMP exchange. Things that were not
obvious and cost time against Windows (assistant, one radio, 2026-12-23):

| What | Finding |
| --- | --- |
| Byte order | Values go over the air least significant byte first; the formulas take them most significant first, so each input is reversed and the result is reversed back |
| Hash output | f1, f2 and f3 take the first (most significant) 128 bits of the HMAC-SHA-256 output |
| Key exchange | The responder sends its key PDU by PDU, each after the other side's LMP_accepted, and its commitment after the last |
| Nonce | The responder answers the initiator's nonce with LMP_accepted first, then its own nonce; the initiator accepts the responder's |
| Transaction id | All PDUs of the exchange use the initiator's id (0 when the master starts) |
| After the link key | The master authenticates the slave (au_rand), then the slave authenticates the master, then encryption starts |

Responder: Windows pairs ("pair result 0"), the link authenticates both ways and encrypts, and an SPP echo works over it. Initiator
(the radio starts, `BTC_Call`): the radio paged Windows and paired with it, with the same checks both ways, and started encryption.
A phone paired (the phone's own screen) and then disconnected, which Android does until an app asks for a connection. Legacy PIN pairing
remains for devices without Secure Simple Pairing (as initiator it is written, not tried).

Android phone, trace read 2026-12-23 (assistant, `gCtlTrace`): the phone completes the key exchange, authenticates the radio and is
authenticated by it. Then it either hangs up or the link dies. Two causes were seen and changed in `bt_ctl.c`; neither change has been
tried with a phone yet:

| Seen | Change |
| --- | --- |
| The host asked for encryption, the phone had not started it within 1.5 s, and the radio sent `encryption_mode_req`. The phone answered not-accepted, reason 0x2A (transaction collision) and disconnected | The radio waits 5 s before it asks |
| After encryption the radio got only receive errors and the link timed out after 6 s. The phone had been checked by the radio first and then checked the radio, so the second check's ACO had replaced the first | The ACO of the radio's own check of the master is kept (the claimant there is the master, as in the Windows order that works) |

## BT AUDIO: A2DP to a sink (2026-12-23)

The app `btaudio` in the apps repository has `a2dp.c` (L2CAP and AVDTP as a client: discover, capabilities, set configuration, open,
start, then media packets, and a small SDP server with one "audio source" record so a PC lists the radio), `sbc.c` (an SBC encoder, 8
subbands, 16 blocks, loudness allocation, mono or two equal channels) and the same `btc.c` as BT SPP. `a2dp.c` takes the place of
`spp.c`: it has the same SPP_ functions that `btc.c` calls.

Tests on the PC: `tests/a2dp_host.py` runs it against a pretend sink and decodes the result with ffmpeg; `tests/sbc_host.py` checks the
encoder alone (66 dB against the input in mono, same in stereo).

Seen on one radio with the Windows PC as the sink (assistant, 2026-12-23, NRF debug build): the radio calls the PC, the PC takes the
stream (Windows `AudioPlaybackConnection`, so the PC is a headset), and the PC's own sound output, recorded through WASAPI loopback,
holds the radio's tune: 262 Hz then 294 Hz and on, and a 440 Hz tone as a single clean line. About 345 frames a second go out, which
is real time at 44.1 kHz. Things found on the way:

| What | Finding |
| --- | --- |
| Mono | Windows plays a mono stream at half the pitch. Stereo (the same sound on both channels) is right, and every sink must take it, so stereo is the default and mono is used only when a sink has no stereo |
| The app's tick | The main loop pass was 90 ms, because every controller event redrew the screen. The audio is fed from the tick that `BT_ClassicLink` gives (every main loop pass) and the app draws twice a second |
| Soft float | The encoder took 6.6 ms a frame (real time is 2.9 ms). With `target("arch=r3")` (the chip's float unit) it takes 0.6 ms |
| Queue | The controller's queue of data for the link is 32 pieces of 27 bytes (was 8): a pass can hand over about 860 bytes |
| Records | Windows lists the radio as a sink only after it has read an SDP record with class 0x110A (AudioSource) and a paired device |

Not done: a real headset (none tried), joint stereo (equal channels cost
twice the bits of mono: the test uses bitpool 16 stereo, about 14 kB/s), and radio audio as the source (the app plays a tune). A call
that is refused (HCI result -3) means the controller still held a link that had come up at the radio level but never finished its LMP
set-up (trace 0x43 shows it); `BTCTL_Page` now closes such a half-open link before it pages, and BT AUDIO repeats the call every 6
seconds until the stream runs (`BTC_Call` also drops a live link first). Seen against Windows: after a link that the radio itself ended,
a second call reaches the baseband (the page is answered) but the PC sends no LMP, so it does not complete; a fresh start of the app
works. Not seen with any other device yet.

## Finding a device (inquiry)

BT AUDIO 0.3, key 2: the app sends HCI Inquiry (`0x0401`), the controller reports each device once as an Extended Inquiry Result
(`0x2F`, with the name when the device sends one) and then Inquiry Complete. UP and DOWN move, MENU saves the address and calls it.
Key 1 still types an address.

| What | Finding |
| --- | --- |
| The frame | One ID frame, format 8, the general inquiry access code, the other train every 4096 slots, window control 70 |
| Where the replies land | The FHS and the extended response are in the long packet buffer (`0x1C00C4`: offset from `*0x1CFC44`, bit 31 on), not in the LMP receive buffer |
| Closing the app | `BT_Raw(false)` now ends the search, the call and the link (`BTCTL_Stop`). Before, a link stayed up while Bluetooth was on for something else, and the next start of the app could neither search nor call |

Seen by the assistant on one radio (NRF, 2026-12-23): it listed a TV, a PC and the ESP32 sink by name, and a picked ESP32 streamed,
three times in a row (once only after about a minute, the first call having timed out).

Sean heard the tune on a FiiO BTR3 picked from the list (2026-12-23), the first real headset. It offers several audio end points and the
first is not SBC, so `a2dp.c` asks each until one is, and answers the sink's own discover and capability requests. It sat about 30
seconds at DISCOVER first: the FiiO asks for the radio's service record with a 48 byte frame and a 32 byte limit, the app answered
with 80 bytes, and the FiiO dropped that and waited 30 seconds. The answer now keeps to both and continues (SDP continuation state);
picking the FiiO then reached STREAMING in 3.4 seconds (seen by the assistant).

## A speaker that pairs before the link is ready (2026-12-28)

A speaker (BTS220) stayed at CONNECTING. The trace (`gCtlTrace`) of an NRF radio without the wire showed:

| What | Finding and change |
| --- | --- |
| Security mode 3 | The speaker asks for pairing (SSP, then the PIN way) before the link's set-up is complete. `btc.c` answered only once the link was reported, so it refused, and the speaker hung up. It now answers the device it called (AUDIO LINK 2.2). After that the PIN pairing went through and the speaker checked our key |
| Check after a PIN pairing | The speaker then waits for our check of it. `bt_ctl.c` did that after SSP only; it now does it after both, in the transaction of the side that started. **Not yet tried on a radio** |
| Encryption asked by the slave | As the master the radio now goes on with the key size and the start. Not yet tried on a radio |
| Calling again | The app called again after 8 s, into the middle of a pairing. A pairing event now starts that time anew, and a new device that does not connect after 5 calls is shown as NOT PAIRED |

## An ESP32 as a test sink (2026-12-23)

An ESP32 (Bluedroid, the stack Android phones use) with a PlatformIO/ESP-IDF build of the A2DP sink example stood in for a phone and
headphones: it logs every HCI step and counts the decoded samples. The radio pages it, pairs (SSP), starts encryption and streams SBC,
and the ESP32 decodes it (a tune at about 28 000 samples a second, peak 12 000; seen by the assistant, ESP32 only). What was wrong
before, all found with it:

| What | Finding and change |
| --- | --- |
| Crash of the ESP32 controller | It asked for more power (`LMP_incr_power_req`, 31) again and again and we never answered. After encryption its controller panicked. We now answer 31 with `LMP_max_power` and 32 with `LMP_min_power`. A phone that drops right after pairing may do the same |
| Page that never ended | The page train swapped every 1.28 s, the same as the sink's page-scan interval, and the two never met. It swaps every 1.92 s now, the call lasts 20 s, and the page-scan frame is given up when the call needs the last frame |
| Second call | `lk.m_req` was not cleared when a link closed, so the second link as master never sent its host connection request and stayed half open |
| Both sides start pairing | The ESP32 host sent its own `io_capability_req`. As master the radio refuses the slave's start with `LMP_not_accepted_ext` (reason 0x2A) and goes on |
| Name request | A Bluedroid host asks for our name and waits for it before it confirms pairing, and its controller does not send the name request in the middle of pairing. As master the radio waits 1.5 s before it starts authentication |
| Encryption | Some controllers switch encryption on before they answer `start_encryption_req`, so the answer cannot be read. After 250 ms we switch our side on too |
| ACO | The ACO of our check of the master is kept as slave only (as master the ACO is the one of the check we asked for) |
| Old key | If the peer has lost its key (`Authentication failure`, 0x06), the radio forgets its key and pairs again |

The radio's own sound (key 5 in BT AUDIO 0.2, "RADIO"): the wire (`WIRE_Start`, 24 000 a second), the FM radio and the key beeps
(`FMRX_Mirror`, a copy made in the FM interrupt and in the beep's fill) are mixed at the stream's rate. Seen against the ESP32: with
nothing playing the stream is silent (peak 2), and a beep (`RADIO_Beep(880, 400)`) arrives at peak 13 400. The FM radio and the wire
were not tried (this radio has no wire, and the FM radio was not on).

The phone case, the radio as the slave (an ESP32 calling the radio, 2026-12-23): pairing failed after 5.4 s with "authentication failed" and a
disconnect with reason 0x08. The radio's own silence timer (6 s without a packet) ran out because the main loop was held for seconds by
the pairing's key arithmetic. The timer now ignores a pass that came more than a second after the last one. After that the ESP32 pairs with
the radio and encrypts (both log success); it then closes the link itself a few seconds later, because the radio takes no incoming A2DP
connection (it only calls out). A phone that stays connected afterwards is not shown yet.

FM in the RADIO source (BT AUDIO key 6 opens the receiver at 99.9 MHz without the speaker): against the ESP32 the FM sound arrives (noise, up to full scale with no station on that frequency; it is mixed at half level). While the receiver runs the stream's rate dropped to about half (the FM interrupt takes most of the CPU), so the sound would break up. Not heard by a person.

Rates (ESP32 sink, assistant, 2026-12-23): the app hands the controller about 326 frames a second (real time is 344.5) and an SBC frame takes 0.74 ms to encode, 1.2 ms while the FM receiver runs. The ESP32 decodes about 120 000 to 130 000 bytes a second of PCM (real time is 176 400) and logs "Pkt dropped" about 12 times a second (one packet is 5 frames, 640 samples: 12 of them are about 7 700 samples a second). So most of the missing audio is the test sink's decoder queue overflowing, not loss on the air; it happened with the sink's speaker output switched off too. What a real headset does with the same stream is not known. With the FM receiver running the radio itself sends only about half of real time, which is a real shortfall.

Rates (BTS220 speaker, NRF radio without the wire, counters in the app, 2026-12-28). Real time is 344.5 frames a second, 8 frames a packet at 96 kbit/s.

| Case | Before | After |
| --- | --- | --- |
| Quiet channel | 344 | 344 |
| After a stall (the queue stays full) | 144 to 240 until the app's clock was restarted | 344 within 2 seconds |
| Channel open | 344, 144 after a stall | 344, no samples lost |
| FM RADIO app | 344 to 352, 100 to 400 samples of 37,500 lost a second (measured with half of the fix) | 344 to 352, no samples lost once open |
| 118 kbit/s, quiet channel | not measured | 270 to 318: more than packets of 1 slot carry |

Two causes: `tx_fill` left the chip's second transmit buffer empty while the first waited, so a full queue moved at half speed, and the app sent its whole backlog instead of going on from now.

### Bigger packets, and decoded voice (2026-12-28, the same radio and speaker)

- As the master the radio asks for packets of 3 slots (`LMP_max_slot_req`) once the link is up, and sends DH3 (183 bytes) when the other side accepts; the BTS220 does. It receives packets of 1 slot only and refuses longer ones. At 229 kbit/s the link carried 31,000 bytes a second in about 460 exchanges.
- The app got its 4 packet credits back once a pass of the main loop: 4 packets a pass were all it could send in a long one. It now collects them when a send is refused.
- The controller's 48 LE receive buffers (14 KB) fell into the FM heap beside AUDIO LINK. It has 10 there now, so P25, NXDN and DMR find room for their voice.
- `FMRX_PcmPut` hands an app's voice (8 kHz) to the app that mirrors the sound, when that one sets `gBtRaw.spare[1]`.

| 229 kbit/s, frames a second (344.5 is real time) | Sent | Samples lost |
| --- | --- | --- |
| Quiet channel, channel open | 344 to 348 | none |
| FM RADIO app | 340 to 356 | about 1,000 in 14 seconds |
| P25, a replayed call, internal input | keeps up, no send refused | none, all 50 voice frames a second decoded |
| NXDN48, the same | keeps up, no send refused | none, the same |

On an NRF radio with the wire (the same day, the same speaker, 229 kbit/s): the replayed P25 call went to the radio's own speaker and to the Bluetooth one at once, all 50 voice frames a second decoded, no send refused but one and no sample lost, main loop passes up to 181 ms. An open channel 344 to 348 frames a second; the FM RADIO app 344 to 376, 292 in one second of 13. Counters only.

### A weak link (2026-12-28)

Sean heard drop-outs when the radio with the wire was moved, and once the speaker disconnected. The transmit power is at its top already: `bt_max_pwr_set(7, ...)` is cut to step 4 of 0 to 4, and the live frame carries `TXSET` `0x00FFFFC2`, all 8 output bits on. JieLi's test tables (fcc, dut, pro) do not go higher.

- The system says in `gBtRaw.spare[2]` how much waits to be sent (in 16 bytes). AUDIO LINK 2.7 lowers the bitpool at once when that grows, down to 80 kbit/s, and raises it slowly.
- A link that drops is called again after 1.5 s, before after 8 s.

A weak link is made on the bench by writing fewer output bits into the live frame (word 116). Set to 229 kbit/s, frames a second of 344.5:

| `TXSET` | Before | After |
| --- | --- | --- |
| `00FFFFC2` (normal) | 336 to 348 | 342 to 350 |
| `00F03FC2` | not measured | 343 to 348 |
| `00F01FC2` | not measured | 344 |
| `00F00FC2` | 28 to 264 | 160 to 224: too weak for 80 kbit/s |

The frequency error against the speaker was about 11 kHz (`0x1CFC18`, low 16 bits). Correcting it as the library does (`PLL_COMP`) changed nothing in these numbers, so it is left out. Packets with error correction (DM3, 121 bytes) carried no more on a weak link than DH3 did, nor did packets of 1 slot (DH1).

### FM transmit beside Bluetooth (2026-12-28)

`make ENABLE_BT_CLASSIC=1 ENABLE_APP_FMTX=1` links: the system image is 269,916 bytes of 311,296 (NRF debug build). `FMTX_Close` took the chip back to its slow clock also while Bluetooth was on, which drops its links; it leaves the clock alone now. On the NRF radio with the wire, FM RADIO transmitted a 1 kHz tone on 97.3 MHz at power 0 for 9 s, twice, with AUDIO LINK streaming at up to 229 kbit/s: 340 to 352 frames a second, no send refused, no sample lost, and the speaker was still connected afterwards. The transmitter asked for 41,700 frames a second, as in November. An RTL-SDR on the PC did not hear the tone, so a signal on the air is not confirmed for this build.

Not tried: a real call, another speaker or headphones.

## The radio as a Bluetooth speaker (BT SPEAKER 0.1, 2026-12-28)

The other direction of AUDIO LINK: a phone or PC finds the radio as a loudspeaker (class of device 0x240414, service 0x110B), connects and
sends SBC. The app plays it on the radio's speaker, which works without the receive wire too, or on the FM broadcast band
(`ENABLE_APP_FMTX=1`).

- **Receiving.** The controller now takes packets of 3 slots in both roles (up to 183 bytes; before, 27). It tells the other side with
  LMP_max_slot (45) and accepts its request (46) up to 3 slots. Received packets wait in a ring: 256 bytes when the radio called, 2048 bytes, half of
  the send ring, when it was called. When the ring is full the packet stays in the chip's buffer, so the other side sends again and
  nothing is lost. An acknowledged packet was dropped there before.
- **The app.** `sink.c`: SDP, L2CAP and AVDTP as the side that is called. It offers SBC at 44.1 and 48 kHz, all channel modes, 8 subbands, bitpool up
  to 35. AVRCP (play and pause keys) is refused. `sbcdec.c`: the decoder, both channels mixed to one before the filter.
- **Clocks.** The phone's clock, the converter's and the FM transmitter's (about 41.7 kHz, not in the library's documents) differ. The app measures what it
  is asked for, and plays up to 1 % faster or slower to keep about 170 ms waiting.
- **Tested on the PC:** `tests/sink_host.py`, a pretend phone, and the decoder against ffmpeg's (71 dB apart). On a radio with the wire, a test copy of the app fed itself
  encoded sound: 344 frames a second on the speaker (8 s) and on 93.9 MHz (13 s), none bad, no gaps, 27 % of the processor, the transmitter
  asking for 41 700 samples a second. AUDIO LINK still sent 343 to 353 frames a second to its speaker with the new receiver. Sean's Android phone
  then connected and played, also out on 93.9 MHz.
- **Two devices to the phone.** The classic side had the BLE identity's address. Android keeps one device per address, so a phone paired for the
  Remote page did not offer the radio as a speaker until that pairing was removed (Sean). The classic address now differs in its top two bits.
  Speakers paired before that must be paired once more. The BLE link goes on beside the app: a PC heard its advertising as often with BT SPEAKER open
  as without (26 and 27 times in 9 s). The app cannot be opened while a phone is
  connected over BLE (PHONE IS CONNECTED, seen by Sean, 2026-12-29): the link uses the RAM the app needs. Disconnect the Remote page first.
- **FM range:** about 4 cm at full power. The pin has no antenna, only its trace. The library has nothing stronger, sends mono already, and a full-scale
  sample already swings the carrier about 75 kHz. The app doubles the sound with its peaks rounded off, so that it stands out more from the hiss.
