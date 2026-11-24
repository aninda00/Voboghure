#include "map.h"
#include "runes.h"

#include <ctype.h>
#include <stdio.h>

static int is_place_argument(const char *args)
{
    static const char expected[] = "place";

    if (args == NULL) {
        return 0;
    }
    while (isspace((unsigned char)*args)) {
        args++;
    }
    for (size_t i = 0; i < sizeof(expected) - 1; i++) {
        if (args[i] == '\0' ||
            tolower((unsigned char)args[i]) != expected[i]) {
            return 0;
        }
    }
    args += sizeof(expected) - 1;
    while (isspace((unsigned char)*args)) {
        args++;
    }
    return *args == '\0';
}

static RuneCommandResult weigh_command(GameMap *map, const char *args,
                                       char *message, size_t message_size)
{
    if (!is_place_argument(args)) {
        return RUNE_CMD_NOT_HANDLED;
    }
    if (map == NULL) {
        if (message_size > 0) {
            (void)snprintf(message, message_size, "The scale is unavailable.");
        }
        return RUNE_CMD_HANDLED;
    }
    if (map->weigh_item_index < 0 ||
        map->weigh_item_index >= map->item_count) {
        if (message_size > 0) {
            (void)snprintf(message, message_size,
                           "The scale has no item assigned.");
        }
        return RUNE_CMD_HANDLED;
    }

    MapItem *item = &map->items[map->weigh_item_index];
    if (map->weigh_placed || item->placed) {
        if (message_size > 0) {
            (void)snprintf(message, message_size,
                           "The item is already on the scale.");
        }
        return RUNE_CMD_HANDLED;
    }
    if (map->weigh_scale_x < 0 || map->weigh_scale_y < 0 ||
        map->player_x != map->weigh_scale_x ||
        map->player_y != map->weigh_scale_y) {
        if (message_size > 0) {
            (void)snprintf(message, message_size,
                           "Stand on the marked scale to place the item.");
        }
        return RUNE_CMD_HANDLED;
    }
    if (!item->collected) {
        if (message_size > 0) {
            (void)snprintf(message, message_size,
                           "Collect the required item before placing it.");
        }
        return RUNE_CMD_HANDLED;
    }

    item->placed = 1;
    map->weigh_placed = 1;
    map->gate_open = 1;
    if (message_size > 0) {
        (void)snprintf(message, message_size,
                       "The item settles onto the scale. The gate opens.");
    }
    return RUNE_CMD_HANDLED;
}

static char weigh_effective_tile(const GameMap *map, int x, int y,
                                 char base_tile)
{
    if (map != NULL && !map->weigh_placed &&
        x == map->weigh_scale_x && y == map->weigh_scale_y &&
        base_tile == ' ') {
        return '=';
    }
    return base_tile;
}

const RuneOps *rune_weigh_ops(void)
{
    static const RuneOps ops = {
        .command = weigh_command,
        .after_move = NULL,
        .effective_tile = weigh_effective_tile,
        .on_enter = NULL,
        .on_map_exit = NULL
    };

    return &ops;
}
