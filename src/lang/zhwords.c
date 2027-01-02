/* Open-UV5R-Mini: the zh build's words at run time (lang/zh_rt.h, ui/extfont.h, docs/CHINESE.md).
 *
 * Both wordings of every TR_ name sit in one table in the system image: the modules call LANG_Word through the
 * module API (module/modules.def) and carry neither string, which keeps them inside their flash units. While the
 * external flash holds the Han font pack the Chinese word is returned; without it, or when it cannot be read,
 * the English one. */
#include <stdint.h>
#include "lang/zh_rt.h"
#include "ui/extfont.h"

#define ZHWORD(name) { name##_Z, name##_E },
static const char *const s_word[][2] = { TR_WORDS(ZHWORD) };
#undef ZHWORD

const char *LANG_Word(uint16_t id)
{
	if (id >= TR_ID_COUNT)
		return "";
	return s_word[id][EXTFONT_Ok() ? 0 : 1];
}
