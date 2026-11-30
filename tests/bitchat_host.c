/* The BITCHAT app (bitchat.c of UV-5R-Mini-Apps) on the PC, its Bluetooth link on stdin and stdout: see tests/bitchat_host.mjs. */
#define OWN_BT
#define OWN_LL
#define main preview_main
#include "extra_preview.c"
#undef main

static int up, scanning, adverts;
static BT_LeReport_t rep[8];
static int rep_n;
static int gone[64], gone_n;
int le_hci_send_acl_packet(const uint8_t *p, uint16_t n)
{
	printf("out %d %d ", p[0] | (p[1] & 15) << 8, !(p[1] & 0x10));
	for (int i = 4; i < n; i++)
		printf("%02x", p[i]);
	printf("\n");
	if (gone_n < 64)
		gone[gone_n++] = p[0] | (p[1] & 15) << 8;
	return 0;
}
int ll_hci_create_conn(const uint8_t *c, const uint8_t *a)
{
	printf("connect %d ", c[0] | c[1] << 8);
	for (int i = 6; i >= 1; i--)
		printf("%02x", a[i]);
	printf(" %d\n", a[0]);
	return 0;
}
int ll_hci_create_conn_cancel(void) { printf("cancel\n"); return 0; }
int ll_hci_disconnect(uint16_t h, uint8_t why) { printf("disc %d %d\n", h, why); return 0; }
bool BT_Raw(bool h) { up = h; if (h) adverts++; printf(h ? "adv\n" : "stop\n"); return true; }
bool BT_LeScanStart(bool a) { (void)a; scanning = 1; rep_n = 0; printf("scan 1\n"); return true; }
void BT_LeScanStop(void) { scanning = 0; rep_n = 0; printf("scan 0\n"); }
bool BT_LePoll(BT_LeReport_t *r)
{
	if (!rep_n)
		return false;
	*r = rep[0];
	memmove(rep, rep + 1, (size_t)--rep_n * sizeof *rep);
	return true;
}
static unsigned bytes(const char *p, uint8_t *b)
{
	unsigned n = 0, v;
	for (; sscanf(p, "%2x", &v) == 1; p += 2)
		b[n++] = (uint8_t)v;
	return n;
}

int main(int argc, char **argv)
{
	for (int n = argc > 1 ? atoi(argv[1]) : 0; n > 0; n--)
		(void)pc_random(9);
	if (argc > 2)
		NAME_Set(argv[2]);
	gAppsUptimeMs += argc > 1 ? 137u * (unsigned)atoi(argv[1]) : 0u;
	char l[2000], *p;
	bool full = true;

	APP_USER.enter();
	while (fgets(l, sizeof l, stdin)) {
		l[strcspn(l, "\r\n")] = 0;
		p = l + 2;
		if (*l == 'E') {                         /* an event */
			uint8_t b[300];
			unsigned n = bytes(p, b);
			if (gBtRaw.evt)
				printf("taken %d\n", gBtRaw.evt(b, (uint16_t)n));
		} else if (*l == 'R') {                  /* heard: address, type, data */
			uint8_t b[64];
			unsigned n = bytes(p, b);
			if (scanning && rep_n < 8) {
				BT_LeReport_t *r = &rep[rep_n++];
				memcpy(r->addr, b, 6);
				r->addr_type = 1;
				r->type = b[6];
				r->len = (uint8_t)(n - 7);
				memcpy(r->data, b + 7, n - 7);
			}
		} else if (*l == 'A') {                  /* handle, first or not, bytes */
			uint8_t b[300];
			int h, first, at = 0;
			sscanf(p, "%d %d %n", &h, &first, &at);
			unsigned n = bytes(p + at, b + 4);
			b[0] = (uint8_t)h;
			b[1] = first ? 0x20 : 0x10;
			b[2] = (uint8_t)n;
			b[3] = 0;
			if (gBtRaw.acl)
				gBtRaw.acl(b, (uint16_t)(n + 4));
		} else if (*l == 'a') {                  /* how it advertises */
			printf("data ");
			for (int i = 0; i < gBtRaw.adv_len; i++)
				printf("%02x", gBtRaw.adv[i]);
			printf("\n");
		} else if (*l == 'L') {
			for (int i = 0; i < LINKS; i++)
				if (L[i].up)
					printf("link %d %s %s %s\n", L[i].handle, L[i].out ? "out" : "in", L[i].sub ? "ready" : "wait", L[i].radio ? "radio" : "-");
		} else if (*l == 't')
			printf("time %llu\n", (unsigned long long)now());
		else if (*l == 'T')
			for (int n = atoi(p); n > 0; n--) {
				for (; gone_n; gone_n--) {
					uint8_t e[7] = { 0x13, 5, 1, (uint8_t)gone[gone_n - 1], 0, 1, 0 };
					(void)gBtRaw.evt(e, 7);
				}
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
				printf("msg %d %s: %s\n", W->msg[i].color == OWN, W->msg[i].who, W->msg[i].text);
		if (*l == 'm')
			for (int i = s_msgs - 1; i >= 0; i--)
				printf("pm %d %s: %s\n", W->msg[i].kind, W->msg[i].who, W->msg[i].text);
		if (*l == 'C')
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
		if (*l == 'W') {                         /* the screen, as a picture */
			FILE *f = fopen(p, "wb");
			fprintf(f, "P6 128 128 255 ");
			for (int i = 0; i < 128 * 128; i++) {
				uint16_t c = fb[i / 128][i % 128];
				fputc(c >> 11 << 3, f);
				fputc((c >> 5 & 63) << 2, f);
				fputc((c & 31) << 3, f);
			}
			fclose(f);
		}
		if (*l == 'e')
			printf("edit %s\n", W->edit);
		if (*l == 'i') {
			printf("id ");
			for (int k = 0; k < 8; k++)
				printf("%02x", W->id[k]);
			printf("\n");
		}
		if (*l == 'P')
			for (int i = 0; i < s_peers; i++)
				printf("peer %s\n", W->peer[i].nick);
		if (*l == 'B')
			printf("bad %d\n", s_bad);
		if (*l == 'S') {                         /* sign: for a check against another one's */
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
		printf(".\n");
		fflush(stdout);
	}
	APP_USER.leave();
	printf("left %d %d\n", gBtRaw.acl != 0 || gBtRaw.evt != 0 || up, bad);
	return 0;
}
