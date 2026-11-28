/* Open-UV5R-Mini: the values of NRFB radios (stock V0.04; src/variant.h). Linked into NRFB images only. The stock
 * V0.04 allocator, run in the emulator, puts the loader header at 0xF91BC and the record at 0xFCF00 (RE-NOTES). */
#include "variant.h"
#include "module/map.h"

const uint32_t gVariantKind __attribute__((section(".syshead.kind"), used)) = SYS_KIND_NRFB;

const Variant_t gVariant = {
	.target   = "NRFB V0.04 HW V1.7",
	.vm_addr  = 0x95000u,   /* + 0x68000 */
	.vm_end   = 0xFD000u,
	.reg37    = 0x9D1Fu,
	.mic_mask = 0x3Fu,
};

const char UPDATE_Marker[] = "OPENUV5R-UPDATE-MODE/1 writes=9000-7A000,F9000-FD000;";
