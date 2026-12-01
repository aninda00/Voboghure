#ifndef VOBOGHURE_MAP_H
#define VOBOGHURE_MAP_H

#include <stddef.h>

#define MAP_ADDRESS_MAX 200
#define MAP_TITLE_MAX 96
#define MAP_WIDTH_MAX 159
#define MAP_HEIGHT_MAX 99
#define MAP_PORTAL_MAX 16
#define MAP_ITEM_MAX 16
#define MAP_TIDE_CELL_MAX 32
#define MAP_ECHO_SEQUENCE_MAX 32
#define MAP_SECRET_MAX 16

typedef enum {
    RUNE_TYPE_ULTO,
    RUNE_TYPE_MIRROR,
    RUNE_TYPE_ECHO,
    RUNE_TYPE_TIDE,
    RUNE_TYPE_WEIGH
} RuneType;

typedef enum {
    SECRET_TOUCH,
    SECRET_NEAR,
    SECRET_REVISIT
} SecretMode;

typedef struct {
    char side;
    int offset;
    char target[MAP_ADDRESS_MAX + 1];
    int target_offset;
} MapPortal;

typedef struct {
    int x;
    int y;
    char glyph;
    char description[96];
    int collected;
    int placed;
} MapItem;

typedef struct {
    int x;
    int y;
    SecretMode mode;
    int visits_required;
    char glyph;
    char description[96];
    int discovered;
} MapSecret;

typedef struct {
    int x;
    int y;
    char ebb_tile;
    char flood_tile;
} MapTideCell;

typedef struct GameMap {
    char address[MAP_ADDRESS_MAX + 1];
    char title[MAP_TITLE_MAX];
    char theme[16];
    int width;
    int height;
    int spawn_x;
    int spawn_y;
    int player_x;
    int player_y;
    int rune_x;
    int rune_y;
    RuneType rune_type;
    int rune_found;
    int gate_x;
    int gate_y;
    int gate_open;
    int layout_reversed;
    int layout_original_valid;
    int layout_mirrored;
    char layout_original_tiles[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int visited;
    int network_scanned;
    int echo_trial_active;
    int echo_route_open;
    int echo_progress;
    int echo_sequence_length;
    char echo_sequence[MAP_ECHO_SEQUENCE_MAX + 1];
    int echo_route_x;
    int echo_route_y;
    int tide_phase;
    int tide_cell_count;
    MapTideCell tide_cells[MAP_TIDE_CELL_MAX];
    int weigh_scale_x;
    int weigh_scale_y;
    int weigh_item_index;
    int weigh_item_x;
    int weigh_item_y;
    int weigh_placed;
    int portal_count;
    int item_count;
    MapPortal portals[MAP_PORTAL_MAX];
    MapItem items[MAP_ITEM_MAX];
    int secret_count;
    MapSecret secrets[MAP_SECRET_MAX];
    unsigned char trail[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    char tiles[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    struct GameMap *next;
} GameMap;

GameMap *map_load(const char *address, char *error, size_t error_size);
int map_load_network(const char *address, char *error, size_t error_size);
size_t map_cached_count(void);
GameMap *map_cached_at(size_t index);
int map_portal_target_exists(const GameMap *map, int index);
int map_portal_at(const GameMap *map, int x, int y);
void map_portal_position(const GameMap *map, int index, int *x, int *y);
void map_portal_address(const GameMap *map, int index,
                        char *buffer, size_t buffer_size);
void map_record_visit(GameMap *map, int x, int y);
int map_follow_portal(GameMap *source, int portal_index, GameMap **target,
                      char *error, size_t error_size);
void map_free_all(void);

#endif
