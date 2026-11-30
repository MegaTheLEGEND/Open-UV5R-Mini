// The system's cryptography (src/driver/crypt.c) as an app uses it, said on the cable: tests/userapp_host.mjs --emu
#include "app/userapp.h"
#include "app/monitor.h"
#include "app/scratch.h"
#include "driver/crypt.h"

#define APP_VERSION "1.0"

static void say(const char *what, const uint8_t *b, int n)
{
	for (int i = 0; i < n; i += 16) {
		char l[48], *o = Put(Put(l, "@sig "), i ? "" : what);
		for (int j = 0; j < 16 && i + j < n; j++) {
			UI_FormatHex(o, b[i + j], 2);
			o += 2;
		}
		*o = 0;
		MON_Line(l);
	}
}

static void enter(void)
{
	static const uint8_t M[] = "a message";
	uint32_t len;
	uint8_t *s = SCRATCH_Get(&len), *seven = s + 2000, *nine = s + 2040, *secret = s + 2080, *pub = s + 2150, *o = s + 2190;
	Crypt_t *w = (Crypt_t *)(void *)s;

	memset(seven, 7, 32);
	memset(nine, 9, 32);
	CRYPT_EdKey(w, seven, secret, pub);
	CRYPT_EdSign(w, M, 9, secret, pub, o);
	say("", o, 64);
	bool good = CRYPT_EdCheck(w, M, 9, o, pub);
	o[40] ^= 1;
	MON_Line(good ? "@sig check 1" : "@sig check 0");
	MON_Line(CRYPT_EdCheck(w, M, 9, o, pub) ? "@sig 1" : "@sig 0");
	(void)CRYPT_X25519(w, pub, seven, 0);
	say("", pub, 32);
	(void)CRYPT_X25519(w, pub, nine, 0);
	(void)CRYPT_X25519(w, o, seven, pub);
	say("", o, 32);
	CRYPT_Sha256(o, M, 4, M + 4, 5);
	say("", o, 32);
	CRYPT_Hmac(o, seven, M, 9, 0, 0);
	say("", o, 32);
	memcpy(o, M, 9);
	CRYPT_Seal(seven, 5, (const uint8_t *)"ad", 2, o, 9);
	say("", o, 25);
	good = CRYPT_Open(seven, 5, (const uint8_t *)"ad", 2, o, 9) && o[0] == 'a' && o[8] == 'e';
	MON_Line(good ? "@sig open 1" : "@sig open 0");
	CRYPT_Seal(seven, 5, (const uint8_t *)"ad", 2, o, 9);
	o[3] ^= 1;
	MON_Line(CRYPT_Open(seven, 5, (const uint8_t *)"ad", 2, o, 9) ? "@sig 1" : "@sig 0");
}

static void leave(void) { }
static AppsResult_t key(KEY_Code_t k) { return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY; }
static AppsResult_t tick(bool full)
{
	if (full)
		Clear("CRYPT", "");
	return APPS_STAY;
}

USER_APP("CRYPT", enter, key, tick, leave, "A TEST");
