/* Open-UV5R-Mini: which kind of UV-5R Mini this build is for (AGENTS.md rule 4: never cross them).
 *
 *   make                 NRF  (stock V0.27): the default, the only kind tried on a radio
 *   make RADIO=nrfb      NRFB (stock V0.04): RADIO_NRFB=1, its own build directory and .ufw (Makefile)
 *
 * The board is the same (docs/RE-NOTES.md, "NRF (V0.27) and NRFB (V0.04)"); calibration, channels and settings sit
 * at the same external-flash addresses (Codeplug Studio traced them on V0.04). What differs:
 *   - the internal flash's VM area (settings store; the update loader is parked at its top): NRF 0x94000 + 0x6A000,
 *     NRFB 0x95000 + 0x68000 (the stock files' app-area directories). On NRFB the stock allocator, run in the
 *     emulator, put the loader header at 0xF91BC and the record at 0xFCF00: the NRF rule, from VM's end;
 *   - BK4819 REG_37 (the TX/RX switch and init): 0x1D0F on NRF, 0x9D1F on NRFB (all three stock writes);
 *   - the mic sensitivity calibration byte (external 0xF210): 5 bits on V0.27, 6 on V0.04. */
#ifndef VARIANT_H
#define VARIANT_H

#ifndef RADIO_NRFB
#define RADIO_NRFB 0
#endif

#if RADIO_NRFB
#define VARIANT_TARGET   "NRFB V0.04 HW V1.7"
#define VARIANT_VM_ADDR  0x95000u
#define VARIANT_VM_END   0xFD000u
#define VARIANT_REG37    0x9D1Fu
#define VARIANT_MIC_MASK 0x3Fu
#else
#define VARIANT_TARGET   "NRF V0.27 HW V1.7"
#define VARIANT_VM_ADDR  0x94000u
#define VARIANT_VM_END   0xFE000u
#define VARIANT_REG37    0x1D0Fu
#define VARIANT_MIC_MASK 0x1Fu
#endif

#endif
