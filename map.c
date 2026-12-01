#include "map.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static GameMap *map_cache;

static void set_error(char *buffer, size_t size, const char *format,
                      const char *value)
{
    if (size > 0) {
        (void)snprintf(buffer, size, format, value);
    }
}

static void strip_newline(char *line)
{
    line[strcspn(line, "\r\n")] = '\0';
}

static int valid_address(const char *address)
{
    size_t length = strlen(address);

    if (length == 0 || length > MAP_ADDRESS_MAX ||
        address[0] == '.' || address[length - 1] == '.') {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        unsigned char character = (unsigned char)address[i];
        if (!isalnum(character) && character != '.' && character != '-') {
            return 0;
        }
        if (character == '.' && i + 1 < length && address[i + 1] == '.') {
            return 0;
        }
    }
    return 1;
}

static int parse_rune_type(const char *name, RuneType *type)
{
    if (strcmp(name, "ULTO") == 0) {
        *type = RUNE_TYPE_ULTO;
    } else if (strcmp(name, "MIRROR") == 0) {
        *type = RUNE_TYPE_MIRROR;
    } else if (strcmp(name, "ECHO") == 0) {
        *type = RUNE_TYPE_ECHO;
    } else if (strcmp(name, "TIDE") == 0) {
        *type = RUNE_TYPE_TIDE;
    } else if (strcmp(name, "WEIGH") == 0) {
        *type = RUNE_TYPE_WEIGH;
    } else {
        return 0;
    }
    return 1;
}

static int parse_secret_mode(const char *name, SecretMode *mode)
{
    if (strcmp(name, "touch") == 0) {
        *mode = SECRET_TOUCH;
    } else if (strcmp(name, "near") == 0) {
        *mode = SECRET_NEAR;
    } else if (strcmp(name, "revisit") == 0) {
        *mode = SECRET_REVISIT;
    } else {
        return 0;
    }
    return 1;
}

static int parse_terrain_tile(char symbol, char *tile)
{
    if (symbol == '#') {
        *tile = '#';
    } else if (symbol == '.') {
        *tile = ' ';
    } else {
        return 0;
    }
    return 1;
}

static int portal_coordinates(const GameMap *map, const MapPortal *portal,
                              int *x, int *y)
{
    switch (portal->side) {
    case 'N':
        *x = portal->offset;
        *y = 0;
        return portal->offset > 0 && portal->offset < map->width - 1;
    case 'S':
        *x = portal->offset;
        *y = map->height - 1;
        return portal->offset > 0 && portal->offset < map->width - 1;
    case 'E':
        *x = map->width - 1;
        *y = portal->offset;
        return portal->offset > 0 && portal->offset < map->height - 1;
    case 'W':
        *x = 0;
        *y = portal->offset;
        return portal->offset > 0 && portal->offset < map->height - 1;
    default:
        return 0;
    }
}

static int is_open_tile(const GameMap *map, int x, int y)
{
    return x >= 0 && x < map->width && y >= 0 && y < map->height &&
           map->tiles[y][x] == ' ';
}

