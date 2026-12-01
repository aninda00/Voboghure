#define _POSIX_C_SOURCE 200809L

#include "save.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SAVE_LINE_MAX 512
#define SAVE_MAP_MAX 4096
#define SAVE_PATH_MAX 4096

static void set_error(char *error, size_t error_size, const char *text)
{
    if (error_size > 0) {
        (void)snprintf(error, error_size, "%s", text);
    }
}

static void set_path_error(char *error, size_t error_size,
                           const char *action, const char *path)
{
    if (error_size > 0) {
        (void)snprintf(error, error_size, "%s %s: %s",
                       action, path, strerror(errno == 0 ? EIO : errno));
    }
}

static void strip_line_ending(char *line)
{
    line[strcspn(line, "\r\n")] = '\0';
}

static int read_line(FILE *file, char *line, size_t line_size,
                     char *error, size_t error_size)
{
    if (fgets(line, (int)line_size, file) == NULL) {
        set_error(error, error_size, "Unexpected end of save file.");
        return -1;
    }
    if (strchr(line, '\n') == NULL && !feof(file)) {
        set_error(error, error_size, "A save-file line is too long.");
        return -1;
    }
    strip_line_ending(line);
    return 0;
}

static int valid_tile_row(const char *row, int width)
{
    if (strlen(row) != (size_t)width) {
        return 0;
    }
    for (int x = 0; x < width; x++) {
        if (row[x] != '#' && row[x] != 'w' && row[x] != ' ' &&
            row[x] != '=') {
            return 0;
        }
    }
    return 1;
}

static int read_grid(FILE *file, GameMap *map,
                     char grid[MAP_HEIGHT_MAX][MAP_WIDTH_MAX],
                     char *error, size_t error_size)
{
    char line[SAVE_LINE_MAX];

    for (int y = 0; y < map->height; y++) {
        if (read_line(file, line, sizeof(line), error, error_size) == -1) {
            return -1;
        }
        if (!valid_tile_row(line, map->width)) {
            set_error(error, error_size, "Invalid map tiles in save file.");
            return -1;
        }
        memcpy(grid[y], line, (size_t)map->width);
    }
    return 0;
}

static int write_grid(FILE *file, const GameMap *map,
                      const char grid[MAP_HEIGHT_MAX][MAP_WIDTH_MAX])
{
    for (int y = 0; y < map->height; y++) {
        if (fwrite(grid[y], 1, (size_t)map->width, file) !=
                (size_t)map->width ||
            fputc('\n', file) == EOF) {
            return -1;
        }
    }
    return 0;
}

static int hex_value(char value)
{
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

static int read_trail(FILE *file, GameMap *map,
                      char *error, size_t error_size)
{
    char line[SAVE_LINE_MAX];

    for (int y = 0; y < map->height; y++) {
        if (read_line(file, line, sizeof(line), error, error_size) == -1) {
            return -1;
        }
        if (strlen(line) != (size_t)map->width * 2) {
            set_error(error, error_size, "Invalid trail row in save file.");
            return -1;
        }
        for (int x = 0; x < map->width; x++) {
            int high = hex_value(line[x * 2]);
            int low = hex_value(line[x * 2 + 1]);
            if (high < 0 || low < 0) {
                set_error(error, error_size, "Invalid trail row in save file.");
                return -1;
            }
            map->trail[y][x] = (unsigned char)(high * 16 + low);
        }
    }
    return 0;
}

static int write_trail(FILE *file, const GameMap *map)
{
    static const char digits[] = "0123456789abcdef";
    char row[MAP_WIDTH_MAX * 2];

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            unsigned char visits = map->trail[y][x];
            row[x * 2] = digits[visits >> 4];
            row[x * 2 + 1] = digits[visits & 0x0f];
        }
        if (fwrite(row, 1, (size_t)map->width * 2, file) !=
                (size_t)map->width * 2 ||
            fputc('\n', file) == EOF) {
            return -1;
        }
    }
    return 0;
}

