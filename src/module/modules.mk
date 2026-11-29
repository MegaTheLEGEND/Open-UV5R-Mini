# made by tools/mkapi.py from modules.def: do not edit
# the modules: where each is linked, its sources and its switch
MODULE_LIST :=
MODULE_SRC :=

MODULE_SRC += src/app/weather.c 
ifneq ($(ENABLE_APP_WEATHER),0)
MODULE_LIST += weather
endif
$(BUILD)/mod/weather.elf: MOD_ARGS := --defsym=APP_DEF=APP_WEATHER --defsym=APP_AT=0x01E39000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=1 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/weather.elf: $(BUILD)/src/app/weather.o

MODULE_SRC += src/app/heard.c 
ifneq ($(ENABLE_APP_HEARD),0)
MODULE_LIST += heard
endif
$(BUILD)/mod/heard.elf: MOD_ARGS := --defsym=APP_DEF=APP_HEARD --defsym=APP_AT=0x01E39800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=2 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/heard.elf: $(BUILD)/src/app/heard.o

MODULE_SRC += src/app/spectrum.c 
ifneq ($(ENABLE_APP_SPECTRUM),0)
MODULE_LIST += spectrum
endif
$(BUILD)/mod/spectrum.elf: MOD_ARGS := --defsym=APP_DEF=APP_SPECTRUM --defsym=APP_AT=0x01E3A000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002AF00 --defsym=APP_RAM_LEN=192 --defsym=APP_ID=3 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0102
$(BUILD)/mod/spectrum.elf: $(BUILD)/src/app/spectrum.o

MODULE_SRC += src/app/meter.c 
ifneq ($(ENABLE_APP_METER),0)
MODULE_LIST += meter
endif
$(BUILD)/mod/meter.elf: MOD_ARGS := --defsym=APP_DEF=APP_METER --defsym=APP_AT=0x01E3A800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002AFC0 --defsym=APP_RAM_LEN=256 --defsym=APP_ID=4 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0101
$(BUILD)/mod/meter.elf: $(BUILD)/src/app/meter.o

MODULE_SRC += src/app/chbook.c 
ifneq ($(ENABLE_APP_CHANNELS),0)
MODULE_LIST += chbook
endif
$(BUILD)/mod/chbook.elf: MOD_ARGS := --defsym=APP_DEF=APP_CHANNELS --defsym=APP_AT=0x01E3B000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=5 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/chbook.elf: $(BUILD)/src/app/chbook.o

MODULE_SRC += src/app/aprs.c src/radio/aprs.c
ifneq ($(ENABLE_APP_APRS),0)
MODULE_LIST += aprs
endif
$(BUILD)/mod/aprs.elf: MOD_ARGS := --defsym=APP_DEF=APP_APRS --defsym=APP_AT=0x01E4F000 --defsym=APP_UNITS=6 --defsym=APP_RAM=0x0002B0C0 --defsym=APP_RAM_LEN=1664 --defsym=APP_ID=6 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0101
$(BUILD)/mod/aprs.elf: $(BUILD)/src/app/aprs.o $(BUILD)/src/radio/aprs.o

MODULE_SRC += src/app/subghz.c src/radio/ook.c
ifneq ($(ENABLE_APP_SUBGHZ),0)
MODULE_LIST += subghz
endif
$(BUILD)/mod/subghz.elf: MOD_ARGS := --defsym=APP_DEF=APP_SUBGHZ --defsym=APP_AT=0x01E4D000 --defsym=APP_UNITS=4 --defsym=APP_RAM=0x0002B740 --defsym=APP_RAM_LEN=160 --defsym=APP_ID=7 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0100
$(BUILD)/mod/subghz.elf: $(BUILD)/src/app/subghz.o $(BUILD)/src/radio/ook.o

MODULE_SRC += src/app/morseapp.c 
ifneq ($(ENABLE_APP_MORSE),0)
MODULE_LIST += morseapp
endif
$(BUILD)/mod/morseapp.elf: MOD_ARGS := --defsym=APP_DEF=APP_MORSE --defsym=APP_AT=0x01E4C000 --defsym=APP_UNITS=2 --defsym=APP_RAM=0x0002B7E0 --defsym=APP_RAM_LEN=320 --defsym=APP_ID=8 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0101
$(BUILD)/mod/morseapp.elf: $(BUILD)/src/app/morseapp.o

MODULE_SRC += src/app/breakout.c 
ifneq ($(ENABLE_APP_BREAKOUT),0)
MODULE_LIST += breakout
endif
$(BUILD)/mod/breakout.elf: MOD_ARGS := --defsym=APP_DEF=APP_BREAKOUT --defsym=APP_AT=0x01E3B800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002B920 --defsym=APP_RAM_LEN=64 --defsym=APP_ID=9 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0100
$(BUILD)/mod/breakout.elf: $(BUILD)/src/app/breakout.o