static int load_file(GameMap *map, const char *requested_address,
                     char *error, size_t error_size)
{
    char path[MAP_ADDRESS_MAX + 16];
    char line[512];
    int have_address = 0;
    int have_title = 0;
    int have_size = 0;
    int have_spawn = 0;
    int have_tiles = 0;
    int have_rune_type = 0;
    int have_weigh_item = 0;

    if (snprintf(path, sizeof(path), "maps/%s.map", requested_address) >=
        (int)sizeof(path)) {
        set_error(error, error_size, "Map address is too long: %s",
                  requested_address);
        return -1;
    }
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        if (error_size > 0) {
            (void)snprintf(error, error_size, "Cannot open %s: %s",
                           path, strerror(errno));
        }
        return -1;
    }

    if (fgets(line, sizeof(line), file) == NULL) {
        set_error(error, error_size, "Empty map file: %s", path);
        fclose(file);
        return -1;
    }
    strip_newline(line);
    if (strcmp(line, "VOBOGHURE_MAP 1") != 0 &&
        strcmp(line, "POTHIK_MAP 1") != 0) {
        set_error(error, error_size, "Unsupported map format: %s", path);
        fclose(file);
        return -1;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        strip_newline(line);
        if (strcmp(line, "tiles") == 0) {
            have_tiles = 1;
            break;
        }
        if (strncmp(line, "address ", 8) == 0) {
            if (strlen(line + 8) > MAP_ADDRESS_MAX ||
                !valid_address(line + 8)) {
                set_error(error, error_size, "Invalid map address in %s", path);
                fclose(file);
                return -1;
            }
            (void)snprintf(map->address, sizeof(map->address), "%s", line + 8);
            have_address = 1;
        } else if (strncmp(line, "title ", 6) == 0) {
            if (strlen(line + 6) >= sizeof(map->title)) {
                set_error(error, error_size, "Map title too long in %s", path);
                fclose(file);
                return -1;
            }
            (void)snprintf(map->title, sizeof(map->title), "%s", line + 6);
            have_title = 1;
        } else if (strncmp(line, "theme ", 6) == 0) {
            if (strlen(line + 6) >= sizeof(map->theme)) {
                set_error(error, error_size, "Map theme too long in %s", path);
                fclose(file);
                return -1;
            }
            (void)snprintf(map->theme, sizeof(map->theme), "%s", line + 6);
        } else if (sscanf(line, "size %d %d", &map->width, &map->height) == 2) {
            have_size = 1;
        } else if (sscanf(line, "spawn %d %d",
                          &map->spawn_x, &map->spawn_y) == 2) {
            have_spawn = 1;
        } else if (sscanf(line, "rune %d %d",
                          &map->rune_x, &map->rune_y) == 2) {
        } else if (strncmp(line, "rune_type ", 10) == 0) {
            if (!parse_rune_type(line + 10, &map->rune_type)) {
                set_error(error, error_size, "Invalid rune type in %s", path);
                fclose(file);
                return -1;
            }
            have_rune_type = 1;
        } else if (sscanf(line, "gate %d %d",
                          &map->gate_x, &map->gate_y) == 2) {
        } else if (strncmp(line, "tide_tile ", 10) == 0) {
            MapTideCell *cell;
            int x;
            int y;
            char ebb_symbol;
            char flood_symbol;

            if (map->tide_cell_count >= MAP_TIDE_CELL_MAX ||
                sscanf(line, "tide_tile %d %d %c %c", &x, &y, &ebb_symbol,
                       &flood_symbol) != 4) {
                set_error(error, error_size, "Invalid tide tile in %s", path);
                fclose(file);
                return -1;
            }
            cell = &map->tide_cells[map->tide_cell_count];
            if (!parse_terrain_tile(ebb_symbol, &cell->ebb_tile) ||
                !parse_terrain_tile(flood_symbol, &cell->flood_tile)) {
                set_error(error, error_size, "Invalid tide tile in %s", path);
                fclose(file);
                return -1;
            }
            cell->x = x;
            cell->y = y;
            map->tide_cell_count++;
        } else if (strncmp(line, "echo_sequence ", 14) == 0) {
            size_t length = strlen(line + 14);
            if (length == 0 || length > MAP_ECHO_SEQUENCE_MAX) {
                set_error(error, error_size, "Invalid echo sequence in %s",
                          path);
                fclose(file);
                return -1;
            }
            (void)snprintf(map->echo_sequence, sizeof(map->echo_sequence),
                           "%s", line + 14);
            map->echo_sequence_length = (int)length;
        } else if (sscanf(line, "echo_route %d %d",
                          &map->echo_route_x, &map->echo_route_y) == 2) {
        } else if (sscanf(line, "scale %d %d",
                          &map->weigh_scale_x, &map->weigh_scale_y) == 2) {
        } else if (sscanf(line, "weigh_item %d %d",
                          &map->weigh_item_x, &map->weigh_item_y) == 2) {
            have_weigh_item = 1;
        } else if (strncmp(line, "portal ", 7) == 0) {
            MapPortal *portal;
            char side;
            int offset;
            int target_offset;
            char target[MAP_ADDRESS_MAX + 1];

            if (map->portal_count >= MAP_PORTAL_MAX ||
                sscanf(line, "portal %c %d %200s %d",
                       &side, &offset, target, &target_offset) != 4 ||
                !valid_address(target)) {
                set_error(error, error_size, "Invalid portal in %s", path);
                fclose(file);
                return -1;
            }
            portal = &map->portals[map->portal_count++];
            portal->side = side;
            portal->offset = offset;
            portal->target_offset = target_offset;
            (void)snprintf(portal->target, sizeof(portal->target), "%s", target);
        } else if (strncmp(line, "item ", 5) == 0) {
            MapItem *item;
            char glyph;
            int x;
            int y;
            char description[sizeof(item->description)];

            if (map->item_count >= MAP_ITEM_MAX ||
                sscanf(line, "item %d %d %c %95[^\n]",
                       &x, &y, &glyph, description) != 4) {
                set_error(error, error_size, "Invalid item in %s", path);
                fclose(file);
                return -1;
            }
            item = &map->items[map->item_count++];
            item->x = x;
            item->y = y;
            item->glyph = glyph;
            (void)snprintf(item->description, sizeof(item->description),
                           "%s", description);
        } else if (strncmp(line, "secret ", 7) == 0) {
            MapSecret *secret;
            char mode_name[16];
            char glyph;
            int visits_required;
            int x;
            int y;
            char description[96];
            SecretMode mode;

            if (map->secret_count >= MAP_SECRET_MAX ||
                sscanf(line, "secret %d %d %15s %d %c %95[^\n]",
                       &x, &y, mode_name, &visits_required,
                       &glyph, description) != 6 ||
                !parse_secret_mode(mode_name, &mode) ||
                visits_required < 0 || visits_required > UCHAR_MAX ||
                (mode == SECRET_REVISIT && visits_required < 2) ||
                (mode != SECRET_REVISIT && visits_required != 0)) {
                set_error(error, error_size, "Invalid hidden reward in %s",
                          path);
                fclose(file);
                return -1;
            }
            secret = &map->secrets[map->secret_count++];
            secret->x = x;
            secret->y = y;
            secret->mode = mode;
            secret->visits_required = visits_required;
            secret->glyph = glyph;
            (void)snprintf(secret->description, sizeof(secret->description),
                           "%s", description);
        } else if (line[0] != '\0') {
            set_error(error, error_size, "Unknown map field in %s", path);
            fclose(file);
            return -1;
        }
    }

    if (!have_tiles || !have_address || !have_title || !have_size ||
        !have_spawn || map->width < 3 || map->width > MAP_WIDTH_MAX ||
        map->height < 3 || map->height > MAP_HEIGHT_MAX ||
        strcmp(map->address, requested_address) != 0 ||
        (have_rune_type && map->rune_type != RUNE_TYPE_ULTO &&
         map->rune_x < 0 && map->rune_y < 0)) {
        set_error(error, error_size, "Incomplete or mismatched map: %s", path);
        fclose(file);
        return -1;
    }

    for (int y = 0; y < map->height; y++) {
        if (fgets(line, sizeof(line), file) == NULL) {
            set_error(error, error_size, "Not enough tile rows in %s", path);
            fclose(file);
            return -1;
        }
        strip_newline(line);
        if (strlen(line) != (size_t)map->width) {
            set_error(error, error_size, "Wrong tile-row width in %s", path);
            fclose(file);
            return -1;
        }
        for (int x = 0; x < map->width; x++) {
            if (line[x] == '#') {
                map->tiles[y][x] = '#';
            } else if (line[x] == '.') {
                map->tiles[y][x] = ' ';
            } else if (line[x] == 'w') {
                map->tiles[y][x] = 'w';
            } else {
                set_error(error, error_size, "Invalid tile in %s", path);
                fclose(file);
                return -1;
            }
        }
    }
    fclose(file);

    for (int i = 0; i < map->tide_cell_count; i++) {
        const MapTideCell *cell = &map->tide_cells[i];
        if (cell->x <= 0 || cell->x >= map->width - 1 ||
            cell->y <= 0 || cell->y >= map->height - 1 ||
            map->tiles[cell->y][cell->x] != '#' ||
            cell->ebb_tile == cell->flood_tile) {
            set_error(error, error_size, "Invalid tide terrain in %s", path);
            return -1;
        }
        for (int j = 0; j < i; j++) {
            if (map->tide_cells[j].x == cell->x &&
                map->tide_cells[j].y == cell->y) {
                set_error(error, error_size, "Duplicate tide tile in %s", path);
                return -1;
            }
        }
    }

    if (map->echo_route_x >= 0 || map->echo_route_y >= 0) {
        if (map->echo_route_x < 0 || map->echo_route_x >= map->width ||
            map->echo_route_y < 0 || map->echo_route_y >= map->height ||
            map->tiles[map->echo_route_y][map->echo_route_x] != '#') {
            set_error(error, error_size, "Invalid echo route in %s", path);
            return -1;
        }
    }

    if (have_weigh_item) {
        for (int i = 0; i < map->item_count; i++) {
            if (map->items[i].x == map->weigh_item_x &&
                map->items[i].y == map->weigh_item_y) {
                map->weigh_item_index = i;
                break;
            }
        }
        if (map->weigh_item_index < 0 || map->weigh_scale_x < 0 ||
            map->weigh_scale_y < 0 ||
            !is_open_tile(map, map->weigh_scale_x, map->weigh_scale_y)) {
            set_error(error, error_size, "Invalid weighing scale in %s", path);
            return -1;
        }
    }

    if (!is_open_tile(map, map->spawn_x, map->spawn_y)) {
        set_error(error, error_size, "Spawn is blocked in %s", path);
        return -1;
    }
    if ((map->rune_x >= 0 || map->rune_y >= 0) &&
        !is_open_tile(map, map->rune_x, map->rune_y)) {
        set_error(error, error_size, "Rune is blocked in %s", path);
        return -1;
    }
    if ((map->gate_x >= 0 || map->gate_y >= 0) &&
        !is_open_tile(map, map->gate_x, map->gate_y)) {
        set_error(error, error_size, "Gate is blocked in %s", path);
        return -1;
    }
    for (int i = 0; i < map->item_count; i++) {
        if (!is_open_tile(map, map->items[i].x, map->items[i].y)) {
            set_error(error, error_size, "Item is blocked in %s", path);
            return -1;
        }
    }
    for (int i = 0; i < map->secret_count; i++) {
        MapSecret *secret = &map->secrets[i];
        if (!is_open_tile(map, secret->x, secret->y)) {
            set_error(error, error_size, "Hidden reward is blocked in %s", path);
            return -1;
        }
        if ((secret->x == map->spawn_x && secret->y == map->spawn_y) ||
            (secret->x == map->rune_x && secret->y == map->rune_y) ||
            (secret->x == map->gate_x && secret->y == map->gate_y)) {
            set_error(error, error_size,
                      "Hidden reward overlaps map feature in %s", path);
            return -1;
        }
        for (int j = 0; j < i; j++) {
            if (map->secrets[j].x == secret->x &&
                map->secrets[j].y == secret->y) {
                set_error(error, error_size,
                          "Duplicate hidden reward in %s", path);
                return -1;
            }
        }
        for (int j = 0; j < map->item_count; j++) {
            if (map->items[j].x == secret->x &&
                map->items[j].y == secret->y) {
                set_error(error, error_size,
                          "Hidden reward overlaps item in %s", path);
                return -1;
            }
        }
        for (int j = 0; j < map->portal_count; j++) {
            int x;
            int y;
            if (portal_coordinates(map, &map->portals[j], &x, &y) &&
                x == secret->x && y == secret->y) {
                set_error(error, error_size,
                          "Hidden reward overlaps portal in %s", path);
                return -1;
            }
        }
    }
    for (int i = 0; i < map->portal_count; i++) {
        int x;
        int y;
        MapPortal *portal = &map->portals[i];
        if (!portal_coordinates(map, portal, &x, &y) ||
            !is_open_tile(map, x, y)) {
            set_error(error, error_size, "Portal is blocked or off-edge in %s",
                      path);
            return -1;
        }
        for (int j = 0; j < i; j++) {
            int other_x;
            int other_y;
            (void)portal_coordinates(map, &map->portals[j], &other_x, &other_y);
            if (x == other_x && y == other_y) {
                set_error(error, error_size, "Duplicate portal in %s", path);
                return -1;
            }
        }
    }

    map->player_x = map->spawn_x;
    map->player_y = map->spawn_y;
    map->visited = 1;
    return 0;
}

