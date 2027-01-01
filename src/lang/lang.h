/* The radio's own words, in the language of the build (features.mk UI_LANGUAGE). A language's file defines the ones it has;
 * en.h gives the rest, so a word with no translation shows in English. Apps and the core image are not translated. */
#ifndef LANG_LANG_H
#define LANG_LANG_H
#if UI_LANGUAGE == 1
#include "lang/es.h"
#elif UI_LANGUAGE == 2
#include "lang/de.h"
#elif UI_LANGUAGE == 3
#include "lang/pl.h"
#elif UI_LANGUAGE == 4
#include "lang/cs.h"
#elif UI_LANGUAGE == 5
#include "lang/ru.h"
#elif UI_LANGUAGE == 6
#include "lang/it.h"
#elif UI_LANGUAGE == 7
#include "lang/fr.h"
#elif UI_LANGUAGE == 8
#include "lang/tr.h"
#elif UI_LANGUAGE == 9
#include "lang/zh.h"
#endif
#include "lang/en.h"
#endif
