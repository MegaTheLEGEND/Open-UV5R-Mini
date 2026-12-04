/* Open-UV5R-Mini: the feature tables and SYS_Feature. See module/feature.h. */
#include "module/feature.h"
#if INPUT_ENABLE
#include "app/input.h"
#endif
#include "app/io.h"
#include "app/serial.h"

/* The rev of a table: the two bytes after its size (module/feature.h). Read as bytes, so no table is reached through
 * a type it is not. */
static uint16_t table_rev(const void *table)
{
	const uint8_t *b = table;
	return (uint16_t)(b[2] | (b[3] << 8));
}

#if INPUT_ENABLE
const InputFeature_t INPUT_FEATURE = {
	.size = sizeof(InputFeature_t),
	.rev = INPUT_FEATURE_REV,
	.down = INPUT_Down,
	.edges = INPUT_Edges,
	.claim = INPUT_Claim,
	.release = INPUT_Release,
};
#endif

/* The cable as a session for the open app (app/serial.c): always in the build, refused while programming or an
 * update has the link. */
static const SerialFeature_t SERIAL_FEATURE = {
	.size = sizeof(SerialFeature_t),
	.rev = SERIAL_FEATURE_REV,
	.claim = SERIAL_Claim,
	.read = SERIAL_Read,
	.write = SERIAL_Write,
	.release = SERIAL_Release,
};

/* The pins, the wire and the clock (app/io.c). Always in the build: the allow table decides what an app may have. */
static const IoFeature_t IO_FEATURE = {
	.size = sizeof(IoFeature_t),
	.rev = IO_FEATURE_REV,
	.pin_claim = IO_Claim,
	.pin_read = IO_Read,
	.pin_write = IO_Write,
	.pin_release = IO_Release,
	.analog_stream = IO_AnalogStream,
	.analog_read = IO_AnalogRead,
	.analog_stop = IO_AnalogStop,
};

static const PerfFeature_t PERF_FEATURE = {
	.size = sizeof(PerfFeature_t),
	.rev = PERF_FEATURE_REV,
	.set = PERF_Set,
	.level = PERF_Level,
};

static const struct {
	uint16_t    id;
	const void *table;
} FEATURES[] = {
#if INPUT_ENABLE
	{ SYS_FEATURE_INPUT, &INPUT_FEATURE },
#endif
	{ SYS_FEATURE_SERIAL, &SERIAL_FEATURE },
	{ SYS_FEATURE_IO, &IO_FEATURE },
	{ SYS_FEATURE_PERF, &PERF_FEATURE },
#if !INPUT_ENABLE
	{ 0u, 0 },                            /* nothing more: SYS_Feature answers NULL for an id that is not here */
#endif
};

const void *SYS_Feature(uint16_t id, uint16_t min_rev)
{
	for (unsigned i = 0; i < sizeof FEATURES / sizeof FEATURES[0]; i++)
		if (FEATURES[i].table && FEATURES[i].id == id)
			return table_rev(FEATURES[i].table) >= min_rev ? FEATURES[i].table : 0;
	return 0;
}
