# TX power presets on one UV-5R Mini

On 145 MHz, the second harmonic was strongest on L. On 435 MHz, L was unstable and M produced about 13 dBm for most of the packet. These measurements do not establish compliance. Check your own radio before using the [presets](TX-POWER.md) on air.

## What was measured

On 19 December 2026 a PC used Bluetooth to select L, M and H on one UV-5R Mini (NRFB V1.7). It ran build `069b59a-web-9269a36c-cbeadbe`. TX POWER+ 1.5 showed saved profiles matching the six drive codes in [TXPOWER_Defaults](../src/radio/txpower.h). This run did not exercise the current build with an empty app shelf.

TEXT+ 1.3 sent one short 1200-baud FSK packet per capture on simplex VFO A, NARROW, channel HIGH. Coax and a nominal 40 dB, 10 W attenuator connected the antenna port to a tinySA Ultra (v1.4-192). The analyzer compensated for 40 dB. The estimates below subtract 0.1 dB using a reported 39.9 dB path loss. Loss at each harmonic remains unverified.

## Window peaks

Each cell gives the first and second burst in dBm. H2 to H4 are windows at two to four times the TX frequency. These are peak readings, not integrated power. A dash means the signal could not be separated reliably from the background. The plots include those windows.

| TX MHz | Level | Bias/G1/G2 | Fundamental | H2 | H3 | H4 |
|---:|:---:|:---:|---:|---:|---:|---:|
| 145 | L | 1/0/1 | 19.3 / 19.3 | **-14.9 / -14.9** | -30.0 / -30.5 | -43.4 / -42.4 |
| 145 | M | 1/0/5 | 29.3 / 29.8 | -17.4 / -16.9 | -24.5 / -26.0 | -30.9 / -30.9 |
| 145 | H | 205/7/7 | 33.8 / 34.3 | -26.5 / -26.4 | -24.0 / -22.0 | -30.4 / -29.9 |
| 435 | L | 88/0/1 | Unstable | - | - | - |
| 435 | M | 120/0/5 | 12.6 / 12.6 | -45.3 / -47.8 | - | - |
| 435 | H | 205/7/7 | 34.6 / 34.6 | Check input | - | - |

![145 MHz. The peak at 290 MHz is higher on L than on H.](tx-power/145.png)

**145 MHz.** Increasing internal attenuation from 6 to 26 dB at 30 kHz resolution bandwidth changed the L peak at 290 MHz by at most 0.5 dB. At 16 dB attenuation and 240 kHz span, both 30 and 100 kHz resolution gave -14.8 dBm. Temporary drive settings 75/0/0 and 96/0/0 gave about 21 and 27 dBm on the fundamental, with 290 MHz still near -16 dBm.

![435 MHz. The L row shows two rejected sweeps. M falls well below its target.](tx-power/435.png)

**435 MHz.** On L the reference changed by +48 and -52 dB across the two plotted cycles. No L cycle gave a reliable ratio. On M the plots use 4 and 10 dB attenuation because the first pair lacked sensitivity. On H the 870 MHz peak moved from -28.3 dBm at 15 dB attenuation to -40.3 and -42.7 dBm at 20 dB. Analyzer distortion may contribute.

With temporary settings 100/1/5 and 130/1/5 the 435 MHz peaks were about 21 and 27 dBm. At 130/1/5, increasing internal attenuation from 8 to 16 dB reduced the 870 MHz reading by 10.5 dB while the fundamental changed by 0.5 dB. These trials left the presets unchanged.

## Reading the plots

The PC read four windows in sequence over USB, then checked the fundamental again. A cycle qualified when both reference peaks exceeded 0 dBm and agreed within 5 dB. Each trace shows the larger value per frequency from two qualified cycles, except the rejected L traces at 435 MHz. Gray lines show the median of three idle scans before and two after each burst. [Plotted values (CSV)](tx-power/spectra.csv) use the offset from each window center.

To report a harmonic in the table, both peaks had to be within 15 kHz of center and at least 10 dB above the 95th percentile of the idle samples in that window. The two levels and their ratios to the fundamental had to agree within 3 dB. These are screening criteria.

## What to verify

On H the analyzer input reached about -5 dBm, above the [tinySA recommendation for harmonic measurements](https://tinysa.org/wiki/pmwiki.php?n=Main.IMD). A repeat with a characterized filter between the power attenuator and the analyzer can test for distortion generated inside the analyzer. Reject the fundamental and correct for the filter loss at the harmonic. Retain the rated load and attenuation throughout.

Measure maximum PEP separately. Check representative voice FM and data modes on the intended build, with known path loss and adequate sensitivity. A comparison with a second calibrated instrument would help resolve the 870 MHz result. The scans above cover only H2 through H4 at two TX frequencies.
