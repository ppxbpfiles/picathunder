#include "lang.h"

static int g_lang_mode = LANG_MODE_AUTO;
static int g_lang_en   = 0;

void lang_set_mode(int mode)
{
    if (mode < LANG_MODE_AUTO || mode > LANG_MODE_EN)
        mode = LANG_MODE_AUTO;
    g_lang_mode = mode;
    if (mode == LANG_MODE_JA) {
        g_lang_en = 0;
    } else if (mode == LANG_MODE_EN) {
        g_lang_en = 1;
    } else {
        LANGID lid = GetUserDefaultUILanguage();
        g_lang_en = (PRIMARYLANGID(lid) == LANG_JAPANESE) ? 0 : 1;
    }
}

int lang_get_mode(void)
{
    return g_lang_mode;
}

int lang_is_en(void)
{
    return g_lang_en;
}

const wchar_t *L_(const wchar_t *ja, const wchar_t *en)
{
    return g_lang_en ? en : ja;
}
