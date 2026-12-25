#ifndef PICATHUNDER_LANG_H
#define PICATHUNDER_LANG_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

enum {
    LANG_MODE_AUTO = 0,
    LANG_MODE_JA   = 1,
    LANG_MODE_EN   = 2
};

void lang_set_mode(int mode);
int  lang_get_mode(void);
int  lang_is_en(void);

/* Return English string when UI language is English, otherwise Japanese */
const wchar_t *L_(const wchar_t *ja, const wchar_t *en);

#endif /* PICATHUNDER_LANG_H */
