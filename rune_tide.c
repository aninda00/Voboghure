#include "map.h"
#include "runes.h"

#include <ctype.h>
#include <stdio.h>

static void set_message(char *message, size_t message_size, const char *text)
{
    if (message != NULL && message_size > 0) {
        (void)snprintf(message, message_size, "%s", text);
    }
}

static int command_is_tide(const char *args)
{
    static const char word[] = "TIDE";

    if (args == NULL) {
        return 0;
    }
    while (isspace((unsigned char)*args)) {
        args++;
    }
    if (*args == '/') {
        args++;
    }
    while (isspace((unsigned char)*args)) {
        args++;
    }
    for (size_t i = 0; i < sizeof(word) - 1; i++) {
        if (args[i] == '\0' ||
            tolower((unsigned char)args[i]) !=
            tolower((unsigned char)word[i])) {
            return 0;
        }
    }
    args += sizeof(word) - 1;
    while (isspace((unsigned char)*args)) {
        args++;
    }
    return *args == '\0';
}

static int in_bounds(const GameMap *map, int x, int y)
{
    return map != NULL && x >= 0 && x < map->width &&
           y >= 0 && y < map->height;
}

static char tile_for_phase(const GameMap *map, int x, int y, int phase,
                           char base_tile)
{
    if (map == NULL) {
        return base_tile;
    }
    if (map->tide_cell_count < 0) {
        return base_tile;
    }
    for (int i = 0; i < map->tide_cell_count; i++) {
        if (map->tide_cells[i].x == x && map->tide_cells[i].y == y) {
            return phase == 0 ? map->tide_cells[i].ebb_tile
                              : map->tide_cells[i].flood_tile;
        }
    }
    return base_tile;
}

static int tile_is_open_in_phase(const GameMap *map, int x, int y,
                                 int phase)
{
    if (!in_bounds(map, x, y)) {
        return 0;
    }
    return tile_for_phase(map, x, y, phase, map->tiles[y][x]) == ' ';
}

static int portal_approach(const GameMap *map, const MapPortal *portal,
                           int *x, int *y)
{
    switch (portal->side) {
    case 'N':
        *x = portal->offset;
        *y = 1;
        return portal->offset > 0 && portal->offset < map->width - 1;
    case 'S':
        *x = portal->offset;
        *y = map->height - 2;
        return portal->offset > 0 && portal->offset < map->width - 1;
    case 'E':
        *x = map->width - 2;
        *y = portal->offset;
        return portal->offset > 0 && portal->offset < map->height - 1;
    case 'W':
        *x = 1;
        *y = portal->offset;
        return portal->offset > 0 && portal->offset < map->height - 1;
    default:
        return 0;
    }
}

static int tide_layout_is_noncritical(const GameMap *map)
{
    if (map->tide_cell_count <= 0) {
        return 0;
    }
    for (int i = 0; i < map->tide_cell_count; i++) {
        const int x = map->tide_cells[i].x;
        const int y = map->tide_cells[i].y;
        const char ebb_tile = map->tide_cells[i].ebb_tile;
        const char flood_tile = map->tide_cells[i].flood_tile;

        if (!in_bounds(map, x, y) || map->tiles[y][x] != '#' ||
            (ebb_tile != '#' && ebb_tile != ' ') ||
            (flood_tile != '#' && flood_tile != ' ') ||
            ebb_tile == flood_tile) {
            return 0;
        }
        for (int j = 0; j < i; j++) {
            if (map->tide_cells[j].x == x && map->tide_cells[j].y == y) {
                return 0;
            }
        }
        for (int j = 0; j < map->portal_count; j++) {
            int portal_x;
            int portal_y;
            switch (map->portals[j].side) {
            case 'N':
                portal_x = map->portals[j].offset;
                portal_y = 0;
                break;
            case 'S':
                portal_x = map->portals[j].offset;
                portal_y = map->height - 1;
                break;
            case 'E':
                portal_x = map->width - 1;
                portal_y = map->portals[j].offset;
                break;
            case 'W':
                portal_x = 0;
                portal_y = map->portals[j].offset;
                break;
            default:
                return 0;
            }
            if (x == portal_x && y == portal_y) {
                return 0;
            }
        }
    }
    return 1;
}

