// KEYS: every contact the radio has (the keypad, PTT-A, PTT-B) as a level and as edges, through the input feature.
//
// PTT normally keys the radio and closes an app; here the app claims it, so a press counts in this list and the radio
// stays as it is. A system without the feature answers SYS_Feature with nothing: the app then shows only what key()
// delivers, and PTT does what it always did.
#include "app/userapp.h"

#define APP_VERSION "1.0"   // raise it when you change the app

static const InputFeature_t *s_in;   // the system's input feature, or 0 on one without it
static int      s_a, s_b, s_keys;    // presses since the app opened
static uint32_t s_ms;                // the time of the newest edge
static bool     s_redraw;

static void enter(void)              // the app opens
{
	const InputFeature_t *f = (const InputFeature_t *)SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV);

	// size: what the system's table holds, which may be shorter than ours. claim: the PTTs are ours from here.
	s_in = f && f->size >= sizeof(InputFeature_t) && f->claim(INPUT_PTT) ? f : 0;
	s_a = s_b = s_keys = 0;
	s_ms = 0;
	s_redraw = true;
}

static void leave(void)              // the app closes: hand the PTTs back
{
	if (s_in)
		s_in->release(INPUT_PTT);
	s_in = 0;
}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (!s_in && (k == KEY_ACT_UP || k == KEY_ACT_DOWN))
		s_keys++;                    // no feature: the keys it does deliver
	s_redraw = true;
	return APPS_STAY;
}

static AppsResult_t tick(bool full)  // about every 10 ms; full: the whole screen has to be drawn
{
	char b[22], *o;

	if (s_in) {                      // the edges since the last tick; a press is down and a let-go is not
		InputEdge_t e[8];
		uint8_t n = s_in->edges(e, 8);

		for (uint8_t i = 0; i < n; i++)
			if (e[i].down) {
				if (e[i].contact == INPUT_PTT_A)
					s_a++;
				else if (e[i].contact == INPUT_PTT_B)
					s_b++;
				else
					s_keys++;
				s_ms = e[i].ms;
			}
	}
	if (full)
		Clear("KEYS", s_in ? "" : "NO INPUT FEATURE");
	if (full || s_redraw) {
		s_redraw = false;
		PrintBig(40, "KEYS", COLOR_ACCENT);
		o = PutInt(Put(b, "A "), s_a);
		o = PutInt(Put(o, "  B "), s_b);
		Print(5, b, COLOR_TEXT);
		o = PutInt(Put(b, "KEYS "), s_keys);
		o = PutInt(Put(o, "  AT "), (int)(s_ms % 100000u));
		Print(7, b, COLOR_TEXT);
		Print(9, "EXIT   LEAVE", COLOR_DIM);
	}
	return APPS_STAY;
}

USER_APP("KEYS", enter, key, tick, leave, "READS THE KEYPAD\nAND BOTH PTTs\nEXIT   LEAVE");
