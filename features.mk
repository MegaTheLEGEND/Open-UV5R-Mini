# Open-UV5R-Mini: which features go into the firmware (as egzumer's UV-K5 Makefile does).
# 1 = built in, 0 = left out. Change a line and run make again: everything that uses it is rebuilt.
# One build without editing this file:  make ENABLE_CHIRP=0 TOOLCHAIN=...

# Programming with CHIRP over the cable in normal mode (src/app/program.c). Off: the cable UART is never set up in
# normal mode (the update mode, PTT-A + = at power-on, always has it).
ENABLE_CHIRP        ?= 1

# Start-up check of the CHIRP cable set-up: T1 BOOT, then W1 FIXED with the cable UART on (shows only if the screen
# survives it), then the CHIRP CABLE pin-check result; about 7 s. Only with ENABLE_CHIRP. Turn off once confirmed.
ENABLE_SCREEN_TEST  ?= 0

# Saving channel, VFO and settings changes to the external flash (src/store/settings.c). Off: the image has no
# external-flash erase or program code at all, and CHIRP uploads are refused.
ENABLE_SAVE         ?= 1

# Transmitting. Off: PTT never keys the transmitter. On: only in the bands allowed by default (AGENTS.md rule 5).
ENABLE_TX           ?= 1

# The LCD and external flash through SPI1's hardware and DMA, as stock (src/driver/spi1.c). It checks itself at
# power-on (the flash ID read through it) and falls back to bit-banging. Off: always bit-banged, as before.
ENABLE_LCD_SPI      ?= 1

# Region-specific transmit modes (src/radio/txlock.h): the REGION item (US, EU/UK, AU) and the TX LOCK modes that
# depend on it (GMRS, PMR446, UHF CB, and each region's amateur band edges). Off: nothing region specific in the
# image; TX LOCK offers only LOCKED, HAM (144-146 and 430-440 MHz, common to all ITU regions) and UNLOCKED.
ENABLE_REGIONS      ?= 1

# Lock the image to one region: 0 = chosen in the menu's REGION item; 1 US, 2 EU/UK, 3 AU (needs ENABLE_REGIONS=1).
REGION              ?= 0

# The UNLOCKED transmit mode (anywhere the radio has a transmit path). Off: the image cannot transmit outside the
# bands of the other modes. The default mode is always HAM.
ENABLE_TX_UNLOCK    ?= 1

# The key test (src/app/keytest.c): menu item KEY TEST, and VM, A/B or the flashlight key held at power-on. It shows
# raw key codes, PTT inputs and chip registers, for finding hardware. Off: not in the image, and the menu items
# after it move up one number.
ENABLE_KEYTEST      ?= 1

