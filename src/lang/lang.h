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
#include "lang/zh_rt.h"
#endif
#include "lang/en.h"

/* The zh build has both wordings of every TR_ name (zh_rt.h) and picks one at run time (ui/extfont.h). For what must
 * be constant at compile time there are the words themselves: TR_Z(name) is the Chinese word, TR_E(name) the English
 * one, and TR_SIZE(name) a size that holds either (with its 0). On the other builds both are the build's one word. */
#if UI_LANGUAGE == 9
#include "ui/extfont.h"
#define TR_Z(name) name##_Z
#define TR_E(name) name##_E
#define TR_SIZE(name) (sizeof name##_Z > sizeof name##_E ? sizeof name##_Z : sizeof name##_E)
#else
#define TR_Z(name) name
#define TR_E(name) name
#define TR_SIZE(name) sizeof name
#endif

/* A table of words with one wording per language at compile time: the caller writes X_ITEMS(S) with S(TR_...) (and
 * S(L_...) for another such table) and makes the two arrays with WORD_TABLE(X); X is then PICK_WORDS(X) below, the
 * zh build choosing by EXTFONT_Ok() and the others taking X_Z. */
#if UI_LANGUAGE == 9
#define WORD_TABLE(name) \
	static const char *const name##_Z[] = name##_ITEMS(TR_Z); \
	static const char *const name##_E[] = name##_ITEMS(TR_E)
#define PICK_WORDS(name) (EXTFONT_Ok() ? name##_Z : name##_E)
#else
#define WORD_TABLE(name) static const char *const name##_Z[] = name##_ITEMS(TR_Z)
#define PICK_WORDS(name) name##_Z
#endif
#endif
