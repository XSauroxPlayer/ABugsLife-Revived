#pragma once
/* game.c: A Bug's Life builds, virtual CD and per-language data */
void game_init(const char *dir, const char *ini);
const char *game_language(void);        /* "en" or "it" */
