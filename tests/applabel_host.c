/* Host test for app_label() cut out of src/app/app.c by tests/applabel_host.py: an app of the external flash that is
 * not in the run slot yet has no ModHead_t (loader.c); it keeps its own name and is not taken for id 0 (FM radio). */
#include <stdio.h>
#include <string.h>

typedef struct AppDef_t { const char *name; } AppDef_t;
typedef struct ModHead_t { unsigned char id; } ModHead_t;
#define MOD_FMRADIO 0
#define MOD_SPECTRUM 3
#define MOD_FCOPY 11

static const char *const TR_FM_RADIO = "FM广播";
static const char *const TR_SPECTRUM = "频谱";
static const char *const TR_APP_FCOPY = "频率复制";
static const ModHead_t *g_head;

const ModHead_t *MODULES_HeadOf(const AppDef_t *def) { (void)def; return g_head; }

#include "app_label.inc"

static int fails;

static void expect(const char *what, const char *got, const char *want)
{
	if (!got || strcmp(got, want)) {
		printf("FAIL %s: got \"%s\", want \"%s\"\n", what, got ? got : "(null)", want);
		fails++;
	}
}

int main(void)
{
	static const AppDef_t shelf = { "SNAKE" };
	static const AppDef_t other = { "P25" };
	static const ModHead_t fm = { MOD_FMRADIO }, spec = { MOD_SPECTRUM }, fcopy = { MOD_FCOPY }, p25 = { 30 };

	g_head = 0;      /* an app of the shelf, not in the run slot: only its name is there */
	expect("shelf app keeps its own name", app_label(&shelf), "SNAKE");
	g_head = &fm;    expect("FM radio (id 0)", app_label(&other), "FM广播");
	g_head = &spec;  expect("SPECTRUM", app_label(&other), "频谱");
	g_head = &fcopy; expect("FCOPY", app_label(&other), "频率复制");
	g_head = &p25;   expect("another app", app_label(&other), "P25");
	g_head = 0;      expect("no app", app_label(0), "");
	g_head = &p25;   expect("no app, a head", app_label(0), "");
	if (!fails)
		printf("all passed\n");
	return fails ? 1 : 0;
}
