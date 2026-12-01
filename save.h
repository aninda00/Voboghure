#ifndef VOBOGHURE_SAVE_H
#define VOBOGHURE_SAVE_H

#include "map.h"

#include <stddef.h>

#define VOBOGHURE_SAVE_FILE "voboghure.sav"

int save_load(const char *path, GameMap **current_map,
              char *error, size_t error_size);
int save_write(const char *path, const GameMap *current_map,
               char *error, size_t error_size);

#endif