static int parse_state(const char *line, GameMap *map,
                       char *error, size_t error_size)
{
    char extra;
    int *values[] = {
        &map->player_x, &map->player_y, &map->rune_found, &map->gate_open,
        &map->layout_reversed, &map->layout_original_valid,
        &map->layout_mirrored, &map->visited, &map->echo_trial_active,
        &map->echo_route_open, &map->echo_progress, &map->tide_phase,
        &map->weigh_placed, &map->weigh_item_index,
        &map->weigh_item_x, &map->weigh_item_y
    };
    int fields = sscanf(line,
        "state %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %c",
        values[0], values[1], values[2], values[3], values[4], values[5],
        values[6], values[7], values[8], values[9], values[10], values[11],
        values[12], values[13], values[14], values[15], &extra);

    if (fields != 16 || map->player_x < 0 ||
        map->player_x >= map->width || map->player_y < 0 ||
        map->player_y >= map->height || map->rune_found < 0 ||
        map->rune_found > 1 || map->gate_open < 0 || map->gate_open > 1 ||
        map->layout_reversed < 0 || map->layout_reversed > 1 ||
        map->layout_original_valid < 0 || map->layout_original_valid > 1 ||
        map->layout_mirrored < 0 || map->layout_mirrored > 1 ||
        map->visited < 0 || map->visited > 1 ||
        map->echo_trial_active < 0 || map->echo_trial_active > 1 ||
        map->echo_route_open < 0 || map->echo_route_open > 1 ||
        map->echo_progress < 0 ||
        map->echo_progress > map->echo_sequence_length ||
        map->tide_phase < 0 || map->tide_phase > 1 ||
        map->weigh_placed < 0 || map->weigh_placed > 1 ||
        map->weigh_item_index < -1 ||
        map->weigh_item_index >= map->item_count) {
        set_error(error, error_size, "Invalid map state in save file.");
        return -1;
    }
    return 0;
}

static int read_map_state(FILE *file, GameMap *map, int version,
                          char *error, size_t error_size)
{
    char line[SAVE_LINE_MAX];
    char extra;
    int item_count;

    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        parse_state(line, map, error, error_size) == -1) {
        return -1;
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        sscanf(line, "items %d %c", &item_count, &extra) != 1 ||
        item_count != map->item_count) {
        set_error(error, error_size, "Saved item list does not match map.");
        return -1;
    }
    for (int i = 0; i < map->item_count; i++) {
        int index;
        int collected;
        int placed;
        if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
            sscanf(line, "itemstate %d %d %d %c",
                   &index, &collected, &placed, &extra) != 3 ||
            index != i || collected < 0 || collected > 1 ||
            placed < 0 || placed > 1) {
            set_error(error, error_size, "Invalid saved item state.");
            return -1;
        }
        map->items[i].collected = collected;
        map->items[i].placed = placed;
    }
    if (version >= 2) {
        if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
            sscanf(line, "secrets %d %c", &item_count, &extra) != 1 ||
            item_count != map->secret_count) {
            set_error(error, error_size,
                      "Saved hidden rewards do not match map.");
            return -1;
        }
        for (int i = 0; i < map->secret_count; i++) {
            int index;
            int discovered;
            if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
                sscanf(line, "secretstate %d %d %c",
                       &index, &discovered, &extra) != 2 ||
                index != i || discovered < 0 || discovered > 1) {
                set_error(error, error_size,
                          "Invalid saved hidden reward state.");
                return -1;
            }
            map->secrets[i].discovered = discovered;
        }
        if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
            strcmp(line, "trail") != 0 ||
            read_trail(file, map, error, error_size) == -1) {
            set_error(error, error_size, "Invalid saved trail.");
            return -1;
        }
    } else {
        memset(map->trail, 0, sizeof(map->trail));
        map_record_visit(map, map->player_x, map->player_y);
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        strcmp(line, "tiles") != 0 ||
        read_grid(file, map, map->tiles, error, error_size) == -1) {
        set_error(error, error_size, "Invalid saved map tiles.");
        return -1;
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        sscanf(line, "original %d %c", &item_count, &extra) != 1 ||
        item_count != map->layout_original_valid) {
        set_error(error, error_size, "Invalid saved original map marker.");
        return -1;
    }
    if (item_count) {
        if (read_grid(file, map, map->layout_original_tiles,
                      error, error_size) == -1) {
            return -1;
        }
    } else {
        memset(map->layout_original_tiles, 0,
               sizeof(map->layout_original_tiles));
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        strcmp(line, "endmap") != 0 ||
        (map->tiles[map->player_y][map->player_x] != ' ' &&
         map->tiles[map->player_y][map->player_x] != '=')) {
        set_error(error, error_size, "Invalid or blocked player position.");
        return -1;
    }
    return 0;
}

