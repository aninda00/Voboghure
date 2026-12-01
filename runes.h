#ifndef VOBOGHURE_RUNES_H
#define VOBOGHURE_RUNES_H

#include "map.h"

#include <stddef.h>

typedef enum {
    RUNE_CMD_NOT_HANDLED,
    RUNE_CMD_HANDLED
} RuneCommandResult;

typedef struct {
    RuneCommandResult (*command)(GameMap *map, const char *args,
                                 char *message, size_t message_size);
    void (*after_move)(GameMap *map, int dx, int dy,
                       char *message, size_t message_size);
    char (*effective_tile)(const GameMap *map, int x, int y, char base_tile);
    void (*on_enter)(GameMap *map, int x, int y,
                     char *message, size_t message_size);
    void (*on_map_exit)(GameMap *map);
} RuneOps;

const RuneOps *rune_mirror_ops(void);
const RuneOps *rune_echo_ops(void);
const RuneOps *rune_tide_ops(void);
const RuneOps *rune_weigh_ops(void);

RuneCommandResult runes_command(GameMap *map, const char *command,
                                char *message, size_t message_size);
void runes_after_move(GameMap *map, int dx, int dy,
                      char *message, size_t message_size);
char runes_effective_tile(const GameMap *map, int x, int y, char base_tile);
void runes_on_enter(GameMap *map, int x, int y,
                    char *message, size_t message_size);
void runes_on_map_exit(GameMap *map);
const char *rune_type_name(RuneType type);

#endif
