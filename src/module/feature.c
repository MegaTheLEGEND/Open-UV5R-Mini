/* Open-UV5R-Mini: the feature tables and SYS_Feature. See module/feature.h. */
#include "module/feature.h"
#include "app/input.h"

/* The start every table has (module/feature.h): SYS_Feature needs no more than this. */
typedef struct {
	uint16_t size;
	uint16_t rev;
} FeatureTable_t;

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
		if (FEATURES[i].id == id) {
			const FeatureTable_t *t = FEATURES[i].table;
			return t->rev >= min_rev ? t : 0;
		}
	return 0;
}
