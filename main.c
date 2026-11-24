#define _POSIX_C_SOURCE 200809L

#include "map.h"
#include "runes.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define MIN_COLUMNS 56
#define MIN_ROWS 34
#define MAP_TOP_ROW 5
#define COMMAND_MAX 64

typedef enum {
    OVERLAY_NONE,
    OVERLAY_INVENTORY,
    OVERLAY_TREE,
    OVERLAY_HELP
} Overlay;

static struct termios original_terminal;
static int terminal_configured;
static volatile sig_atomic_t running = 1;
static volatile sig_atomic_t resize_pending = 1;
static GameMap *current_map;
static int command_entry;
static char command_buffer[COMMAND_MAX];
static size_t command_length;
static Overlay overlay;
static char message[160] = "Wander freely. Every marked edge leads somewhere.";
static int terminal_columns;
static int terminal_rows;
static int map_left_column;

static int write_all(const char *text, size_t length)
{
    size_t written = 0;

    while (written < length) {
        ssize_t result = write(STDOUT_FILENO, text + written, length - written);
        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("write");
            return -1;
        }
        if (result == 0) {
            fprintf(stderr, "Could not write to the terminal.\n");
            return -1;
        }
        written += (size_t)result;
    }
    return 0;
}

static void restore_terminal(void)
{
    if (terminal_configured) {
        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &original_terminal) == -1) {
            perror("tcsetattr");
        }
        static const char cleanup[] = "\033[0m\033[?25h\033[?1049l";
        (void)write_all(cleanup, sizeof(cleanup) - 1);
        terminal_configured = 0;
    }
}

static void handle_signal(int signal_number)
{
    if (signal_number == SIGWINCH) {
        resize_pending = 1;
    } else {
        running = 0;
    }
}

static int configure_terminal(void)
{
    struct termios raw;

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fprintf(stderr, "Pothik needs to run in a terminal.\n");
        return -1;
    }
    if (tcgetattr(STDIN_FILENO, &original_terminal) == -1) {
        perror("tcgetattr");
        return -1;
    }

    raw = original_terminal;
    raw.c_iflag &= (tcflag_t) ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= (tcflag_t) ~OPOST;
    raw.c_cflag |= CS8;
    raw.c_lflag &= (tcflag_t) ~(ECHO | ICANON | IEXTEN);
    raw.c_lflag |= ISIG;
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        perror("tcsetattr");
        return -1;
    }

    terminal_configured = 1;
    if (atexit(restore_terminal) != 0) {
        restore_terminal();
        fprintf(stderr, "Could not register terminal cleanup.\n");
        return -1;
    }
    static const char setup[] = "\033[?1049h\033[?25l";
    if (write_all(setup, sizeof(setup) - 1) == -1) {
        restore_terminal();
        return -1;
    }
    return 0;
}

static int install_signal_handlers(void)
{
    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGWINCH, &action, NULL) == -1 ||
        sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        return -1;
    }
    return 0;
}

static int read_terminal_size(int *columns, int *rows)
{
    struct winsize size;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == -1) {
        perror("ioctl");
        return -1;
    }
    *columns = size.ws_col;
    *rows = size.ws_row;
    return 0;
}

static void move_cursor(int row, int column)
{
    printf("\033[%d;%dH", row, column);
}

static int terminal_is_large_enough(void)
{
    return terminal_columns >= current_map->width + 2 &&
           terminal_columns >= MIN_COLUMNS &&
           terminal_rows >= current_map->height + 9 &&
           terminal_rows >= MIN_ROWS;
}

static void draw_text_row(int row, const char *text)
{
    if (row < 1 || row > terminal_rows || terminal_columns < 1) {
        return;
    }
    move_cursor(row, 1);
    printf("\033[K%.*s", terminal_columns - 1, text);
}

static const char *theme_wall_color(const GameMap *map, int boundary)
{
    if (strcmp(map->theme, "forest") == 0) {
        return boundary ? "\033[102m" : "\033[42m";
    }
    if (strcmp(map->theme, "frost") == 0) {
        return boundary ? "\033[106m" : "\033[46m";
    }
    if (strcmp(map->theme, "violet") == 0) {
        return boundary ? "\033[105m" : "\033[45m";
    }
    if (strcmp(map->theme, "desert") == 0) {
        return boundary ? "\033[103m" : "\033[43m";
    }
    return boundary ? "\033[47m" : "\033[100m";
}

