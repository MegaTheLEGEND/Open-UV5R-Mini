# TX POWER+ presets for 2 m and 70 cm

## Quick setup

Build the firmware and the external [TX POWER+ editor](../tools/txplus.c) from this branch. The editor uses the branch's headers and needs its system feature. The editor alone cannot add the shortcut to a release. This port targets 1.0.26 and includes editor 1.4. The measurements used the 1.0.25 TXP4 prototype with editor 1.1.

Keep an installed TX POWER+ 1.1 on the shelf to reuse its saved values. The feature ID, function table and record layout are compatible. Removing the app erases its records.

These are starting values from one 5RMINI NRFB (original V0.05, hardware V1.7). The firmware does not install them automatically. Save three slots on HIGH for each band. Editor 1.1 needs exactly 145.000 and 435.000 MHz for this setup. Editor 1.4 maps HIGH to those records anywhere in the corresponding band. LOW records remain separate for manual use.

| TX MHz | Channel | Slot | Bias | Gain 1 | Gain 2 | Measured dBm | Approx. output |
|---|---|---|---:|---:|---:|---:|---:|
| 145.000 | HIGH | 1 L | 1 | 0 | 1 | 19.0 | 79 mW |
| 145.000 | HIGH | 2 M | 1 | 0 | 5 | 26.5 | 447 mW |
| 145.000 | HIGH | 3 H | 205 | 7 | 7 | 34.0 | 2.51 W |
| 145.000 | HIGH | 4 P | channel | channel | channel | 35.0 | 3.16 W |
| 435.000 | HIGH | 1 L | 88 | 0 | 1 | 20.3 | 107 mW |
| 435.000 | HIGH | 2 M | 120 | 0 | 5 | 27.3 | 537 mW |
| 435.000 | HIGH | 3 H | 205 | 7 | 7 | 34.3 | 2.69 W |
| 435.000 | HIGH | 4 P | channel | channel | channel | 35.3 | 3.39 W |

1. Select HIGH and open TX POWER+. Choose slot 1, 2 or 3 and press 5.
2. Select each field with 1 (bias), 2 (Gain 1) or 3 (Gain 2). Adjust with UP/DOWN. Keys 7/9 change bias by ten.
3. Press MENU to apply. Verify the output on your unit. Press 0 in the editor to save and check for SAVED. If PTT closed the app, reselect the intended slot and reapply the values before saving.
4. Save all three slots. Key 4 restores channel power and needs no saved values. On this unit HIGH used 250/7/7. Use 4 before changing frequency to clear the override.
5. On the main screen hold 6 or press F then 6 to cycle L/M/H/P. Repeat setup for the other band.

The table combines the TXP4 repeat measurements on VHF with UHF measurements taken during adjustment. The original 145 MHz L and M settings produced readings of -65 and -54.8 dBm at 435 MHz. The cause of those low readings was not established. The UHF checks below kept Gain 1 at 0.

| UHF target | Gain 2 | Bias and displayed dBm |
|---|---:|---|
| L | 1 | 50 = -65.3, 85 = 18.8, 88 = 20.3, 95 = 22.3, 100 = 23.3 |
| M | 5 | 100 = 23.8, 120 = 27.3 |

## Original TXP3 measurements at 145 MHz

The operator keyed the radio manually. A tinySA Ultra measured the carrier through a nominal 40 dB attenuator. The operator reported about 41 dB path loss at 145 MHz on a NanoVNA and used attenuation compensation on the analyzer. The tables use the displayed readings without a second correction. A 1 dB difference in compensation alone changes the inferred power by a factor of 1.26.

### Initial settings on HIGH

| App key | TXP4 shortcut | Bias | Gain 1 | Gain 2 | Expected REG_36 | Display | Approx. power |
|---|---|---:|---:|---:|---|---:|---:|
| 1 | L, Low | 1 | 0 | 1 | 0x01C1 | 20.0 dBm | 100 mW |
| 2 | M, Mid | 1 | 0 | 5 | 0x01C5 | 27.0 dBm | 501 mW |
| 3 | H, High | 205 | 7 | 7 | 0xCDFF | 34.0 dBm | 2.51 W |
| 4 | P, Power | 250 | 7 | 7 | 0xFAFF | 35.8 dBm | 3.80 W |

