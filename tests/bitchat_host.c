/* The BITCHAT app (web/extra/bitchat.c) on the PC, its Bluetooth link on stdin and stdout: see tests/bitchat_host.mjs. */
#define OWN_BT
#define main preview_main
#include "extra_preview.c"
#undef main

static int up, room = 6;
int BT_AclSend(const uint8_t *d, uint16_t n, bool first)
{
	if (!up)
		return -1;
	if (!n)
		return 1;
	if (!room)
		return 0;
	room--;
	printf("out %d ", first);
	for (int i = 0; i < n; i++)
		printf("%02x", d[i]);
	printf("\n");
	return 1;
}

int main(void)
{
	char l[2000], *p;
	bool full = true;

	APP_USER.enter();
	while (fgets(l, sizeof l, stdin)) {
		l[strcspn(l, "\r\n")] = 0;
		p = l + 2;
		if (*l == 'C') {
			up = 1;
			gBtLe.conns++;
		} else if (*l == 'D')
			up = 0;
		else if (*l == 'A') {                    /* first or not, bytes */
			uint8_t b[300] = { 1, *p == '1' ? 0x20 : 0x10 };
			unsigned n = 0, v;
			for (p += 2; sscanf(p, "%2x", &v) == 1; p += 2)
				b[4 + n++] = (uint8_t)v;
			b[2] = (uint8_t)n;
			if (gBtRaw.acl)
				gBtRaw.acl(b, (uint16_t)(n + 4));
		} else if (*l == 'T')
			for (int n = atoi(p); n > 0; n--) {
				room = 6;
				(void)APP_USER.tick(full);
				full = false;
				gAppsUptimeMs += 10;
			}
		else if (*l == 'K')
			for (unsigned k = 0; k < sizeof KEYS / sizeof KEYS[0]; k++)
				if (!strcmp(p, KEYS[k].name))
					printf("key %d\n", APP_USER.key(KEYS[k].k));
		if (*l == 'M')
			for (int i = s_msgs - 1; i >= 0; i--)
				printf("msg %d %s: %s\n", W->msg[i].own, W->msg[i].who, W->msg[i].text);
		if (*l == 'P')
			for (int i = 0; i < s_peers; i++)
				printf("peer %s\n", W->peer[i].nick);
		if (*l == 'B')
			printf("bad %d\n", s_bad);
		if (*l == 'S') {                         /* sign: for a check against another one's */
			uint8_t sig[64];
			unsigned n = (unsigned)strlen(p);
			ed_sign((const uint8_t *)p, n, sig);
			printf("sig ");
			for (int i = 0; i < 64; i++)
				printf("%02x", sig[i]);
			for (int i = 0; i < 32; i++)
				printf("%s%02x", i ? "" : " ", W->pub[i]);
			printf("\n");
		}
		printf(".\n");
		fflush(stdout);
	}
	APP_USER.leave();
	printf("left %d %d\n", gBtRaw.acl != 0, bad);
	return 0;
}
