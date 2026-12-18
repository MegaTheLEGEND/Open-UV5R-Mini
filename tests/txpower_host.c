/* gcc -std=c11 -Isrc tests/txpower_host.c -o build/txpower_host */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../tools/txpower.c"

Vfo_t gVfo;
uint16_t gTheme[THEME_COUNT];
static bool patched, writable;
static unsigned bias;
static Record data[COUNT];
static uint32_t read_data(uint32_t tag, void *b, uint32_t n)
{
	assert(tag == TAG && n == sizeof data);
	memcpy(b,data,n);
	return n;
}
static uint32_t write_data(uint32_t tag, const void *b, uint32_t n)
{
	assert(tag == TAG && n == sizeof data);
	if (!writable)
		return 0;
	memcpy(data,b,n);
	return n;
}
static uint32_t info(uint32_t *a) { *a = bias; return 130; }
static bool apply(uint32_t f, unsigned v)
{
	assert((!v && !f) || (v && v <= 130 && f == current()));
	bias = v;
	return true;
}
const void *SYS_Feature(uint16_t id, uint16_t rev)
{
	static const TxPowerApi power = { sizeof power,1,info,apply };
	static const StorageFeature_t storage = { sizeof storage,APPDATA_FEATURE_REV,read_data,write_data,NULL };
	assert(rev == (id == SYS_FEATURE_STORE ? APPDATA_FEATURE_REV : 1));
	if (id == TXPOWER_ID)
		return patched ? &power : NULL;
	return &storage;
}
void ST7735S_FillRect(uint8_t x,uint8_t y,uint8_t w,uint8_t h,uint16_t c) {}
void UI_TitleBar(const char *a,const char *b) {}
char *APPS_PutInt(char *b,int v) { return b + sprintf(b,"%d",v); }
uint8_t UI_PrintPadded(const char *t,uint8_t x,uint8_t y,uint16_t a,uint16_t b,uint8_t w)
{
	assert(strlen(t) <= w && y <= 115);
	puts(t);
	return 0;
}
int main(void)
{
	gVfo.freq = 14555000;
	enter(); tick(true); key(KEY_MENU); assert(!api && !bias);
	patched = true;
	enter(); key(KEY_MENU); assert(!bias);
	key(KEY_UP); key(KEY_9); key(KEY_MENU); assert(bias == 11);
	key(KEY_0); assert(!data[0].point && !saved());
	writable = true;
	key(KEY_0); assert(saved() == 11);
	key(KEY_2); key(KEY_9); key(KEY_MENU); key(KEY_0);
	assert(saved() == 21);
	key(KEY_3);
	for (int i=0;i<20;i++) key(KEY_9);
	key(KEY_MENU); key(KEY_0); assert(saved() == 130);
	tick(true); assert(key(KEY_EXIT) == APPS_EXIT); leave();
	enter(); assert(choice == 2 && value == 130);
	key(KEY_1); assert(value == 11 && bias == 130);
	key(KEY_5); key(KEY_DOWN); assert(value == 129);
	key(KEY_4); key(KEY_MENU); assert(!bias);
	gVfo.tx_freq = 14500000;
	key(KEY_1); key(KEY_MENU); assert(!bias);
	enter(); assert(!value);
	gVfo.tx_freq = 0; gVfo.power = 1;
	enter(); assert(!value);
	gVfo.power = 0; enter(); key(KEY_2); assert(value == 21 && !bias);
	tick(true);
	puts("PASS");
}