static const char *portal_glyph(char side)
{
    switch (side) {
    case 'N': return "^";
    case 'S': return "v";
    case 'E': return ">";
    case 'W': return "<";
    default: return "?";
    }
}

static void draw_cell(int x, int y)
{
    char tile;

    if (!terminal_is_large_enough()) {
        return;
    }

    move_cursor(MAP_TOP_ROW + y, map_left_column + x);
    if (current_map->player_x == x && current_map->player_y == y) {
        printf("\033[1;36m●\033[0m");
        return;
    }
    tile = runes_effective_tile(current_map, x, y, current_map->tiles[y][x]);
    if (tile == 'w') {
        printf("\033[103m \033[0m");
        return;
    }
    if (tile == '#') {
        int boundary = y == 0 || y == current_map->height - 1 ||
                       x == 0 || x == current_map->width - 1;
        printf("%s \033[0m", theme_wall_color(current_map, boundary));
        return;
    }
    if (!current_map->rune_found &&
        current_map->rune_x == x && current_map->rune_y == y) {
        printf("\033[1;35mᚱ\033[0m");
        return;
    }
    if (!current_map->gate_open &&
        current_map->gate_x == x && current_map->gate_y == y) {
        printf("\033[1;31m+\033[0m");
        return;
    }
    if (current_map->weigh_placed &&
        current_map->weigh_scale_x == x && current_map->weigh_scale_y == y &&
        current_map->weigh_item_index >= 0 &&
        current_map->weigh_item_index < current_map->item_count) {
        printf("\033[1;33m%c\033[0m",
               current_map->items[current_map->weigh_item_index].glyph);
        return;
    }
    for (int i = 0; i < current_map->item_count; i++) {
        MapItem *item = &current_map->items[i];
        if (!item->collected && !item->placed &&
            item->x == x && item->y == y) {
            printf("\033[1;33m%c\033[0m", item->glyph);
            return;
        }
    }
    int portal_index = map_portal_at(current_map, x, y);
    if (portal_index >= 0) {
        printf("\033[1;37m%s\033[0m",
               portal_glyph(current_map->portals[portal_index].side));
        return;
    }
    if (tile == '=') {
        printf("\033[1;33m=\033[0m");
    } else {
        putchar(' ');
    }
}

static void draw_hud(void)
{
    char text[512];

    if (terminal_columns < MIN_COLUMNS || terminal_rows < MIN_ROWS) {
        draw_text_row(1, "Pothik - The Wandering Dot");
        snprintf(text, sizeof(text), "Enlarge terminal to at least %dx%d.",
                 MIN_COLUMNS, MIN_ROWS);
        draw_text_row(3, text);
        fflush(stdout);
        return;
    }

    snprintf(text, sizeof(text), "Pothik - The Wandering Dot");
    draw_text_row(1, text);
    snprintf(text, sizeof(text), "%s  [%s]  %s%s",
             current_map->title, current_map->address, current_map->theme,
             current_map->layout_reversed ? " | reversed" : "");
    draw_text_row(2, text);
    draw_text_row(3, "Arrows/WASD move | /help for commands | Q quit");
    if (command_entry) {
        snprintf(text, sizeof(text), "Command> /%s_", command_buffer);
    } else {
        snprintf(text, sizeof(text), "%s", message);
    }
    draw_text_row(4, text);

    snprintf(text, sizeof(text), "Rune (%s): %s | Gate: %s | Map address: %s",
             rune_type_name(current_map->rune_type),
             current_map->rune_x < 0 ? "none" :
             (current_map->rune_found ? "found" : "hidden"),
             current_map->gate_x < 0 ? "none" :
             (current_map->gate_open ? "open" : "sealed"),
             current_map->address);
    draw_text_row(terminal_rows - 2, text);

    size_t used = (size_t)snprintf(text, sizeof(text), "Links: ");
    for (int i = 0; i < current_map->portal_count; i++) {
        MapPortal *portal = &current_map->portals[i];
        int written = snprintf(text + used, sizeof(text) - used, "%s%c>%s",
                               i == 0 ? "" : " | ",
                               (char)tolower((unsigned char)portal->side),
                               portal->target);
        if (written < 0 || (size_t)written >= sizeof(text) - used) {
            break;
        }
        used += (size_t)written;
    }
    draw_text_row(terminal_rows - 1, text);
    fflush(stdout);
}

