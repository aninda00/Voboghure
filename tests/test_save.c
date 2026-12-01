#include "../save.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void write_v1_grid(FILE *file, const GameMap *map,
                          const char grid[MAP_HEIGHT_MAX][MAP_WIDTH_MAX])
{
    for (int y = 0; y < map->height; y++) {
        assert(fwrite(grid[y], 1, (size_t)map->width, file) ==
               (size_t)map->width);
        assert(fputc('\n', file) != EOF);
    }
}

static void write_v1_save(const char *path, const GameMap *map)
{
    FILE *file = fopen(path, "w");
    assert(file != NULL);
    assert(fprintf(file, "VOBOGHURE_SAVE 1\ncurrent %s\nmaps 1\nmap %s\n",
                   map->address, map->address) > 0);
    assert(fprintf(file,
        "state %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n"
        "items %d\n",
        map->player_x, map->player_y, map->rune_found, map->gate_open,
        map->layout_reversed, map->layout_original_valid, map->layout_mirrored,
        map->visited, map->echo_trial_active, map->echo_route_open,
        map->echo_progress, map->tide_phase, map->weigh_placed,
        map->weigh_item_index, map->weigh_item_x, map->weigh_item_y,
        map->item_count) > 0);
    for (int i = 0; i < map->item_count; i++) {
        assert(fprintf(file, "itemstate %d %d %d\n", i,
                       map->items[i].collected, map->items[i].placed) > 0);
    }
    assert(fputs("tiles\n", file) >= 0);
    write_v1_grid(file, map, map->tiles);
    assert(fprintf(file, "original %d\n", map->layout_original_valid) > 0);
    if (map->layout_original_valid) {
        write_v1_grid(file, map, map->layout_original_tiles);
    }
    assert(fputs("endmap\nend\n", file) >= 0);
    assert(fclose(file) == 0);
}

int main(void)
{
    const char *path = "tests/test_save.sav";
    const char *legacy_path = "tests/test_save_v1.sav";
    char error[256];
    GameMap *root = map_load("0", error, sizeof(error));
    GameMap *echo = map_load("0.w", error, sizeof(error));
    GameMap *weigh = map_load("0.s", error, sizeof(error));
    assert(root != NULL && echo != NULL && weigh != NULL);

    root->rune_found = 1;
    root->gate_open = 1;
    root->layout_reversed = 1;
    root->layout_original_valid = 1;
    memcpy(root->layout_original_tiles, root->tiles,
           sizeof(root->layout_original_tiles));
    int fragile_x = -1;
    int fragile_y = -1;
    for (int y = 0; y < root->height && fragile_x == -1; y++) {
        for (int x = 0; x < root->width; x++) {
            if (root->tiles[y][x] == 'w') {
                fragile_x = x;
                fragile_y = y;
                root->tiles[y][x] = ' ';
                root->layout_original_tiles[y][x] = ' ';
                break;
            }
        }
    }
    assert(fragile_x >= 0);
    root->items[0].collected = 1;
    root->items[1].collected = 1;
    root->items[1].placed = 1;
    root->secrets[0].discovered = 1;
    root->trail[8][9] = 17;
    write_v1_save(legacy_path, root);

    echo->rune_found = 1;
    echo->echo_trial_active = 1;
    echo->echo_progress = 2;
    echo->player_x = echo->spawn_x;
    echo->player_y = echo->spawn_y;
    weigh->rune_found = 1;
    weigh->weigh_placed = 1;

    assert(save_write(path, echo, error, sizeof(error)) == 0);
    map_free_all();

    GameMap *current = NULL;
    assert(save_load(path, &current, error, sizeof(error)) == 1);
    assert(current != NULL);
    assert(strcmp(current->address, "0.w") == 0);
    assert(current->echo_trial_active);
    assert(current->echo_progress == 2);
    assert(map_cached_count() == 3);

    GameMap *loaded_root = map_load("0", error, sizeof(error));
    assert(loaded_root != NULL);
    assert(loaded_root->rune_found);
    assert(loaded_root->gate_open);
    assert(loaded_root->layout_reversed);
    assert(loaded_root->layout_original_valid);
    assert(loaded_root->tiles[fragile_y][fragile_x] == ' ');
    assert(loaded_root->layout_original_tiles[fragile_y][fragile_x] == ' ');
    assert(loaded_root->items[0].collected);
    assert(loaded_root->items[1].collected && loaded_root->items[1].placed);
    assert(loaded_root->secrets[0].discovered);
    assert(loaded_root->trail[8][9] == 17);

    GameMap *loaded_weigh = map_load("0.s", error, sizeof(error));
    assert(loaded_weigh != NULL);
    assert(loaded_weigh->rune_found && loaded_weigh->weigh_placed);

    map_free_all();
    assert(save_load(legacy_path, &current, error, sizeof(error)) == 1);
    assert(current != NULL && strcmp(current->address, "0") == 0);
    assert(current->trail[current->player_y][current->player_x] == 1);
    assert(current->secrets[0].discovered == 0);
    map_free_all();
    assert(remove(path) == 0);
    assert(remove(legacy_path) == 0);
    puts("Save, trail memory, and legacy migration checks passed.");
    return 0;
}
