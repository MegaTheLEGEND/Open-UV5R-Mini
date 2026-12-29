/* AUDIO LINK's encoder on the PC: gcc -std=c11 -Isrc -o build/audiolink_host tests/audiolink_host.c src/app/audiolink.c -lm
 * Feeds a sweep through AUDIO_Pcm8k and prints, per line, the samples it kept ("s ...") and the line ("%..."), for
 * tests/audiolink_host.py, which decodes the lines with web/lib/audio.js and compares. */
#include <math.h>
#include <stdio.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include "app/audiolink.h"
#include "driver/wire.h"
#include "radio/radio.h"

bool WIRE_StartRx(WireTap_t f) { (void)f; return false; }
void WIRE_Stop(void) {}
bool WIRE_On(void) { return false; }
void RXIN_Need(void) {}
RadioState_t RADIO_State(void) { return RADIO_RX_OPEN; }

int main(void)
{
	char line[AUDIO_LINE + 1];
	int16_t x[40];
	unsigned t = 0, kept = 0;

	AUDIO_Start();
	for (int b = 0; b < 400; b++) {          /* 2 s at 8 kHz: a 300-2500 Hz sweep, a quiet part, a loud part */
		for (int i = 0; i < 40; i++, t++) {
			double s = t / 8000.0, f = 300 + 1100 * s, a = s < 0.7 ? 8000 : s < 1.2 ? 300 : 26000;
			x[i] = (int16_t)(a * sin(2 * M_PI * f * s));
			if ((t + 1) & 3u) {               /* the ones AUDIO_Pcm8k keeps (3 of 4) */
				printf("s %d\n", x[i]);
				kept++;
			}
		}
		AUDIO_Pcm8k(x, 40);
		while (AUDIO_Line(line))
			printf("%s\n", line);
	}
	fprintf(stderr, "kept %u\n", kept);
	return 0;
}
