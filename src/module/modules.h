/* made by tools/mkapi.py from modules.def: do not edit */
#ifndef MODULE_MODULES_H
#define MODULE_MODULES_H

#define API_MAJOR 1u
#define API_COUNT 137u
enum {
	MOD_WEATHER = 1,
	MOD_HEARD = 2,
	MOD_SPECTRUM = 3,
	MOD_METER = 4,
	MOD_CHANNELS = 5,
	MOD_APRS = 6,
	MOD_SUBGHZ = 7,
	MOD_MORSE = 8,
	MOD_BREAKOUT = 9,
	MOD_CWBEACON = 10,
	MOD_FCOPY = 11,
	MOD_SNAKE = 12,
	MOD_BTSCAN = 13,
	MOD_BTBEACON = 14,
	MOD_BTSERIAL = 15,
	MOD_BTCHIRP = 16,
	MOD_BTINFO = 17,
	MOD_SYSINFO = 18,
	MOD_WATERFALL = 19,
	MOD_FREQLIST = 20,
	MOD_MARINE = 21,
	MOD_ANTENNA = 22,
	MOD_TIMER = 23,
	MOD_HAMREF = 24,
	MOD_DODGE = 25,
	MOD_REFLEX = 26,
	MOD_FINDHUB = 27,
	MOD_TEXT = 28,
	MOD_TEXTAES = 29,
};
#define MOD_RAM        0x0002A900u   /* the modules' RAM: the shared area, then each one's own */
#define MOD_RAM_SHARED 0x600u
#define MOD_RAM_END    0x0002BDC0u

#endif
