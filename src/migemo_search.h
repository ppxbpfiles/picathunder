#ifndef PICATHUNDER_MIGEMO_SEARCH_H
#define PICATHUNDER_MIGEMO_SEARCH_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/*
 * C/Migemo incremental search engine:
 * - Dynamically loads migemo.DLL next to picathunder.exe (64-bit)
 * - Auto-detects dict\UTF-8\migemo-dict (or dict\migemo-dict / dict\cp932\migemo-dict)
 * - Falls back to built-in Romaji -> Hiragana/Katakana matcher if DLL/dict not found
 */

typedef struct MigemoMatcher MigemoMatcher;

void migemo_search_set_extra_dir(const wchar_t *dir);
void migemo_search_init(void);
void migemo_search_shutdown(void);
int  migemo_search_has_dll(void);

/* Compile query string into reusable matcher (caller frees with migemo_matcher_free) */
MigemoMatcher *migemo_matcher_compile(const wchar_t *query);
void           migemo_matcher_free(MigemoMatcher *m);

/* Returns 1 if text matches compiled Migemo query, 0 otherwise */
int            migemo_matcher_match(const MigemoMatcher *m, const wchar_t *text);

#endif /* PICATHUNDER_MIGEMO_SEARCH_H */
