/* Open-UV5R-Mini: the radio's contacts as levels and edges, to an app that claims them (app/input.c).
 *
 * An app used to see the keypad only as key() calls, and PTT never: PTT closed the app. This is the input feature
 * behind SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV). An app that claims a contact has it: the core does not act
 * on it (a claimed PTT does not key the radio, a claimed key is not delivered to key()), and no other app can claim it
 * while it does. Claims last until the app goes: leave, EXIT, eviction, the power switch and an empty battery all end
 * them (app.c). A PTT still held when the app goes stays the radio's only after it has been let go, so a contact held
 * through EXIT does not become voice PTT on the next tick.
 *
 * Contacts: the keypad's codes are their own bit (KEY_1 is bit 9, and so on), and PTT-A and PTT-B are above them. The
 * power switch is not a contact: INPUT_POWER's bit is refused, and is never in INPUT_ALL or in what down() returns.
 * Neither is EXIT: an app always has a way out, whatever it claims. */
#ifndef APP_INPUT_H
#define APP_INPUT_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/keyboard.h"
#include "module/feature.h"

#define INPUT_PTT_A 24u
#define INPUT_PTT_B 25u
#define INPUT_POWER 26u               /* refused: the power switch stays the core's */
#define INPUT_BIT(c) (1ul << (c))
#define INPUT_PTT   (INPUT_BIT(INPUT_PTT_A) | INPUT_BIT(INPUT_PTT_B))
#define INPUT_ALL   (0x001FFFFFul | INPUT_PTT)         /* every contact there is: bits 0-20, 24, 25 */

#define INPUT_FEATURE_REV 1u
#define INPUT_EDGE_MAX 16u            /* the ring of changes: a reader slower than this loses the oldest, not the newest */

/* One contact changing. ms is the system's millisecond count when it happened: a later edge has a larger number. */
typedef struct {
	uint8_t  contact;             /* KEY_1, or INPUT_PTT_A */
	bool     down;                /* true: pressed; false: let go */
	uint32_t ms;
} InputEdge_t;

/* SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV). Size first, then the revision; members are only added at the end. */
typedef struct {
	uint16_t size;
	uint16_t rev;
	uint32_t (*down)(void);                        /* every contact down now, one bit each */
	uint8_t  (*edges)(InputEdge_t *out, uint8_t max);   /* the changes since the last call, oldest first; up to max */
	bool     (*claim)(uint32_t mask);               /* false: one of them is claimed already */
	void     (*release)(uint32_t mask);
} InputFeature_t;

/* An app reads these, so their layout is fixed: on a radio (4-byte pointers) the table is 20 bytes and an edge is 8.
 * Adding a member at the end of the table is a new revision; anything else stops the build here. */
#ifdef __cplusplus
static_assert(sizeof(void *) != 4 || sizeof(InputFeature_t) == 20, "InputFeature_t: the input table's layout changed");
static_assert(sizeof(void *) != 4 || sizeof(InputEdge_t) == 8, "InputEdge_t: an edge's layout changed");
#else
_Static_assert(sizeof(void *) != 4 || sizeof(InputFeature_t) == 20, "InputFeature_t: the input table's layout changed");
_Static_assert(sizeof(void *) != 4 || sizeof(InputEdge_t) == 8, "InputEdge_t: an edge's layout changed");
#endif

/* The core's side: app.c calls INPUT_Tick every tick with the debounced contacts, and INPUT_Reset when an app goes. */
void     INPUT_Tick(uint32_t ms, KEY_Code_t held, bool ptt_a, bool ptt_b);
uint32_t INPUT_Down(void);
uint8_t  INPUT_Edges(InputEdge_t *out, uint8_t max);
bool     INPUT_Claim(uint32_t mask);
void     INPUT_Release(uint32_t mask);
bool     INPUT_Taken(uint32_t mask);               /* claimed, or held since an app left: not the radio's */
void     INPUT_Reset(void);

#endif