int save_load(const char *path, GameMap **current_map,
              char *error, size_t error_size)
{
    char line[SAVE_LINE_MAX];
    char current_address[MAP_ADDRESS_MAX + 1];
    char address[MAP_ADDRESS_MAX + 1];
    char extra;
    int version;
    size_t map_count;
    int current_found = 0;
    GameMap *loaded_current = NULL;

    if (path == NULL || current_map == NULL) {
        set_error(error, error_size, "Invalid save-file request.");
        return -1;
    }
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            file = fopen("pothik.sav", "r");
            if (file == NULL) {
                if (errno == ENOENT) {
                    return 0;
                }
                set_path_error(error, error_size, "Could not read save file",
                               "pothik.sav");
                return -1;
            }
        }
        else {
            set_path_error(error, error_size, "Could not read save file", path);
            return -1;
        }
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        (strcmp(line, "VOBOGHURE_SAVE 1") != 0 &&
         strcmp(line, "VOBOGHURE_SAVE 2") != 0 &&
         strcmp(line, "POTHIK_SAVE 1") != 0 &&
         strcmp(line, "POTHIK_SAVE 2") != 0)) {
        set_error(error, error_size, "Unsupported or corrupt Voboghure save.");
        fclose(file);
        return -1;
    }
    version = line[strlen(line) - 1] - '0';
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        sscanf(line, "current %200s %c", current_address, &extra) != 1) {
        set_error(error, error_size, "Invalid current map in save file.");
        fclose(file);
        return -1;
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        sscanf(line, "maps %zu %c", &map_count, &extra) != 1 ||
        map_count == 0 || map_count > SAVE_MAP_MAX) {
        set_error(error, error_size, "Invalid map count in save file.");
        fclose(file);
        return -1;
    }

    GameMap **loaded_maps = calloc(map_count, sizeof(*loaded_maps));
    if (loaded_maps == NULL) {
        set_error(error, error_size, "Not enough memory to load save file.");
        fclose(file);
        return -1;
    }
    for (size_t i = 0; i < map_count; i++) {
        if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
            sscanf(line, "map %200s %c", address, &extra) != 1) {
            set_error(error, error_size, "Invalid map record in save file.");
            goto load_failed;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(loaded_maps[j]->address, address) == 0) {
                set_error(error, error_size, "Duplicate map in save file.");
                goto load_failed;
            }
        }
        GameMap *map = map_load(address, error, error_size);
        if (map == NULL) {
            goto load_failed;
        }
        loaded_maps[i] = map;
        if (strcmp(current_address, address) == 0) {
            loaded_current = map;
            current_found = 1;
        }
        if (read_map_state(file, map, version, error, error_size) == -1) {
            goto load_failed;
        }
    }
    if (read_line(file, line, sizeof(line), error, error_size) == -1 ||
        strcmp(line, "end") != 0 || !current_found) {
        set_error(error, error_size, "Incomplete Voboghure save file.");
        goto load_failed;
    }
    free(loaded_maps);
    if (fclose(file) != 0) {
        set_path_error(error, error_size, "Could not close save file", path);
        return -1;
    }
    *current_map = loaded_current;
    return 1;

