#include "map.h"
#include "runes.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void set_message(char *message, size_t message_size,
                        const char *text)
{
    if (message != NULL && message_size > 0) {
        (void)snprintf(message, message_size, "%s", text);
    }
}

static int valid_interior_position(const GameMap *map, int x, int y)
{
    return x > 0 && x < map->width - 1 &&
           y > 0 && y < map->height - 1;
}

static int reflected_optional_position(const GameMap *map, int x, int y,
                                      int *reflected_x, int *reflected_y)
{
    if (x == -1 && y == -1) {
        *reflected_x = -1;
        *reflected_y = -1;
        return 0;
    }
    if (!valid_interior_position(map, x, y)) {
        return -1;
    }
    *reflected_x = map->width - 1 - x;
    *reflected_y = y;
    return 0;
}

static int is_closed_gate(const GameMap *map, int gate_x, int gate_y,
                          int x, int y)
{
    return !map->gate_open && gate_x >= 0 &&
           x == gate_x && y == gate_y;
}

static int carve_minimal_route(char tiles[MAP_HEIGHT_MAX][MAP_WIDTH_MAX],
                               const GameMap *map, int player_x, int player_y,
                               int gate_x, int gate_y, int target_x,
                               int target_y)
{
    int distance[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int previous_x[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int previous_y[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    unsigned char visited[MAP_HEIGHT_MAX][MAP_WIDTH_MAX] = {{0}};

    if (!valid_interior_position(map, player_x, player_y) ||
        !valid_interior_position(map, target_x, target_y) ||
        is_closed_gate(map, gate_x, gate_y, player_x, player_y) ||
        is_closed_gate(map, gate_x, gate_y, target_x, target_y)) {
        return -1;
    }

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            distance[y][x] = INT_MAX;
            previous_x[y][x] = -1;
            previous_y[y][x] = -1;
        }
    }
    distance[player_y][player_x] = 0;

    for (;;) {
        int best_x = -1;
        int best_y = -1;
        int best_distance = INT_MAX;

        for (int y = 1; y < map->height - 1; y++) {
            for (int x = 1; x < map->width - 1; x++) {
                if (!visited[y][x] && distance[y][x] < best_distance) {
                    best_distance = distance[y][x];
                    best_x = x;
                    best_y = y;
                }
            }
        }
        if (best_x < 0) {
            return -1;
        }
        if (best_x == target_x && best_y == target_y) {
            break;
        }
        visited[best_y][best_x] = 1;

        const int dx[] = {0, 1, 0, -1};
        const int dy[] = {-1, 0, 1, 0};
        for (int direction = 0; direction < 4; direction++) {
            int next_x = best_x + dx[direction];
            int next_y = best_y + dy[direction];
            if (!valid_interior_position(map, next_x, next_y) ||
                visited[next_y][next_x] ||
                is_closed_gate(map, gate_x, gate_y, next_x, next_y)) {
                continue;
            }
            int cost = tiles[next_y][next_x] == ' ' ? 0 : 1;
            if (best_distance + cost < distance[next_y][next_x]) {
                distance[next_y][next_x] = best_distance + cost;
                previous_x[next_y][next_x] = best_x;
                previous_y[next_y][next_x] = best_y;
            }
        }
    }

    int x = target_x;
    int y = target_y;
    for (;;) {
        tiles[y][x] = ' ';
        if (x == player_x && y == player_y) {
            return 0;
        }
        int next_x = previous_x[y][x];
        int next_y = previous_y[y][x];
        if (next_x < 0 || next_y < 0) {
            return -1;
        }
        x = next_x;
        y = next_y;
    }
}

static int portal_approach(const GameMap *map, const MapPortal *portal,
                           int *x, int *y)
{
    switch (portal->side) {
    case 'N':
        *x = portal->offset;
        *y = 1;
        break;
    case 'S':
        *x = portal->offset;
        *y = map->height - 2;
        break;
    case 'E':
        *x = map->width - 2;
        *y = portal->offset;
        break;
    case 'W':
        *x = 1;
        *y = portal->offset;
        break;
    default:
        return -1;
    }
    return valid_interior_position(map, *x, *y) ? 0 : -1;
}

static int mirror_layout(GameMap *map)
{
    char tiles[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int player_x;
    int player_y;
    int spawn_x;
    int spawn_y;
    int rune_x;
    int rune_y;
    int gate_x;
    int gate_y;

    if (map == NULL || map->width < 3 || map->width > MAP_WIDTH_MAX ||
        map->height < 3 || map->height > MAP_HEIGHT_MAX ||
        map->portal_count < 0 || map->portal_count > MAP_PORTAL_MAX ||
        map->item_count < 0 || map->item_count > MAP_ITEM_MAX ||
        !valid_interior_position(map, map->player_x, map->player_y) ||
        !valid_interior_position(map, map->spawn_x, map->spawn_y) ||
        reflected_optional_position(map, map->rune_x, map->rune_y,
                                    &rune_x, &rune_y) == -1 ||
        reflected_optional_position(map, map->gate_x, map->gate_y,
                                    &gate_x, &gate_y) == -1) {
        return -1;
    }

    player_x = map->width - 1 - map->player_x;
    player_y = map->player_y;
    spawn_x = map->width - 1 - map->spawn_x;
    spawn_y = map->spawn_y;

    memcpy(tiles, map->tiles, sizeof(tiles));
    for (int y = 1; y < map->height - 1; y++) {
        for (int x = 1; x < map->width - 1; x++) {
            tiles[y][x] = map->tiles[y][map->width - 1 - x];
        }
    }

    for (int i = 0; i < map->item_count; i++) {
        if (!valid_interior_position(map, map->items[i].x, map->items[i].y)) {
            return -1;
        }
        tiles[map->items[i].y][map->width - 1 - map->items[i].x] = ' ';
    }
    tiles[player_y][player_x] = ' ';
    tiles[spawn_y][spawn_x] = ' ';
    if (rune_x >= 0) {
        tiles[rune_y][rune_x] = ' ';
    }
    if (gate_x >= 0) {
        tiles[gate_y][gate_x] = ' ';
    }

    for (int i = 0; i < map->portal_count; i++) {
        int target_x;
        int target_y;
        if (portal_approach(map, &map->portals[i], &target_x,
                            &target_y) == -1 ||
            carve_minimal_route(tiles, map, player_x, player_y, gate_x,
                                gate_y, target_x, target_y) == -1) {
            return -1;
        }
    }
    for (int i = 0; i < map->item_count; i++) {
        if (!map->items[i].collected &&
            carve_minimal_route(tiles, map, player_x, player_y, gate_x,
                                gate_y,
                                map->width - 1 - map->items[i].x,
                                map->items[i].y) == -1) {
            return -1;
        }
    }

    memcpy(map->tiles, tiles, sizeof(tiles));
    map->player_x = player_x;
    map->player_y = player_y;
    map->spawn_x = spawn_x;
    map->spawn_y = spawn_y;
    map->rune_x = rune_x;
    map->rune_y = rune_y;
    map->gate_x = gate_x;
    map->gate_y = gate_y;
    for (int i = 0; i < map->item_count; i++) {
        map->items[i].x = map->width - 1 - map->items[i].x;
    }
    map->layout_mirrored = !map->layout_mirrored;
    return 0;
}

static int is_mirror_command(const char *args)
{
    const char *start;
    const char *end;
    static const char command[] = "MIRROR";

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
    start = args;
    while (*args != '\0' && !isspace((unsigned char)*args)) {
        args++;
    }
    end = args;
    while (isspace((unsigned char)*args)) {
        args++;
    }
    if (*args != '\0' || (size_t)(end - start) != sizeof(command) - 1) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(command) - 1; i++) {
        if (toupper((unsigned char)start[i]) != command[i]) {
            return 0;
        }
    }
    return 1;
}

static RuneCommandResult mirror_command(GameMap *map, const char *args,
                                        char *message, size_t message_size)
{
    if (!is_mirror_command(args)) {
        return RUNE_CMD_NOT_HANDLED;
    }
    if (map == NULL || !map->rune_found) {
        set_message(message, message_size,
                    "The MIRROR rune has not been discovered yet.");
        return RUNE_CMD_HANDLED;
    }
    if (mirror_layout(map) == -1) {
        set_message(message, message_size,
                    "MIRROR: the layout could not be changed safely; nothing changed.");
        return RUNE_CMD_HANDLED;
    }
    set_message(message, message_size,
                map->layout_mirrored
                    ? "MIRROR: the maze and its contents now face the other way."
                    : "MIRROR: the maze and its contents return to their prior orientation.");
    return RUNE_CMD_HANDLED;
}

static void mirror_on_enter(GameMap *map, int x, int y,
                            char *message, size_t message_size)
{
    if (map == NULL || map->rune_type != RUNE_TYPE_MIRROR ||
        map->rune_found ||
        x != map->rune_x || y != map->rune_y) {
        return;
    }
    map->rune_found = 1;
    set_message(message, message_size,
                "The MIRROR rune awakens: west becomes east, and east becomes west.");
}

static const RuneOps mirror_ops = {
    .command = mirror_command,
    .after_move = NULL,
    .effective_tile = NULL,
    .on_enter = mirror_on_enter,
    .on_map_exit = NULL
};

const RuneOps *rune_mirror_ops(void)
{
    return &mirror_ops;
}
