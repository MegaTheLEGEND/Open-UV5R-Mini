// What tests/bitchat_host.c asks of the app's own state.
#include <stdio.h>
#include <string.h>
#include "bitchat.hpp"
#pragma clang attribute pop

extern "C" void inside(char what, const char *p)
{
	if (what == 'L') {
		for (int i = 0; i < LINKS; i++)
			if (L[i].up)
				printf("link %d %s %s %s\n", L[i].handle, L[i].out ? "out" : "in", L[i].sub ? "ready" : "wait", L[i].radio ? "radio" : "-");
	}
	if (what == 't')
		printf("time %llu\n", (unsigned long long)now());
	if (what == 'M')
		for (int i = s_msgs - 1; i >= 0; i--)
			printf("msg %d %s: %s\n", W->msg[i].color == OWN, W->msg[i].who, W->msg[i].text);
	if (what == 'm')
		for (int i = s_msgs - 1; i >= 0; i--)
			printf("pm %d %s: %s\n", W->msg[i].kind, W->msg[i].who, W->msg[i].text);
	if (what == 'C')
		for (int i = 0; i < CHATS; i++)
			if (W->chat[i].on) {
				printf("chat ");
				for (int k = 0; k < 8; k++)
					printf("%02x", W->chat[i].id[k]);
				printf(" ");
				for (int k = 0; k < 32; k++)
					printf("%02X", W->chat[i].print[k]);
				printf("\n");
			}
	if (what == 'e')
		printf("edit %s\n", W->edit);
	if (what == 'i') {
		printf("id ");
		for (int k = 0; k < 8; k++)
			printf("%02x", W->id[k]);
		printf("\n");
	}
	if (what == 'P')
		for (int i = 0; i < s_peers; i++)
			printf("peer %s\n", W->peer[i].nick);
	if (what == 'B')
		printf("bad %d\n", s_bad);
	if (what == 'S') {                         /* sign: for a check against another one's */
		uint8_t sig[64];
		unsigned n = (unsigned)strlen(p);
		CRYPT_EdSign(&W->c, (const uint8_t *)p, n, W->secret, W->pub, sig);
		printf("sig ");
		for (int i = 0; i < 64; i++)
			printf("%02x", sig[i]);
		for (int i = 0; i < 32; i++)
			printf("%s%02x", i ? "" : " ", W->pub[i]);
		printf("\n");
	}
}