Key 4 clears the override. The last row is the measured HIGH ceiling setting on this unit. The later TXP4 shortcut readings appear at the top. On a LOW channel, 4 restores LOW. Register words are calculated from the code. Power in mW is 10^(dBm/10).

TXP4 displays these letters after a shortcut selection. The app shows target labels. No other radio, frequency, battery condition, modulation quality or harmonic level is qualified by these readings. The displayed battery level was about half during the later tests. Treat these codes as examples for reproduction, not factory defaults.

### What changed the carrier level at 145 MHz

| Bias | Gain 1 | Gain 2 | Display (dBm) |
|---:|---:|---:|---:|
| 1 | 0 | 0 | 8.9 |
| 1 | 0 | 1 | 20.0 |
| 1 | 0 | 3, 4 | 26.5 each |
| 1 | 0 | 5 | 27.0 |
| 1 | 0 | 7 | 27.4 |
| 1 | 7 | 0, 7 | 27.9 each |
| 75 | 7 | 7 | 27.9 |
| 150 | 7 | 7 | 30.4 to 30.9 |
| 205 | 7 | 7 | 34.0 |
| 215 | 7 | 7 | 34.5 |
| 250 | 7 | 7 | 35.8 |
| 250 | 4, 2, 0 | 7 | 35.3 each |
| 250 | 0 | 5, 3, 2, 1, 0 | 35.4 each |

- **Bias** sets the PA bias code. At gains 7/7, codes 1 and 75 gave the same reading. Above 150 the measured points rose with bias. A bias-only slider missed the 100 mW target.
- **Gain 1** changed output by 19 dB from 0 to 7 at bias 1 and Gain 2 at 0. With Gain 2 at 7 the same change gave only 0.5 dB.
- **Gain 2** provided the two low settings with bias 1 and Gain 1 at 0. Its first step raised the reading by 11.1 dB. At bias 250 and Gain 1 at 0 the entire measured spread was 0.1 dB.

These controls interact. There is no constant dB per step in this sweep. The small differences at high bias could include measurement variation. The sweep cannot establish the internal circuit topology or prove saturation.

## Recall and edit

Open TX POWER+ on HIGH to edit a band. Use the original reference frequency with editor 1.1. Keys 1 to 3 recall a saved slot immediately. An empty slot only selects it and leaves the previous power active. Check the active codes before transmitting. Key 4 restores channel power.

Select a slot, press 5, then choose 1 for bias, 2 for Gain 1 or 3 for Gain 2. UP/DOWN changes one step. Keys 7/9 change bias by ten. MENU applies the setting for testing. After measuring, press 0 in the editor to save that active setting. If PTT closed the app, reopen it and check the slot and values before saving. Selecting an occupied slot recalls its old values. EXIT does not clear an applied profile. A reboot clears a manual override. A memory channel then loads its saved selection. Use the channel menu to change that selection permanently.

## Code path and rationale

- [tools/txplus.c](../tools/txplus.c) edits three slots at each of 25 points. The key is a frequency in 10 Hz units with bit 31 for LOW. HIGH uses a shared key within each of the two bands.
- [src/app/txprofiles.h](../src/app/txprofiles.h) defines storage format v1 for the editor and firmware. Tag 0x47503131 identifies 25 ten-byte rows. Each row holds the little-endian point, three low bytes and three high bytes.
- [src/module/feature.c](../src/module/feature.c) exposes [TxPowerFeature_t](../src/radio/txpower.h) through SYS_FEATURE_TXPOWER (0xD518, revision 1). The setting packs bias in bits 7..0, Gain 2 in 10..8 and Gain 1 in 13..11.
- [src/radio/radio.c](../src/radio/radio.c) supplies the channel limits through power_info(). Invalid calibration prevents an override. power_apply() checks each field and rejects changes during TX. tx_refusal() blocks a mismatched point until the operator clears the override, returns to the point or applies a valid replacement. RADIO_StartTx() and RADIO_CwPrepare() use the same override. Only voice PTT was measured.
- [src/store/calib.c](../src/store/calib.c) CALIB_PaBias() reads frequency and power dependent calibration. CALIB_PaGain() supplies 0xFF for HIGH and 0xD7 for LOW. tx_gain() preserves bits 7..6 and inserts Gain 1 in 5..3 and Gain 2 in 2..0. [BK4819_SetPa()](../src/driver/bk4819.c) writes bias in the high byte of register 0x36 and this gain byte in the low byte. For example, app value 0x0501 becomes 0x01C5. Bias zero in the driver switches the PA off. Clearing an app override restores channel control. Neither operation edits factory calibration.