static int fixed_routes_open_in_phase(const GameMap *map, int phase)
{
    if (map->spawn_x >= 0 && map->spawn_y >= 0 &&
        !tile_is_open_in_phase(map, map->spawn_x, map->spawn_y, phase)) {
        return 0;
    }
    if ((map->rune_x >= 0 || map->rune_y >= 0) &&
        !tile_is_open_in_phase(map, map->rune_x, map->rune_y, phase)) {
        return 0;
    }
    if ((map->gate_x >= 0 || map->gate_y >= 0) &&
        !tile_is_open_in_phase(map, map->gate_x, map->gate_y, phase)) {
        return 0;
    }
    for (int i = 0; i < map->item_count; i++) {
        const MapItem *item = &map->items[i];
        if (!item->collected &&
            !tile_is_open_in_phase(map, item->x, item->y, phase)) {
            return 0;
        }
    }
    for (int i = 0; i < map->portal_count; i++) {
        int x;
        int y;
        if (!portal_approach(map, &map->portals[i], &x, &y) ||
            !tile_is_open_in_phase(map, x, y, phase)) {
            return 0;
        }
    }
    return 1;
}

static RuneCommandResult tide_command(GameMap *map, const char *args,
                                      char *message, size_t message_size)
{
    int current_phase;
    int next_phase;

    if (!command_is_tide(args)) {
        return RUNE_CMD_NOT_HANDLED;
    }
    if (map == NULL || !tide_layout_is_noncritical(map)) {
        set_message(message, message_size,
                    "The tide cannot turn safely; no phase was changed.");
        return RUNE_CMD_HANDLED;
    }

    current_phase = map->tide_phase != 0;
    next_phase = current_phase == 0 ? 1 : 0;
    if (!tile_is_open_in_phase(map, map->player_x, map->player_y,
                               next_phase)) {
        set_message(message, message_size,
                    "Step off a shifting stone before changing the tide.");
        return RUNE_CMD_HANDLED;
    }
    if (!fixed_routes_open_in_phase(map, 0) ||
        !fixed_routes_open_in_phase(map, 1)) {
        set_message(message, message_size,
                    "The tide cannot turn safely; a marked route would close.");
        return RUNE_CMD_HANDLED;
    }

    map->tide_phase = next_phase;
    if (next_phase == 1) {
        set_message(message, message_size,
                    "The tide floods the marked stones; solid walls open into paths. Step off a shifting stone before ebbing.");
    } else {
        set_message(message, message_size,
                    "The tide ebbs and the flood paths close. Step off a shifting stone before flooding again.");
    }
    return RUNE_CMD_HANDLED;
}

static void tide_after_move(GameMap *map, int dx, int dy,
                            char *message, size_t message_size)
{
    (void)map;
    (void)dx;
    (void)dy;
    (void)message;
    (void)message_size;
}

static char tide_effective_tile(const GameMap *map, int x, int y,
                                char base_tile)
{
    return tile_for_phase(map, x, y, map != NULL && map->tide_phase != 0,
                          base_tile);
}

static void tide_on_enter(GameMap *map, int x, int y,
                          char *message, size_t message_size)
{
    if (map != NULL && map->rune_type == RUNE_TYPE_TIDE &&
        !map->rune_found && x == map->rune_x && y == map->rune_y) {
        map->rune_found = 1;
        set_message(message, message_size,
                    "The TIDE rune reveals /TIDE: high water opens marked walls. Step off a shifting stone before ebbing.");
    }
}

static void tide_on_map_exit(GameMap *map)
{
    (void)map;
}

const RuneOps *rune_tide_ops(void)
{
    static const RuneOps ops = {
        .command = tide_command,
        .after_move = tide_after_move,
        .effective_tile = tide_effective_tile,
        .on_enter = tide_on_enter,
        .on_map_exit = tide_on_map_exit
    };
    return &ops;
}