static int compare_map_addresses(const void *left, const void *right)
{
    const GameMap *const *left_map = left;
    const GameMap *const *right_map = right;
    return strcmp((*left_map)->address, (*right_map)->address);
}

static int map_is_last_sibling(GameMap **maps, size_t count, size_t index)
{
    const char *address = maps[index]->address;
    const char *separator = strrchr(address, '.');
    if (separator == NULL) {
        return 1;
    }

    size_t parent_length = (size_t)(separator - address);
    for (size_t i = index + 1; i < count; i++) {
        const char *candidate = maps[i]->address;
        const char *candidate_separator = strrchr(candidate, '.');
        if (candidate_separator != NULL &&
            (size_t)(candidate_separator - candidate) == parent_length &&
            strncmp(candidate, address, parent_length) == 0) {
            return 0;
        }
    }
    return 1;
}

static size_t map_index_for_prefix(GameMap **maps, size_t count,
                                   const char *address, size_t length)
{
    for (size_t i = 0; i < count; i++) {
        if (strlen(maps[i]->address) == length &&
            strncmp(maps[i]->address, address, length) == 0) {
            return i;
        }
    }
    return count;
}

static size_t inventory_count(void)
{
    size_t count = 0;
    for (size_t i = 0; i < map_cached_count(); i++) {
        GameMap *map = map_cached_at(i);
        for (int j = 0; j < map->item_count; j++) {
            if (map->items[j].collected && !map->items[j].placed) {
                count++;
            }
        }
    }
    return count;
}

static void draw_overlay(void)
{
    char text[512];
    int row = 5;

    if (terminal_columns < 20 || terminal_rows < 10) {
        draw_text_row(1, "Pothik - command view");
        draw_text_row(3, "Enlarge terminal to at least 20x10.");
        fflush(stdout);
        return;
    }

    if (overlay == OVERLAY_INVENTORY) {
        snprintf(text, sizeof(text), "Pothik - Inventory");
        draw_text_row(1, text);
        snprintf(text, sizeof(text), "Collected items: %zu", inventory_count());
        draw_text_row(3, text);

        if (inventory_count() == 0) {
            draw_text_row(row++, "Your inventory is empty. Explore to find things.");
        } else {
            int truncated = 0;
            for (size_t i = 0; i < map_cached_count() && !truncated; i++) {
                GameMap *map = map_cached_at(i);
                for (int j = 0; j < map->item_count; j++) {
                    MapItem *item = &map->items[j];
                    if (!item->collected || item->placed) {
                        continue;
                    }
                    if (row >= terminal_rows - 2) {
                        truncated = 1;
                        break;
                    }
                    snprintf(text, sizeof(text), "%c  %s  [%s]",
                             item->glyph, item->description, map->address);
                    draw_text_row(row++, text);
                }
            }
            if (truncated) {
                draw_text_row(row, "...more items are not shown.");
            }
        }
        draw_text_row(terminal_rows - 1, "Esc or /close to return to the map.");
    } else if (overlay == OVERLAY_TREE) {
        size_t count = map_cached_count();
        GameMap **maps = malloc(count * sizeof(*maps));
        if (maps == NULL && count > 0) {
            snprintf(message, sizeof(message), "Could not allocate map tree.");
            draw_text_row(1, "Pothik - World Tree");
            draw_text_row(3, message);
            draw_text_row(terminal_rows - 1, "Esc or /close to return to the map.");
            return;
        }
        for (size_t i = 0; i < count; i++) {
            maps[i] = map_cached_at(i);
        }
        qsort(maps, count, sizeof(*maps), compare_map_addresses);
        draw_text_row(1, "Pothik - World Tree");
        draw_text_row(3, "Map addresses show how each place branches from the root.");
        for (size_t i = 0; i < count; i++) {
            int depth = 0;
            for (const char *c = maps[i]->address; *c != '\0'; c++) {
                if (*c == '.') {
                    depth++;
                }
            }
            if (row >= terminal_rows - 2) {
                draw_text_row(row, "...more connected maps are not shown.");
                break;
            }
            if (depth == 0) {
                snprintf(text, sizeof(text), "[%s]  %s",
                         maps[i]->address, maps[i]->title);
            } else {
                const char *segment = strrchr(maps[i]->address, '.');
                char direction = (char)toupper((unsigned char)segment[1]);
                char prefix[MAP_ADDRESS_MAX * 4 + 1] = "";
                size_t prefix_length = 0;
                const char *separator = strchr(maps[i]->address, '.');
                for (int ancestor_depth = 1;
                     ancestor_depth < depth && separator != NULL;
                     ancestor_depth++) {
                    separator = strchr(separator + 1, '.');
                    if (separator == NULL) {
                        break;
                    }
                    size_t ancestor_index = map_index_for_prefix(
                        maps, count, maps[i]->address,
                        (size_t)(separator - maps[i]->address));
                    int ancestor_is_last = ancestor_index == count ||
                        map_is_last_sibling(maps, count, ancestor_index);
                    const char *continuation = ancestor_is_last ? "    " : "│   ";
                    size_t remaining = sizeof(prefix) - prefix_length;
                    int written = snprintf(prefix + prefix_length, remaining,
                                           "%s", continuation);
                    if (written < 0 || (size_t)written >= remaining) {
                        break;
                    }
                    prefix_length += (size_t)written;
                }
                snprintf(text, sizeof(text), "%s%s %c -> %s  %s", prefix,
                         map_is_last_sibling(maps, count, i) ? "└──" : "├──",
                         direction, maps[i]->address, maps[i]->title);
            }
            draw_text_row(row++, text);
        }
        free(maps);
        draw_text_row(terminal_rows - 1, "Esc or /close to return to the map.");
    } else {
        draw_text_row(1, "Pothik - Commands");
        draw_text_row(3, "/inventory  View the items you have collected");
        draw_text_row(4, "/tree       View connected maps in a branching tree");
        draw_text_row(5, "/help       Show this command list");
        draw_text_row(6, "/close      Close an overlay and return to the map");
        draw_text_row(7, "/ULTO       Toggle the root map after finding its rune");
        draw_text_row(8, "/rasengan north|east|south|west");
        draw_text_row(9, "Breaks one adjacent fragile wall; solid walls hold.");
        draw_text_row(10, "Fragile walls guard collectible side paths.");
        draw_text_row(11, "/MIRROR    Turn a discovered mirror maze around");
        draw_text_row(12, "/ECHO      Speak after finding the Echo rune; follow its route");
        draw_text_row(13, "/TIDE      Shift marked terrain after finding the Tide rune");
        draw_text_row(14, "/WEIGH place  Set the carried bell on the marked scale");
        draw_text_row(15, "A placed item stays on the scale, outside your inventory.");
        draw_text_row(terminal_rows - 1, "Esc or /close to return to the map.");
    }

    if (command_entry) {
        snprintf(text, sizeof(text), "Command> /%s_", command_buffer);
        draw_text_row(terminal_rows - 2, text);
    }
    fflush(stdout);
}

