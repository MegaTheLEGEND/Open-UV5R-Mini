/* Open-UV5R-Mini: the values of NRF radios (stock V0.27; src/variant.h). Linked into NRF images only. */
#include "variant.h"

const Variant_t gVariant = {
	.target   = "NRF V0.27 HW V1.7",
	.vm_addr  = 0x94000u,   /* + 0x6A000 */
	.vm_end   = 0xFE000u,
	.reg37    = 0x1D0Fu,
	.mic_mask = 0x1Fu,
};

const char UPDATE_Marker[] = "OPENUV5R-UPDATE-MODE/1 writes=1000-7C000,FA000-FE000;";