# Apps (MENU -> APPS; src/app/apps.h), one switch each. Off: the app's file is left out and its menu row goes (the
# rows after it move up one number). With all off, the APPS section itself goes.
# Spectrum: the band around the VFO frequency from the receiver's signal strength (src/app/spectrum.c).
ENABLE_APP_SPECTRUM ?= 1
# Signal meter for fox hunting: level, S-units, peak, history, tick sound (src/app/meter.c).
ENABLE_APP_METER    ?= 1
# Channel book: the channel list with names, pick one (src/app/chbook.c).
ENABLE_APP_CHANNELS ?= 1
# System info: battery, calibration, flash, channels, TX lock, uptime, build (src/app/sysinfo.c). In MENU -> ABOUT (key 1),
# not the APPS list.
ENABLE_APP_SYSINFO  ?= 1
# APRS: position beacon (AFSK from the BK4819's tone generator) and receive through the BK4819's FSK modem
# (experimental), a list of heard stations (src/app/aprs.c, src/radio/ax25.c, aprs.c, fskrx.c).
ENABLE_APP_APRS     ?= 1
# SUB-GHZ: receive only; records 315/433 MHz remote controls (OOK) from the signal strength and finds
# PT2262/EV1527 codes; debug builds hand them to the PC as Flipper .sub files (src/app/subghz.c, src/radio/ook.c).
ENABLE_APP_SUBGHZ   ?= 1
# BLE SCAN: Bluetooth Low Energy devices nearby, strongest first, with details (src/app/btscan.c, src/bt/le_adv.c).
# Receive only. Needs a Bluetooth backend that scans (src/bt/bt.h); the open build has none yet, so it says so.
ENABLE_APP_BTSCAN   ?= 1
# BT INFO: what the Bluetooth backend can do, the radio's address, the stock BTIF bytes, read only (src/app/btinfo.c).
ENABLE_APP_BTINFO   ?= 1
# BT BEACON: the radio's own BLE beacon (its name, an iBeacon, or an Eddystone URL), non-connectable, only while
# the app is open (src/app/btbeacon.c). Needs a backend that advertises; the open build has none yet.
ENABLE_APP_BTBEACON ?= 1
# FIND HUB: the radio as a tracker in Google's Find Hub network, with a key from the PC; sent for 5 s every minute while it
# is on, whatever the radio shows (src/app/findhub.c, docs/FINDHUB.md). Needs the BLE backend. Experimental, off: not
# tried on a radio, not shown in Google's own app, and the PC tool it needs has to be run every 4 days.
ENABLE_APP_FINDHUB  ?= 0
# TEXT: text messages in the BK4819's FSK packets, to and from the UV-5R Mini mod by jakegarrett13-afk ("5RM", answered) and
# the messenger of piotr022's UV_K5_playground (src/app/text.c, textcore.c, src/radio/txt.c, docs/TEXT.md).
ENABLE_APP_TEXT     ?= 1
# AES TEXT: RESEARCH ONLY, do not use it without a dummy load. Text messages encrypted by the CPU's AES block, in
# groups and rooms (src/app/textaes.c, src/radio/txtaes.c, src/driver/aes.c, docs/TEXT.md). Off unless asked for.
ENABLE_APP_TEXTAES  ?= 0
# BT SERIAL: a small terminal on the Bluetooth serial link (src/app/btserial.c). Needs a serial link (SDK edition).
ENABLE_APP_BTSERIAL ?= 1
# BT CHIRP: CHIRP programming over the BLE serial link (src/app/btchirp.c, the cable's protocol from
# src/app/program.c); on the PC tools/ble_serial.py bridges it to a TCP port CHIRP opens. Needs ENABLE_CHIRP and the
# BLE backend (ENABLE_BT_LE); without them the app says so.
ENABLE_APP_BTCHIRP  ?= 1
# FREQ COPY: find a nearby radio's frequency and tone with the BK4819's frequency counter, then save them to the
# VFO, as the UV-5R's frequency copy (src/app/fcopy.c). Receive only.
ENABLE_APP_FCOPY    ?= 1
# CW BEACON: a line of Morse (MENU edits it) sent on the selected side once or every 1-30 min, through every
# transmit check (src/app/cwbeacon.c), after F4HWN's Beacon app.
ENABLE_APP_CWBEACON ?= 1
# BREAKOUT: a brick-breaking game (src/app/breakout.c), after the UV-K5 firmwares' Breakout.
ENABLE_APP_BREAKOUT ?= 1
# MORSE app: Morse heard on the selected side as text (carrier or tone keyed), the typed text sent
# on the air or played here, practice groups (src/app/morseapp.c, src/radio/morse.c).
ENABLE_APP_MORSE    ?= 1
# WEATHER: the NOAA / Canadian weather radio channels, receive only (src/app/weather.c).
ENABLE_APP_WEATHER  ?= 1
# HEARD: the last receptions, with how long and how long ago (src/app/heard.c).
ENABLE_APP_HEARD    ?= 1
# A snake game (src/app/snake.c).
ENABLE_APP_SNAKE    ?= 1
# WATERFALL: the band over time as colours, around the VFO (src/app/waterfall.c).
ENABLE_APP_WATERFALL ?= 1
# FREQ LIST: well-known frequencies, MENU tunes the VFO there (src/app/freqlist.c).
ENABLE_APP_FREQLIST ?= 1
# MARINE: the VHF marine channels, receive only (src/app/marine.c).
ENABLE_APP_MARINE   ?= 1
# ANTENNA: how long an antenna for a frequency is (src/app/antenna.c).
ENABLE_APP_ANTENNA  ?= 1
# TIMER: stopwatch and countdown (src/app/timer.c).
ENABLE_APP_TIMER    ?= 1
# HAM REF: phonetic alphabet, Q codes, RST and Morse to look up (src/app/hamref.c).
ENABLE_APP_HAMREF   ?= 1
# DODGE: a game, stay out of the way (src/app/dodge.c).
ENABLE_APP_DODGE    ?= 1
# REFLEX: a game, how fast you press a key (src/app/reflex.c).
ENABLE_APP_REFLEX   ?= 1
# FM broadcast radio, 64-108 MHz through the speaker (src/app/fmradio.c, src/platform/jl_sdk/fmrx.c). Needs JieLi's
# FM and DAC libraries from their public SDK in build/sdk/ (sh tools/sdk/fm_libs.sh <sdk clone>); without them it is
# left out with a warning. The image then holds JieLi's closed (Apache-2.0) library code: docs/THIRD-PARTY.md.
ENABLE_APP_FM       ?= 1
ifeq ($(ENABLE_APP_FM),1)
ifeq ($(wildcard build/sdk/cpu.a build/sdk/media.a),)
$(warning ENABLE_APP_FM: build/sdk/cpu.a and media.a not found (tools/sdk/fm_libs.sh); the FM radio is left out)
override ENABLE_APP_FM := 0
endif
endif
# FM broadcast TRANSMIT in the FM RADIO app (0 there): carrier, tone or a Morse ID on 87.5-108 MHz from the MCU's own
# FM block (src/platform/jl_sdk/fmtx.c, JieLi's fm_emitter). Its only output pin on this board is PB11 (the power
# switch sense) with no antenna: a few metres. Works on a radio (2026-11-29). No mic: the MCU gets only its loudness. Needs ENABLE_APP_FM.
ENABLE_APP_FMTX     ?= 0
ifneq ($(ENABLE_APP_FM),1)
override ENABLE_APP_FMTX := 0
endif

