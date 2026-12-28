#!/usr/bin/env python3
"""PC test of FM SEEK: the scan status is set only inside FMRX_Seek, and the app's search passes its origin, wraps and
ends. The real code of fmrx.c, fm_glue.c and fmradio.c with mocks. python tests/fm_seek_host.py"""
from pathlib import Path
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def block(s, marker):
    a = s.index(marker)
    end = s.index('{', a) + 1
    depth = 1
    while depth:
        depth += (s[end] == '{') - (s[end] == '}')
        end += 1
    return s[a:end]


def source(path):
    return (ROOT / path).read_text(encoding='utf-8')


glue = source('src/platform/jl_sdk/fm_glue.c')
scope = '\n'.join(line for line in glue.splitlines() if 's_fm_scan_status' in line)
probe = block(source('src/platform/jl_sdk/fmrx.c'), 'bool FMRX_Seek(')
tick = block(source('src/app/fmradio.c'), 'if (s_ok && s_seek && (s_mode & FMRX_RX))')

code = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define FMRX_MIN_KHZ 64000u
#define FMRX_MAX_KHZ 108000u
#define FMRX_RX 2u
#define FM_SEEK_STEP 100u
''' + scope + r'''
static bool s_open = true, s_ok = true, s_seek, s_seek_first;
static uint32_t s_mode = FMRX_RX, s_khz, s_seek_from, calls, saved, station;
static uint16_t s_seek_left;
static void save_scan_freq_org(uint32_t f) { saved = f; }
static uint8_t fm_inside_freq_set(uint32_t f) { assert(get_fm_scan_status()); calls++; return f == station; }
static void RDS_Reset(int n) { (void)n; }
static void FMWEAK_Reset(void) {}
static void freq_text(void) {}
static void hint(void) {}
static void draw(bool full) { (void)full; }
''' + probe + '''
static void one_tick(void)
{
''' + tick + r'''
}
static void begin(uint32_t f)
{
	s_khz = s_seek_from = f;
	s_seek = s_seek_first = true;
	s_seek_left = (FMRX_MAX_KHZ - FMRX_MIN_KHZ) / FM_SEEK_STEP + 1u;
	saved = 0;
}
int main(void)
{
	assert(!get_fm_scan_status());
	station = 90000; begin(89900); one_tick();
	assert(!s_seek && s_khz == 90000 && saved == 89900 && !get_fm_scan_status());
	begin(108000); one_tick();                       /* wraps: the origin starts again */
	assert(s_seek && s_khz == 64000 && saved == 64000);
	station = 0; begin(90000);                       /* nothing on the air: once round, then stop */
	for (unsigned i = 0; s_seek && i < 500; i++) one_tick();
	assert(!s_seek && s_khz == 90000);
	begin(90050);                                    /* off the grid: the count ends it */
	for (unsigned i = 0; s_seek && i < 500; i++) one_tick();
	assert(!s_seek && s_seek_left == 0);
	uint32_t n = calls;
	s_mode = 0; assert(!FMRX_Seek(90000, 0)); s_mode = FMRX_RX;
	assert(!FMRX_Seek(0, 0) && calls == n && !get_fm_scan_status());
	puts("fm_seek_host: all passed");
	return 0;
}
'''
os.chdir(ROOT)
Path('build').mkdir(exist_ok=True)
Path('build/fm_seek_host.c').write_text(code, encoding='utf-8')
subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', 'build/fm_seek_host.c', '-o', 'build/fm_seek_host'], check=True)
subprocess.run([str(ROOT / 'build' / 'fm_seek_host')], check=True)
