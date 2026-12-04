/* Open-UV5R-Mini: the feature tables and SYS_Feature. See module/feature.h. */
#include "module/feature.h"
#include "app/input.h"

/* The rev of a table: the two bytes after its size (module/feature.h). Read as bytes, so no table is reached through
 * a type it is not. */
static uint16_t table_rev(const void *table)
{
	const uint8_t *b = table;
	return (uint16_t)(b[2] | (b[3] << 8));
}

const InputFeature_t INPUT_FEATURE = {
	.size = sizeof(InputFeature_t),
	.rev = INPUT_FEATURE_REV,
	.down = INPUT_Down,
	.edges = INPUT_Edges,
	.claim = INPUT_Claim,
	.release = INPUT_Release,
};

static const struct {
	uint16_t    id;
	const void *table;
} FEATURES[] = {
	{ SYS_FEATURE_INPUT, &INPUT_FEATURE },
};

const void *SYS_Feature(uint16_t id, uint16_t min_rev)
{
	for (unsigned i = 0; i < sizeof FEATURES / sizeof FEATURES[0]; i++)
		if (FEATURES[i].id == id)
			return table_rev(FEATURES[i].table) >= min_rev ? FEATURES[i].table : 0;
	return 0;
}
