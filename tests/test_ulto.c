#define main voboghure_game_main
#include "../main.c"
#undef main

#include <assert.h>

static int in_original_core(int x, int y)
{
    return x >= 25 && x <= 73 && y >= 12 && y <= 36;
}

static int passage_density(const GameMap *map, int core)
{
    int total = 0;
    int open = 0;

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            if (in_original_core(x, y) != core) {
                continue;
            }
            total++;
            if (map->tiles[y][x] == ' ' || map->tiles[y][x] == 'w') {
                open++;
            }
        }
    }
    return open * 100 / total;
}

static void assert_outer_items_reachable(const GameMap *map)
{
    int visited[MAP_HEIGHT_MAX][MAP_WIDTH_MAX] = { { 0 } };
    int queue[MAP_HEIGHT_MAX * MAP_WIDTH_MAX][2];
    int head = 0;
    int tail = 0;

    for (int i = 0; i < map->portal_count; i++) {
        int x;
        int y;
        map_portal_position(map, i, &x, &y);
        if (!visited[y][x]) {
            visited[y][x] = 1;
            queue[tail][0] = x;
            queue[tail++][1] = y;
        }
    }
    while (head < tail) {
        int x = queue[head][0];
        int y = queue[head++][1];
        static const int dx[] = { 1, -1, 0, 0 };
        static const int dy[] = { 0, 0, 1, -1 };
        for (int i = 0; i < 4; i++) {
            int next_x = x + dx[i];
            int next_y = y + dy[i];
            if (next_x < 0 || next_x >= map->width ||
                next_y < 0 || next_y >= map->height ||
                visited[next_y][next_x] ||
                map->tiles[next_y][next_x] != ' ') {
                continue;
            }
            visited[next_y][next_x] = 1;
            queue[tail][0] = next_x;
            queue[tail++][1] = next_y;
        }
    }
    for (int i = 0; i < map->item_count; i++) {
        const MapItem *item = &map->items[i];
        if (!in_original_core(item->x, item->y)) {
            assert(visited[item->y][item->x]);
        }
    }
    for (int i = 0; i < map->secret_count; i++) {
        const MapSecret *secret = &map->secrets[i];
        if (!secret->discovered) {
            assert(visited[secret->y][secret->x]);
        }
    }
}