GameMap *map_load(const char *address, char *error, size_t error_size)
{
    if (!valid_address(address)) {
        set_error(error, error_size, "Invalid map address: %s", address);
        return NULL;
    }
    for (GameMap *map = map_cache; map != NULL; map = map->next) {
        if (strcmp(map->address, address) == 0) {
            return map;
        }
    }

    GameMap *map = calloc(1, sizeof(*map));
    if (map == NULL) {
        set_error(error, error_size, "Out of memory loading map %s", address);
        return NULL;
    }
    map->rune_x = -1;
    map->rune_y = -1;
    map->gate_x = -1;
    map->gate_y = -1;
    map->echo_route_x = -1;
    map->echo_route_y = -1;
    map->weigh_scale_x = -1;
    map->weigh_scale_y = -1;
    map->weigh_item_x = -1;
    map->weigh_item_y = -1;
    map->weigh_item_index = -1;
    if (load_file(map, address, error, error_size) == -1) {
        free(map);
        return NULL;
    }
    map->next = map_cache;
    map_cache = map;
    return map;
}

int map_load_network(const char *address, char *error, size_t error_size)
{
    if (map_load(address, error, error_size) == NULL) {
        return -1;
    }

    for (;;) {
        GameMap *pending = NULL;
        for (GameMap *map = map_cache; map != NULL; map = map->next) {
            if (!map->network_scanned) {
                pending = map;
                break;
            }
        }
        if (pending == NULL) {
            return 0;
        }
        for (int i = 0; i < pending->portal_count; i++) {
            if (!map_portal_target_exists(pending, i)) {
                continue;
            }
            if (map_load(pending->portals[i].target, error, error_size) == NULL) {
                return -1;
            }
        }
        pending->network_scanned = 1;
    }
}