load_failed:
    free(loaded_maps);
    fclose(file);
    return -1;
}

int save_write(const char *path, const GameMap *current_map,
               char *error, size_t error_size)
{
    char temporary_path[SAVE_PATH_MAX];
    size_t map_count = map_cached_count();
    int current_found = 0;

    if (path == NULL || current_map == NULL || map_count == 0 ||
        map_count > SAVE_MAP_MAX ||
        snprintf(temporary_path, sizeof(temporary_path), "%s.tmp", path) >=
            (int)sizeof(temporary_path)) {
        set_error(error, error_size, "Invalid save-file request.");
        return -1;
    }
    for (size_t i = 0; i < map_count; i++) {
        if (map_cached_at(i) == current_map) {
            current_found = 1;
            break;
        }
    }
    if (!current_found) {
        set_error(error, error_size, "Current map is not in the map cache.");
        return -1;
    }

    FILE *file = fopen(temporary_path, "w");
    if (file == NULL) {
        set_path_error(error, error_size,
                       "Could not write temporary save file",
                       temporary_path);
        return -1;
    }
    int failed = fprintf(file, "VOBOGHURE_SAVE 2\ncurrent %s\nmaps %zu\n",
                         current_map->address, map_count) < 0;
    for (size_t i = 0; i < map_count && !failed; i++) {
        const GameMap *map = map_cached_at(i);
        failed = fprintf(file,
            "map %s\nstate %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n"
            "items %d\n",
            map->address, map->player_x, map->player_y, map->rune_found,
            map->gate_open, map->layout_reversed,
            map->layout_original_valid, map->layout_mirrored, map->visited,
            map->echo_trial_active, map->echo_route_open, map->echo_progress,
            map->tide_phase, map->weigh_placed, map->weigh_item_index,
            map->weigh_item_x, map->weigh_item_y, map->item_count) < 0;
        for (int j = 0; j < map->item_count && !failed; j++) {
            failed = fprintf(file, "itemstate %d %d %d\n", j,
                             map->items[j].collected,
                             map->items[j].placed) < 0;
        }
        if (!failed) {
            failed = fprintf(file, "secrets %d\n", map->secret_count) < 0;
        }
        for (int j = 0; j < map->secret_count && !failed; j++) {
            failed = fprintf(file, "secretstate %d %d\n", j,
                             map->secrets[j].discovered) < 0;
        }
        if (!failed) {
            failed = fprintf(file, "trail\n") < 0 ||
                     write_trail(file, map) == -1;
        }
        if (!failed) {
            failed = fprintf(file, "tiles\n") < 0 ||
                     write_grid(file, map, map->tiles) == -1;
        }
        if (!failed) {
            failed = fprintf(file, "original %d\n",
                             map->layout_original_valid) < 0;
        }
        if (!failed && map->layout_original_valid) {
            failed = write_grid(file, map,
                                map->layout_original_tiles) == -1;
        }
        if (!failed) {
            failed = fprintf(file, "endmap\n") < 0;
        }
    }
    if (!failed) {
        failed = fprintf(file, "end\n") < 0;
    }
    if (failed) {
        errno = EIO;
        set_path_error(error, error_size,
                       "Could not write temporary save file",
                       temporary_path);
        fclose(file);
        (void)unlink(temporary_path);
        return -1;
    }
    if (fflush(file) == EOF || fsync(fileno(file)) == -1) {
        set_path_error(error, error_size,
                       "Could not flush temporary save file",
                       temporary_path);
        fclose(file);
        (void)unlink(temporary_path);
        return -1;
    }
    if (fclose(file) != 0) {
        set_path_error(error, error_size,
                       "Could not close temporary save file",
                       temporary_path);
        (void)unlink(temporary_path);
        return -1;
    }
    if (rename(temporary_path, path) == -1) {
        set_path_error(error, error_size, "Could not replace save file", path);
        (void)unlink(temporary_path);
        return -1;
    }
    return 0;
}