int main(void)
{
    char error[256];
    GameMap *map = map_load("0", error, sizeof(error));
    assert(map != NULL);

    current_map = map;
    map->rune_found = 1;
    map->items[0].collected = 1;
    map->items[1].collected = 1;
    map->items[1].placed = 1;
    assert(map->width == 99);
    assert(map->height == 49);
    if (map_load_network("0", error, sizeof(error)) == -1) {
        fprintf(stderr, "%s\n", error);
        assert(0);
    }
    assert(map_cached_count() == 7);
    int distinct_dimensions = 0;
    int dormant_portals = 0;
    int attached_portals = 0;
    for (size_t i = 0; i < map_cached_count(); i++) {
        GameMap *cached = map_cached_at(i);
        assert(cached->width >= 89);
        assert(cached->height >= 49);
        assert(cached->portal_count >= 5);
        assert(cached->width != cached->height);
        int core_density = passage_density(cached, 1);
        int outer_density = passage_density(cached, 0);
        assert(core_density >= 40 && core_density <= 60);
        assert(outer_density >= 40 && outer_density <= 60);
        assert(abs(core_density - outer_density) <= 5);
        assert_outer_items_reachable(cached);
        for (size_t j = 0; j < i; j++) {
            GameMap *previous = map_cached_at(j);
            if (previous->width != cached->width ||
                previous->height != cached->height) {
                distinct_dimensions++;
                break;
            }
        }
        int map_dormant = 0;
        for (int j = 0; j < cached->portal_count; j++) {
            MapPortal *portal = &cached->portals[j];
            int edge_center = (portal->side == 'N' || portal->side == 'S')
                                  ? cached->width / 2
                                  : cached->height / 2;
            assert(portal->offset != edge_center);
            if (map_portal_target_exists(cached, j)) {
                GameMap *destination = NULL;
                attached_portals++;
                assert(map_follow_portal(cached, j, &destination,
                                         error, sizeof(error)) == 0);
                assert(destination != NULL);
            } else {
                GameMap *destination = NULL;
                dormant_portals++;
                map_dormant++;
                assert(map_follow_portal(cached, j, &destination,
                                         error, sizeof(error)) == -1);
                assert(strstr(error, "No map is attached") != NULL);
            }
        }
        assert(map_dormant >=
               (strcmp(cached->address, "0") == 0 ? 3 : 4));
    }
    assert(distinct_dimensions > 0);
    assert(dormant_portals >= 22);
    assert(attached_portals == 12);

    GameMap *echo_map = map_load("0.w", error, sizeof(error));
    assert(echo_map != NULL);
    echo_map->rune_found = 1;
    char echo_message[160];
    assert(runes_command(echo_map, "ECHO", echo_message,
                         sizeof(echo_message)) == RUNE_CMD_HANDLED);
    assert(echo_map->echo_trial_active);
    assert(strstr(echo_message, "one tile per direction") != NULL);
    runes_after_move(echo_map, 0, -1, echo_message, sizeof(echo_message));
    assert(echo_map->echo_progress == 0);
    current_map = echo_map;
    echo_map->player_x = echo_map->rune_x;
    echo_map->player_y = echo_map->rune_y;
    terminal_columns = 19;
    terminal_rows = 10;
    viewport_map = NULL;
    move_player('d');
    assert(echo_map->player_x == echo_map->rune_x + 1);
    move_player('s');
    assert(echo_map->player_y == echo_map->rune_y + 1);
    move_player('a');
    assert(echo_map->player_x == echo_map->rune_x);
    move_player('w');
    assert(echo_map->player_y == echo_map->rune_y);
    assert(echo_map->echo_route_open);
    assert(strstr(message, "wall north") != NULL);
    current_map = map;

    terminal_columns = 40;
    terminal_rows = 18;
    viewport_map = NULL;
    update_viewport();
    assert(viewport_width == 38);
    assert(viewport_height == 11);
    assert(viewport_width < map->width);
    assert(viewport_height < map->height);
    assert(map->player_x >= viewport_left);
    assert(map->player_x < viewport_left + viewport_width);
    assert(map->player_y >= viewport_top);
    assert(map->player_y < viewport_top + viewport_height);
    int previous_viewport_left = viewport_left;
    map->player_x = viewport_left + viewport_width - 2;
    update_viewport();
    assert(viewport_left > previous_viewport_left);
    terminal_columns = 200;
    terminal_rows = 100;
    viewport_map = NULL;
    update_viewport();
    assert(viewport_width == VIEWPORT_WIDTH_MAX);
    assert(viewport_height == VIEWPORT_HEIGHT_MAX);
    assert(viewport_width < map->width);
    assert(viewport_height < map->height);
    terminal_columns = 40;
    terminal_rows = 18;
    viewport_map = NULL;
    map->player_x = map->width - 1;
    map->player_y = map->height - 1;
    update_viewport();
    assert(viewport_left + viewport_width == map->width);
    assert(viewport_top + viewport_height == map->height);
    map->player_x = map->spawn_x;
    map->player_y = map->spawn_y;
    viewport_map = NULL;
    update_viewport();

    char original_tiles[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    MapItem original_items[MAP_ITEM_MAX];
    memcpy(original_tiles, map->tiles, sizeof(original_tiles));
    memcpy(original_items, map->items, sizeof(original_items));

    assert(reverse_layout() == 0);
    assert(map->layout_reversed);
    for (int i = 0; i < map->item_count; i++) {
        const MapItem *item = &map->items[i];
        assert(item->x == original_items[i].x);
        assert(item->y == original_items[i].y);
        assert(item->glyph == original_items[i].glyph);
        assert(item->collected == original_items[i].collected);
        assert(item->placed == original_items[i].placed);
        if (!item->collected && !item->placed) {
            assert(map->tiles[item->y][item->x] == ' ');
        }
    }

    assert(reverse_layout() == 0);
    assert(!map->layout_reversed);
    assert(memcmp(map->tiles, original_tiles, sizeof(original_tiles)) == 0);
    for (int i = 0; i < map->item_count; i++) {
        const MapItem *item = &map->items[i];
        assert(item->x == original_items[i].x);
        assert(item->y == original_items[i].y);
        assert(item->glyph == original_items[i].glyph);
        assert(item->collected == original_items[i].collected);
        assert(item->placed == original_items[i].placed);
    }

    int wall_x = -1;
    int wall_y = -1;
    for (int y = 1; y < map->height - 1 && wall_x == -1; y++) {
        for (int x = 2; x < map->width - 1; x++) {
            if (map->tiles[y][x] == 'w' && map->tiles[y][x - 1] == ' ') {
                wall_x = x;
                wall_y = y;
                break;
            }
        }
    }
    assert(wall_x != -1);
    map->player_x = wall_x - 1;
    map->player_y = wall_y;
    cast_rasengan("east");
    assert(map->tiles[wall_y][wall_x] == ' ');
    assert(map->layout_original_tiles[wall_y][wall_x] == ' ');

    memcpy(original_tiles, map->tiles, sizeof(original_tiles));
    assert(reverse_layout() == 0);
    assert(reverse_layout() == 0);
    assert(memcmp(map->tiles, original_tiles, sizeof(original_tiles)) == 0);

    map_free_all();
    puts("Maze density, reachability, viewport, Echo, and ULTO checks passed.");
    return 0;
}
