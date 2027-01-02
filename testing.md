# To test on a radio

What is written but nobody has tried on a radio yet, as of 2026-11-30. Tick a box when it works; write what happened next to it when it doesn't. How to flash, and the risks: [docs/TESTING.md](docs/TESTING.md).

Transmit tests: into a dummy load or on a band you may use, lowest power.

## Screen and green light during a call

- [ ] A P25 call turns the screen on and lights the green light; the screen goes off after 10 s, the light stays, and a
      key lights the screen again. BACKLIGHT ALWAYS keeps it on; DARK MODE stays dark
- [ ] A long FM reception and a long transmission (the radio's PTT): the screen comes on and goes
      off after 10 s. PTT in the P25 app lights the screen, which stays on for that send

## Dual watch with a digital mode on the other side

Needs a mode app installed. Tested in the emulator only.

- [x] The same with BAT SAVE on, after the radio has been idle for a minute: a P25 call that starts then is heard
- [ ] DUAL WATCH with an FM channel selected and a P25 channel on the other side, a strong P25 signal: the radio goes to
      the P25 side, stays for the whole call and comes back; squelch noise alone on that side does not hold it
- [ ] A digital call on the side not selected: the radio goes there and decodes it
- [ ] 5 seconds after the call it goes back; a key press there keeps the radio on that side
- [ ] PTT during the visit answers on the digital channel
- [ ] DUAL WATCH with the digital channel selected: the DW tag shows, a signal on the FM side is heard, then the mode
      decodes again
- [ ] The same: a digital call on the selected side still decodes from its start, or soon after
- [ ] Two digital channels: a call on either one is decoded, then the radio goes back

## MODULATION AUTO finds digital voice

Needs at least one mode app installed. Tested on a PC and in the emulator only.

- [ ] AUTO with no mode app installed behaves as before
- [ ] AUTO in the airband plays AM and does not look for digital voice
- [ ] AUTO, an FM call: heard as FM, no app starts. Without the wire, note how much of the start is lost
      (the speaker is quiet while it listens, up to 0.8 s)
- [ ] AUTO, a P25, M17, NXDN, dPMR, YSF, D-STAR or DMR call: its app starts by itself, the badge shows its name; note
      which modes are found
- [ ] It stays in that mode for about 10 s after the signal, then reads the next one afresh
- [ ] A mode whose app is missing: the bottom line says which, for example "M17: NOT INSTALLED", and FM stays
- [ ] PTT after a call was found opens that app; PTT with none found transmits FM
- [ ] A scan that stops on a channel set to AUTO finds the mode before it moves on

## Power-on picture and title bar (issues 389, 390)

- [ ] A picture that is white at the top, and one all white, show at power-on
- [ ] In Spanish and Russian, the title bar shows whole letters (MENU help page)

## Apps over 48 KB (needs the system of this change and the website)

- [ ] Update an older system by cable or Bluetooth (no full flash): the apps installed before still open
- [ ] Install an app over 48 KB from the Apps page: it opens, works, and opens again after another app
- [ ] The same with an app in the background (BITCHAT) while it is opened
- [ ] Leave it with EXIT, many times and right after a power-on: the radio does not restart
- [ ] An app built with no `leave` function (`USER_APP(..., 0, ...)`): EXIT closes it and the radio does not restart

## PTT opens a digital voice app (needs an app that talks; none is published yet)

- [ ] MODULATION on a talking voice app (P25): a PTT tap on the main screen opens the app on that channel and sends nothing
- [ ] PTT held: the app opens and goes on into its transmission, with no FM transmission first
- [ ] PTT-B on a side with that mode opens it for side B; FM and TEXT channels transmit as before
- [ ] An app PTT opened closes by itself 10 s after the last transmission, signal or key, and the selected side
      is back
- [ ] The same app opened from the menu stays open

## PAIR CODE 123456 (issue 365)

- [ ] MENU, BLUETOOTH, PAIR CODE set to 123456. Switch BLUETOOTH off and on, pair a phone or PC that is
      not paired yet: it asks for a code, 123456 pairs it, and the link works.
- [ ] Switch the radio off and on: PAIR CODE still says 123456, and a second new pairing takes 123456.
- [ ] PAIR CODE back to RANDOM: the next new pairing shows a code that is not 123456, and that code pairs.
- [ ] The same with 5 in BT SERIAL or BT CPS for pairing mode.

## Listen from an app's page

- [ ] Phone, an app's page with a Listen button (P25 TRX from the test repository): tap it, the radio's sound plays; tap again, it stops

## Issue counts, thumbs and the install count

- [ ] Apps page, computer and phone: an app with open issues shows GitHub's circle and a number, after the version
- [ ] An app's page: the thumb up opens the short form on GitHub, the thumb down the app's issues
- [ ] After a cable flash and after a system update the install numbers in `issues.json` go up (they are written on a schedule)

## Room for big apps, and Run once

- [ ] A radio with many apps and its free space in pieces: updating P25-P2 or NXDN no longer says `no room`. It waits a few
      seconds first. All other apps still open, with their settings.
- [ ] Apps page, an app that is not installed, **Run once**: the radio asks `RUN, NOT INSTALLED?`; MENU, and the app opens
      without a restart. By cable, and by Bluetooth from a phone.
- [ ] EXIT, then open it again from the radio's menu. After switching off and on it is gone.
- [ ] Run once a big one, then open two or three big installed ones: they open, and the first one leaves the menu.
- [ ] A big one (P25-P2) the same way.
- [ ] An app that uses Bluetooth itself, run from a phone: the radio says `PHONE IS CONNECTED`; it opens from the menu after the
      phone has disconnected.

## The phone's screen stays on

- [ ] A phone with a short screen time-out: an app or system update over Bluetooth, reading and writing channels, and the power-on
      picture. The screen stays on until it is done, then goes off as usual. (Sean, 2026-12-29: it never worked before this.)
- [ ] It stays on while the page waits for MENU on the radio, and until the radio is back after its restart.
- [ ] With battery saver on: the window says `This screen may turn off. Is battery saver on?`
- [ ] Look at another app during a long transfer and come back: the screen stays on again.

## 2.4G SCOPE (UV-5R-Mini-Apps, a test)

- [ ] Open it near a Wi-Fi router: a hump over the router's channel. Start a big download: the hump gets brighter
- [ ] Turn on a microwave oven, or move a wireless mouse: something new in the picture
- [ ] EXIT: back to the main screen, the radio does not restart. Then connect the phone as usual
- [ ] With a phone connected it says PHONE CONNECTED and draws nothing

## 2.4G FINDER (UV-5R-Mini-Apps, a test)

- [ ] Open it: after about three seconds it shows a frequency and a number. Walk toward the Wi-Fi router: the number goes up, and down when you walk away
- [ ] Turn around slowly with the radio against your chest: the number drops when your body is between the radio and the router
- [ ] `*` ticks, faster as the signal gets stronger. UP and DOWN change the frequency, MENU finds the strongest again
- [ ] EXIT: back to the main screen, the radio does not restart

## RX AUDIO

- [ ] On an unmodified radio, RX AUDIO on AUTO: P25 opens with STARTING P25, NO WIRE MOD DETECTED, USING INTERNAL INPUT. On a radio with the
  wire: WIRE MOD DETECTED, and the voice plays as before.
- [ ] A digital mode on the main screen of an unmodified radio: call details, no raw buzz from the speaker; back to FM, the speaker works.
- [ ] On an unmodified radio choose SYSTEM > RX AUDIO > INTERNAL. Restart. The choice and SHOW A/B AS
  are kept. SSTV receives a complete picture. DMR shows the expected call details and stays silent.
- [ ] Start with Bluetooth off (issue #186). Try DMR in the app and as a mode on each available input.
  Check for missed calls or a restart. Repeat with Bluetooth on.
  After EXIT or a return to FM, key beeps and normal reception work. Check sleep and wake too.
- [x] No wire: channels on the main screen are heard on the phone over Bluetooth (Sean, NRF, 2026-12-28; that system needed AUDIO LINK opened first)
- [x] Listen right after the radio was switched on: it plays on the phone without opening AUDIO LINK (Sean, NRF without the wire, 2026-12-28)
- [ ] Phone connected and listening, then AUDIO LINK is opened: the radio says PHONE IS CONNECTED, does not open it, and the sound goes on (NRF, 2026-12-28, with a PC on the link: refused, the link stayed; the sound was not listened to)
- [ ] AUDIO LINK 2.4 opened with no phone connected, left with EXIT: the phone can connect again without a restart (NRF, 2026-12-28: a PC could; no phone yet)
- [ ] Remote > Listen with the squelch open plays analog audio. Stop and disconnect in separate tries.
  A decoder can then take the input. Check AUDIO LINK started on the radio can still wait for a phone.
- [ ] On a radio with the PC6 wire, an upgrade goes on using the wire (RX AUDIO is AUTO). P25 plays a real call in the app and as a mode,
  with Bluetooth on and off. Check the battery reading, change back to FM and check the receiver audio.

## Pagers and the phone's sound without the wire mod

- [ ] WEATHER 1.2: the radio's squelch is followed, holding = opens it until it is let go (monitoring tried by Sean, NRF, 2026-12-28)
- [ ] PAGER 1.0 on a radio without the wire: the first line says P+F INT; on a POCSAG frequency pages come in, whatever their rate; `!app s` says lost 0
- [ ] PAGER on a FLEX frequency (929 to 932 MHz in the USA), either input: no real FLEX signal has been tried at all
- [ ] PAGER as MODULATION POCSAG and FLEX: the bottom line says the page, FM afterwards sounds as before
- [ ] Listen on the Remote page, no wire: a P25 or DMR call with MODULATION P25 or DMR is heard on the phone; the bottom line says VOICE TO THE PHONE
- [ ] UPDATE screen: EXIT while an app is coming in cancels it, and the page can send again. (Cut off by the PC, the radio gave up after 20 seconds and took the app again: tried on an NRF radio, 2026-12-28)
- [x] A speaker that wants pairing at once (BTS220) pairs and plays (Sean, NRF, 2026-12-28, AUDIO LINK 2.4)
- [ ] AUDIO LINK 2.5: a station on the main screen plays on the speaker without pops; try with dual watch on and off
- [ ] AUDIO LINK 2.5: the FM radio on the speaker at BITRATE 118 KBPS is steadier than at 96, with no dropouts
- [ ] Remote > Listen, then FM RADIO on the radio: the station is heard on the phone; leaving FM RADIO, the channels are again (NRF, 2026-12-28, over the cable: 5,987 samples a second leave the radio; not heard on a phone yet)
- [ ] While Listen plays the radio's top bar shows a phone with sound waves; it goes when Listen is stopped or the phone disconnects (NRF, 2026-12-28: set and cleared, read over the cable)
- [ ] AUDIO LINK 2.4 on a system with classic Bluetooth, no wire: a station is heard in the headphones, its first word whole; key beeps come back when it ends
- [ ] No wire, Listen on (Remote page): P25 and DMR show TO PHONE, and a call is heard on the phone. (NRF, 2026-12-28: the screens change; no call yet.)
- [ ] No wire: each -E app says NO WIRE MOD DETECTED and shows call details; with Listen on, a call with a key you put in is heard on the phone.
- [ ] Pull the cable during an app transfer: EXIT on the radio leaves RECEIVING, and the page can send again without a restart.

## Website languages

- [ ] Change the language at the top of the site: the pages read well on a computer and a phone
- [ ] A speaker of each language reads the pages (machine translated)
- [ ] Flash from the site in another language: the radio's screen comes up in it
- [ ] The app shows the site's languages after it downloads the newer pages

## Screen languages

- [ ] Built in Español, Deutsch, Polski and Čeština: every screen reads well and fits; a speaker of each checks the words.
- [ ] A radio name or a message with Ą Ę Ł Ż or Č Ě Ř Ů shows the letters.
- [ ] French: menus and help read right and fit.
- [ ] Turkish (`UI_LANGUAGE=8`): menus and help read right to a Turkish speaker and fit; Ğ, İ and Ş are clear in all three letter sizes.
- [ ] Italian: menus and help read right and fit.
- [ ] Russian: menus and help read right, a channel name typed in Cyrillic on the PC shows.
- [ ] Radio options: changing the language sends a patch and the menus change; back to English works.
- [ ] A build in another language with FM RADIO on flashes, and FM RADIO shows its text while you use Listen (issue 344; PC only so far).

## Accented letters

- [ ] BITCHAT: a message with Å Ä Ö é ü ø ß from a phone shows the letters, readable.
- [ ] With a system font of your own: plain letters as before, accented ones in the built-in font.

## Transmit frequency in green

- [ ] A memory channel with an offset, DISPLAY as NAME, FREQ and NAME + FREQ: while PTT is held the frequency is the
  transmit one, in green; on release the receive one is back.
- [ ] The same on side B, and in a zone.
- [ ] A radio that never chose SHOW A AS starts with NAME + FREQ on both sides; one that did keeps its choice.

## Apps page as a list

- [ ] On a phone: Apps, Installed, Updates and Radio, search and categories stay on top while scrolling.
- [ ] A tap on an app opens its details; Install, Apply and MENU on the radio put it in; Delete and Update work.
- [ ] Radio: the system update, Radio options and apps from other people are there.

## Apps with a web page

- [ ] Apps page, connected: Open on an installed app starts it on the radio, by cable and by Bluetooth.
- [ ] WEB DEMO: its page appears, a sent line shows on the radio, MENU on the radio shows on the page.
- [ ] An added repository's app with a `web/` folder: the page asks before it shows, and shows while its app is open (`MegaTheLEGEND/uv5r-test-apps`, P25 TALK)
- [ ] P25 TALK page over Bluetooth, on a phone: hold to talk, another radio on P25 hears it (dummy load)
- [ ] P25 TALK page over the cable: the same
- [ ] Leaving the app on the radio closes the page.
- [ ] On a phone: the page is usable, typing and Send work.
- [ ] DECK: the page fills the screen, and Full screen hides the browser bars.
- [ ] DECK: frequency and signal follow the radio; tune, type a frequency, squelch, wide/narrow and a channel work.
- [ ] DECK open: audio and PTT work as usual, by cable and by Bluetooth.

## README button for app repositories

- [ ] Make one on the wiki (App development), put it in a README: it shows on GitHub in light and dark, and a tap opens a window that lists its apps and adds it after I understand.
- [ ] Change an app in an added repository: the page shows the new version within ten minutes, without a button.

## Source of an app

- [ ] Add a repository with an app named like one of ours: one card only. Pick the other source in its details, install: that one runs.
- [ ] Pick our source again: Switch source puts ours back, and Update all does not change the source.

## Added repositories on the Apps page

- [ ] Add a repository: its apps are under <owner>'s apps, and under their category when that is picked.
- [ ] Install one from the Apps page: it asks first, then it runs on the radio and shows under Installed.

## Update to a branch

- [ ] Radio, Firmware: pick a branch, Update system: it asks first, builds, and the radio runs that branch. Going back to a release works.

## Radio options (Apps page)

- [ ] With a radio on a site build: **Radio options** shows its switches as they are. Change one, **Save and send**, MENU: it restarts with the change, and the window shows it next time.
- [ ] The same over Bluetooth.

## Safe mode (EXIT held at power-on)

- [ ] Hold EXIT and switch on: `SAFE MODE: RX/TX OFF` shows, both VFOs read `SAFE MODE`, nothing is heard, PTT says `NO TX: SAFE MODE`.
- [ ] In safe mode change a setting and BLUETOOTH, switch off, switch on normally: both have applied.
- [ ] A normal start afterwards receives and transmits as before.
- [ ] With MODULATION on an app's mode (issue 186: DMR, Bluetooth off): safe mode says `MODE OFF: SAFE START` and does not restart; set FM there, restart normally, it stays FM.

## Simpler flash page (issue 293)

- [ ] Flash page: Begin flash builds, walks through cable and update mode, and flashes a radio
- [ ] Flash page on a computer: a changed language or feature is in the build that Begin flash makes

## The page's colors from the radio's theme

- [ ] Set a theme with THEME, connect the Remote page by cable: the accent color follows, and goes back on Disconnect
- [ ] The same over Bluetooth
- [ ] A radio with the default colors leaves the page as it was

## Optional 16-character names

See [CHANNEL-NAMES.md](docs/CHANNEL-NAMES.md) for storage and compatibility details.

- [x] Underlying UI+ implementation on NRF HW V1.7: after restart, a long name scrolls once without wrapping; operator confirmed. All 249 channels (166 extended names) and backed-up codeplug areas matched.
- [ ] Repeat on the exact focused contribution build, with the option enabled and disabled.
- [ ] Edit a 16-character name on the radio, restart, and confirm the saved name.
- [ ] Upload/edit/restore extended names through the contributed web CPS on a radio.
- [ ] Repeat on NRFB hardware.

## 1. First: the new start-up (do this before anything else)

For a radio that has not run an image in parts (core, system, apps) before. It runs on one radio. **If the core doesn't start, the cable update may not work either and the only way back is the case-open rescue.** Have the rescue wires and a full backup ready. This build needs one full flash; after that updates go in parts.

- \[-\] The radio starts and shows the main screen
- \[-\] It starts as fast as before
- \[-\] Switch off. Hold PTT-A + `=`, switch on: `UPDATE...` shows
- [ ] A full cable update from there works (**prove this before testing any patch**)
  - \[x\] NRFB V0.05, one radio (2026-12-10): works on the second try; the first stopped in the loader fetch (step 4, before any flash write) and the radio started as before after a power cycle ([UPDATE-MODE](docs/UPDATE-MODE.md))
- [ ] Receive, transmit, menu, settings and channels are as before
- [ ] Every app opens: APPS, BLUETOOTH, ABOUT → SYSTEM INFO
- [ ] After a day of use: no restarts, nothing odd on the screen

## NRFB V0.05 [recovery after 0x88](docs/NRFB05-RECOVERY.md)

- [ ] On an already affected radio, record the USB adapter and driver, any repeated requests and the result with the nonblocking Python reader.
- [ ] Browser on an affected radio: a full 0x88 offers one retry. Check the log, boot, channels and audio after a confirmed recovery.
- [ ] Optional browser cable check on a waiting V0.05 loader: record the count, adapter and duration. Cancellation or failure must send no header or firmware data.
- [x] One GT-5R Mini booted Open 1.0.25 after a one-off recovery over the cable. The owner confirmed that the menu worked.
- [x] On an independently affected unit with a known V0.05 history and a waiting loader, verify the CLI, restart and menu. Keep the trace and the image hash. (2026-12-31, PL2303 on Linux: 0x00, image `0ddab9b2...358eeabd`)
- [ ] Compare resource checksums with those from a known-good V0.05 unit. Verify the affected functions before wider use.

## External flash with ID `684015` (Boya, some NRFB V0.05 radios, issue 158)

- [x] The start-up note no longer says NO EXT FLASH (one NRFB V0.05 radio, 2026-12-31)
- [x] A changed setting is saved, and apps install and are still there after a system update (same radio, 2026-12-31)
- [x] SYSTEM INFO says CALIB OK and FLASH OK (same radio, 2026-12-31)
- [ ] A channel saved on the radio is still there after a restart
- [x] Transmits on 2 m and on 70 cm (446.000 MHz), each at low and high power (same radio, 2026-12-31; power and frequency not measured)
- [x] A second NRFB V0.05 radio, flash ID not read: CALIB OK, FLASH OK, a changed setting is saved, transmits on 2 m and 70 cm at low and high power (2026-12-31; power and frequency not measured)
- [ ] Transmit power and frequency, measured, are right (the calibration was read)
- [ ] CHIRP reads the radio over the cable

## 2. Task manager (SYSTEM → TASK MANAGER)

- [ ] MEMORY: the numbers make sense; no bar is full
- [ ] STORAGE: core, system and apps
- [ ] RUNNING: CPU moves when you open SPECTRUM or FM RADIO
- [ ] APPS: the list is right; MENU opens one
- [ ] After 1.0.19 (TASK MANAGER is a module of the main flash now): it still opens from SYSTEM, the four pages as above, STACK is not 0

## 3. Updates in parts (charge the battery first)

On the page: Apps → connect. Or `python tools/radio_update.py`.

By cable:

- [ ] Connecting shows the right apps and build
- [ ] With an older build in the radio, the radio shows UPDATE AVAILABLE
- [ ] EXIT on it: nothing changes
- [ ] Pressing MENU on the **page's** keypad does not start it
- [ ] The radio's screen stays on from the question to the restart, with BACKLIGHT at 5S and SLEEP on, also if the radio was asleep; a phone's screen too
- [ ] Updates over the cable no longer end with FAILED and `crc` (Sean saw it on every app): one small app, APRS, then the system
- [ ] Delete one app from the page (Sean: it failed on the build before this): the radio says DELETE THIS APP? and MENU DELETE, and it is gone after the restart
- [ ] Delete several from the page: DELETE THESE APPS? with their names
- [ ] Menu: hold EXIT on an app: DELETE?; EXIT keeps it; MENU deletes it, the radio carries on, the app sharing its flash sector still opens
- [ ] Menu: hold EXIT on FM RADIO: it asks before deleting it (an app since 1.0.22); a short EXIT on an app still goes back
- [ ] Menu: the version under OPEN
- [ ] After deleting on the radio: install the app again from the page
- \[x\] First flash the build with layout 3: cause of the deletes coming back found (writes went 4 KB too low). The apps damaged before are back after it
- [ ] On an older build the Apps page says to flash once and offers nothing
- \[-\] Menu delete and page delete: the app is still gone after switching off and on (Sean: it came back). If it fails, note the words it shows (`FLASH LEFT ...`, `FLASH ERASE ...`)
- \[x\] Install an app that was deleted: it is in the menu after the restart (Sean: it did not show up)
- [ ] FM RADIO with dual watch on and the two sides on different frequencies (both in one band, and one on VHF and one on UHF): no clicks or pops, and a call on either side is still heard
- [ ] FM RADIO: no yellow pixels above the bottom line, and it opens a little faster (0.4 s)
- [ ] FM RADIO stays open once it plays, with no signal and with the squelch at 1 (Sean: it fell back to the main screen)
- [ ] WATERFALL runs past 42 rows without starting again (Sean: reset after 3 lines)
- [ ] SPECTRUM, WEATHER and MARINE stay open 5 minutes with no call
- [ ] A real call in BREAKOUT, HAM REF or another app: the top bar turns green with A or B, the name or frequency and the strength; you hear it; the app goes on; its own bar is back 5 s after
- [ ] The same in FM RADIO, SPECTRUM and WATERFALL: the picture waits, you hear the call, and 5 s after it the app goes on (WATERFALL with its rows)
- [ ] The same for a call on the other side with dual watch: the bar says that side, and keys in a game don't cut the call
- [ ] PTT during such a call answers on the right side (PTT-A on A, PTT-B on B), the bar is red, the app stays open
- [ ] EXIT and MENU during such a call in SPECTRUM: EXIT closes the app, MENU goes to the main screen
- [ ] Main screen: after a call each side shows how long ago it was (seconds up to 60, then minutes); change channel and back: still there; nothing on a channel not heard; `0` in HEARD clears it
- [ ] TIMER: start it, leave the app: its time takes turns with the battery (3 s battery, 5 s timer) on the main screen, in the menu and in other apps
- [ ] TIMER: the countdown beeps at zero with the app closed, also with the screen asleep; `#` (again) starts it over
- [ ] EXIT is back everywhere: typing, then a page (FM RDS, APRS details and settings, BLE SCAN details), then the app, then the menu page it was opened from
- [ ] EXIT while MORSE or CW BEACON sends: stops; EXIT again leaves. SPECTRUM listening: EXIT sweeps again
- [ ] SYSTEM INFO and BT INFO: only EXIT leaves
- [ ] WEATHER and MARINE: no gap in the sound (Sean: a hiccup every second)
- [ ] After a full flash of the newest commit the page offers no update; a commit without firmware changes offers none either (Sean: it did)
- [ ] The question says what is new; UP and DOWN scroll it
- [ ] Update everything (system and apps): one MENU press, one restart, and it does not ask again after
- [ ] Connect again after an update: no second question for the same thing
- [ ] Install all the others: one restart
- [ ] A write that fails: the radio and the page say why (note the words here)
- [ ] Remove SNAKE: gone from the menu after the restart, all else there
- [ ] Install SNAKE again: it plays
- [ ] Several installs and deletes in one go: one MENU press, one restart
- [ ] The page connects again by itself after the restart (cable)
- [ ] Remove one small app: the one sharing its flash sector still opens (WEATHER and HEARD share one)
- [ ] Update one small app: the same
- [ ] Switch off right while an app is being written: the others still work (its sector neighbour may be gone)
- [ ] Update all apps
- [ ] Update one app
- [ ] Update the system: progress on the screen, then the new build in ABOUT
- [ ] Settings, channels and calibration are the same after it
- [ ] PTT-A + `=` still shows `UPDATE...` after it
- [ ] Pull the cable while an app is coming in: LINK LOST, the radio carries on
- [ ] Pull the cable while the system is coming in: the same
- [ ] Switch off in the middle of INSTALLING UPDATE, then on: it goes on and finishes
- [ ] The same three times, at different points
- [ ] With the battery under 20 %: refused
- [ ] PTT during an update: NO TX: UPDATING
- [ ] A long time without an answer: the question goes away

By Bluetooth (BT SERIAL, press 9). The last try (1.0.0) lost the link after a few seconds; the fix is untried, so check that first:

- [ ] BT SERIAL stays connected for five minutes
- [ ] Connecting shows the apps
- [ ] The question shows on the radio and the link stays
- [ ] Update one app
- [ ] Update the system as a patch
- [ ] Update the whole system (1 to 2 minutes expected)
- [ ] Walk out of range in the middle: the radio carries on

Faster Bluetooth (1.0.9), BLUETOOTH ON, timed before and after:

- [ ] An app and a whole system over Bluetooth from the PC: quicker, no more lines sent again than before
- [ ] The link holds through it, and 5 minutes idle after it
- [ ] When the link stops in the middle, the page connects again by itself and the update goes on
- [ ] With 48 receive buffers (after 1.0.9): long sending as fast as the PC can no longer loses the link
- [ ] The remote's picture and keys are quicker
- [ ] The same from a phone
- [ ] BITCHAT beside it still works

Apps in the external flash (1.0.8). Keep the last cable-installable file at hand.

- [ ] After the system update everything that was in the radio still opens, before anything is moved
- [ ] The Apps page shows two memories; CALC and BITCHAT in the main flash say *Can move*; **Update everything** moves them, HAM REF too; all open after the restart
- [ ] The external flash's data is as before: calibration (power, squelch), channels, settings, power-on picture
- [ ] After the RAM fix for FM transmit (the power-on picture and calibration are read through the shared scratch RAM): the picture shows whole at power-on, HIGH/LOW power and the squelch act as before
- [ ] A build with FM transmit ticked on the web page builds and starts
- [ ] In that build: FM RADIO still receives, with the RDS station name, after transmitting (one RDS ring and 2 KB of the FM heap moved)
- [ ] CALC, BREAKOUT, GLASS opened one after the other: each opens within a second (how long?), the right one, and works
- [ ] The same app again opens at once; after switching off and on too
- [ ] Thirty times back and forth between two of them: never a wrong screen, a hang or a restart
- [ ] Bluetooth on and the remote linked while one is opened: the link stays, or comes back
- [ ] FM radio playing, then an app opened from a key: the sound stops and it opens
- [ ] BITCHAT in the background, BREAKOUT opened and left: BITCHAT is back by itself
- [ ] A message for TEXT or AES TEXT by its calling tone opens it, AES TEXT from the external flash
- [ ] EXIT held on such an app in the menu, MENU: deleted; installed again from the page
- [ ] BUTTON MAP: a key on an app of the external flash opens it
- [ ] All fifteen of ours installed; TASK MANAGER: both bars, the apps with +, MENU opens one
- [ ] Power switched off while an app is being sent, and while one is opened: the radio starts, the app is the old or the new one, or says so
- [ ] The page: an app changed in UV-5R-Mini-Apps is offered within ten minutes

Erasing an apps area another firmware left data in (a radio that says `memory in use` for every app):

- [x] The Apps page shows the box "Apps can't be installed yet" after the install fails (NRFB V0.05, 2026-12-22)
- [x] **Erase the old data** stays off until the box is ticked; the radio shows ERASE with its warning; EXIT: nothing erased, the page says so (NRFB V0.05, 2026-12-22)
- [x] MENU on the radio: erased; an app then installs and opens (NRFB V0.05, 2026-12-22)
- [x] Channels, settings, the power-on picture, and the calibration (power, squelch) are as before (NRFB V0.05, 2026-12-22)
- [ ] `tools/radio_update.py scan`, `save FILE` and `clear` over the cable do the same
- [ ] An app over 16 KB (RX-P25 1.1, 38 KB) installs from the page and opens (from the big slot); then CALC, then it again: each the right one
- [ ] A system update with a big app installed: afterwards it opens again (it is copied back into the slot)

## 4. Everyday use

- [ ] 8.33 kHz step (in the emulator only): menu → STEP → 8.33K, type 118.000. UP goes 118.0083, 118.0167, 118.0250.
      An airband scan in this step stops on a station, and the step is still 8.33K after switching off and on.

- [ ] Dual watch: 2 s on a side after a signal, half a second after a transmission
- [ ] The DW tag goes away while dual watch is paused and comes back
- \[x\] Dual watch while an app is open
- [ ] Fast scan: faster, stops on a signal, doesn't skip weak ones
- [ ] Issue 23: fast scan in VFO on VHF at the default squelch runs quickly again and still stops on weak signals, NRF and NRFB
- [ ] Scan with a signal on one channel and on one VFO frequency (squelch 3): it stops there and stays, with and without a receive tone (before 2026-12-02 it ran past)
- [ ] Another station stops sending: no rush of noise at the end (strong and weak signal, simplex and through a repeater); weak or moving signals are not chopped up
- [ ] Frequency trim (`0xF216`, needs an SDR or a counter): on a radio with `F216 = 9`, the carrier on a known channel moves about +70 Hz at 145 MHz and +210 Hz at 435 MHz compared with the build before; TEXT and AES TEXT still receive on that channel
- [ ] Squelch at 185 MHz (180-199 MHz) opens at the `0xF0C9` threshold less `0xF0F0`, whatever the level, on a radio whose `0xF0F9` differs from `0xF0F0`; below 130 MHz it is the same as before
- [ ] A receive-only channel: a TX crossed out in red on the big line, left of its name or frequency; PTT still says RX ONLY CHANNEL
- [ ] Squelch tag at the right of each side's tags (SQ3), none in the top bar; with two different tones it is only the digit; the DW tag sits by the F
- [ ] Scan: skip a channel while scanning
- [ ] Scan from / scan to in the menu
- [ ] Reverse (listen on the repeater's input)
- [ ] Channel to VFO
- [ ] SHOW A / SHOW B in the menu
- [ ] A call while an app is open leaves the app open, with its state (see the green bar boxes in section 3)
- [ ] Each VFO keeps its own squelch
- [ ] Battery save and sleep; wakes for a call
- [ ] Automatic battery full voltage: with no saved reference, it starts near 7.7 V. Leave the radio awake at a steady load through a full charge; a higher voltage sustained for 60 s raises the reference, which survives off/on. Check that unplugging, transmit recovery, sleep and load changes do not learn a brief peak. Nothing is learned while
      it counts as charging: after a full charge, unplug and leave it awake for a few minutes. See [BATTERY-AUTO-FULL](docs/BATTERY-AUTO-FULL.md).
- [ ] The battery icon agrees with the percentage: four bars at 100 %, and it loses them as the percentage drops
- [ ] BATT RESET (switch on with = held): shows the voltage that reads 100 %; MENU, MENU: RESET, FULL 7.6V or 7.7V, also after off and on
- [ ] Sleep overnight on a full battery: what BATTERY says in the evening and the morning (before 2026-11-29 the battery was empty by morning)
- [ ] Asleep, no restart: ABOUT does not say RESTARTED after a night (the CPU now stops between ticks, new)
- [ ] Asleep: a key and both PTTs still wake it, the power switch still turns it off, and the cable remote still reaches it
- [ ] Woken by a call, it goes back to sleep about 15 s after the call
- [ ] Asleep with SPECTRUM or WATERFALL open: it sleeps, and a key brings the app back
- [ ] Asleep with FM RADIO or WEATHER open: it plays on
- [ ] First call after a sleep on VHF and on UHF: as strong as before (the receive switches are turned off asleep)
- [ ] Dual watch in SNAKE or BREAKOUT while pressing keys all the time
- [ ] Typing with the keys; `#` switches letters and numbers; caps
- [ ] Power-off with the switch
- [ ] MENU → SYSTEM: BATTERY, BAT SAVE, SLEEP, LOCK PTT, = PRESS, = DOUBLE, = HOLD keep what they were set to before this build, change, and stay after off and on (their code was rewritten for the Radio tab)
- [ ] MENU → SYSTEM → BUTTON MAP: opens, EXIT goes back to its row; = PRESS, = DOUBLE, = HOLD are as they were set before this build
- [ ] BUTTON MAP: an app on LAMP PRESS, A/B HOLD, V/M HOLD, MENU HOLD and the = keys opens; still set after off and on
- [x] Hold `*` 1 s: keys lock, and again unlocks (main screen, menu, in an app). Hold `#` on the main screen: scan. Tap `*`: W/N. Tap `#`: F (Sean, NRF, 2026-12-10: works)
- [ ] BUTTON MAP: A/B, V/M and MENU tapped work as before, also with a hold set; the flashlight key held is still the help page
- [ ] BUTTON MAP: MONITOR on a hold is open while the key is down; with an action on LAMP PRESS the light still works in apps and menus
- [ ] 840–1300 MHz: type `1296*5` MENU, 915000, 840000; UP over 660 goes to 840; something strong is heard (a 900 MHz signal near by); PTT there is refused
- [ ] The same in SPECTRUM and WATERFALL; 18–660 MHz is as before
- [ ] MENU: BANDWIDTH, MODULATION, SCAN MODE, TSCAN SAVE, RX TONE and TX TONE step through all values, both ways
- [-] Airband AM (issue #60): an ATIS or AWOS is clear, without popping, with AM FIX on and off (NRF, Sean, 2026-12-17: the AM fix tried, the result was not described; AM FIX on against off not reported)
- [ ] AM FIX (SYSTEM): airband, near and far stations, on and off: which sounds better; the squelch still opens and closes; the S-meter doesn't jump
- [ ] MODULATION, USB: an SSB station on 2 m or 70 cm (or another radio's carrier, which gives a tone that changes as you tune) with squelch 0; is speech understood
- [ ] USB: UP and DOWN tune by 0.1 to 4 kHz (a 25th of STEP); PTT says NO TX IN AM/USB
- [ ] After USB or AM, FM on the same side and the other side sounds as before, with dual watch too; the spectrum as before
- [ ] USB is still chosen after switching off and on

## 5. Apps

- [ ] WEATHER: finds the strongest channel; keys 1–7, up and down
- [ ] WEATHER 1.1: opens on the strongest channel every time (each read three times)
- [ ] A fading station is no longer cut into pieces: a dip under what was being heard is not cut (2026-12-05)
- [ ] The noise burst after a call is still gone: 100 ms of the level staying 8 dB under what was being heard mutes it, before the chip closes
- [ ] A strong signal is still heard on a radio whose RSSI reads under the squelch's open level: the two are never compared (2026-12-05, it went silent)
- [ ] Squelch 1 opens on a weak station the monitor hears (162.400 read -118 dBm), stays open while it is there and closes when it goes; 2 to 9 open on progressively stronger signals (2026-12-05: no level but 0 opened on it)
- [ ] TIMER: start it, EXIT, open TIMER again: it shows the time still running and keeps counting (the app takes the clocks back)
- [ ] DTMF: hold PTT and press a digit, * or #: the tone goes out while the key is down (1.0.20 sent none)
- [ ] An app that transmits (SPECTRUM or a game keys through its own leave, TONECALL): left with EXIT while it is keyed, the
  transmission ends with it, the red LED goes out and receive comes back
- [ ] TX TIMEOUT 0 (unlimited): a PTT held for two minutes is not cut, and the next PTT works
- [ ] TX TIMEOUT 3: a held PTT ends at 45 s; TX TIMEOUT 8: at 120 s, as before (the 60 s ceiling is the app's)
- [ ] An app's transmission (TONECALL, MORSE 1) ends by itself with TX TIME OUT and a beep: at 15 s X TX TIMEOUT when
  that is 1 to 3 (45 s at 3), else at 60 s (so the same at TX TIMEOUT 0 and 8); a PTT pressed under a `ptt_stays` app
  (SIGNAL METER) is still the radio's and keeps TX TIMEOUT
- [ ] FM RADIO's transmitter (`ENABLE_APP_FMTX`, dummy load): a broadcast is not cut after a minute
- [ ] VFO to channel mode goes back to the channel you were on, not channel 1
- [ ] ABOUT and SYSTEM INFO show the release number when installed from a release, the commit otherwise
- [ ] FM RADIO (an app since 1.0.22): opens with 0 on the main screen and from APPS; plays, seeks, RDS, volume, a call over it, plays on asleep, as before
- [ ] FM RADIO: read the name and text on two RDS stations in succession. Check that audio and keys stay responsive while RDS is decoding.
- [ ] KEYS 1.2 (an example, on the page): the KEPT count goes up by one each time it opens — wait at least 5 s after
  the previous save, or the save is refused and the screen's count leads the stored one — and is still there after
  EXIT and a restart (its own two sectors of the external flash); taking it off the shelf removes the count with it
- [ ] KEYS (an example, on the page): PTT and MENU are the app's — A and B count on PTT and the radio does not
  transmit, MENU counts and the app stays, EXIT leaves; with PTT held at EXIT, the radio is still receiving and the next
  PTT is the radio's
- [ ] HEARD: lists calls; MENU goes to one; 0 clears
- [ ] FREQ COPY: frequency and tone of a nearby radio; the tone scan can be left with EXIT; MENU saves
- [ ] MORSE: reads code off the air; typing; 1 transmits; 2 plays; 3 practice
- [ ] CW decode on the main screen: no false letters on noise
- [ ] CW BEACON: one ID, then every 10 minutes
- [ ] APRS: the call sign, position and beacon set before this build are still there
- [ ] APRS: hears packets; sends a beacon that another station hears
- [ ] APRS: OK counts up on real packets in mode M1 (the new receive values)
- [ ] APRS: 2 opens messages; write one, SEND, the screen says IT WAS RECEIVED when the other station answers
- [ ] APRS: a message to you opens by itself; MENU answers it; a numbered one is acknowledged on the air
- [ ] APRS: EXIT steps back: typing, message, messages, list
- [ ] Menu: RX TONE, TX TONE, OFFSET and the rest show their values (Sean: all said 74)
- [ ] SUB-GHZ: decodes a remote
- [ ] SPECTRUM, SIGNAL METER, CHANNELS after the move to modules
- [ ] SPECTRUM (and WATERFALL) show bars and mark a strong signal, with Bluetooth connected and after FM RADIO too (the 3.2 ms settle now in real time)
- [ ] FM RADIO, its presets, and RDS on a strong station
- \[x\] BREAKOUT
- [ ] SNAKE after the move to modules; a new game waits for the first steering key
- [ ] WATERFALL: colours match what is on the air; the marker and MENU tune there; it keeps up
- [ ] FREQ LIST: MENU tunes the VFO
- [ ] MARINE: a channel is heard; `=` ship / coast; UP and DOWN skip to the next valid one
- [ ] MARINE 1.3: silent on an empty channel, opens on a signal; `=` held 1 s opens the squelch until it is let go
- [ ] RAILROAD 1.0: scans 001 to 097 in silence, stops on a signal, goes on about 3 s after it ends; `*` goes on at once
- [ ] SSTV 1.6 on an NRF radio without the wire: a whole Robot 36 picture
- [ ] SOFT TNC 0.92: a packet is received; over Bluetooth it sends only after key 0 was pressed on the radio
- [x] SIMPLE HOME: a broadcast station (93.9 MHz) in VFO mode sounds right. (Sean, 2026-12-29, one NRF radio.)
- [ ] LOCKEE and SIMPLE HOME: the same with a station stored in a channel; the next channel, a two-way one, is heard after it
- [ ] CW BEACON 1.4: the text, the speed and the interval are still there after the radio was off
- [ ] Apps page: every one of our apps shows the issues sign, also with 0 open
- [ ] PAGER 1.1, web page: with the radio connected, a message shows within a few seconds with the right time; the list is there again after closing the app and connecting once more
- [ ] PAGER 1.1: a long message, key 0 shows its next part; key 8 changes the sound; a new page while reading leaves the page on the screen
- [ ] SIMPLE HOME 1.1: V/M KEY OFF, ONE LETTER SIZE with a long name, FREQ AND SIGNAL (the bar follows a signal)
- [ ] APRS 1.9: region and a received message are still there after the radio was off
- [ ] ANTENNA: typing a frequency, `*` the factor
- [ ] TIMER: both keep counting while closed; the beep at zero is heard; `#` starts again by itself; PTT leaves it open
- [ ] HAM REF: all four sections scroll to the end
- [ ] SERIAL (an example, on the page): the PC's terminal sees the line MENU sends, and what is typed there counts
  in the app; with the app open, a CHIRP read over the cable still starts (its hello ends the app's session) and the
  radio does not transmit while the cable is in use
- [ ] KEYS (`web/examples`): PTT-A and PTT-B count in the app and do not key the radio; EXIT with PTT held leaves
  nothing transmitting, and PTT does nothing until it is pressed again; after the app leaves, a fresh PTT keys the radio
- [ ] PINS (PC6): an app that claims PC6 as an output drives a meter on pin 34, reads it back, and leaves it an input
  with no pulls after EXIT, after an eviction and after the power switch
- [ ] WIRE (PC6): an app's 24 kHz stream on the soldered wire shows the receiver's audio; it stops on EXIT and does
  not clash with FM or WIRE
- [ ] RF (APP_RF): an app declaring `APP_RF` keys only inside the amateur bands, at the channel's calibrated power,
  and `key off`, RELEASE, EXIT, an eviction, the power switch and a CHIRP session all end in receive; a second request
  while it holds the radio is refused, and so is a request while it holds PC6, the wire or the fast clock; a
  transmission ended by the ceiling, TOT or low battery, and an app that stopped using the session, all leave receive and the
  frequency back (a tick that never returns needs the watchdog, DECISIONS 3)
- [ ] RF sidetone: the beep is heard and CANCEL stops it at once, with no click or held audio; the receive overlay
  refuses every mode but off, and off leaves the squelch as it was
- [ ] CW on MORSE 1.5 with RF revision 2. PTT-A is a dit and PTT-B a dah. Keys 7 and 8 select iambic A/B and swap the
  paddles. Use 4 and 6 for WPM and UP/DOWN to tune. Check the keyed carrier at the displayed TX frequency, local
  sidetone, and the 700 Hz receive beat at the RX frequency before and between marks when starting from an FM VFO.
  Exit and check that ordinary FM audio returns.
- [ ] In standalone WATERFALL, move the marker and press MENU: the main VFO opens at that frequency, also with MORSE
  installed.
- [ ] MORSE with dual watch on: no switching to the other side while sending or hearing; it resumes after 5 s of quiet.
  Paddles plugged in at power-on work.
- \[x\] NRFB, 2026-12-07: the operator confirmed the paddle response fix on CW3 with MORSE 1.5.
- [x] NRFB held-dah bench test at a 144.048 MHz dial setting and 15 WPM on system 02AFBC0C with MORSE 1.10.
  The SDR captured 264 consecutive marks with 320 ms median spacing and no long gaps. The radio keyed 293
  elements over the full hold, handled ten ramp delays past the old cutoff and logged zero PLL or timing faults.
- [x] NRFB prototype bench test, 2026-12-17. With a dummy load, system AA609CDB and local MORSE 1.12,
  the RTL-SDR recorded 59 consecutive dahs at a dial setting of 144.080 MHz and 44 at 145.650 MHz.
  Both runs at 15 WPM had 320 ms median start spacing and zero logged PLL or timing faults.
- [x] NRFB prototype 8B08067B with local MORSE 1.17, 2026-12-18. At 144.050 MHz, 15 WPM into a
  dummy load, the radio confirmed one fifth attempt. The RTL-SDR counted 235 marks for 235 key-downs
  in the same interval. The radio logged no PLL or timing faults.
- [ ] Repeat on the current firmware with the store app. Check 144.050, 144.080 and 145.650 MHz
  into a dummy load. Compare the transmitted marks and gaps at 15 and 40 WPM with the paddle input.
- [ ] Repeat held dits and dahs with the port on NRF and NRFB. Check QSK receive recovery with a weak CW signal.
- [ ] Compare short taps on both paddles in LOCAL and QSK. Hold a paddle through EXIT and check that
  voice PTT waits for the next press.
- [ ] CW without a permit to transmit: a channel outside the amateur bands, a receive-only channel, an erased
  calibration endpoint (`NO CW: CALIB FF`) or low battery each refuses before a mark and the screen says which.
- [ ] While MORSE owns both paddles, send data over the wired cable and check that CW continues. Leave MORSE and
  retry a fresh wired monitor or CHIRP request. A Bluetooth update request should still close MORSE and ask for
  approval with TX off.
- [ ] CW capacity: hold PTT-A at 5 WPM for a minute (60 s ceiling), stop with the TOT, and EXIT mid-mark: each ends
  in receive with the PA off, and EXIT gives the paddles back without a voice PTT
- [ ] RF timings: `prepare` then `key` on a bench radio shows the CW build's 4 ms ramp down, 1 ms dead time and 5 ms
  settle (the requested 10 ms gap; the host test uses a stub clock), and the PA is off; the display and link are not
  deferred because the real-time session is refused (DECISIONS 9.2), so this box only confirms the PA and receive timing
- [ ] PERF: measure the timer's rate at level 1 on a radio (SYSTEM_Ms against a stopwatch; the arithmetic is
  2.5 MHz, bcast.c measures its own), set `PERF_FAST_MEASURED`, then level 1 makes the app's timing faster and level 0
  puts it back; with the level on, it is refused while BT SERIAL is connected, while CHIRP programs, while an update
  runs and while the wire samples; leaving the app, a call, programming taking the radio all restore the clock
  as voice again; the power switch still turns the radio off with the app open
- [ ] DODGE: keys are fast enough to play; MENU plays again
- [ ] REFLEX: green comes at random; the time looks right

- \[x\] POWER TEST (`tests/powertest_app.c`): 1 LATCH, 2 SWITCH, 3 HANG (2026-12-01: POWER STAYED ON, OFF BY SWITCH, STOPPED AT 4.0 S)
- \[x\] POWER TEST: 5 STAY ON: the radio keeps running with the switch off (2026-12-01)
- [ ] POWER TEST: 5 STAY ON: it goes on when it is switched on again; left alone, it is off after 60 s
- [ ] POWER TEST: after it the radio's name, channels and settings are as before
- [ ] Battery empty (6.0 V or less, half a minute): EMPTY: KEY = 5 MIN and beeps; a key: on for five minutes more
- [ ] No key: half a minute later it is dark and silent; a key or PTT shows BATTERY EMPTY and the voltage for five seconds
- [ ] Dark: the power switch turns it off; switched on again with the battery still empty: a minute, then dark again
- [ ] Dark, charger in: it starts by itself some time later (6.40 V for ten seconds); ABOUT does not say RESTARTED; settings as before
- [ ] It never says EMPTY on a battery that is not: transmitting at high power with the battery low, a day's use
- [ ] The voltage it shows against a meter; what it draws while it is dark; the pack's voltage after a night of it
- [ ] POWER TEST: 4 RUNDOWN keeps the lowest voltage and the time, also asleep and over a power-off
- [x] Squelch tail (1.0.29): when a station stops, no more than a tick of noise is heard, on a quiet channel and where the noise is over the squelch's level (squelch 1 or 2) (Sean, NRF, 2026-12-28: much less noise)
- [ ] The same with a weak, noisy station and one that fades (driving): its voice is not chopped; a loud voice is not either
- [x] PTT LATCH on (MENU, TRANSMIT; into a dummy load): a tap of PTT-A or PTT-B transmits on, TX ON: PTT ENDS IT; the next press ends it; held longer it works as ever; without a TX TIMEOUT it ends after three minutes (Sean, NRF, 2026-12-28: the latch works; the three minutes not tried)
- [ ] A scan over channels with MODULATION P25 or DMR (issue 278, wire needed): it stops on a call and plays it, goes on after it, and plays the next one
- [ ] Wire rate and battery reading (system update, wire needed): P25 listening for a minute plays the voice without gaps; the battery still reads right during and after
- [x] DMR, D-STAR and YSF (wire, 1 kOhm): calls decode and the voice is good (2026-12-28, issue 284: NRFB V0.05, 1.0.28)
- [x] P25 (wire): works (2026-12-28, issue 284: NRFB V0.05)
- [ ] P25 1.6 (wire needed): a real P25 call plays without gaps, with BLUETOOTH ON and OFF; the same with MODULATION P25 (a replayed signal inside the radio was counted, not listened to)
- [ ] P25-P2 0.1 (wire needed, a site with Phase 2 calls on VHF or UHF): tuned to the control channel, MENU says WAITING FOR A CALL within some 6 seconds; a call's voice is clear and its talkgroup right; encrypted ones are passed over
- [ ] P25 2.1 (wire needed, a VHF or UHF trunked system): 3 FOLLOW CALLS goes past encrypted calls (ENC counts them); 5 holds the talkgroup on the air, 5 again lets it go; 6 leaves it and does not come back
- [ ] P25 1.6: 3 FOLLOW CALLS: a call is taken at once and plays without a gap each second; back on the control channel a second after it; EXIT and the keys answer meanwhile
- [ ] DMR 1.6 (wire needed): a real DMR call shows the color code and caller, and the voice plays without gaps, with BLUETOOTH ON and OFF
- [ ] NXDN 1.6 (wire needed): MODULATION NXDN48 plays a real call (1.5 made no voice as a mode), without gaps, with BLUETOOTH ON and OFF; quiet after the call
- [ ] NXDN 1.6: a conventional repeater or a radio talking directly is heard (1.5 played only trunked traffic channels)
- [ ] NXDN 1.6: 3 follows a call at once and without a gap each second; an encrypted call is silent after its first third of a second
- [ ] NXDN 1.6: MODULATION NXDN96 on a real 12.5 kHz NXDN signal (tested only with frames made on a PC)
- [ ] DMR 1.6 on a weak signal: a conversation can be followed; the voice is not muffled and does not gargle (new error correction and voice synthesis); quiet and loud callers are about as loud. The same for NXDN and P25 (they share the synthesis)
- [ ] DMR 1.6: after a call the screen says VOICE GOOD, FAIR or WEAK; the number goes down where the signal is stronger, and GOOD is easy to understand
- [ ] P25 1.6 on a weak call: the voice goes on through fades and can be understood (its words are now read by how sure each symbol is)
- [ ] NXDN 1.6 on a weak call, NXDN48 and NXDN96: the voice goes on without cutting out (the receive filter, the call's header and its signalling are now read by how sure each symbol is)
- [ ] DMR 1.6: a weak call plays without cutting out, and goes quiet within a second of its end (muted by the voice's own errors now, not only the EMB)
- [ ] DMR, P25 and NXDN 1.6 on the speaker: the voice is about as loud at the start of a call as later, and a loud word does not turn down the ones after it
- [ ] DMR 1.6 on a channel that is on the air without anyone talking (a weak one too): silence, no jumble
- [x] DMR 1.6, MENU, the cable out: no hiss between calls (one NRF radio, 2026-12-27)
- [ ] The same in NXDN and P25
- [ ] DMR, NXDN and P25, the cable out: a call turns the speaker on, the voice is heard from its start, the speaker goes off after it
- [ ] DMR 1.6: after a call its slot shows `TG ... FROM ...` and `... SEC AGO`; it counts on in minutes; UP / DOWN clears it
- [ ] DMR 1.6: the voice after the clean-up (consonants lifted, stray high tones and sudden loud sounds held down) on the speaker
- [ ] MODULATION DMR or P25 with BLUETOOTH OFF: the radio does not restart (issue 186); an hour asleep, then a call still plays
- [ ] Listen to an FM channel, MODULATION DMR (or P25, NXDN) for a while, back to FM: it sounds the same as before
- [ ] BLUETOOTH switched off and on while MODULATION P25 runs: the voice goes on, the phone connects again
- [ ] The battery with MODULATION P25 or DMR on for an hour, BLUETOOTH OFF: the clock is the fast one meanwhile

## 6. Computer and phone

- [ ] Web remote by cable: the real picture with colors, keys, long press
- [ ] Web remote by Bluetooth
- [ ] Web remote by cable: the screen follows at once; the radio stays quick (games, scan, menu) while it is watched
- [ ] Web remote by Bluetooth: the same
- [ ] Web remote: press a key many times fast: every press counts
- [ ] **PTT-B does not key by itself** while you spam keys in the remote, during an update, or with the cable just plugged in (use a dummy load)
- [ ] PTT-A and PTT-B still key at once, with and without the cable, on the main screen, in SPECTRUM and in WATERFALL
- [ ] PTT-A and PTT-B let go: transmit ends at once
- [ ] TASK MANAGER, APPS: each app shows its version and size
- [ ] Radio tab by cable: every setting shows the value the radio has; change a few of each kind, look in the menu, switch off and on
- [ ] Radio tab by Bluetooth: the same
- [ ] Radio tab: change RX tone while on a channel: it does; CH NAME and SCAN ADD are listed, and work
- [ ] Radio tab: change the squelch and frequency while dual watch is on: the right side changes
- [ ] Radio tab: change something while the radio sleeps: it wakes and takes it
- [ ] Radio tab: APRS and FM settings show up in the apps; a call sign set in the app shows on the page
- [ ] Radio tab: reading all settings doesn't make receive audio stutter badly
- [ ] Radio tab: a radio with a build from before it: the page says to update the system
- [ ] Radio tab: while scanning, in an app or in the menu it says why it can't; delete APRS and its settings are gone
- [ ] Radio tab: read, upload and remove the power-on picture (cable, then Bluetooth); it shows at power-on; pull the cable in the middle, then upload again
- [ ] Update all from v1.0.26 with an app that has saved settings and an update: the system restarts first, MENU again sends the app, its settings are still there
- [ ] The site on a phone and on a computer: the Remote, Apps, Channels and Radio tabs; Radio's pages, their back arrow and the phone's back button
- [ ] Radio tab with a radio connected: the card shows the version and battery; each settings group opens, a change reaches the radio, the search finds a setting
- [ ] Radio tab, Firmware: an update to a released and to an unreleased version; Features sends its change
- [ ] Apps and Remote after the new layout: install, delete and update an app; keys, live screen and full screen
- [ ] The site on a phone: the bar at the bottom, the apps list, the remote's screen and keys in one view, the Radio settings
- [ ] On an Android phone by Bluetooth: connect, keys, hold a key, install an app
- [ ] CHIRP read and write by cable, then by Bluetooth
- [ ] Power-on picture from the flash page (the older way, cable only): send, read back, remove
- [ ] Flash stock V0.27 from the page, and your own `.ufw`
- [ ] BT SCAN, BT BEACON, BT INFO after the move to modules
- [ ] Pairing with a phone
- [ ] Rescue mode: ABOUT, `*`: the PC sees the USB device
- [ ] AUDIO LINK (wire needed for analog): Remote page by Bluetooth, Listen: an open squelch on the main screen plays on the phone; closed is silent
- [ ] AUDIO LINK: MODULATION RX-P25 or NXDN48: only the decoded voice plays on the phone, no hiss between calls
- [ ] AUDIO LINK: the app's TO PHONE row turns it on and off; EXIT keeps it sending; open SPECTRUM or another app: no clicks, the app still works
- [ ] App cache: open 6 installed apps in turn, then again: the second time each opens at once (no copy); power off and on: still at once
- [ ] App cache: BITCHAT in the background, then open 8 other apps one after another: BITCHAT still gets messages
- [ ] App cache: an app installed before 1.0.19 still opens (or asks for an update); update it from the Apps page: it opens
- [ ] App cache: a system patch while apps are cached in the big slot: they still open after it
- [ ] AUDIO LINK by cable with the DMR app decoding: the voice plays without gaps (before 1.0.20 about a quarter of it came through)
- [ ] DMR app with BLUETOOTH OFF: a call plays on the speaker and the radio doesn't restart; the same with NXDN and P25
- [ ] AUDIO LINK by cable: Listen plays too; the remote's screen still follows while it sends

## 7. Off by default, or another radio

- [ ] FIND HUB: the key from the Radio tab goes in with the app open (cable); without it open the page says so
- [ ] FIND HUB: typing a key on the radio; the key is still there after off and on, and after changing settings many times
- [ ] FIND HUB: the radio shows on a BLE scanner app 5 s a minute, with the app closed, asleep too; nothing hangs when Bluetooth goes on and off for hours
- [ ] FIND HUB: receive, dual watch, FM RADIO and the other Bluetooth apps work as before while it is on
- [ ] FIND HUB: a place shows up in GoogleFindMyTools
- [ ] FIND HUB: how much sooner the battery is empty with it on
- [ ] TEXT, between two of ours: a message arrives and shows as delivered; a long one (two parts); SYNC, OK and BAD count. Two NRFB radios with 1.0.26 (2026-12-25): with TEXT open on both, a message arrives and shows as delivered, after both were switched off and on (before that: not delivered, cause not known); the rest not tried
- [ ] TEXT 5RM with a radio that has jakegarrett13-afk's mod, both ways
- [ ] TEXT K5 with a UV-K5 that has UV_K5_playground, both ways
- [ ] TEXT: ready messages, reading, no answer (8 tries, then `!`), EXIT stops it, PTT talks in it, the receiver is as before after EXIT
- [ ] Radio name: after the update the radio has one (MENU, SYSTEM, RADIO NAME), another on a second radio; the same after switching off and on
- [ ] Radio name: changed on the radio and on the web page's Radio tab; kept after switching off; channels, settings and DTMF codes are as before
- [ ] Radio name: BT SERIAL, BT CHIRP and BT BEACON show up under it on a phone
- [ ] TEXT: messages start with the name; 3 leaves it out; TEXT still opens after the update (its place in the flash moved)
- [ ] TEXT 1.4: the list is still there after EXIT and opening it again, and after switching the radio off and on; 0 clears it for good; deleting the app deletes it
- [ ] AES TEXT: installs from the Apps page, under Digital; an older AES TEXT is replaced
- [ ] AES TEXT, into dummy loads only: it opens (the AES block passes its test), two radios with the same password read each other, another password shows nothing
- [ ] AES TEXT, dummy loads: 3 changes the speed on both; which of 150 to 4800 baud get through, and which are the most reliable
- [ ] AES TEXT, dummy load and a meter: LOW and HIGH power
- [ ] AES TEXT, dummy loads: with CARRIER 500 the first message is heard; with none, is it?
- [ ] AES TEXT, dummy loads: three radios: both others answer, names show; 4 gets what a radio missed
- [ ] AES TEXT, dummy loads: two servers joined on one radio, messages from both and from several channels arrive; unread numbers, `*`, the line that says where
- [ ] AES TEXT: the servers are there after switching off and on; leaving one takes it away for good
- [ ] Make an app (web page): HELLO as it is, over the cable: it is in APPS after the restart and works; installed again with a change it replaces the old one
- [ ] Make an app: over Bluetooth; DICE and WATCH; deleted on the Apps page and in the menu; every other app still opens
- [ ] Make an app: an app with an endless loop in `tick`: the radio restarts, the app can be deleted
- [ ] Apps from other people: add a GitHub repository, install one app and then another, both open; Sync after a version was raised, Update
- [ ] Apps from other people: Update for several at once, one MENU press; Delete; a wrong link says what is wrong
- [ ] Extra apps: one installs from the Apps page and opens; EXIT leaves each and the radio receives as before
- [ ] GLASS: a strong station shows in its place; 1-7 change the band, MENU tunes to the peak
- [ ] LEVEL: readings 1 to 4 kept, the difference in dB makes sense with two antennas
- [ ] SAT: a real pass heard from rise to set; the Doppler shown goes from + to -
- [ ] MDC ID: a radio that sends MDC1200 is shown with its number (HEARD goes up without GOOD: bit order or tone is wrong, say so)
- \[x\] TRUNK (the old P25 app, now RX-P25) opened and searched; no 800 MHz signal gets to the chip: every channel reads -132 dBm, the noise at 451 MHz -101 (2026-12-01). Its decoder read a live control channel from an SDR recording
- \[x\] RX PATH (`tests/rxpath_app.c`, made on the page): which path, tuning and gain shows the most DB on a channel that is always there (one NRF radio: tuned to a third, about +2.5 dB on one control channel and +1.2 dB on another, gone 25 kHz away; far from the 14 dB TRUNK needs)
- [ ] RX PATH again with real 20 ms waits (those in the run above were about 3 ms: `SYSTEM_DelayUs` is several times too short at 120 MHz): the same result
- \[x\] RX REG 1.1 (`tests/rxreg_app.c`, made on the page): tuned straight to a channel that is always there above 800 MHz (one NRF radio: +2.6 to +3.8 dB on one control channel with the UHF front end, +3.6 to +4.8 with the narrow filter, less 5 kHz off, 0 with the VHF one; no other setting beats BASE by more than 0.1 dB; EXIT gives back normal receive)
- \[x\] CPU RX 1.1 (`tests/cpurx_app.c`, made on the page): tunes a broadcast station by hand to the FM code's own level; how low the VCO goes (one NRF radio: about 3830 MHz, up to 4400 or more, so straight to 800 MHz is out of reach with N 1; the 5th and 7th harmonics show no more at 869 to 894 MHz than beside it; the 9th shows the broadcast stations)
- \[x\] CPU RX 1.2 (one NRF radio): the VCO goes up to about 4675 MHz; N 4 with the 3rd harmonic locks up to 874 MHz and shows no phone masts at 870 to 874; nothing of a weather station with N 6; no 6 MHz wide television at 482 to 547 or 192 to 217; single peaks in the 500 and 800 MHz bands come back in a second run, but are wider than a 3rd harmonic's signal could be when tuned 300 kHz off
- \[x\] CPU OOK 1.1 (`tests/cpuook_app.c`, made on the page): N stays near 0 with no remote (one NRF radio: yes on the 3rd harmonic; the 5th harmonic and 162.4 to 163.6 MHz straight count pulses with none there, and a hiss learnt on one way spoils the next); a 315 MHz remote held next to the radio shows pulses (no: two minutes on the 3rd harmonic, both sides, 0 and 1 pulses and the same level)
- [ ] `tools/cable_bridge.py`: the radio on a laptop's cable, `radiomon.py` and an app's installation from another PC
- [ ] FM RADIO on a strong and a weak station, 10 minutes with no call: it never leaves by itself (the BK4819 now listens all the time, FM's noise may look like a call); a short call is heard, also on the other side with dual watch
- [ ] PC INSTALL on APPS+SYS: a system update by cable without MENU; deleting still asks
- [ ] PC INSTALL (power on with `=` held, MENU → SYSTEM): set to APPS with the radio's keys it stays over power-off; the cable then puts an app in the external flash without MENU; a system update and deleting still ask
- [ ] FM RADIO 2.5 in a build with `ENABLE_APP_FMTX=1` (issue 259): 0 switches to transmit and back; the frequency is drawn in the font, three times its size
- [ ] Apps page, a radio whose system has FM broadcast transmit on: updating FM RADIO keeps transmit (it is built in the browser); switching it on or off in Radio options sends the right FM RADIO too
- [ ] HEARD 1.1 after more than seven channels or frequencies: UP and DOWN scroll on to the older ones (when, not how long), MENU goes there (issue 260)
- [ ] Key help: held 4 says SIG METER (issue 261)
- [ ] The apps that read the receive wire (DMR, P25, NXDN, YSF, D-STAR, DPMR, M17, SSTV, and PAGER with key 3) on a radio without the wire: about a second after opening, the title says NO WIRE?; on a radio with it, it does not
- [ ] The same: no sound from the speaker while it looks, and a call is heard as before afterwards (MENU pressed at once after opening too)
- [ ] WIRE TEST 0.3 (`tests/wiretone_app.c`), a radio with the wire, squelch closed: nothing is heard, and it says TONE HEARD.
      (Run over the cable on one NRF radio, 2026-12-27: TONE 128, 57 at 6000 Hz, QUIET 0.0, receiving again after EXIT. Still to do: listen that it is silent.)
- [ ] WIRE TEST 0.3, a radio without the wire: it says NO TONE, and the TONE numbers stay near the QUIET ones
      (Run over the cable on a second NRF radio, 2026-12-27: NO TONE, 0.0 for every tone; its pin rests at 1023, 470 with the wire.)
- \[x\] PIN LOOK 1.2 (`tests/pinlook_app.c`): MENU, cable out, quiet, then talk: PC6 does not move while PA1 does (one NRF radio: PC6 512 throughout, PA1 0 then 457)
- \[x\] FLAT AUDIO 1.1 (`tests/flataudio_app.c`): keys 1 2 3 switch the receive filters off, 4 the audio's kind; recorded through a K1-to-TRRS cable, the noise gets wider (one NRF radio)
- \[x\] P25 CPU (`tests/p25cpu_app.c`, `python tests/p25cpu_make.py`, `python tests/p25cpu.py send`): a P25 recording sent over the cable decodes as on the PC; with the float unit about 20 % of the CPU (one NRF radio)
- \[x\] P25 LIVE 1.1 (`tests/p25live_app.c`, `python tests/p25live.py`): with the receive-audio wire to PC6, blocks at 24 000 a second reach the PC: quiet is flat, receiver noise is strong and reaches below 300 Hz (one NRF radio)
- [ ] P25 LIVE `live`: a strong P25 signal decodes on the radio from the wire (tried only on a weak 800 MHz one: nothing, and 14 % of the samples missed)
- [ ] The PC6 guard: after the system update the radio starts and works as before; with the wire, the speaker sounds the same
- [ ] The wire sampler (`WIRE_Start`, Timer 1): RX-P25 decodes for minutes with MISSED near 0; the keys, the screen and the battery reading go on; EXIT, then the radio as before
- [ ] RX-P25 (the wire and a system with `WIRE_Start`): MENU on a P25 control channel in VHF or UHF: NAC, SITE and MSGS count; 2 sweeps and finds it
- [ ] RX-P25: 3 follows a call to its voice channel, shows its talkgroup, comes back when it ends; ENC on an encrypted one
- [ ] RX-P25: `!app p` streams voice frames to the PC during a call
- [ ] RX-P25 1.1: the voice of a clear call on the speaker, no PC; the volume knob sets it; the raw buzz quiet under it; `!app s` gives voice, us, max
- [ ] Sound from an app (`FMRX_PcmStart`): stops when the app ends; FM RADIO and the key beeps as before
- [ ] NXDN48 1.0: MENU on an NXDN control channel shows its site; 1 scans the memory channels; 3 follows a call
- [ ] NXDN48: the voice of a clear call on the speaker, no PC; `!app s` gives voice, us, max (each frame under 20 000 us)
- [ ] MODULATION set to NXDN48 (1.0.11): the main screen shows NXDN48 in the tags; a call on that frequency is heard decoded; the raw buzz stays quiet
- [ ] The same with RX-P25 on a P25 frequency
- [ ] With a mode set: opening an app and leaving it, changing the frequency, sending, switching off and on: the mode comes back by itself, the radio as before
- [ ] MODULATION back to FM: the radio sounds as before (squelch, volume, the filters)
- [ ] Channel settings follow the channel: set MODULATION (e.g. NXDN48), STEP and SQUELCH on a channel, CH SAVE; another channel and back brings them; the VFO keeps its own (VFO on P25, a channel on FM: VFO/MR switches the mode)
- [ ] A channel saved with a digital voice mode while DUAL WATCH is on: the DW tag stays, and the mode plays
- [ ] Channels from CHIRP or stock (no settings of ours): AUTO, no mode, the side's step and squelch; CHIRP still reads and writes them
- [ ] VFO/MR to channels and back: the VFO is where it was tuned, not the channel's frequency (both sides; also after power-on in channel mode)
- [ ] Typing 462.5625 (4625625, MENU) and 446.00625 (44600625) tunes there; 146520 and a pause still works as before
- [ ] POWER: HIGH, LOW, OFF; OFF refuses PTT on that channel, is kept with the channel, and CHIRP reads it as duplex off; the POWER key only switches HIGH/LOW
- [ ] Two radios with BLUETOOTH ON: each shows under its own name on a phone (BT SERIAL open), and each pairs on its own; a phone paired before needs to forget the radio and pair again once
- [ ] Web page installed as an app: Bluetooth stays connected when switching Apps, Remote and Tools
- [ ] BLUETOOTH ON and MODULATION NXDN48 (or RX-P25): the mode starts (before: MODE DID NOT START); a phone on BT SERIAL meanwhile still works
- [ ] APRS or TEXT as a mode with DUAL WATCH on: the DW tag goes, the bottom line says DW PAUSED, and the mode works
- [ ] When a mode can't run, the bottom line says why once (MODE OFF: SCANNING, UPDATE WAITING, MODE APP NOT THERE, ...)
- [ ] RX-P25 1.3 / NXDN48 1.2 as a mode: a call shows `TG ... FROM ...` (or `GRP ...`) on the main screen's bottom once, not on every frame; an encrypted one says ENCRYPTED in yellow
- [ ] NXDN48 1.3: a 10 s call gives far more voice frames than 1.2 did (Sean saw 28 of about 500); `!app s` after it: lich and sacch mostly good, few bad. Between calls the speaker stays quiet (fewer false frames from noise)
- [ ] System 1.0.16 with NXDN 1.4 (was NXDN48): MODULATION lists NXDN48 and NXDN96; each runs as the mode and its name shows on the main screen; a channel saved with NXDN96 comes back as NXDN96, and so does the VFO after a restart
- [ ] NXDN 1.4 as an app: MENU listens until MENU again, the counts change while it listens; UP / DOWN tune (the frequency on the top line), listening goes on there
- [ ] 1.0.18: more than 32 apps installed (small ones), all in the menu after a restart
- [ ] 1.0.18: an app numbered over 39 (installed after 30-39 were taken) on a BUTTON MAP key, kept after power-off
- [ ] 1.0.18: BITCHAT going on in the background stays on while SNAKE, SUB-GHZ or another installed app is open (BITCHAT installed again after the system update: it moves to the big slot)
- [ ] 1.0.18: with APRS installed, the Remote page lists the APRS settings (call sign, SSID, icon, beacon, position) and changes them; without it, none
- [ ] 1.0.18: an update over Bluetooth carries on when the link drops for a moment (walk away and back while it sends)
- [ ] Apps moved to the apps repo (1.0.18): after the system update, MENU -> APPS has only WEATHER and HEARD (and FM RADIO); the Apps page offers SPECTRUM, SIGNAL METER and the other 18 to install, and no install or delete for WEATHER, HEARD, SYSTEM INFO; installed SPECTRUM opens from F+5; APRS on MODULATION; TIMER keeps counting after EXIT; BT CHIRP with CHIRP
- [ ] TX POWER follows the channel: on a channel set OFF, go to another channel and back: still OFF (no transmit); LOW the same; set HIGH again: it transmits on its receive frequency
- [ ] Squelch follows the channel: on a channel, change SQUELCH (menu or the SQL keys); another channel keeps its own; back on the first, it has the new one; VFO/MR back to the VFO brings the VFO's own. The same for STEP and MODULATION
- [ ] P25 1.4 (was RX-P25): UP / DOWN tune while it listens (MENU) or stands still
- [ ] After installing NXDN and P25: delete the old NXDN48 and RX-P25 apps; MODULATION then lists only the new names
- [ ] MODULATION set to APRS on the APRS frequency: the packet sound is off; a station heard shows on the bottom with distance and direction (your position set) or what it sent
- [ ] APRS mode: a message to you shows `MSG FROM ...` with the envelope, is acknowledged on the air, and is unread in the APRS app
- [ ] APRS mode with BEACON set: the beacon goes out on time, with no CTCSS tone or PTT ID on it, and waits while someone else is on the channel
- [ ] APRS mode: open the APRS app: the stations heard meanwhile are on its list; leave it: the mode comes back
- [ ] FSK LOOK (`tests/fsklook_app.c`, driven over the cable): the level on a busy and an empty frequency differ; sync words found on a known 1200 bit/s FSK signal, none on an empty one
- [ ] CPU LAB 1.1 (`tests/cpulab_app.c`, made on the page, driven by `python tests/cpulab.py COM4 map out.json`): the sweep runs from 66 to 1160 MHz; what stands out, with the antenna on and off
- [ ] P25 FM (`p25fm` in UV-5R-Mini-Apps, needs a system with `FMRX_Tap`): it starts, the sound of the FM receiver is there, the keys still answer, EXIT gives back the radio and the key beeps
- [ ] P25 FM on a P25 signal in the FM band (a test transmitter): FRAMES counts; on a control channel above 108 MHz: whether FRAMES ever counts
- [ ] TONECALL: 1750 Hz opens a repeater that wants it (into a dummy load first); refused outside the TX lock
- [ ] CALC, METRONOME, MINES: played with; the metronome is steady
- [ ] Apps page: a 1.0.3 radio is offered 1.0.4; "Update everything" puts it in and the radio starts; then BITCHAT installs (or says what to delete)
- [ ] **The crystal fix (after 1.0.5), first of all:** BT SERIAL shows on this PC's scanner, which never heard the radio; nRF Connect shows its service 6E400001 and stays connected for a minute
- [ ] **The link fix (after the crystal fix):** BT SERIAL with a phone and with Windows: connected for five minutes; after disconnecting, it can be found again without EXIT
- [ ] The link fix: BT SERIAL, 9 REMOTE: the web remote by Bluetooth shows the screen and presses keys; the radio doesn't hang
- [ ] The crystal fix: FM RADIO: a weak station sounds the same or better, and RDS
- [ ] The crystal fix: pairing (press 5) with a phone and with Windows
- [ ] Paired-only builds (the default): BT SERIAL from an unpaired PC is refused ("insufficient authentication"); after 5 and pairing, with the code typed on the PC, it links and installs an app
- [ ] Apps page on a radio flashed elsewhere (a release): "Update everything" says it is building the system the radio runs and sends about 30 KB, not the full cable flash; the radio restarts on the newer system
- [ ] Apps page from a second browser, on a radio the first one flashed with switches off their defaults: the log says the switches it read from the build name, and it sends a small patch, not the whole system
- [ ] A build name carrying a compiler id the site does not publish (`v1.0.21-web-<other>`): the page names the missing id instead of building; with that compiler kept (`mksite.py --toolchain-keep <dir>`) the same radio is rebuilt and patched
- [ ] SLEEP NOW and waking with BT SERIAL's link, with BITCHAT and with BLUETOOTH on: no restart (1.0.5 and before restarted)
- [ ] MENU, BLUETOOTH, BLUETOOTH ON: the phone finds the radio by name, asks for the code the radio's main screen shows, and the remote works
- [ ] The radio off and on: Bluetooth is on again and the page connects without pairing
- [ ] After two minutes: a BLE scanner shows no name, and another address a quarter of an hour later; the paired phone still connects
- [ ] A phone that isn't paired: no remote, and it is dropped after 20 s
- [ ] BLUETOOTH ON and BITCHAT in the background together: both work for half an hour
- [ ] BLUETOOTH ON: how much sooner the battery is empty
- [ ] The page installed on an Android phone: it asks, opens on the remote control, starts without a network
- [ ] Installed app: radio off, or walk away and come back: it connects again by itself; screen of the phone off for ten minutes, then back
- [ ] Remote page refreshed while connected by cable: it connects again by itself; after Disconnect it does not; the cable pulled and put back: it connects again
- [ ] Remote page refreshed while connected by Bluetooth: it connects again by itself, or says that this browser cannot (say which browser)
- [ ] The letters on the remote's keys match what the radio types
- [ ] Charger plugged in on the main screen, radio quiet: within ten seconds the battery in the top bar has a bolt; pulled: it goes
- [ ] The same with the screen dark, with percent or volts shown (green), with Bluetooth on, with the battery nearly full, with another charger
- [ ] Charger in while a station is heard, while an app is open, or before switching on: the bolt comes in three to ten minutes (or not: say so)
- [ ] No bolt without a charger in a day's use: after transmitting, FM radio, flashlight, scanning, sleep
- \[x\] SLEEP NOW, then the charger in: the screen comes on (2026-11-30)
- [ ] It comes on within half a second (a second while it listens), with the bolt; it sleeps again by itself; pulled: it stays asleep, the bolt is gone at the next wake
- [ ] CHG SLEEP OFF (SYSTEM) and SLEEP 1 MIN, charger in: still awake after two minutes; pulled: asleep a minute later (15 s if the charger had woken it)
- [ ] The same with the charger pulled while an app is open: it still goes to sleep later
- [ ] CHG SLEEP is kept over power-off; with it OFF, SLEEP NOW still sleeps while charging
- [ ] Charging with the bolt, then an update (a restart) with the charger left in: the bolt is there again after ten seconds
- [ ] Asleep for a night without a charger: the screen does not come on by itself
- [ ] Screen dark but not asleep, charger in: the light comes on within ten seconds
- [ ] On an iPhone's home screen: opens on the remote control and says that Safari can't reach the radio
- [ ] Top bar: Bluetooth's sign, blue with a link, grey while waiting, gone when off; on the main screen and in apps; F still shows instead while on
- [ ] BT SERIAL, remote control linked, EXIT: the link stays and the remote works on every screen; it opens FM RADIO and comes back after it; five minutes after the PC goes, Bluetooth is off
- [ ] BITCHAT 3.1 (C++): installs over 3.0; public chat, private chat and the background work as before
- [ ] Make an app: COIN (several files) and BALL (C++) build, install, open and close on the radio
- [ ] BITCHAT 3.0: installs on the new system; opens in a second or two; the public chat works as before, with a phone
- [ ] BITCHAT 3.0: 2, MENU on the phone's name, write: the phone shows it as a private message; the radio's line ends in + and then ++ (say iPhone or Android)
- [ ] BITCHAT 3.0: a private message from the phone: shown with *, a higher beep; the phone shows delivered, and read once the chat is on the screen
- [ ] BITCHAT 3.0: 2 in the private chat: THEIRS and OURS are what the phone shows as fingerprints
- [ ] BITCHAT 3.0: the phone app closed for good and opened again: the next private message still arrives, either way
- [ ] BITCHAT 3.0: a private message in the background: envelope, beep; read only after the app is opened
- [ ] BITCHAT 3.0: two radios: a private chat, each reads the other; a third one between them shows nothing of it
- [ ] BITCHAT 3.0: the links hold while keys are agreed on (about a second), nothing restarts
- [ ] BITCHAT 2.5: EXIT, then a message: screen on, three green blinks, a beep, the envelope; opening BITCHAT shows the message and the envelope goes
- [ ] BITCHAT 2.5 in the background: receive, transmit, scan, dual watch and games as before; FM RADIO, BLE SCAN and BT SERIAL work, and it links again after them
- [ ] BITCHAT 2.5: AES TEXT or SUB-GHZ open meanwhile: both work, BITCHAT starts anew after them; 9, EXIT: it ends
- [ ] BITCHAT 2.5: how much sooner the battery is empty with it in the background
- [ ] TEXT 1.2, two radios: the other on its main screen: a message opens TEXT there and arrives; asleep, with dual watch on the other side, with a CTCSS tone; it closes by itself when nothing comes; 4 turns it off. Two NRFB radios with 1.0.26 (2026-12-25): TEXT did not open. The five tones were heard, but the other radio showed nothing, `DTMF C` or `DTMF 9`
- [x] TEXT 2.0, MODULATION on TEXT, the app closed: a message shows on the main screen and is in TEXT's list (two NRFB radios with 1.0.26, the same code installed as TEXT2, 2026-12-25)
- [ ] TEXT 2.0 as a mode, on an NRF radio: the same
- [x] TEXT 2.0 as a mode: the sender's message shows as delivered (two NRFB radios with 1.0.26, RX TONE off, TX TONE 67.0, the same code installed as TEXT2, 2026-12-25)
- [ ] TEXT 2.0 as a mode, used for some days: no message arrives that the sender shows as not delivered. It happened on 2026-12-25 until both radios were switched off and on. If it happens again, note what was done before and the bottom line of the receiving radio, then switch off
- [ ] TEXT 2.0 as a mode: a long message (two parts); three messages before TEXT is opened are all in the list, and still there after EXIT and switching the radio off and on
- [ ] TEXT 2.0 as a mode, a reply that can't be sent (TX LOCK on a band it refuses): the bottom line says why after the message
- [ ] TEXT 2.0 as a mode, asleep (SLEEP 1 MIN): a message comes in with RX TONE off and with RX TONE set. With RX TONE set the packets are not heard
- [ ] TEXT 2.0 as a mode: voice both ways as on FM; after PTT or a scan messages come in again; with DUAL WATCH on, the bottom line says `DW PAUSED: TEXT`; MODULATION back to FM: the radio as before
- [ ] TEXT 2.0 as a mode: an app installed from the Apps page meanwhile works, and messages come in again after it
- [ ] TEXT 2.0 as a mode: how much sooner the battery is empty
- [ ] AES TEXT 2.1, dummy loads: a message opens AES TEXT on the other radio's main screen; after `*` it arrives
- \[x\] BITCHAT 2.2: a message while the screen is dark: the screen comes on, three fast green blinks (Sean, 2026-11-29)
- [ ] BITCHAT 2.2: a message while the radio sleeps: the screen comes on, three fast green blinks, a beep; a key then works at once
- [ ] BITCHAT 2.3: each person's messages in a colour of their own, on every line of them; what the radio says is grey
- [ ] BITCHAT 2.2: the phone's name stays (not ?199C) after ten minutes linked
- [ ] BITCHAT 2.0: installs after the page says what to delete; opens at once and says LOOKING FOR OTHERS
- [ ] BITCHAT 2.0: one radio and a phone with Bitchat open: they link with nothing to do on either; a message each way; say iPhone or Android, and what the bottom line says
- [ ] BITCHAT 2.0: two radios, no phone: they find each other (how long?), a message each way
- [ ] BITCHAT 2.0: two radios and a phone that only one of them reaches: messages go through
- [ ] BITCHAT 2.0: two phones at once, out of each other's reach: the radio passes messages on
- [ ] BITCHAT 2.0: the radio's name shows on the phone; 3 changes it everywhere; stays linked for five minutes; comes back after going out of reach
- [ ] BITCHAT 2.0: after EXIT the radio receives as before, and BLE SCAN, BT SERIAL and BT BEACON work as before
- \[x\] FM broadcast transmit (`ENABLE_APP_FMTX`), into a dummy load only
- [ ] `ENABLE_DEBUGGING=1` build starts
- \[-\] NRFB radio (stock V0.04): flash from the page with NRFB picked, then the same list from section 1. A user did: it starts, CALIB OK ([issue 1](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/issues/1), 2026-12-03); the rest of the list not reported yet
- [ ] NRFB: the microphone is as loud as on stock V0.04 (the 6-bit gain), and the V0.04-only init registers did not make receive or transmit worse
- [ ] NRFB (test build `nrfb-rxtx`, on Clear, V0.05): receive and transmit set-up as stock V0.04 (REG_4F per band, 47, 43, 52, 51, 25, 24). In SDR Workbench against `nrfb-filters` and against stock on Black: a weak station on 145 and 435 MHz (and one outside the ham bands, such as airband or 400 MHz) is received as well or better; transmit deviation (wide and narrow) is as stock or nearer; a CTCSS tone (88.5 and 131.8 Hz) is sent at the right frequency and a station using it opens the squelch; DCS normal and inverted are both sent and decoded between this radio and a second one; DTMF still decodes; DTMF and call tones transmit (the `REG_24` value for them is unconfirmed); transmit start: with the debug build's register view, `REG_52` reads the tone's value after PTT with CTCSS and 0 with DCS
- [ ] NRFB (test build `nrfb-filters`, on Clear, V0.05; Clear's filter bytes are all 0, so set 0: `54/44 = 9009`, `55/45 = 31A9`, `75/74 = F50B`): receive on a weak station on 145 and 435 MHz is as in `nrfb-init` or better, no new noise or deafness; check the filter registers in the debug build's register view: the six read as above
- [ ] NRFB (test build `nrfb-init`, on Clear, V0.05): the BK4819 start-up values are stock V0.04's. In SDR Workbench against the build before: a weak station on 145 and 435 MHz is received as well or better, and transmit deviation on the SDR is as before or nearer stock; CW and AM FIX (airband) still work
- [ ] NRFB: back to stock V0.04 from the page
- [ ] Receive (1.0.22): a station that gets much weaker mid-transmission but keeps the squelch open is still heard
- [ ] RF chip `0x4829` (Black or Clear; the key test shows `REG_00`): after this build, APRS receive from another radio hears packets; voice receive on a weak station is no worse than before; TEXT with the messaging fix later. On Green (`0x4819`) nothing changes
- [ ] NRFB V0.05: flash from the page with stock V0.05 picked: it starts, CALIB OK, receive and transmit
- [ ] NRFB V0.05: update mode again (PTT-A + `=`), a second flash works, and back to stock V0.05 from the page
- \[x\] ABOUT shows the stock base on NRF V0.27, NRFB V0.04 and NRFB V0.05, including after an Open to Open update: one radio of each (2026-12-14, this change on upstream `91d9bc2`)

## 8. Menu pages (the flicker when a page changes)

- \[x\] NRF (this radio, 2026-12-06, `fee54e6-web-9269a36c-c5e5edf`): a page change paints over the old one; scrolling one row and five; EXIT back to the main screen; the apps as before
- \[x\] NRFB (samuelson's radio, 2026-12-05, as reported in the pull request)
- [ ] Both kinds, a long menu: hold DOWN at the last row and at the first, and MENU on a page: nothing on the panel is left from the page before

## 9. Flasher, either kind

- [ ] `python tools/uv5r_flasher.py --radio nrf` and `--radio nrfb` on a radio of each kind: the kind is named before anything is sent, and a file of the other kind is refused
- [ ] The same for a `.json` patch: an image that is not MM9PDY's to-stock one is refused for its update mode
- [ ] Flash page, step 1: it asks hardware, then firmware version, then NRF or NRFB, one at a time; changing an earlier
      answer takes back the later ones; a pair that does not go together (V0.04 and NRF) is refused; Flash stays off until
      all three are answered
- [ ] Flash page: V1.0 offers V0.27 and V0.26, V1.7 does not offer V0.26
- [ ] ABOUT names the stock version and hardware: HW V1.7 on a V1.7 radio (NRF and NRFB), HW V1.0 on a V1.0 one,
      without the PTT swap changing it
- [ ] A hardware V1.0 radio that came with V0.27: it flashes and PTT-A and PTT-B are right with the swap on; step 4 says PTT-B + =; the
      Stock choice puts it back (note whether A and B are then reversed)
- [ ] Flash page: V1.0 warns that stock V0.27 leaves PTT-A and PTT-B reversed, and can still be flashed
- [ ] Flash page: V1.0 ticks Swap PTT-A and PTT-B under Features, V1.7 unticks it
- [ ] A hardware V1.0 radio with Swap PTT-A and PTT-B built in: the large PTT keys side A and the small one side B, KEY
      TEST and apps agree, and update mode is still entered with the small PTT + =
- [ ] A hardware V1.0 radio that came with V0.26, with a full flash dump and the rescue wires ready: flash from the page
      with V1.0, V0.26, NRF. It starts, ABOUT says NRF V0.26 HW V1.0, CALIB is OK, the voice and beeps sound right,
      receive works, transmit on an allowed band works, PTT-A and PTT-B are on the right sides
- [ ] On that radio: a second cable flash with PTT-B + =, and a wireless update from a browser that did not build the
      first one (the PTT swap stays)
- [ ] On that radio: the Stock choice downloads the V0.26 file and puts stock V0.26 back; it starts, the voice works

## Zones

Needs a zone table in the radio (MM9PDY's MMZ1 format, written over the programming cable).

- [ ] MENU, SCAN, ZONE: lists ALL and each zone with a channel; A and B keep their own
- [ ] UP, DOWN and the channel scan stay in the zone; a channel typed by number still works
- [ ] Delete some channels from the radio while they still belong to the selected zone. UP, DOWN and scan stay responsive and skip the deleted slots.
- [ ] The small line shows the number and the zone name
- [ ] The zones of both sides are still selected after a restart
- [ ] CHIRP upload and download afterwards: channels and the zone table are as before
- [ ] ZONES app (Apps page, system with the zone table; open it from BUTTON MAP): it lists ALL CHANNELS and each zone, MENU puts the selected side in the zone, V/M lists the zone's channels, EXIT leaves. Switch sides on the main screen and do side B
- [ ] ZONES with the side on a VFO: it says so and changes nothing
- [ ] TEXT 1.9 (Mini mode), dummy loads, on a radio with calibration byte `0xF216` in 0-7 or 9-16 (8 and 17-255 give no trim): update to system 1.0.24 or newer. Both TEXT and AES TEXT 2.8 start at -550 Hz from the channel and retune up to +/-1200 Hz on retries. Immediately after opening the app, before a retry retunes it, read REG_38 and REG_39 using a debug build and remote link (`bk 38`, `bk 39` in `radiomon.py`). REG_39 is the high word and REG_38 the low word, in 10 Hz units. Compare with the same app, mode and offset on a radio with trim byte 8, or calculate the expected frequency: the trim is about (byte - 8) x 0.5 ppm, applied after the app offset. A message arrives both ways with a radio whose trim byte is 8, including on a channel at 435 MHz, where the largest trim is about 1.7 kHz. The AES TEXT 2.8 half is for someone licensed to try it, on dummy loads.
- [ ] TEXT 1.7 and AES TEXT 2.6 on two radios: a message gets its = mark (the other radio answers) when the channel is a little noisy; the microphone stays off while it sends, also on an NRFB radio, and works again after

## CPS (Channels, channels)

- [ ] One connection: connect by cable at the top, then Read radio; with nothing connected the page says to connect there, and a file still opens and edits
- [ ] A browser with Bluetooth and no cable support (Chrome on Android, Bluefy on an iPhone): Read radio and Write are shown
- [ ] While Read or Write runs the remote's polling and Listen are off; after it, also after an error or a cancel, they come back
- [ ] The table: one line a channel (#, name, receive, transmit or offset, tones, power, width, scan, zones); the header stays while only the table scrolls
- [ ] Click, Shift click and Ctrl click select; double click on name, receive or transmit edits that cell; Enter or a double click elsewhere opens the editor beside the table
- [ ] The All filter with all 999 places: the table scrolls without a pause and the page does not grow
- [ ] A cable read: the channel list is the radio's, and Write says the radio already has it, so nothing is written
- [ ] One name changed and written: the page asks first and counts one channel changed; the radio shows the name after a restart
- [ ] A channel deleted and one added, written, then read again: the summary and the second read agree
- [ ] The backup downloaded before the write opens again with File, Open a backup
- [ ] CHIRP's own download afterwards: the channels are as the page has them, and its upload still works
- [ ] Settings, DTMF and VFO: one change each, written, and the radio keeps them after a restart
- [ ] A phone at 375 px: a row shows #, name, receive and a small shift and tone mark; the editor is a sheet over the page; the page does not scroll sideways

## CPS (Bluetooth)

- [x] A write from the web CPS succeeded (Sean, 2026-12-08)
- [x] Test build installed from a phone over Bluetooth; Read radio then works from the main screen, with no app open (Sean, 2026-12-08)
- [x] iPhone with Bluefy: Read radio over Bluetooth gets the channels (johnhcc, NRFB with 1.0.27, 2026-12-26, issue 201)
- [ ] iPhone with Bluefy: a write. The same person saw problems, not yet described
- [ ] Connected by Bluetooth, Read radio: the channels come, and the remote works again afterwards
- [ ] One channel renamed and written over Bluetooth: each block reads back, and the radio shows the name
- [ ] The same with the older system and BT CHIRP open on the radio

## CPS (modes of apps)

- [ ] Connected, Channels, a channel, More: Modulation/Mode lists AUTO, FM, AM, USB and only the modes of apps in the radio
- [ ] A channel set to DMR (or another installed mode) and written: the radio shows that mode on it, and it receives
- [ ] A backup with a mode whose app is not in the radio, opened and written: the page says which, the channel plays FM. The app installed after that: the channel is in the mode, without writing again
- [ ] On a phone: the list shows the mode beside the frequency, and the editor's Modulation/Mode can be chosen

## CPS (TX lock warning)

- [ ] Needs the new system. Read the radio, save a channel that transmits outside what the TX lock allows: the editor says the radio will not transmit there, and why. With TX lock UNLOCKED there is no warning

## CPS (Channels, zones)

- [ ] Read a radio that has zones (MM9PDY's table): the Zones tab lists them with their channel counts, and Write says the radio already has it
- [ ] A zone renamed and a channel ticked into it, written: the page counts a zone changed, and the radio's MENU, SCAN, ZONE shows the new name
- [ ] A zone deleted, written: the radio no longer offers it and its channels are still there
- [ ] A radio whose firmware has none: Write says the firmware has no zones and to update the system
- [ ] Sorting the channel list and writing: each channel keeps its zones
- [ ] A phone at 360 px: the zone list and its channel ticks fit, and the page does not scroll sideways

## Home app (SIMPLE HOME)

- [ ] SIMPLE HOME asks SET AS HOME?; yes: it opens at power-on; other apps come back to it
- [ ] Its MENU: change VOLUME and SQUELCH, SCAN and stop it, LOCK KEYS and * held to unlock
- [ ] V/M in its menu: take a row out and add one; kept after a restart
- [ ] V/M and UP/DOWN on its screen do not blink; the colors follow the THEME app
- [ ] The key lock (* held, or LOCK KEYS): a padlock in the top bar of any app, gone again on unlock
- [ ] EXIT held at power-on gives the normal screen; removing the app does too; HOME APP NORMAL switches it off
- [ ] PTT and receive on the home app, and a signal while it is open
- [ ] The APPS row in its menu opens the radio's APPS section; EXIT out of it comes back to SIMPLE HOME; an app opened from there closes back to it
- [x] = on the home app is the monitor: the squelch opens at once while it is down and closes when it is let go (NRF, Sean, 2026-12-17)
- [x] Typing a frequency in VFO mode on the home app: MHz digits, then decimals, MENU or a pause sets it (tried on a radio, 2026-12-16)

## Scan keys and range

- [ ] A memory scan and a frequency scan stopped on a signal: UP goes on upwards, DOWN downwards (issue 105); the signal stops it again the next time round
- [ ] A frequency scan goes on from where it is through 660 MHz to 840, through 1300 to 18 MHz, both ways, without looping in a part; EXIT comes back

## Scan display and progress

### Compact typography and display-mode ordering

- [ ] Final spacing refinement (`sp21-space`): confirm the added gaps in NAME and NAME + FREQ on an NRF radio, including scanning and receive/hold transitions. Renderer checks cover both name-length configurations; this spacing revision has not been flashed.
- [x] NRF, 2026-12-21: installed `sp21-test` (source `52622ad`, 16-character names enabled); user confirmed the display looks correct. Readback preserved all 249 channels, 166 extended names, settings, VFOs, zones, DTMF, fonts and installed-app inventory.
- [ ] NRF and NRFB: inspect the 9x12 SCANNING heading and 6x6 details/progress in single and dual views; check NAME + FREQ while scanning, receiving and holding.
- [ ] SHOW A/B AS: confirm NAME, CH #, FREQ, NAME + FREQ ordering on the radio and remote Settings; existing choices survive an update and restart. CPS shows Name, CH #, Freq.

[Implementation and validation](docs/SCAN-PRESENTATION.md). NRFB remains build-tested only; the detailed scan/restart checklist above remains open.

### Earlier scan/progress implementation

Matched SDK builds against upstream `216d599` used the same compiler, options and build identifier
for each target. System sizes in bytes exclude installed apps.

| Target | Upstream | This branch | Increase | Free of 311,296 B |
| --- | ---: | ---: | ---: | ---: |
| nrf | 219,684 | 221,060 | +1,376 | 90,236 |
| nrfb-debug | 220,356 | 221,540 | +1,184 | 89,756 |

Ordinary BSS grows by 136 B; RAM2 and other allocated RAM sections are unchanged. Production selection/
progress/cadence tests pass with ASan/UBSan, including zones/fallback, skips/expiry/undo, both directions,
999 slots, VFO and clock wrap. The real renderer passes pixel bounds and full/incremental comparisons
for the three display modes, both sides, single/dual layouts and receive/hold/TX/entry transitions.
Preview screenshots are under `docs/scan-display/`. This upstream-font branch has not been flashed.
A related UI+ version boots on one NRF, but perceived motion and throughput still need hardware review.

Full `make check` passed on Linux. The earlier native macOS run stopped at Clang's ELF section
error in `appdata.c`. No update/core, storage layout, channel ABI or font asset changes.

## Microphone meter (main screen)

- [ ] Holding PTT and speaking: a bar of 12 segments (green, yellow, red) moves at the right of the bottom line, beside "TX 0:42" on the left
- [ ] The bar follows the voice after MIC GAIN: the same speech reads higher at +15 than at -15. Silence is empty and loud speech reaches red. It reads the chip's voice amplitude (REG_64) on a log scale, 6 dB a segment from 8, which is a guess: if it sits low or high, say where
- [ ] The bar is gone when PTT is released, and there is none on receive
- [ ] BLUETOOTH ON with no phone connected: transmitting makes no ticking in the audio on a second radio (the radio stops advertising while you transmit); a connected phone still ticks, and the radio is found again after PTT is released
- [ ] MENU, TRANSMIT, MIC METER OFF: no bar while transmitting, and the quiet pulse in the transmitted audio is gone or not (say which); ON brings the bar back; the setting is still there after a restart; BAT SAVE keeps its value
- [ ] MENU, SYSTEM, MIC GAIN (under VOLUME): -15 to +15 (one chip step, 0.5 dB, each) moves the transmit audio the other station hears (try it on a second radio); 0 is the calibrated gain; the setting is still there after a restart

## Layout 4 (bigger firmware)

- [ ] Full cable update from 1.0.22: the radio starts, settings and channels are as before.
- [ ] Apps installed before the update still open (or the Apps page says which to install again).
- [x] After that, a system update from the Apps page installs (the patch waits in the external flash). NRF, 2026-12-08.
- [x] Power cut during that install (battery out): it carries on at the next power-on. The power switch alone does not stop it. NRF, 2026-12-08.
- [ ] Back to stock from layout 4.
- [ ] The Apps page on a radio still on the old layout shows the cable update notice.

## Theme

The default gray for the side not in use is brighter (issue 72):

- [ ] In daylight the side not in use can be read, and still looks different from the selected side

Optional [UI+ font downloads](assets/fonts/uploadable/README.md), host-checked against the FNT1 browser parser
and C reader; the upload path has not been tried on a radio with these files:

- [ ] Upload UI+ 9x12 for channel names: a 12-character name fits; inspect both sides and the single-VFO view
- [ ] With 16-character names on, a NAME font of another size than 9x12 (for example 4x8 or 6x8) draws the name in its own size and scrolls by its width (looked at on one NRF radio by screenshots over the cable, 2026-12-21; not yet tried from the web editor)
- [ ] Upload UI+ 6x6 for menus and settings: glyphs remain legible within the existing 6x8 cells
- [ ] Both selections survive restart; Use built-in restores each role independently

System with the theme table (the colors of the radio's own screens) and the THEME app from the Apps page. Tried so far
only through the cable monitor and screenshots on one NRF radio (2026-12-11), not by a person holding it.

- [ ] THEME (MENU, APPS): the ten rows and the preview; 1 presets, MENU picks one, 2 applies it: the status bar, the
      main screen, the menu and the help screen all change at once
- [ ] Each of the six presets: nothing unreadable on the main screen, the menu (selected row), the status bar and a tag
- [ ] After switching the radio off and on the colors are still the ones applied
- [ ] Hold EXIT while switching on: the default colors, and the saved theme is still there the next time without EXIT
- [ ] A white background with white text: REFUSED with the reason; nothing changes
- [ ] 3 puts the defaults back, also after a restart
- [ ] Applying twice within a second: the second says to try again
- [ ] While transmitting or during a cable update an apply is refused
- [ ] The built-in apps (FM RADIO, WEATHER, HEARD) and apps from the Apps page keep their default colors
- [ ] Power the radio off while an apply runs (a few tries): it starts with the old colors or the defaults, never a broken screen
- [ ] THEME, a font slot applied: the channel's name on the main screen is drawn in that font, in the active side's
      color, centered on the big line; both sides and the single-VFO screen
- [ ] A name that is too wide for the installed font: the big built-in font, as before
- [ ] A longer name instead of a shorter one: no pieces of the older name stay on the line
- [ ] After switching the radio off and on the font is still the one applied; a slot blanked through the monitor
      link goes back to the built-in font
- [ ] Radio tab, Channel name font: a font file (.otf, .ttf, .woff or .woff2) drawn by itself in the
      preview, the sample line and the 64 characters at the radio's size; Upload puts it in the chosen slot and the
      slots line says its name and size
- [ ] Upload and use: the channel name on the main screen is in it at once, and THEME's FONT screen shows it in use
- [ ] The font is still there after switching the radio off and on
- [ ] Use built-in: the radio's own font is back, and the slot keeps its font
- [ ] Remove from slot: the slot says empty, and the font in use falls back to the built-in one
- [ ] Radio tab, Fonts, Saved fonts, From the repository (once a .fnt file is in assets/fonts/uploadable): pick a
      font, the preview and the pixel grid show it; Upload and use puts it on the radio's screen
- [ ] After Upload or Upload and use, the font is in Saved fonts under its name, also after reloading the page; picking
      it shows it again; Forget removes it from the list and leaves the radio's slot alone
- [ ] Read from slot also puts the font in Saved fonts, under its name
- [ ] Read from slot: the preview and the pixel grid show the font that was uploaded, with its name; an empty slot
      gives a message
- [ ] Download .fnt after a read: a file is saved; opening it with the Font box shows the same font; Upload puts it in
      the other slot and it draws the same on the radio
- [ ] Edit a character (click or drag sets pixels, Shift clears them), then Upload: the radio draws the edited shape
- [ ] A file over 5 MB: refused, with the size in the message
- [ ] A font whose letters are too thin at the chosen threshold: raising the threshold or ticking Bold makes them
      readable; one whose letters do not fit 14 pixels is that font's limit, and the message says so
- [ ] A name too long for the font (a long channel name): the main screen uses the built-in font, as before
- [ ] THEME on a system of revision 1 (one from before the fonts): the colors still work, and 4 shows NEEDS A NEWER
      SYSTEM
- [ ] Radio tab, Use for: Menus and settings (or Both) only offers a cell 6 to 8 high and 4 to 6 wide, with the line
      that says why; the second preview shows two menu rows in the radio's 6 x 8 cells
- [ ] THEME, 4, then 6 (MENUS): BUILT-IN and the two slots, a slot bigger than 6 x 8 shown as TOO BIG and stepped
      over, MENU applies it; 4 goes back to NAME
- [ ] A 6 x 8 font applied to the menus: every menu page, the settings, the status bar and the big frequency on the
      main screen are drawn in it at once
- [ ] The same slot used for the channel name and the menus at once: both are in it
- [ ] A font too big for the menus offered through the monitor link ('font use 2 sys'): refused with 6 x 8 at most, and
      the menus keep their font
- [ ] Use built-in with Menus and settings: the built-in font is back on every screen, and the channel name's font
      stays
- [ ] Use built-in with Both: both are back, the second write waits out the one-second gap
- [ ] An older system (no third field in 'font get'): the Use for choices for the menus are not offered

## Fixes and requests from the issues (2026-12-28)

- [ ] A scan of a zone and of all channels: the number after the slash is the number of channels scanned (issue 264)
- [x] WATCH MODE SINGLE VFO: PTT-A and PTT-B both transmit on the side shown (Sean, one NRF radio, 2026-12-27)
- [ ] SINGLE WATCH and DUAL WATCH: each PTT on its own side as before
- [ ] SHOW A AS NAME: a name of up to 9 characters is as large as a frequency, a longer one is in the middle size
- [ ] VFO with SHIFT and OFFSET: while transmitting the large number is the transmit frequency, in green
- [x] BACKLIGHT 5S: with the screen dark, the first key press only lights it (Sean, one NRF radio, 2026-12-27)
- [ ] The same with a key held, with = and in an app; PTT in the dark transmits at once. A key pressed on the Remote page works at once
- [ ] BUTTON MAP, TONE SCAN on a key: it finds a CTCSS tone and a DCS code; the key again stops it
- [ ] Airband: 127105 typed goes to 127.100 with CHANNEL 127.105 on the bottom line; 127110 goes to 127.10833
- [ ] Channels page: a CHIRP CSV with AM channels keeps AM, and imported channels keep the radio's squelch; Modulation and Squelch for several selected channels

## Apps opening apps

- [ ] RELAY (`web/examples/launch.c`, built on the make page): MENU reopens it with HOP 1, FROM RELAY; EXIT goes to the radio screen
- [ ] An RF app asking RF_POWER_LOW with the channel on HIGH transmits at low power, and the channel is HIGH again after
- [ ] MEMORY 999 (`web/examples/memory.c`): MENU saves channel 999 and it shows in channel mode; MENU again removes it
- [ ] An app with APP_SHORTCUTS (RICKROLL): BUTTON MAP lists "RICKROLL PLAY"; set it on MENU HOLD, hold MENU: the app opens and transmits at once. The plain "RICKROLL" choice only opens it. Both are kept after a restart.
- [x] WATCH MODE SINGLE VFO: one side; A/B switches sides; the signal meter at the top right follows a signal; PTT, frequency entry and channel mode look right; kept after a restart.
- [x] WATCH MODE SINGLE WATCH and DUAL WATCH: as DUAL WATCH off and on before. F then 8 and a BUTTON MAP key step through the three.
- [ ] Key help (hold the flashlight key) on the main screen, the menu and some apps: a table of keys and actions; UP/DOWN scroll it, EXIT goes back. Buttons set in BUTTON MAP are listed at the top on the main screen, and at the end in the app they open.
- [ ] RADIO_TxPitch (RICKROLL, on a second radio): the melody and the second voice are heard, notes change cleanly, EXIT ends the transmission, voice PTT works normally afterwards. A DTMF key during it does not leave it silent.
- [ ] MENU, SYSTEM, AWAKE LED (under CHG SLEEP), off by default. Off: only the sleeping radio shows a LED, a red flash every 5 s. On: the green LED also flashes briefly every 5 s while the radio is awake and listening; it does not flash during a transmission or while a signal is open. The setting is still there after a restart. (Sean on one NRF radio, 2026-12-09: "that works"; which parts of this box were tried was not said.)

## Timed temporary skip

- [ ] SCAN → SKIP TIME: SESSION, 5 MIN, 10 MIN, 15 MIN; selection survives power-off
- [ ] While scanning holds on a signal, keypad 0 skips it; keypad 1 restores every skip
- [ ] SYSTEM → BUTTON MAP → = PRESS / = DOUBLE → TEMP SKIP: each gesture skips once without stopping scan
- [ ] Each timed channel returns after its own duration, including across stop/restart and sleep
- [ ] SESSION survives scan stop/restart and clears on power-off; skips do not alter SCAN ADD or zones
- [ ] Locked keys, transmitting, menu use and an actively sweeping scanner do not skip a random channel
- [ ] A full shared pool reports SKIP LIST FULL and keeps the existing exclusions
- [ ] Scan speed with timed skips is unchanged in an on-radio comparison

- [x] Dual watch with squelch 0 on the side in use: the audio stays open and does not cut about once a second (issue 89);
      dual watch comes back when the squelch is raised
- [x] Dual watch with squelch 0 on the other side: the radio stays on the side in use, no jumping
- [x] Channels: set the squelch on one channel, scroll to others, on A and on B: each shows its own, and a channel
      never given one shows the VFO's

- [ ] MENU, SYSTEM, BRIGHTNESS: 50, 25 and 10 % dim the screen without flicker, also while the CPU is busy (SPECTRUM, scanning, Bluetooth); 100 % is as before; kept after a restart
- [-] The backlight timeout, and the power switch: the screen dims to dark over about 3/4 s from each BRIGHTNESS level, with no flash at the start or end; a key during the timeout's fade brings the light back (NRF, 2026-12-16, v1.0.25-46-ge9de230: the fade works; each level and a key during the fade not reported)
- [ ] BRIGHTNESS 50, 25 and 10 %: PB7 shows a steady PWM (no blinking) on a scope or meter; at 100 % and off PB7 is steady high/low and the PWM is disconnected
- [x] Switch the radio off, then on again while the screen is still dimming: it restarts at once instead of finishing the fade (and then powering off); a switch left off still dims and powers off as before (NRF, 2026-12-17: tried by Sean, works; also `tests/poweroff_emu.mjs` in the emulator)
- [ ] BRIGHTNESS dimmed: no whine in the speaker, receive unchanged, LAMP and LEDs as before, BACKLIGHT timeout still works
- [ ] BRIGHTNESS dimmed: still dimmed after the FM radio or Bluetooth is started, and after sleep
- [-] An app using `light->level`: the flashlight and the green LED dim at 10, 25 and 50 without flicker, 100 is full and 0 is off (lower number is dimmer, not brighter); the red LED is on or off (NRF, 2026-12-16: the flashlight and green LED dim; each level and flicker not reported)
- [ ] After the app closes, the flashlight key, the green squelch LED and the screen BRIGHTNESS work as before
- [ ] The radio stays on while an app dims the green LED (its PWM channel's other pin is the power latch, PB10)
- [ ] MENU, SYSTEM, DARK MODE, open the row, DOWN: it asks `DARK UNTIL MENU+ON?`; EXIT says no and nothing changes; MENU says yes and the screen goes dark at once
- [ ] DARK MODE on: no screen light and no LED for a station heard, keys, PTT, an app (FKEY, FM RADIO), while transmitting, in the last 10 s before TX TIMEOUT and asleep; the station is heard; the flashlight lights neither from its key (locked or not), BUTTON MAP nor an app, and switching DARK MODE on puts it out (one NRFB V0.04, 2026-12-30: dark, and the flashlight key never lights it; the rest not reported yet)
- [ ] DARK MODE on, BACKLIGHT 5S (one NRFB V0.04, 2026-12-30: the lock works; the rest not reported yet): 5 s after the last key a key does nothing; `*` held unlocks, and they lock again; PTT transmits unless LOCK PTT is on; after a restart the keys work until the light's time has run out
- [x] DARK MODE on: MENU held shows the screen dimly, also with the keys locked, then it fades out about 5 s after the last key (one NRFB V0.04, 2026-12-30)
- [x] DARK MODE on: MENU held peeks in the menu (the row neither moves nor opens) and in an app; `*` held during a peek unlocks, and the screen stays on while you walk through the menu (one NRFB V0.04, 2026-12-30)
- [ ] DARK MODE on, SLEEP 1 MIN: once asleep, a MENU press wakes the radio and shows the screen at once
- [ ] DARK MODE on: an update from the PC (Apps page or `tools/radio_update.py`) shows its question dimly, MENU accepts it, and the progress stays shown
- [ ] DARK MODE on, switch the radio on with MENU held (one NRFB V0.04, 2026-12-30: it pauses; the rest not reported yet): it starts as usual, lit, `DARK MODE PAUSED`, LEDs and keys as usual; MENU, SYSTEM, DARK MODE shows ON and goes OFF at once; the next normal start is dark if it was left ON
- [ ] DARK MODE on, switch the radio on with EXIT held (safe mode): the screen is lit
- [ ] On the Apps and full-flash pages, follow a companion-app link in a card description or warning. It should first warn that you are leaving the site, showing the address. Continue opens it in a new tab, Cancel
      stays, and neither selects an app.

## Shorter silent FM scan checks

Matched SDK builds against upstream `216d599` used the same compiler, options and build identifier
for each target. System sizes in bytes exclude installed apps.

| Target | Upstream | This branch | Increase | Free of 311,296 B |
| --- | ---: | ---: | ---: | ---: |
| nrf | 219,684 | 219,716 | +32 | 91,580 |
| nrfb-debug | 220,356 | 220,372 | +16 | 90,924 |

All allocated static RAM sections are unchanged. Candidate scheduler/timer tests pass with ASan/UBSan
for FAST_SCAN on/off. Skip tests pass; all three radio_host variants pass with ASan/UBSan using a local
macOS adapter that changes only ELF section names in generated test copies. A related NRF fork carrying
this change was flashed and the user reported roughly seven seconds for approximately 100 memories;
that is informal, not a controlled sensitivity/scan-time comparison. Weak/fading FM and CTCSS/DCS
acquisition still need hardware validation, as does NRFB reception.

Full `make check` passed on Linux. The earlier native macOS run stopped at Clang's ELF section
error in `appdata.c`. No update/core, storage layout, channel ABI or font asset changes.

## Battery life (branch battery-life, 2026-12-18)

People said the battery dies fast. Three changes, none tried on a radio. Emulator: `node tests/dark_emu.mjs`, `node tests/sleep_emu.mjs`. No current was measured: the best check is the voltage of a full pack left on the main screen (backlight timeout 5 S, SLEEP OFF, BAT SAVE OFF, BLUETOOTH OFF) for some hours, against the same on the build before.

- [ ] The CPU rests between ticks while awake: keys (including held and double presses), PTT, the volume and every menu feel as before; no key is lost or doubled
- [ ] TASK MANAGER (SYSTEM) shows a lower CPU load awake on the main screen than before
- [ ] Transmit, receive, scan, dual watch and tone scan behave as before (audio has no gaps or clicks)
- [ ] Backlight off after its timeout: the screen is dark and stays dark when something changes (a signal on the other side, the clock, the battery)
- [ ] A key lights it again with the whole screen drawn at once, no half-drawn or old picture; after a long dark (more than 5 s, the panel sleeps) it comes back within a fraction of a second
- [ ] The last 10 s before SLEEP: the backlight still blinks and shows the screen
- [ ] The remote control (RADIOMON or the web page) shows the screen and its picture while the backlight is off, and keeps updating
- [ ] An app that dims or switches the backlight off (LAMP, a clock app) still shows its screen when it lights it
- [ ] The percent: full pack 100, a pack left on the radio for hours falls roughly evenly; near 3.4 V a cell it reads under 10 %; BATTERY LOW and the empty-battery sleep still come at the same voltages as before
## Broadcast FM level

The FM receiver's level is negative and dBm-like on a radio (strong stations read -40 and -30 on one NRFB,
2026-12-15). Both meters now span -100 (empty) to -20 (full); a positive reading keeps the old 0-60 scale.

- [ ] Broadcast FM (WFM) on the main screen: the signal meter fills on a station, more on a strong one than a weak one, and is empty on a frequency with no station
- \[x\] FM RADIO 2.1: the level meter fills on a station (2.0 left it empty: the FM receiver's level is negative); seen on one NRFB, 2026-12-15
- [ ] FM RADIO 2.1: a weak station and a frequency with no station, to check the bottom of the range (-100)

## Scan range

- [ ] MENU, SCAN: SCAN FROM and SCAN TO read ALL. Set 144 and 148: a VFO scan stays between them, and from outside it comes in at the near end.
- [ ] SCAN FROM down to ALL (or typing 000) is the whole receive range again. Check the same over the Bluetooth link and the web Radio tab.
- [ ] A radio that had stock's 400 to 470 range reads ALL. A range of 400 to 470 cannot be set, as that pair counts as ALL.

## Pairing code stays on screen

- [ ] Pair a phone by passkey and let the phone drop the request before typing the code: the six digits stay for 30 s (issue 134). A completed pairing clears them at once.

## Larger app storage records

- [ ] Save and reload a 4076-byte record after power-off on NRF and NRFB.
- [ ] Measure 256-byte versus 4076-byte save latency while idle and receiving.
- [ ] Check audio continuity, keypad response and Bluetooth during a large save.
- [ ] Check the previous full record survives an interrupted replacement.
- [ ] Open an existing app using revision 1 storage and confirm its saved settings.

## Tones while transmitting (issue 96)

The sound heard locally now comes from the MCU's DAC, as the key beeps do, and the tone mode no longer restarts the
transmitter. Try with a second radio listening. Emulator: `node tests/tone_emu.mjs`. Tried on one NRF radio by Sean (2026-12-17, v1.0.25-74, PR 120 on main): the roger, the DTMF sidetone and PTT ID on a channel work; what a second radio heard was not reported, so those boxes are partly ticked.

- [-] ROGER ON: at PTT release the second radio hears 1000 Hz then 850 Hz (100 ms each), and this radio plays the same beep, with no pop alone
- [ ] ROGER ON with TAIL ELIM ON: the roger is heard first, then the squelch tail; a CTCSS receiver does not hear a squelch burst
- [-] PTT ID BOTH (menu, on a channel whose own PTT-ID is OFF): the up code after PTT and the down code at release; the second radio decodes both
- [ ] SIDETONE ID: the PTT-ID codes are heard on this radio, with no click between codes; SIDETONE OFF: silent here, still sent
- [-] SIDETONE KEYS: a digit held while transmitting is heard here and decoded on the second radio; = held sends 1750 Hz
- [ ] PTT pressed again during the roger or the down code: the new transmission starts cleanly
- [ ] With the FM radio playing (it has the DAC), the tones still go out; heard locally through the radio chip as before

## Update window (web pages)

- [ ] Apps page, Update all (or one app): a window in the middle of the page says what it is doing (building, press MENU, sending), shows a bar with a percentage, and says not to leave the page; it cannot be closed with Esc until the work ends, then it has a Close button
- [ ] Build and flash page, Flash: the same window appears during the cable flash, the bar and the percentage move, and it ends with the result
- [ ] Channels, Write to radio (after the confirmation): the window appears while the channels are written and ends with the "Written" line
- [ ] Power-on picture, Upload picture / No picture: the window appears while it is written; Read from radio does not show it
- [ ] Every progress bar on the pages is thicker and has its percentage beside it (also on a phone)

## BT_Raw advertising address (gBtRaw.addr, PR 125)

An app's connectable advert can use a static random address (`addr` = 1) or the controller's public address (`addr` = 2) instead of the rotating private one, for centrals that drop private addresses.

- [-] A BT_Raw app (APRS KISS 1.91) with `addr` = 2 is found by a Garmin MARQ Aviator Gen 2 (Connect IQ 6.0.4), which connects and runs KISS over BLE (NRF, SA0RUN, per the pull request; not tried by the maintainer)
- [ ] `addr` = 1 (static random): the same app is found by a phone (nRF Connect) and by the watch, and its address differs from the serial link's
- [ ] `addr` = 0 (default): as before, BITCHAT beside the remote still connects, and the advert is still not found by the Garmin watch

## BACKLIGHT times

Stock's byte 0x03 keeps 0 to 4 (ALWAYS, 5S to 20S); 5 to 8 are new. CHIRP shows those as Always On. Emulator:
`node tests/backlight_emu.mjs` (5S, 30S and 1M against the backlight pin).

- \[x\] MENU -> BACKLIGHT offers ALWAYS, 5S to 20S as before, then 30S, 1M, 2M and 5M; each keeps the screen lit that long after the last key or signal, then it fades out (the longer times, one NRFB, 2026-12-19, in a build with the same change)
- [ ] A longer time is kept over power-off; CHIRP shows it as Always On and leaves it as it is unless it is changed there; the web CPS shows it by name

## Built-in channel-name fonts and NAME + FREQ

- [x] NRF HW V1.7: compare NAME + FREQ with standard and bundled 9x12/6x6 fonts, both optional font selections disabled. User preferred the bundled-font layout (2026-12-19, candidate nf19-51f6f1db, system checksum 676350A4).
- [x] Final core-font revision `cf20-5168de3d`, NRF HW V1.7: user power-cycled the radio and confirmed 12-character names look correct in NAME and NAME + FREQ, with optional font selections disabled (2026-12-19).
- [ ] Separate display storage: migrate an earlier PR build with NAME + FREQ selected, power-cycle, and confirm the choice remains while stock bytes 0x0D/0x0E contain 0–2. Check CHIRP read/apply/upload, legacy FREQ/NUMBER changes, and rollback to stock.
- [ ] NRF and NRFB: check single/dual views, unnamed channels, zones, scan/hold, RX/TX, frequency entry, uploaded NAME fonts and receive-only channels on hardware.

Linux host checks and NRF/NRFB debug builds passed. Host rendering checks cover the twelfth glyph and redraw transitions, including RX-only frequency-entry return. See [NAME-FREQUENCY](docs/NAME-FREQUENCY.md) for size, compatibility and screenshots.

## Optional names based on PR #156

Linux host/CPS checks and NRF/NRFB builds cover both option states. All 48 disabled-mode
previews match #156. The production renderer also checks the full 16-character scroll
endpoint, return and fixed frequency row. Actual CHIRP-driver tests exercise unchanged,
edited, deleted, moved, swapped and restored channel records on all three simulated links.
See [CHANNEL-NAMES](docs/CHANNEL-NAMES.md) for storage limits, sizes and earlier UI+ hardware results.

- [ ] Exact rebased NRF/NRFB build: edit and save a 16-character name in the radio and web CPS; verify after a cold restart.
- [ ] Exact rebased build: check NAME and NAME + FREQ, single/dual views, one-pass scrolling, RX-only, scan and typing.
- [ ] Exact rebased build: rename/delete through a legacy programmer and restore the old record; the old suffix stays cleared. Confirm capability-aware web CPS retains full names.

## Web flasher: DTR and RTS (issue 167)

- [ ] A CP2102 K1 cable on V1.0: with no answer after half the wait, the flasher turns DTR and RTS on and the radio answers (the reporter found the radio answers only with them on). The page names PTT-B for V1.0.
- [ ] A cable that works today (CH340, FTDI, PL2303) still answers at the first ping, with DTR and RTS off.

## Classic Bluetooth and AUDIO LINK's headphones (docs/BLUETOOTH-CLASSIC.md)

Classic is off by default: switch on "Classic Bluetooth (headphones)" on the web builder, or build with `ENABLE_BT_CLASSIC=1`. The system is our own small controller, not JieLi's link manager. The assistant saw it on one
NRF radio with an ESP32 test speaker and, in earlier builds, a Windows PC. A person tries it with a system update first.

- [ ] A build with classic on starts and the radio still works: menu, receive, a BLE app such as BT SERIAL or BITCHAT. If it does not start, say at which step.
- [ ] NRFB: the same, then pair headphones.
- [ ] The web builder's "Classic Bluetooth (headphones)" switch: off by default, the build works and AUDIO LINK 2.4 says headphones are unavailable, with TO PHONE still there. On: headphones too.
- [x] The earlier app (BT AUDIO 0.3) found a FiiO BTR3 in pairing mode, connected, and the test tune was heard on it (Sean, 2026-12-23; how clean it sounds was not said).
- [ ] AUDIO LINK 2.4: My devices, Pair new device (headphones in pairing mode are listed by name), `*` forgets. Opening the app does not connect: MENU on the device does.
- [ ] AUDIO LINK 2.4: CONNECT ON BOOT on, switch the radio off and on with the headphones ready: they connect without opening the app. Off: nothing connects.
- [ ] AUDIO LINK 2.4: it keeps playing while other apps are open, with the headphones sign at the top left. Opening it again from the menu keeps the connection.
- [ ] AUDIO LINK 2.4: FM radio into headphones without cut-outs, also while another app draws its screen.
- [ ] AUDIO LINK 2.4: SOUND steps through All, FM radio and Test tune without the headphones dropping (All never starts the FM radio). Radio channels are heard only with the receive-audio wire.
- [ ] AUDIO LINK 2.4: BITRATE 80 to 229 kbps: each connects again by itself and plays. Disconnect and connect again from the list, several times.
- [ ] AUDIO LINK 2.7: carry the speaker out of range and back, or open and close apps: the sound breaks up only for a moment and goes on by itself, without connecting again.
- [ ] AUDIO LINK 2.7: a channel is about as loud as the FM radio, and its start makes no thump.
- [ ] AUDIO LINK 2.7 at 229 kbps: ten minutes of the FM RADIO app without the pitch wandering.
- [ ] AUDIO LINK 2.7 on a radio with the wire: a P25 or DMR call is heard on the radio's speaker and on the Bluetooth speaker.
- [ ] AUDIO LINK 2.7 on a radio without the wire: the P25 app says TO BT with a speaker connected, and a real call is understood on it. DMR, NXDN and the -E apps too.
- [ ] AUDIO LINK 2.7: turn and carry the radio while it plays. The sound gets duller instead of choppy, and comes back after a lost link by itself.
- [x] `ENABLE_APP_FMTX=1` with a Bluetooth speaker connected: FM RADIO on an empty frequency, 0: an FM receiver beside the radio hears the tone, and the speaker stays connected after 0 again. (Sean, 2026-12-28: heard on 93.9; that the speaker stays connected was read over the cable.)
- [ ] AUDIO LINK 2.7: other headphones and speakers connect and play at 96 and 229 kbps.
- [x] BT SPEAKER 0.4: a phone connects and plays. (Sean, 2026-12-29, one NRF radio.)
- [ ] BT SPEAKER 0.4: music plays on the radio's speaker for ten minutes without gaps. A PC too.
- [ ] BT SPEAKER 0.1: pause and play on the phone; volume with UP and DOWN; disconnect and connect again without pairing again, also after EXIT.
- [x] BT SPEAKER 0.1 on a system with `ENABLE_APP_FMTX=1`: a phone's music is heard on an FM receiver beside the radio. (Sean, 2026-12-28, on 93.9, up to 4 cm away.)
- [ ] BT SPEAKER 0.2: * and # change the FM frequency, 5 the power (LOW, HIGH). Pausing takes it off the air after 3 seconds.
- [ ] BT SPEAKER 0.2: a phone paired with the radio for the Remote page also finds it as a speaker, without removing that pairing. (With the Remote page connected the app does not open: PHONE IS CONNECTED. Sean, 2026-12-29. Disconnect the page first.)
- [ ] Apps page, BT SPEAKER: a radio without classic Bluetooth in its system shows "needs classic Bluetooth" and no Install; "Turn on Classic Bluetooth", Save and send, MENU on the radio: after the restart Install is there. The same for FM broadcast transmit, which is only a notice.
- [ ] AUDIO LINK after this update: a speaker paired before is paired once more and plays.
- [ ] BT SPEAKER 0.1: after EXIT the receiver, the key beeps and the FM radio work as before.
- [ ] Listen on the Remote page with the FM RADIO app open: no holes in the sound.
- [ ] A phone and headphones at the same time (TO PHONE on with headphones connected): say what works.

## VOX ends only its own transmissions

- [ ] VOX on, ROGER and PTT ID (down code) on: after PTT is let go, the code, the roger and the tail are sent in full.
- [ ] VOX keys the radio, then MENU or a held LAMP while talking: the transmission ends.
- [ ] VOX keys the radio, then PTT while talking: PTT carries on and ends on release.

## A partly typed channel or frequency is dropped

- [ ] One digit of a channel, or two of a frequency, then no key: after 5 s the entry is gone, and battery save, dual watch and auto lock go on.
- [ ] A frequency typed with three decimals and a pause is still taken.

## BUTTON MAP actions during dual watch

- [ ] Dual watch on, = PRESS set to SQUELCH + or POWER: pressed several times, only the side shown changes, and the other side's channel stays as it was.

## A channel is written when the key is let go

- [ ] Channel mode, MENU SQUELCH, hold UP, let go, switch off and on: the channel has the last value.
- [ ] The same, then another channel and back: the value is there.

## Programming with an app open

- [ ] Open an app, read and write the radio with CHIRP: the radio is on the main screen, settings are saved again afterwards, and the home app and app modes work.

## PTT during a VOX transmission

- [ ] VOX keys the radio, then PTT while talking: no beep, and PTT carries on until release.

## Apps that tune; VFO scan in USB

- [ ] In VFO mode, tune a channel from an app, then V/M: the VFO is as it was.
- [ ] From a channel, let an app tune a frequency (SPECTRUM): V/M back and forth gives the channel and a sensible VFO.
- [ ] VFO scan in USB: it moves in the small step shown.

## Updating an app of the external flash

- [ ] Save something in an app, install a newer version of it: the data is there.
- [ ] With the external flash nearly full, an update that does not fit says no room and the old app still opens.

## An app installed over an old cached copy

- [ ] Open an app of the external flash, install an app into the main flash, restart: it is in the list.

## A removed app after a power cut in its update

- [ ] Cut the power while an app is being updated, restart, delete the app, restart: it does not come back.

## App audio

- [ ] An app that plays audio while the wire is sampled (a decoder with sound), 10 minutes: the sound does not stop or repeat.

## CHIRP: a write that fails

- [ ] CHIRP read and write as before: no WRITE FAIL, and the data is there.

## DTMF after a closed squelch

- [ ] Receive a DTMF code right as a transmission starts: the first digit is there.

## FM SEEK

- [x] NRFB V0.05 HW1.7: SEEK stops on stations (the pull request's author, an earlier build of the same fix, 2026-12-25).
- [ ] NRF: SEEK stops on stations; = stops it, EXIT leaves, it wraps from 108 to 64 MHz, tuning by hand is as before.

## FM RADIO 2.4: presets, new screen, weak stations

Tested on the PC (`tests/fmradio_host.py`, `tests/fmweak_host.py`) with made-up stations and in the emulator (`tests/fmradio_emu.mjs`); not on a radio.

- [ ] The new screen: the frequency, the dial's needle, STEREO, the signal bars, the station name and the text change as they should, with no flicker while tuning and seeking.
- [ ] MENU, `=` on a row saves the station; its name comes by itself some seconds later if it was not known yet. After switching off and on the presets are there, and the radio's name, the button map and the home app are as before.
- [ ] MENU or 1-9 in the list plays a preset, V/M on the main FM screen the next one; 0 twice deletes one.
- [ ] A weak station that squealed: less than before (it needs the system update, not only the app). A strong station sounds as before, in the FM app and as WFM on the main screen.
- [ ] Keys, RDS and the clock are as quick as before on a weak station (the FM interrupt does a little more there).

## YSF, D-STAR, DPMR and M17 1.0 (UV-5R-Mini-Apps; the receive-audio wire)

Tested on the PC with real recordings (not M17: only made-up signals), many made-up calls and in the emulator; not on a radio.

- [ ] Each opens, MENU listens, the frequency and DBM change; EXIT leaves with the radio as before.
- [ ] A call of each mode is understood on the speaker, without gaps; `!app s` after it: `us` under 20000, `vlost` 0.
- [ ] YSF: a DN call and a VW call; FROM, TO and the repeater's links are right.
- [ ] D-STAR: FROM, TO, VIA and the message; the name also comes when tuned in in the middle of a call.
- [ ] DPMR: FROM, TO and CODE.
- [ ] M17: FROM and TO; both ways up of the levels (* flips, a call heard from its start does it alone).
- [ ] MODULATION lists YSF, D-STAR, DPMR and M17; each plays on the main screen and says who talks once a call.
- [ ] 1 scans the memory channels, stays on a call and goes on 4 s after it.
- [ ] Wire volume (all seven voice apps, `wirevol.h`): while a call plays, 7 and 8 change the noise under the voice; note the lowest level that still reads the call and the best sounding one.
- [ ] Wire volume: it is still there after EXIT and a restart, and MODULATION with that app plays at the same level, also on system 1.0.27.

## PAGER 0.6 (UV-5R-Mini-Apps): POCSAG through the chip's modem, no wire

0.5 was tried on a radio and never read a page. 0.6 is tested with made-up pages on the PC and in the emulator; not on a radio.

- [ ] On a frequency with POCSAG pages: PRE and SYN in the app's bottom row count up, and pages with readable text come (key 7: the bit rate, or ALL).
- [ ] If PRE counts and SYN does not, or most letters are ?: `!app s`, then `!app v 0` to `!app v 7`, `!app k 0` and `!app o` with -100, 100 (1 kHz lower, higher), each for some pages; note `good` and `bad`.
- [ ] Ten minutes on an empty frequency: no page, and no restart of the radio. The speaker stays silent.
- [ ] MODULATION at POCSAG: the main screen says a page; FM again: voice is heard as before.
- [ ] The bit rate set in the app is still there after a restart, in the app and as the mode.
- [ ] FLEX with the receive-audio wire: SYNC counts up on a FLEX frequency, and pages come.

## Locked keys in menus, the home screen, the pairing note

- [ ] Lock the keys, switch off, switch on with = held: the menu takes keys. Outside it they are locked as before.
- [ ] A home app set: MENU, then hold EXIT: the menu stays until EXIT is let go, then the home app. The plain main screen does not show.
- [ ] BLUETOOTH on for over 2 minutes, then pair a phone: the radio shows TO PAIR: BT OFF, ON. After switching it off and on, the pairing works.

## Listen over Bluetooth, sound as bytes

- [ ] A phone on the Remote page over Bluetooth, Listen on a busy channel: no steady half-second holes, and the page does not say part of the sound is missing.
- [ ] The picture of the radio's screen still updates while listening, and Stop answers at once.
- [ ] An older page or an older radio still plays Listen.

## Listen with the FM radio

- [x] FM RADIO open and playing, Listen on the Remote page: the station is heard on the phone.

## New front page, statistics, thumbs and the apps page

- [ ] Install an app on a radio from the website: after an hour it shows on the statistics page.
- [ ] Tap a thumb on an app card: it shows at once, and for someone else within about an hour.
- [ ] On a phone: the app drawer slides up and can be swiped down; Back closes the large picture, then the drawer.
- [ ] Android app: Back goes to the tab before, and only leaves from the first one.
- [ ] Android app: Listen as soon as a radio connects (Advanced): sound plays without a tap.


## Statistics date and Android app update

- [ ] Statistics page: pick a date, the totals change to that day; "Back to now" returns them.
- [ ] Android app: an update shows a drawer with progress; Cancel then Resume continues the download.
- [ ] Android app: cancel Android's install question; Install works without a new download.
- [ ] Android 12 or newer: after "install unknown apps" is allowed, the update installs without asking.

## Listen on an FM station with RDS

- [x] Listen on a station that sends RDS: the sound does not cut, and the name and text stop changing.
- [ ] Stop: RDS text updates again.
- [x] A build with the FM transmitter on: RDS shows on a station that sends it.
- [ ] A build with the FM transmitter on: the transmitter still works.
- [ ] While Listen is on, the FM screen shows RDS PAUSED where the radio text is.
- [ ] Listen on a channel or VFO is about as loud as on FM radio, and loud voices do not crackle. On a radio with the wire and one without.
- [ ] Remote page: Listen opens a drawer; the preamp and cut change the loudness while it plays, and are kept.
- [ ] Remote page: dragging the Listen equalizer and its Q slider changes the sound while it plays; Clear voice makes speech easier to follow. On a phone too.
