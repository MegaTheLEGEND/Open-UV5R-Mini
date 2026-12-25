#!/usr/bin/env python3
"""Exercise the actual scoped probe and the app's tick SEEK block with host mocks; no RF or flash."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
def block(s, marker):
    a = s.index(marker)
    brace = s.index("{", a)
    depth = 1
    end = brace + 1
    while depth:
        depth += (s[end] == "{") - (s[end] == "}")
        end += 1
    return s[a:end]

fm = (ROOT / "src/platform/jl_sdk/fmrx.c").read_text()
glue = (ROOT / "src/platform/jl_sdk/fm_glue.c").read_text()
app = (ROOT / "src/app/fmradio.c").read_text()
scope = glue[glue.index("static volatile uint8_t s_fm_scan_status;"):glue.index("/* ------------------------------------------------------------------------------------------- OS (DAC driver)")]
pre = r'''
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define FMRX_MIN_KHZ 64000u
#define FMRX_MAX_KHZ 108000u
#define FMRX_RX 2u
#define FM_SEEK_STEP 100u
static bool s_open=true, s_ok=true;
static uint32_t s_mode=FMRX_RX;
static uint32_t ms, calls, resets, saved, last, expected, detects, logs;
static bool debug=true;
#define DEBUG_ON debug
static char s_lb[96]; static unsigned s_ln;
static void lc(char c) { assert(s_ln < sizeof s_lb); s_lb[s_ln++]=c; }
static void ls(const char *s) { while(*s) lc(*s++); }
static void ld(uint32_t n) { char b[16]; snprintf(b,sizeof b,"%u",n); ls(b); }
static void UART_Send(const uint8_t *p, unsigned n) {
    assert(!get_fm_scan_status()); assert(n>0 && n<96);
    assert(memmem(p,n,"ret=",4)); assert(memmem(p,n," r=-93",6));
    assert(memmem(p,n," c=12",5)); assert(memmem(p,n," ms=44",6)); logs++;
}
static uint32_t SYSTEM_Ms(void) { return ms; }
static void save_scan_freq_org(uint32_t f) { assert(!get_fm_scan_status()); saved=f; }
static uint8_t fm_inside_freq_set(uint32_t f) {
    assert(get_fm_scan_status()==expected); calls++; last=f; ms+=44;
    return f==detects ? 1 : 0;
}
static int fm_inside_rssi_read(void) { assert(get_fm_scan_status()); return -93; }
static int8_t fm_inside_cnr_read(void) { assert(get_fm_scan_status()); return 12; }
static void RDS_Reset(int n) { assert(n==0 && !get_fm_scan_status()); resets++; }
'''
# Scope must precede mocks; include standard headers for the production types.
head = "#define _GNU_SOURCE\n#include <stdbool.h>\n#include <stdint.h>\n" + scope + pre
probe = block(fm, "bool FMRX_SeekProbe(")
tick = block(app, "if (s_ok && s_seek && (s_mode & FMRX_RX))")
tail = r'''
static bool s_seek, s_seek_first,s_seek_exp;
static uint32_t s_khz,s_seek_from;
static uint16_t s_seek_left;
static void freq_text(void) {}
static void hint(void) {}
static void draw(bool full) { (void)full; }
static void one_tick(void)
''' + "{\n" + tick + r'''
}
static void begin(uint32_t f,bool exp) {
    s_khz=s_seek_from=f; s_seek_first=s_seek=true; s_seek_exp=exp;
    s_seek_left=(FMRX_MAX_KHZ-FMRX_MIN_KHZ)/FM_SEEK_STEP+1u;
    expected=exp; saved=0;
}
int main(void) {
    expected=0; detects=90000;
    assert(FMRX_SeekProbe(90000,89900,false) && saved==0);
    assert(!get_fm_scan_status() && calls==1 && resets==1 && logs==1);
    expected=1; assert(!FMRX_SeekProbe(90100,90000,true) && saved==90000);
    assert(!get_fm_scan_status() && calls==2 && resets==2 && logs==2);
    assert(!FMRX_SeekProbe(90200,0,true) && saved==90000);
    s_open=false; assert(!FMRX_SeekProbe(90300,0,true)); s_open=true;
    s_mode=0; assert(!FMRX_SeekProbe(90300,0,true)); s_mode=FMRX_RX;
    assert(!FMRX_SeekProbe(0,0,true) && calls==3 && !get_fm_scan_status());
    debug=false; begin(89900,true); one_tick();
    assert(!s_seek && last==90000 && saved==89900);
    begin(108000,true); one_tick(); assert(s_seek && last==64000 && saved==64000);
    s_seek=false; uint32_t n=calls; one_tick(); assert(calls==n);
    detects=0; begin(90000,false);
    for (unsigned i=0;s_seek && i<442;i++) one_tick();
    assert(!s_seek && s_khz==90000 && saved==0);
    begin(90050,true);
    for (unsigned i=0;s_seek && i<442;i++) one_tick();
    assert(!s_seek && s_seek_left==0 && !get_fm_scan_status());
    puts("PASS: baseline/experiment status, cached signed levels, timing, origin, wrap, cancel, band limit, guards");
}
'''
with tempfile.TemporaryDirectory() as d:
    p = Path(d) / "probe.c"
    p.write_text(head + probe + tail)
    exe = Path(d) / "probe"
    subprocess.run(["gcc","-std=c11","-Wall","-Wextra","-Werror",str(p),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
