#!/usr/bin/env python3
"""HEARD (src/app/heard.c) and its list (APP_Heard, since_put in src/app/app.c) on the PC: more receptions than the screen has rows, scrolled
through, and one picked. python tests/heard_host.py"""
import os, re, subprocess
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
app = open('src/app/app.c', encoding='utf8').read()
a = app.index('/* ---- receptions, for HEARD */')
code = app[a:app.index('static void heard_tick(void)', a)]
C = '''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app/heard.c"
#undef __attribute__
#define section(x) unused
uint32_t gAppsUptimeMs = 1000000, gAppsTune; __typeof__(gAppTickMs) gAppTickMs = 10; int gAppsChannel;
%s
static char rows[7][32];
static int marked;
uint8_t UI_PrintPadded(const char *s, uint8_t x, uint8_t y, uint16_t c, uint16_t b, uint8_t n)
{ (void)x; (void)b; assert(strlen(s) <= n); if (y < 100) { strcpy(rows[(y - 15) / 12], s); if (c == COLOR_WARN) marked = (y - 15) / 12; } return 0; }
uint8_t UI_PrintString(const char *s, uint8_t x, uint8_t y, uint16_t c, uint16_t b, uint8_t k) { (void)s; (void)x; (void)y; (void)c; (void)b; (void)k; return 0; }
void UI_TitleBar(const char *a, const char *b) { (void)a; (void)b; }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
char *UI_FormatDec(char *b, uint32_t v, uint8_t d) { b[d] = 0; while (d--) { b[d] = (char)('0' + v %% 10); v /= 10; } return b; }
char *APPS_PutInt(char *o, int v) { return o + sprintf(o, "%%d", v); }
char *APPS_FormatMhz(char *o, uint32_t f) { return o + sprintf(o, "%%u.%%03u", f / 100000, f %% 100000 / 100); }
static void hear(uint32_t f, int ch, uint32_t at)
{
	for (unsigned i = HEARD_MAX - 1u; i; i--) s_heard.h[i] = s_heard.h[i - 1u];
	if (s_heard.n < HEARD_MAX) s_heard.n++;
	s_heard.h[0] = (Reception_t){ .freq = f, .ch = (int16_t)ch, .len_ms = 3000, .end = at };
	since_put(f, ch, at);
}
int main(void)
{
	Reception_t h;
	enter(); tick(true);
	assert(!APP_Heard(0, &h) && !APP_Heard(7, &h) && !APP_Heard(-1, &h));
	for (int i = 0; i < 60; i++) hear(44600000u + 1250u * (unsigned)i, i & 1 ? i : -1, 1000u * (unsigned)(i + 1));
	hear(44600000u + 1250u * 30u, -1, 61000);            /* 30 again: once in the list, at the top */
	uint32_t last = 0xFFFFFFFFu; int n = 0;
	for (; APP_Heard(n, &h); n++) {
		assert(h.end < last && (n < 7) == (h.len_ms != 0));
		assert(n ? h.freq != 44637500u : h.freq == 44637500u);
		last = h.end;
	}
	assert(n == 48);
	enter(); tick(true);
	puts(rows[0]);
	assert(marked == 0);
	for (int i = 0; i < 60; i++) key(KEY_ACT_DOWN);
	assert(s_sel == 47 && marked == 6);
	puts(rows[6]);
	APP_Heard(47, &h);
	AppsResult_t r = key(KEY_ACT_MENU);
	assert(h.ch >= 0 ? r == APPS_CHANNEL && gAppsChannel == h.ch : r == APPS_TUNE && gAppsTune == h.freq);
	for (int i = 0; i < 10; i++) key(KEY_ACT_UP);
	assert(s_sel == 37 && s_top == 37 && marked == 0);
	for (int i = 0; i < 60; i++) key(KEY_ACT_UP);
	assert(s_sel == 0 && s_top == 0);
	key(KEY_ACT_DOWN); key(KEY_0);
	assert(!APP_Heard(0, &h) && s_sel == 0 && s_top == 0);
	puts("heard_host: all passed");
	return 0;
}
''' % re.sub(r' __attribute__\(\(section\("[^"]*"\)\)\)', '', code)
os.makedirs('build/host', exist_ok=True)
open('build/host/heard_host.c', 'w', encoding='utf8').write(C)
exe = os.path.join(ROOT, 'build', 'host', 'heard_host' + ('.exe' if os.name == 'nt' else ''))
subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-Wno-unused-function', '-DAPP_HEARD_ENABLE=1', '-Isrc', 'build/host/heard_host.c', '-o', exe], check=True)
subprocess.run([exe], check=True)