# The BLE backend: Bluetooth Low Energy scanning and advertising on JieLi's own controller library, run from our
# main loop (src/platform/jl_sdk/bt_le.c, bt_glue.c), only while a Bluetooth app uses it. Needs build/sdk/btctrler.a
# (sh tools/sdk/fm_libs.sh <sdk clone>) and the FM radio's glue (ENABLE_APP_FM); without them the build has no
# Bluetooth (src/bt/bt_none.c) and the Bluetooth apps say so. Closed (Apache-2.0) library code: docs/THIRD-PARTY.md.
ENABLE_BT_LE        ?= 1
# Only paired phones and PCs may use the Bluetooth serial link (BT SERIAL, BT CHIRP): others are asked to pair, which
# works only in pairing mode (5 in those apps). 0 = pairing is offered but not needed.
ENABLE_BT_PAIRED_ONLY ?= 0
ifeq ($(ENABLE_BT_LE),1)
ifneq ($(ENABLE_APP_FM),1)
$(warning ENABLE_BT_LE needs ENABLE_APP_FM (its glue and libraries); Bluetooth is left out)
override ENABLE_BT_LE := 0
else ifeq ($(wildcard build/sdk/btctrler.a),)
$(warning ENABLE_BT_LE: build/sdk/btctrler.a not found (tools/sdk/fm_libs.sh); Bluetooth is left out)
override ENABLE_BT_LE := 0
endif
endif

# Debugging aids for bring-up: the FM app's debug lines (step trace, heartbeat, live counters), the FM cable monitor
# and the FM log on the cable UART. Crash readouts (screen and cable) stay in either way. Off for normal use.
ENABLE_DEBUGGING    ?= 0
# Remote control: the radio's screen text, state and keys from a PC or phone (web/remote.html, tools/radiomon.py),
# over the cable and over Bluetooth once BT SERIAL's REMOTE is on (src/app/monitor.c). Reads, key presses, settings and the power-on picture;
# ENABLE_DEBUGGING adds memory and register writes.
ENABLE_REMOTE       ?= 1
# Receive priority: a call while an app is open plays and takes over the app's top bar, the app stays open (one that has
# the receiver checks the side once a second, a few ms each, and waits while the call lasts). Never during cable programming or transmitting.
ENABLE_RX_PRIORITY  ?= 1
# Morse heard on receive read live on the main screen, on the bottom line as DTMF ("CW ..."; src/radio/morse.c).
ENABLE_CW_DECODE    ?= 1
# scanning looks only at the level until something is there, as OneOfEleven's fast scan on the UV-K5 (app.c, scan_hop)
ENABLE_FAST_SCAN    ?= 1