size_t map_cached_count(void)
{
    size_t count = 0;
    for (GameMap *map = map_cache; map != NULL; map = map->next) {
        count++;
    }
    return count;
}

void map_record_visit(GameMap *map, int x, int y)
{
    if (map != NULL && x >= 0 && x < map->width &&
        y >= 0 && y < map->height && map->trail[y][x] < UCHAR_MAX) {
        map->trail[y][x]++;
    }
}

int map_portal_target_exists(const GameMap *map, int index)
{
    char path[MAP_ADDRESS_MAX + 16];

    if (map == NULL || index < 0 || index >= map->portal_count ||
        snprintf(path, sizeof(path), "maps/%s.map",
                 map->portals[index].target) >= (int)sizeof(path)) {
        return 0;
    }
    return access(path, F_OK) == 0;
}

GameMap *map_cached_at(size_t index)
{
    GameMap *map = map_cache;
    while (map != NULL && index > 0) {
        map = map->next;
        index--;
    }
    return map;
}

int map_portal_at(const GameMap *map, int x, int y)
{
    for (int i = 0; i < map->portal_count; i++) {
        int portal_x;
        int portal_y;
        (void)portal_coordinates(map, &map->portals[i], &portal_x, &portal_y);
        if (x == portal_x && y == portal_y) {
            return i;
        }
    }
    return -1;
}

