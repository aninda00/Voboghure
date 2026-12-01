#define main voboghure_game_main
#include "../main.c"
#undef main

#include <assert.h>

static int secret_reachable(const GameMap *map, const MapSecret *secret)
{
    int visited[MAP_HEIGHT_MAX][MAP_WIDTH_MAX] = { { 0 } };
    int queue[MAP_HEIGHT_MAX * MAP_WIDTH_MAX][2];
    int head = 0;
    int tail = 0;

    queue[tail][0] = map->spawn_x;
    queue[tail++][1] = map->spawn_y;
    visited[map->spawn_y][map->spawn_x] = 1;
    while (head < tail) {
        int x = queue[head][0];
        int y = queue[head++][1];
        static const int dx[] = { 1, -1, 0, 0 };
        static const int dy[] = { 0, 0, 1, -1 };

        if (x == secret->x && y == secret->y) {
            return 1;
        }
        for (int i = 0; i < 4; i++) {
            int next_x = x + dx[i];
            int next_y = y + dy[i];
            if (next_x < 0 || next_x >= map->width ||
                next_y < 0 || next_y >= map->height ||
                visited[next_y][next_x] ||
                map->tiles[next_y][next_x] != ' ' ||
                (!map->gate_open && next_x == map->gate_x &&
                 next_y == map->gate_y)) {
                continue;
            }
            visited[next_y][next_x] = 1;
            queue[tail][0] = next_x;
            queue[tail++][1] = next_y;
        }
    }
    return 0;
}

int main(void)
{
    char error[256];
    current_map = map_load("0", error, sizeof(error));
    GameMap *glass = map_load("0.e", error, sizeof(error));
    GameMap *meridian = map_load("0.n.e", error, sizeof(error));
    assert(current_map != NULL && glass != NULL && meridian != NULL);

    const char *addresses[] = {
        "0", "0.n", "0.e", "0.s", "0.w", "0.n.e", "0.x1"
    };
    for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
        GameMap *map = map_load(addresses[i], error, sizeof(error));
        assert(map != NULL && map->secret_count == 1);
        assert(secret_reachable(map, &map->secrets[0]));
    }

    MapSecret *near_secret = &current_map->secrets[0];
    assert(near_secret->mode == SECRET_NEAR);
    assert(discover_secrets(current_map, near_secret->x - 1,
                            near_secret->y) == 1);
    assert(near_secret->discovered);

    MapSecret *revisit_secret = &glass->secrets[0];
    assert(revisit_secret->mode == SECRET_REVISIT);
    glass->trail[revisit_secret->y][revisit_secret->x] = 2;
    assert(discover_secrets(glass, revisit_secret->x,
                            revisit_secret->y) == 0);
    glass->trail[revisit_secret->y][revisit_secret->x] = 3;
    assert(discover_secrets(glass, revisit_secret->x,
                            revisit_secret->y) == 1);
    assert(revisit_secret->discovered);

    MapSecret *touch_secret = &meridian->secrets[0];
    assert(touch_secret->mode == SECRET_TOUCH);
    assert(discover_secrets(meridian, touch_secret->x,
                            touch_secret->y) == 1);

    assert(inventory_count() == 3);

    current_map->player_x = current_map->spawn_x;
    current_map->player_y = current_map->spawn_y;
    terminal_columns = 80;
    terminal_rows = 24;
    viewport_map = NULL;
    zoom_scale = 1;
    update_viewport();
    int normal_width = viewport_width;
    int normal_height = viewport_height;
    zoom_scale = 2;
    viewport_map = NULL;
    update_viewport();
    assert(viewport_width < normal_width);
    assert(viewport_height < normal_height);
    assert(current_map->player_x >= viewport_left &&
           current_map->player_x < viewport_left + viewport_width);
    assert(current_map->player_y >= viewport_top &&
           current_map->player_y < viewport_top + viewport_height);

    terminal_columns = 20;
    terminal_rows = 10;
    zoom_scale = ZOOM_LEVEL_MAX;
    viewport_map = NULL;
    update_viewport();
    assert(viewport_width > 0 && viewport_height > 0);
    assert(current_map->player_x >= viewport_left &&
           current_map->player_x < viewport_left + viewport_width);
    assert(current_map->player_y >= viewport_top &&
           current_map->player_y < viewport_top + viewport_height);

    terminal_columns = 0;
    terminal_rows = 0;
    zoom_scale = 1;
    viewport_map = NULL;
    map_record_visit(current_map, current_map->player_x,
                     current_map->player_y);
    update_viewport();
    int dx[] = { 0, 1, 0, -1 };
    int dy[] = { -1, 0, 1, 0 };
    char keys[] = { 'w', 'd', 's', 'a' };
    int moved = 0;
    for (int i = 0; i < 4 && !moved; i++) {
        int x = current_map->player_x + dx[i];
        int y = current_map->player_y + dy[i];
        if (x >= 0 && x < current_map->width &&
            y >= 0 && y < current_map->height &&
            current_map->tiles[y][x] == ' ') {
            assert(move_player(keys[i]) >= 0);
            assert(current_map->trail[y][x] > 0);
            moved = 1;
        }
    }
    assert(moved);

    command_length = 6;
    memcpy(command_buffer, "wander", command_length + 1);
    submit_command();
    assert(wander_active);
    stop_wander_on_input();
    assert(!wander_active);
    assert(strstr(message, "stopped") != NULL);

    map_free_all();
    puts("Path memory, hidden rewards, zoom, and wander checks passed.");
    return 0;
}