MODULE_SRC += src/app/cwbeacon.c 
ifneq ($(ENABLE_APP_CWBEACON),0)
MODULE_LIST += cwbeacon
endif
$(BUILD)/mod/cwbeacon.elf: MOD_ARGS := --defsym=APP_DEF=APP_CWBEACON --defsym=APP_AT=0x01E3C000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002B960 --defsym=APP_RAM_LEN=256 --defsym=APP_ID=10 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0101
$(BUILD)/mod/cwbeacon.elf: $(BUILD)/src/app/cwbeacon.o

MODULE_SRC += src/app/fcopy.c 
ifneq ($(ENABLE_APP_FCOPY),0)
MODULE_LIST += fcopy
endif
$(BUILD)/mod/fcopy.elf: MOD_ARGS := --defsym=APP_DEF=APP_FCOPY --defsym=APP_AT=0x01E4B000 --defsym=APP_UNITS=2 --defsym=APP_RAM=0x0002BA60 --defsym=APP_RAM_LEN=224 --defsym=APP_ID=11 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0100
$(BUILD)/mod/fcopy.elf: $(BUILD)/src/app/fcopy.o

MODULE_SRC += src/app/snake.c 
ifneq ($(ENABLE_APP_SNAKE),0)
MODULE_LIST += snake
endif
$(BUILD)/mod/snake.elf: MOD_ARGS := --defsym=APP_DEF=APP_SNAKE --defsym=APP_AT=0x01E3C800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=12 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0101
$(BUILD)/mod/snake.elf: $(BUILD)/src/app/snake.o

MODULE_SRC += src/app/btscan.c src/bt/le_adv.c
ifneq ($(ENABLE_APP_BTSCAN),0)
MODULE_LIST += btscan
endif
$(BUILD)/mod/btscan.elf: MOD_ARGS := --defsym=APP_DEF=APP_BTSCAN --defsym=APP_AT=0x01E49000 --defsym=APP_UNITS=4 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=13 --defsym=APP_FLAGS=5 --defsym=APP_VER=0x0100
$(BUILD)/mod/btscan.elf: $(BUILD)/src/app/btscan.o $(BUILD)/src/bt/le_adv.o

MODULE_SRC += src/app/btbeacon.c src/bt/le_adv.c
ifneq ($(ENABLE_APP_BTBEACON),0)
MODULE_LIST += btbeacon
endif
$(BUILD)/mod/btbeacon.elf: MOD_ARGS := --defsym=APP_DEF=APP_BTBEACON --defsym=APP_AT=0x01E3D000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002BB40 --defsym=APP_RAM_LEN=96 --defsym=APP_ID=14 --defsym=APP_FLAGS=1 --defsym=APP_VER=0x0100
$(BUILD)/mod/btbeacon.elf: $(BUILD)/src/app/btbeacon.o $(BUILD)/src/bt/le_adv.o

MODULE_SRC += src/app/btserial.c 
ifneq ($(ENABLE_APP_BTSERIAL),0)
MODULE_LIST += btserial
endif
$(BUILD)/mod/btserial.elf: MOD_ARGS := --defsym=APP_DEF=APP_BTSERIAL --defsym=APP_AT=0x01E3D800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002BBA0 --defsym=APP_RAM_LEN=384 --defsym=APP_ID=15 --defsym=APP_FLAGS=1 --defsym=APP_VER=0x0100
$(BUILD)/mod/btserial.elf: $(BUILD)/src/app/btserial.o

MODULE_SRC += src/app/btchirp.c 
ifneq ($(ENABLE_APP_BTCHIRP),0)
MODULE_LIST += btchirp
endif
$(BUILD)/mod/btchirp.elf: MOD_ARGS := --defsym=APP_DEF=APP_BTCHIRP --defsym=APP_AT=0x01E3E000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002BD20 --defsym=APP_RAM_LEN=96 --defsym=APP_ID=16 --defsym=APP_FLAGS=1 --defsym=APP_VER=0x0100
$(BUILD)/mod/btchirp.elf: $(BUILD)/src/app/btchirp.o

MODULE_SRC += src/app/btinfo.c 
ifneq ($(ENABLE_APP_BTINFO),0)
MODULE_LIST += btinfo
endif
$(BUILD)/mod/btinfo.elf: MOD_ARGS := --defsym=APP_DEF=APP_BTINFO --defsym=APP_AT=0x01E3E800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=17 --defsym=APP_FLAGS=5 --defsym=APP_VER=0x0101
$(BUILD)/mod/btinfo.elf: $(BUILD)/src/app/btinfo.o

MODULE_SRC += src/app/sysinfo.c 
ifneq ($(ENABLE_APP_SYSINFO),0)
MODULE_LIST += sysinfo
endif
$(BUILD)/mod/sysinfo.elf: MOD_ARGS := --defsym=APP_DEF=APP_SYSINFO --defsym=APP_AT=0x01E3F000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=18 --defsym=APP_FLAGS=6 --defsym=APP_VER=0x0101
$(BUILD)/mod/sysinfo.elf: $(BUILD)/src/app/sysinfo.o

MODULE_SRC += src/app/waterfall.c 
ifneq ($(ENABLE_APP_WATERFALL),0)
MODULE_LIST += waterfall
endif
$(BUILD)/mod/waterfall.elf: MOD_ARGS := --defsym=APP_DEF=APP_WATERFALL --defsym=APP_AT=0x01E3F800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=19 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0102
$(BUILD)/mod/waterfall.elf: $(BUILD)/src/app/waterfall.o