## Selecting power

On the main screen hold 6, press F then 6 or use a mapped POWER key to cycle L, M, H, P and back to L. A short 6 enters a digit. In memory mode the shortcut and CHANNEL > TX POWER save the choice for that channel. Select HIGH or LOW in that menu to remove the preset. OFF disables TX. In VFO mode the shortcut selection is temporary.

The **transmit** frequency, including any repeater shift, determines the band.

| TX range (upper limit excluded) | Shared HIGH record | Example |
|---|---|---|
| 144 to 146 MHz | 145.000 MHz | TX 145.520 MHz uses the 2 m settings |
| 430 to 440 MHz | 435.000 MHz | RX 439.025 MHz with a -7.600 MHz shift uses the 70 cm settings at TX 431.425 MHz |

L, M and H use the three saved drive settings. P uses the radio's calibrated HIGH output at the actual TX frequency. Selecting a preset can exceed the channel's original LOW output. There is no fixed wattage. The radio checks the drive against its calibration and TX restrictions at the transmit frequency. Verify output on your own radio.

- [power_levels()](../src/app/app.c) reads the saved settings on selection or recall. [APPDATA_TxLevels()](../src/app/appdata.c) checks the tag, record length and CRC independently of the app name. Two matching editors give MULTIPLE PROFILES. Without a complete set or an active override, the shortcut toggles HIGH/LOW. It leaves receive-only channels alone.
- [RADIO_LoadPower()](../src/radio/radio.c) caches the selected drive with the VFO. PTT never reads app storage. If saved L, M or H cannot be resolved on recall, the display shows ! and TX is blocked. Restore the profiles or select normal channel power. A manual editor override shows C and is tied to the exact TX point. Clear it with key 4 in the editor.
- [channels.c](../src/store/channels.c) uses codes 9 through 12 in the upper nibble of byte 18 of the checksummed Open extension. The lower nibble holds squelch. The original channel power bit remains available to older firmware. Other editors may discard the extension. The web channel editor preserves the slot on unrelated edits and clears it when RX, TX or normal power changes.

## Verification

The operator tested the four TXP4 levels at 145 and 435 MHz on one radio. The revised 435 MHz L and M settings were measured separately, saved and recalled after reopening the app. A cold restart with the final values, further radios, battery levels, modulation and harmonics at each level remain to be checked.

Run the host checks with GCC and Python from the repository root.

~~~sh
python tests/radio_host.py
python tests/settings_host.py
node tests/cps_host.mjs
python tests/appdata_host.py
python tests/txpower_apps.py
python tests/feature_host.py
python tests/featureoff_host.py
~~~

The radio test checks the PA word and the fixture's own channel limit. The editor test reads an original 435 MHz row. Neither test measures RF output.

With a built firmware image, the emulator, Node.js and the web toolchain in build/site, run the shortcut test.

~~~sh
node tests/txpower_emu.mjs
~~~

The emulator uses synthetic 145 and 435 MHz profiles. It checks the shortcut, mapped keys and duplicate editors, then sets M on repeater channel 023 and L on 024. Both selections survive a simulated restart. It also checks the display, the underlying LOW bit and the repeater TX frequency.