FEATURE_FLAGS := -DPROGRAM_ENABLE=$(ENABLE_CHIRP) -DPROGRAM_SCREEN_TEST=$(ENABLE_SCREEN_TEST) \
                 -DSETTINGS_ENABLE_SAVE=$(ENABLE_SAVE) -DRADIO_ENABLE_TX=$(ENABLE_TX) -DLCD_HW_SPI=$(ENABLE_LCD_SPI) \
                 -DTXLOCK_REGIONS=$(ENABLE_REGIONS) -DTXLOCK_REGION=$(REGION) -DTXLOCK_UNLOCK=$(ENABLE_TX_UNLOCK) \
                 -DKEYTEST_ENABLE=$(ENABLE_KEYTEST) \
                 -DAPP_SPECTRUM_ENABLE=$(ENABLE_APP_SPECTRUM) -DAPP_METER_ENABLE=$(ENABLE_APP_METER) \
                 -DAPP_CHANNELS_ENABLE=$(ENABLE_APP_CHANNELS) -DAPP_SYSINFO_ENABLE=$(ENABLE_APP_SYSINFO) \
                 -DAPP_SNAKE_ENABLE=$(ENABLE_APP_SNAKE) -DAPP_FM_ENABLE=$(ENABLE_APP_FM) -DAPP_FMTX_ENABLE=$(ENABLE_APP_FMTX) \
                 -DAPP_APRS_ENABLE=$(ENABLE_APP_APRS) -DAPP_SUBGHZ_ENABLE=$(ENABLE_APP_SUBGHZ) -DAPP_MORSE_ENABLE=$(ENABLE_APP_MORSE) -DAPP_BREAKOUT_ENABLE=$(ENABLE_APP_BREAKOUT) -DAPP_CWBEACON_ENABLE=$(ENABLE_APP_CWBEACON) -DAPP_FCOPY_ENABLE=$(ENABLE_APP_FCOPY) -DAPP_WEATHER_ENABLE=$(ENABLE_APP_WEATHER) -DAPP_HEARD_ENABLE=$(ENABLE_APP_HEARD) \
                 -DAPP_WATERFALL_ENABLE=$(ENABLE_APP_WATERFALL) -DAPP_FREQLIST_ENABLE=$(ENABLE_APP_FREQLIST) -DAPP_MARINE_ENABLE=$(ENABLE_APP_MARINE) -DAPP_ANTENNA_ENABLE=$(ENABLE_APP_ANTENNA) \
                 -DAPP_TIMER_ENABLE=$(ENABLE_APP_TIMER) -DAPP_HAMREF_ENABLE=$(ENABLE_APP_HAMREF) -DAPP_DODGE_ENABLE=$(ENABLE_APP_DODGE) -DAPP_REFLEX_ENABLE=$(ENABLE_APP_REFLEX) \
                 -DAPP_BTSCAN_ENABLE=$(ENABLE_APP_BTSCAN) -DAPP_BTINFO_ENABLE=$(ENABLE_APP_BTINFO) \
                 -DAPP_BTBEACON_ENABLE=$(ENABLE_APP_BTBEACON) -DAPP_FINDHUB_ENABLE=$(ENABLE_APP_FINDHUB) -DAPP_TEXT_ENABLE=$(ENABLE_APP_TEXT) -DAPP_TEXTAES_ENABLE=$(ENABLE_APP_TEXTAES) -DAPP_BTSERIAL_ENABLE=$(ENABLE_APP_BTSERIAL) \
                 -DAPP_BTCHIRP_ENABLE=$(ENABLE_APP_BTCHIRP) -DBT_LE_ENABLE=$(ENABLE_BT_LE) -DBT_PAIRED_ONLY=$(ENABLE_BT_PAIRED_ONLY) \
                 -DDEBUGGING=$(ENABLE_DEBUGGING) -DRX_PRIORITY=$(ENABLE_RX_PRIORITY) -DCW_DECODE=$(ENABLE_CW_DECODE) -DFAST_SCAN=$(ENABLE_FAST_SCAN) -DREMOTE_ENABLE=$(ENABLE_REMOTE)
# CHIRP over the BLE serial link: the BT CHIRP app with the BLE backend and CHIRP programming
ifeq ($(ENABLE_BT_LE)$(ENABLE_APP_BTCHIRP)$(ENABLE_CHIRP),111)
FEATURE_FLAGS += -DPROGRAM_BT=1
endif