MODULE_SRC += src/app/freqlist.c 
ifneq ($(ENABLE_APP_FREQLIST),0)
MODULE_LIST += freqlist
endif
$(BUILD)/mod/freqlist.elf: MOD_ARGS := --defsym=APP_DEF=APP_FREQLIST --defsym=APP_AT=0x01E40000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=20 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/freqlist.elf: $(BUILD)/src/app/freqlist.o

MODULE_SRC += src/app/marine.c 
ifneq ($(ENABLE_APP_MARINE),0)
MODULE_LIST += marine
endif
$(BUILD)/mod/marine.elf: MOD_ARGS := --defsym=APP_DEF=APP_MARINE --defsym=APP_AT=0x01E40800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=21 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/marine.elf: $(BUILD)/src/app/marine.o

MODULE_SRC += src/app/antenna.c 
ifneq ($(ENABLE_APP_ANTENNA),0)
MODULE_LIST += antenna
endif
$(BUILD)/mod/antenna.elf: MOD_ARGS := --defsym=APP_DEF=APP_ANTENNA --defsym=APP_AT=0x01E41000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=22 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/antenna.elf: $(BUILD)/src/app/antenna.o

MODULE_SRC += src/app/timer.c 
ifneq ($(ENABLE_APP_TIMER),0)
MODULE_LIST += timer
endif
$(BUILD)/mod/timer.elf: MOD_ARGS := --defsym=APP_DEF=APP_TIMER --defsym=APP_AT=0x01E41800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002BD80 --defsym=APP_RAM_LEN=64 --defsym=APP_ID=23 --defsym=APP_FLAGS=0 --defsym=APP_VER=0x0101
$(BUILD)/mod/timer.elf: $(BUILD)/src/app/timer.o

MODULE_SRC += src/app/hamref.c 
ifneq ($(ENABLE_APP_HAMREF),0)
MODULE_LIST += hamref
endif
$(BUILD)/mod/hamref.elf: MOD_ARGS := --defsym=APP_DEF=APP_HAMREF --defsym=APP_AT=0x01E42000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=24 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/hamref.elf: $(BUILD)/src/app/hamref.o

MODULE_SRC += src/app/dodge.c 
ifneq ($(ENABLE_APP_DODGE),0)
MODULE_LIST += dodge
endif
$(BUILD)/mod/dodge.elf: MOD_ARGS := --defsym=APP_DEF=APP_DODGE --defsym=APP_AT=0x01E42800 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=25 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/dodge.elf: $(BUILD)/src/app/dodge.o

MODULE_SRC += src/app/reflex.c 
ifneq ($(ENABLE_APP_REFLEX),0)
MODULE_LIST += reflex
endif
$(BUILD)/mod/reflex.elf: MOD_ARGS := --defsym=APP_DEF=APP_REFLEX --defsym=APP_AT=0x01E43000 --defsym=APP_UNITS=1 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=26 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/reflex.elf: $(BUILD)/src/app/reflex.o

MODULE_SRC += src/app/findhub.c 
ifneq ($(ENABLE_APP_FINDHUB),0)
MODULE_LIST += findhub
endif
$(BUILD)/mod/findhub.elf: MOD_ARGS := --defsym=APP_DEF=APP_FINDHUB --defsym=APP_AT=0x01E48000 --defsym=APP_UNITS=2 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=27 --defsym=APP_FLAGS=5 --defsym=APP_VER=0x0100
$(BUILD)/mod/findhub.elf: $(BUILD)/src/app/findhub.o

MODULE_SRC += src/app/text.c src/app/textcore.c src/radio/txt.c
ifneq ($(ENABLE_APP_TEXT),0)
MODULE_LIST += text
endif
$(BUILD)/mod/text.elf: MOD_ARGS := --defsym=APP_DEF=APP_TEXT --defsym=APP_AT=0x01E46000 --defsym=APP_UNITS=4 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=28 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/text.elf: $(BUILD)/src/app/text.o $(BUILD)/src/app/textcore.o $(BUILD)/src/radio/txt.o

MODULE_SRC += src/app/textaes.c src/app/textcore.c src/radio/txt.c src/radio/txtaes.c src/driver/aes.c
ifneq ($(ENABLE_APP_TEXTAES),0)
MODULE_LIST += textaes
endif
$(BUILD)/mod/textaes.elf: MOD_ARGS := --defsym=APP_DEF=APP_TEXTAES --defsym=APP_AT=0x01E44000 --defsym=APP_UNITS=4 --defsym=APP_RAM=0x0002A900 --defsym=APP_RAM_LEN=1536 --defsym=APP_ID=29 --defsym=APP_FLAGS=4 --defsym=APP_VER=0x0100
$(BUILD)/mod/textaes.elf: $(BUILD)/src/app/textaes.o $(BUILD)/src/app/textcore.o $(BUILD)/src/radio/txt.o $(BUILD)/src/radio/txtaes.o $(BUILD)/src/driver/aes.o