static void draw_full(void)
{
    printf("\033[H\033[2J");
    map_left_column = (terminal_columns - current_map->width) / 2 + 1;
    if (overlay != OVERLAY_NONE) {
        draw_overlay();
        return;
    }
    if (!terminal_is_large_enough()) {
        draw_hud();
        return;
    }

    draw_hud();
    for (int y = 0; y < current_map->height; y++) {
        for (int x = 0; x < current_map->width; x++) {
            draw_cell(x, y);
        }
    }
    fflush(stdout);
}

static void draw_command_prompt(void)
{
    char text[COMMAND_MAX + 16];
    snprintf(text, sizeof(text), "Command> /%s_", command_buffer);
    if (overlay == OVERLAY_NONE) {
        draw_hud();
    } else {
        draw_text_row(terminal_rows - 2, text);
        fflush(stdout);
    }
}

static int open_route_to(int target_x, int target_y)
{
    static const int dx[] = { 1, -1, 0, 0 };
    static const int dy[] = { 0, 0, 1, -1 };
    int wall_cost[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int step_count[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int previous_x[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int previous_y[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int visited[MAP_HEIGHT_MAX][MAP_WIDTH_MAX] = { { 0 } };

    for (int y = 0; y < current_map->height; y++) {
        for (int x = 0; x < current_map->width; x++) {
            wall_cost[y][x] = INT_MAX;
            step_count[y][x] = INT_MAX;
            previous_x[y][x] = -1;
            previous_y[y][x] = -1;
        }
    }
    wall_cost[current_map->player_y][current_map->player_x] = 0;
    step_count[current_map->player_y][current_map->player_x] = 0;

    for (;;) {
        int x = -1;
        int y = -1;
        for (int scan_y = 1; scan_y < current_map->height - 1; scan_y++) {
            for (int scan_x = 1; scan_x < current_map->width - 1; scan_x++) {
                if (visited[scan_y][scan_x] ||
                    wall_cost[scan_y][scan_x] == INT_MAX) {
                    continue;
                }
                if (x == -1 || wall_cost[scan_y][scan_x] < wall_cost[y][x] ||
                    (wall_cost[scan_y][scan_x] == wall_cost[y][x] &&
                     step_count[scan_y][scan_x] < step_count[y][x])) {
                    x = scan_x;
                    y = scan_y;
                }
            }
        }
        if (x == -1) {
            return -1;
        }
        if (x == target_x && y == target_y) {
            break;
        }
        visited[y][x] = 1;

        for (int direction = 0; direction < 4; direction++) {
            int next_x = x + dx[direction];
            int next_y = y + dy[direction];
            if (next_x <= 0 || next_x >= current_map->width - 1 ||
                next_y <= 0 || next_y >= current_map->height - 1 ||
                visited[next_y][next_x]) {
                continue;
            }
            int next_cost = wall_cost[y][x] +
                            (current_map->tiles[next_y][next_x] != ' ' ? 1 : 0);
            int next_steps = step_count[y][x] + 1;
            if (next_cost < wall_cost[next_y][next_x] ||
                (next_cost == wall_cost[next_y][next_x] &&
                 next_steps < step_count[next_y][next_x])) {
                wall_cost[next_y][next_x] = next_cost;
                step_count[next_y][next_x] = next_steps;
                previous_x[next_y][next_x] = x;
                previous_y[next_y][next_x] = y;
            }
        }
    }

    int x = target_x;
    int y = target_y;
    while (x != current_map->player_x || y != current_map->player_y) {
        int next_x = previous_x[y][x];
        int next_y = previous_y[y][x];
        if (next_x == -1 || next_y == -1) {
            return -1;
        }
        current_map->tiles[y][x] = ' ';
        x = next_x;
        y = next_y;
    }
    current_map->tiles[y][x] = ' ';
    return 0;
}

static int reverse_layout(void)
{
    char original[MAP_HEIGHT_MAX][MAP_WIDTH_MAX];
    int original_gate_open = current_map->gate_open;

    if (!current_map->rune_found) {
        return -1;
    }
    memcpy(original, current_map->tiles, sizeof(original));
    for (int y = 1; y < current_map->height - 1; y++) {
        for (int x = 1; x < current_map->width - 1; x++) {
            current_map->tiles[y][x] =
                current_map->tiles[y][x] == ' ' ? '#' : ' ';
        }
    }
    current_map->tiles[current_map->player_y][current_map->player_x] = ' ';
    if (current_map->gate_x >= 0) {
        current_map->tiles[current_map->gate_y][current_map->gate_x] = ' ';
    }
    if (current_map->rune_x >= 0) {
        current_map->tiles[current_map->rune_y][current_map->rune_x] = ' ';
    }
    for (int i = 0; i < current_map->item_count; i++) {
        MapItem *item = &current_map->items[i];
        if (!item->collected) {
            current_map->tiles[item->y][item->x] = ' ';
        }
    }
    current_map->gate_open = 1;

    for (int i = 0; i < current_map->portal_count; i++) {
        int target_x;
        int target_y;
        MapPortal *portal = &current_map->portals[i];
        switch (portal->side) {
        case 'N':
            target_x = portal->offset;
            target_y = 1;
            break;
        case 'S':
            target_x = portal->offset;
            target_y = current_map->height - 2;
            break;
        case 'E':
            target_x = current_map->width - 2;
            target_y = portal->offset;
            break;
        case 'W':
            target_x = 1;
            target_y = portal->offset;
            break;
        default:
            memcpy(current_map->tiles, original, sizeof(original));
            current_map->gate_open = original_gate_open;
            return -1;
        }
        if (open_route_to(target_x, target_y) == -1) {
            memcpy(current_map->tiles, original, sizeof(original));
            current_map->gate_open = original_gate_open;
            return -1;
        }
    }
    for (int i = 0; i < current_map->item_count; i++) {
        MapItem *item = &current_map->items[i];
        if (!item->collected &&
            open_route_to(item->x, item->y) == -1) {
            memcpy(current_map->tiles, original, sizeof(original));
            current_map->gate_open = original_gate_open;
            return -1;
        }
    }

    current_map->layout_reversed = !current_map->layout_reversed;
    if (current_map->layout_reversed) {
        snprintf(message, sizeof(message),
                 "ULTO: walls become paths, paths become walls.");
    } else {
        snprintf(message, sizeof(message), "ULTO: the original layout returns.");
    }
    return 0;
}

static int command_equals(const char *command, const char *expected)
{
    while (*command != '\0' && *expected != '\0') {
        if (tolower((unsigned char)*command) !=
            tolower((unsigned char)*expected)) {
            return 0;
        }
        command++;
        expected++;
    }
    return *command == '\0' && *expected == '\0';
}

static void speak_rune_word(const char *word)
{
    if (!current_map->rune_found) {
        snprintf(message, sizeof(message), "No rune yet. Search this map.");
    } else if (current_map->rune_type != RUNE_TYPE_ULTO) {
        snprintf(message, sizeof(message),
                 "This rune answers /%s, not /ULTO.",
                 rune_type_name(current_map->rune_type));
    } else if (command_equals(word, "ULTO")) {
        if (reverse_layout() == -1) {
            snprintf(message, sizeof(message),
                     "The reversal could not open every portal.");
        }
    } else {
        snprintf(message, sizeof(message), "The rune does not answer that word.");
    }
}

static int token_equals(const char *token, size_t length, const char *expected)
{
    return strlen(expected) == length &&
           strncmp(token, expected, length) == 0;
}

static void cast_rasengan(const char *arguments)
{
    while (*arguments == ' ') {
        arguments++;
    }
    size_t direction_length = strcspn(arguments, " ");
    const char *remaining = arguments + direction_length;
    while (*remaining == ' ') {
        remaining++;
    }
    if (direction_length == 0 || *remaining != '\0') {
        snprintf(message, sizeof(message),
                 "Use /rasengan north, east, south, or west.");
        return;
    }

    int dx = 0;
    int dy = 0;
    if (token_equals(arguments, direction_length, "north") ||
        token_equals(arguments, direction_length, "n")) {
        dy = -1;
    } else if (token_equals(arguments, direction_length, "south") ||
               token_equals(arguments, direction_length, "s")) {
        dy = 1;
    } else if (token_equals(arguments, direction_length, "east") ||
               token_equals(arguments, direction_length, "e")) {
        dx = 1;
    } else if (token_equals(arguments, direction_length, "west") ||
               token_equals(arguments, direction_length, "w")) {
        dx = -1;
    } else {
        snprintf(message, sizeof(message),
                 "Use /rasengan north, east, south, or west.");
        return;
    }

    int x = current_map->player_x + dx;
    int y = current_map->player_y + dy;
    if (x < 0 || x >= current_map->width ||
        y < 0 || y >= current_map->height) {
        snprintf(message, sizeof(message), "There is no wall in that direction.");
    } else if (current_map->tiles[y][x] == 'w') {
        current_map->tiles[y][x] = ' ';
        snprintf(message, sizeof(message),
                 "Rasengan breaks the fragile wall. A new path opens.");
        draw_cell(x, y);
    } else if (current_map->tiles[y][x] == '#') {
        snprintf(message, sizeof(message), "That wall is too solid to break.");
    } else {
        snprintf(message, sizeof(message), "There is no wall in that direction.");
    }
}

static void submit_command(void)
{
    RuneCommandResult rune_result;

    while (command_length > 0 && command_buffer[command_length - 1] == ' ') {
        command_buffer[--command_length] = '\0';
    }
    command_entry = 0;
    rune_result = runes_command(current_map, command_buffer, message,
                                sizeof(message));
    if (command_equals(command_buffer, "inventory")) {
        overlay = OVERLAY_INVENTORY;
        snprintf(message, sizeof(message), "Your collected items.");
    } else if (command_equals(command_buffer, "tree")) {
        char error[256];
        if (map_load_network("0", error, sizeof(error)) == -1) {
            overlay = OVERLAY_NONE;
            snprintf(message, sizeof(message), "%.*s",
                     (int)sizeof(message) - 1, error);
        } else {
            overlay = OVERLAY_TREE;
        }
    } else if (command_equals(command_buffer, "help")) {
        overlay = OVERLAY_HELP;
    } else if (command_equals(command_buffer, "close")) {
        overlay = OVERLAY_NONE;
        snprintf(message, sizeof(message), "Back to exploring.");
    } else if (command_equals(command_buffer, "ULTO")) {
        overlay = OVERLAY_NONE;
        speak_rune_word(command_buffer);
    } else if (strncmp(command_buffer, "rasengan", 8) == 0 &&
               (command_buffer[8] == '\0' || command_buffer[8] == ' ')) {
        overlay = OVERLAY_NONE;
        cast_rasengan(command_buffer + 8);
    } else if (rune_result == RUNE_CMD_HANDLED) {
        overlay = OVERLAY_NONE;
    } else if (command_buffer[0] == '\0') {
        snprintf(message, sizeof(message), "Enter a command after /.");
    } else {
        snprintf(message, sizeof(message), "Unknown command /%s. Try /help.",
                 command_buffer);
    }
    command_length = 0;
    command_buffer[0] = '\0';
}

static void begin_command_entry(void)
{
    command_entry = 1;
    command_length = 0;
    command_buffer[0] = '\0';
}

static int move_player(char key)
{
    int dx = 0;
    int dy = 0;

    switch (key) {
    case 'w':
    case 'W': dy = -1; break;
    case 's':
    case 'S': dy = 1; break;
    case 'a':
    case 'A': dx = -1; break;
    case 'd':
    case 'D': dx = 1; break;
    default: return 0;
    }

    int next_x = current_map->player_x + dx;
    int next_y = current_map->player_y + dy;
    if (next_x < 0 || next_x >= current_map->width ||
        next_y < 0 || next_y >= current_map->height) {
        return 0;
    }
    char next_tile = runes_effective_tile(current_map, next_x, next_y,
                                          current_map->tiles[next_y][next_x]);
    if (next_tile != ' ' && next_tile != '=') {
        snprintf(message, sizeof(message), "%s",
                 next_tile == 'w'
                     ? "A fragile wall blocks this way. Try /rasengan."
                     : "A solid wall blocks this way.");
        return 0;
    }
    if (!current_map->gate_open && next_x == current_map->gate_x &&
        next_y == current_map->gate_y) {
        snprintf(message, sizeof(message), "The gate is sealed. Find the rune-word.");
        return 0;
    }

    int portal_index = map_portal_at(current_map, next_x, next_y);
    if (portal_index >= 0) {
        GameMap *destination = NULL;
        char error[256];
        if (map_follow_portal(current_map, portal_index, &destination,
                              error, sizeof(error)) == -1) {
            snprintf(message, sizeof(message), "%.*s",
                     (int)sizeof(message) - 1, error);
            return 0;
        }
        runes_on_map_exit(current_map);
        current_map = destination;
        snprintf(message, sizeof(message), "You arrive at %s.", current_map->title);
        return 1;
    }

    int old_x = current_map->player_x;
    int old_y = current_map->player_y;
    int had_rune = current_map->rune_found;
    int echo_route_was_open = current_map->echo_route_open;

    current_map->player_x = next_x;
    current_map->player_y = next_y;
    snprintf(message, sizeof(message), " ");
    for (int i = 0; i < current_map->item_count; i++) {
        MapItem *item = &current_map->items[i];
        if (!item->collected && !item->placed &&
            item->x == next_x && item->y == next_y) {
            item->collected = 1;
            snprintf(message, sizeof(message), "%s", item->description);
            break;
        }
    }
    runes_on_enter(current_map, next_x, next_y, message, sizeof(message));
    if (!had_rune && !current_map->rune_found &&
        next_x == current_map->rune_x && next_y == current_map->rune_y) {
        current_map->rune_found = 1;
        switch (current_map->rune_type) {
        case RUNE_TYPE_MIRROR:
            snprintf(message, sizeof(message),
                     "The MIRROR rune awakens. Speak /MIRROR to turn west into east.");
            break;
        case RUNE_TYPE_ECHO:
            snprintf(message, sizeof(message),
                     "The ECHO rune is yours. Speak /ECHO, then follow the backward route.");
            break;
        case RUNE_TYPE_TIDE:
            snprintf(message, sizeof(message),
                     "The TIDE rune awakens. Speak /TIDE to shift marked terrain.");
            break;
        case RUNE_TYPE_WEIGH:
            snprintf(message, sizeof(message),
                     "The WEIGH rune awakens. Carry the bell to the scale; use /WEIGH place.");
            break;
        case RUNE_TYPE_ULTO:
        default:
            snprintf(message, sizeof(message),
                     "The rune reveals ULTO. Speak it with /.");
            break;
        }
    }
    runes_after_move(current_map, dx, dy, message, sizeof(message));
    if (!echo_route_was_open && current_map->echo_route_open) {
        draw_cell(current_map->echo_route_x, current_map->echo_route_y);
    }
    if (old_x != next_x || old_y != next_y) {
        draw_cell(old_x, old_y);
        draw_cell(next_x, next_y);
    }
    return 0;
}

static void handle_command_byte(unsigned char byte, int *escape_state)
{
    if (byte == '\033') {
        command_entry = 0;
        command_length = 0;
        command_buffer[0] = '\0';
        overlay = OVERLAY_NONE;
        *escape_state = 1;
    } else if (byte == '\r' || byte == '\n') {
        submit_command();
    } else if (byte == 8 || byte == 127) {
        if (command_length > 0) {
            command_buffer[--command_length] = '\0';
        }
    } else if (isalnum(byte) || byte == '-' || byte == '_' || byte == ' ') {
        if (byte == ' ' &&
            (command_length == 0 || command_buffer[command_length - 1] == ' ')) {
            return;
        }
        if (command_length < sizeof(command_buffer) - 1) {
            command_buffer[command_length++] =
                byte == ' ' ? ' ' : (char)tolower(byte);
            command_buffer[command_length] = '\0';
        }
    }
}

int main(void)
{
    char error[256];
    int escape_state = 0;

    current_map = map_load("0", error, sizeof(error));
    if (current_map == NULL) {
        fprintf(stderr, "%s\n", error);
        return EXIT_FAILURE;
    }
    if (configure_terminal() == -1 || install_signal_handlers() == -1) {
        map_free_all();
        return EXIT_FAILURE;
    }
    if (read_terminal_size(&terminal_columns, &terminal_rows) == -1) {
        map_free_all();
        return EXIT_FAILURE;
    }
    resize_pending = 0;
    draw_full();

    while (running) {
        struct pollfd input = { .fd = STDIN_FILENO, .events = POLLIN };
        int ready = poll(&input, 1, escape_state == 1 ? 50 : 250);
        if (ready == -1 && errno != EINTR) {
            perror("poll");
            map_free_all();
            return EXIT_FAILURE;
        }
        if (ready == 0 && escape_state == 1) {
            escape_state = 0;
            if (overlay != OVERLAY_NONE) {
                overlay = OVERLAY_NONE;
                draw_full();
            }
        }
        if (resize_pending) {
            resize_pending = 0;
            if (read_terminal_size(&terminal_columns, &terminal_rows) == -1) {
                map_free_all();
                return EXIT_FAILURE;
            }
            draw_full();
        }
        if (ready == -1) {
            continue;
        }
        if (input.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            break;
        }
        if (!(input.revents & POLLIN)) {
            continue;
        }

        unsigned char bytes[32];
        ssize_t count = read(STDIN_FILENO, bytes, sizeof(bytes));
        if (count == -1) {
            if (errno == EINTR || errno == EAGAIN) {
                continue;
            }
            perror("read");
            map_free_all();
            return EXIT_FAILURE;
        }
        for (ssize_t i = 0; i < count; i++) {
            unsigned char byte = bytes[i];
            int changed_map = 0;

            if (command_entry) {
                handle_command_byte(byte, &escape_state);
                if (command_entry) {
                    draw_command_prompt();
                } else {
                    draw_full();
                }
                continue;
            }
            if (escape_state == 1) {
                escape_state = byte == '[' ? 2 : 0;
                continue;
            }
            if (escape_state == 2) {
                if (overlay == OVERLAY_NONE) {
                    switch (byte) {
                    case 'A': changed_map = move_player('w'); break;
                    case 'B': changed_map = move_player('s'); break;
                    case 'C': changed_map = move_player('d'); break;
                    case 'D': changed_map = move_player('a'); break;
                    default: break;
                    }
                }
                escape_state = 0;
            } else if (byte == '\033') {
                escape_state = 1;
            } else if (byte == '/') {
                begin_command_entry();
                draw_command_prompt();
            } else if (byte == 'q' || byte == 'Q') {
                running = 0;
                break;
            } else if (overlay == OVERLAY_NONE) {
                changed_map = move_player((char)byte);
            }

            if (changed_map) {
                draw_full();
            } else {
                draw_hud();
            }
        }
    }

    map_free_all();
    return EXIT_SUCCESS;
}