void map_portal_position(const GameMap *map, int index, int *x, int *y)
{
    if (index >= 0 && index < map->portal_count) {
        (void)portal_coordinates(map, &map->portals[index], x, y);
    }
}

void map_portal_address(const GameMap *map, int index,
                        char *buffer, size_t buffer_size)
{
    if (index < 0 || index >= map->portal_count) {
        if (buffer_size > 0) {
            buffer[0] = '\0';
        }
        return;
    }
    (void)snprintf(buffer, buffer_size, "%s/%c%d -> %s",
                   map->address, map->portals[index].side,
                   map->portals[index].offset,
                   map->portals[index].target);
}

static char opposite_side(char side)
{
    switch (side) {
    case 'N': return 'S';
    case 'S': return 'N';
    case 'E': return 'W';
    case 'W': return 'E';
    default: return '?';
    }
}

int map_follow_portal(GameMap *source, int portal_index, GameMap **target,
                      char *error, size_t error_size)
{
    if (portal_index < 0 || portal_index >= source->portal_count) {
        set_error(error, error_size, "Invalid portal index in map %s",
                  source->address);
        return -1;
    }
    MapPortal *portal = &source->portals[portal_index];
    if (!map_portal_target_exists(source, portal_index)) {
        set_error(error, error_size,
                  "No map is attached to opening %s",
                  portal->target);
        return -1;
    }
    GameMap *destination = map_load(portal->target, error, error_size);
    if (destination == NULL) {
        return -1;
    }

    int reciprocal_found = 0;
    for (int i = 0; i < destination->portal_count; i++) {
        MapPortal *back = &destination->portals[i];
        if (back->side == opposite_side(portal->side) &&
            back->offset == portal->target_offset &&
            back->target_offset == portal->offset &&
            strcmp(back->target, source->address) == 0) {
            reciprocal_found = 1;
            break;
        }
    }
    if (!reciprocal_found) {
        set_error(error, error_size, "Map %s has no matching return portal",
                  destination->address);
        return -1;
    }

    int previous_x = destination->player_x;
    int previous_y = destination->player_y;
    switch (portal->side) {
    case 'N':
        destination->player_x = portal->target_offset;
        destination->player_y = destination->height - 2;
        break;
    case 'S':
        destination->player_x = portal->target_offset;
        destination->player_y = 1;
        break;
    case 'E':
        destination->player_x = 1;
        destination->player_y = portal->target_offset;
        break;
    case 'W':
        destination->player_x = destination->width - 2;
        destination->player_y = portal->target_offset;
        break;
    default:
        set_error(error, error_size, "Invalid portal direction in map %s",
                  source->address);
        return -1;
    }
    if (!is_open_tile(destination, destination->player_x, destination->player_y)) {
        destination->player_x = previous_x;
        destination->player_y = previous_y;
        set_error(error, error_size, "Portal arrival is blocked in map %s",
                  destination->address);
        return -1;
    }

    destination->visited = 1;
    *target = destination;
    return 0;
}

void map_free_all(void)
{
    while (map_cache != NULL) {
        GameMap *next = map_cache->next;
        free(map_cache);
        map_cache = next;
    }
}
