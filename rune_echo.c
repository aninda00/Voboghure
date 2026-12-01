#include "map.h"
#include "runes.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static void set_message(char *message, size_t message_size,
                        const char *text)
{
    if (message != NULL && message_size > 0) {
        (void)snprintf(message, message_size, "%s", text);
    }
}

static int parse_echo_command(const char *args, int *has_extra_arguments)
{
    const char *cursor = args;
    const char *word;
    size_t word_length;

    *has_extra_arguments = 0;
    if (cursor == NULL) {
        return 0;
    }
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    if (*cursor == '/') {
        cursor++;
    }
    word = cursor;
    while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
        cursor++;
    }
    word_length = (size_t)(cursor - word);
    if (word_length != 4 ||
        tolower((unsigned char)word[0]) != 'e' ||
        tolower((unsigned char)word[1]) != 'c' ||
        tolower((unsigned char)word[2]) != 'h' ||
        tolower((unsigned char)word[3]) != 'o') {
        return 0;
    }
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    *has_extra_arguments = *cursor != '\0';
    return 1;
}

static int valid_sequence(const GameMap *map)
{
    size_t sequence_length;

    if (map->echo_sequence_length <= 0) {
        return 0;
    }
    sequence_length = strlen(map->echo_sequence);
    if (sequence_length != (size_t)map->echo_sequence_length) {
        return 0;
    }
    for (size_t i = 0; i < sequence_length; i++) {
        char direction = (char)toupper((unsigned char)map->echo_sequence[i]);
        if (direction != 'N' && direction != 'E' &&
            direction != 'S' && direction != 'W') {
            return 0;
        }
    }
    return 1;
}

static RuneCommandResult echo_command(GameMap *map, const char *args,
                                      char *message, size_t message_size)
{
    int has_extra_arguments;

    if (!parse_echo_command(args, &has_extra_arguments)) {
        return RUNE_CMD_NOT_HANDLED;
    }
    if (map == NULL) {
        set_message(message, message_size, "The Echo rune is unavailable.");
        return RUNE_CMD_HANDLED;
    }
    if (!map->rune_found) {
        set_message(message, message_size,
                    "Find the Echo rune before speaking /ECHO.");
        return RUNE_CMD_HANDLED;
    }
    if (has_extra_arguments) {
        set_message(message, message_size, "Use /ECHO without arguments.");
        return RUNE_CMD_HANDLED;
    }
    if (map->echo_route_open) {
        set_message(message, message_size, "The hidden route is already open.");
        return RUNE_CMD_HANDLED;
    }
    if (!valid_sequence(map) ||
        map->echo_route_x < 0 || map->echo_route_x >= map->width ||
        map->echo_route_y < 0 || map->echo_route_y >= map->height ||
        map->tiles[map->echo_route_y][map->echo_route_x] != '#') {
        set_message(message, message_size,
                    "The Echo rune cannot resolve its sequence or route.");
        return RUNE_CMD_HANDLED;
    }

    map->echo_progress = 0;
    map->echo_trial_active = 1;
    set_message(message, message_size,
                "Echo trial started. Follow the nearby clue backward, one "
                "tile per direction; a wrong step resets it.");
    return RUNE_CMD_HANDLED;
}

static char direction_for_move(int dx, int dy)
{
    if (dx == 0 && dy == -1) {
        return 'N';
    }
    if (dx == 1 && dy == 0) {
        return 'E';
    }
    if (dx == 0 && dy == 1) {
        return 'S';
    }
    if (dx == -1 && dy == 0) {
        return 'W';
    }
    return '\0';
}

static void echo_after_move(GameMap *map, int dx, int dy,
                            char *message, size_t message_size)
{
    char direction;
    char expected;

    if (map == NULL || !map->echo_trial_active || map->echo_route_open) {
        return;
    }
    if (!valid_sequence(map) || map->echo_progress < 0 ||
        map->echo_progress >= map->echo_sequence_length) {
        map->echo_progress = 0;
        map->echo_trial_active = 0;
        set_message(message, message_size,
                    "The Echo sequence is unreadable; the attempt ends.");
        return;
    }

    direction = direction_for_move(dx, dy);
    expected = (char)toupper((unsigned char)
                             map->echo_sequence[map->echo_progress]);
    if (direction != expected) {
        map->echo_progress = 0;
        set_message(message, message_size,
                    "Wrong step. Echo progress reset; follow the clue's "
                    "backward directions.");
        return;
    }

    map->echo_progress++;
    if (map->echo_progress == map->echo_sequence_length) {
        map->echo_trial_active = 0;
        map->echo_route_open = 1;
        set_message(message, message_size,
                    "Echo complete. The sealed wall north of the rune opens; "
                    "enter the hidden chamber.");
        return;
    }

    if (message != NULL && message_size > 0) {
        (void)snprintf(message, message_size, "Echo steps: %d of %d correct.",
                       map->echo_progress, map->echo_sequence_length);
    }
}

static char echo_effective_tile(const GameMap *map, int x, int y,
                                char base_tile)
{
    if (map != NULL && map->echo_route_open &&
        x == map->echo_route_x && y == map->echo_route_y &&
        base_tile == '#') {
        return ' ';
    }
    return base_tile;
}

static void echo_on_enter(GameMap *map, int x, int y,
                          char *message, size_t message_size)
{
    if (map != NULL && map->echo_route_open &&
        x == map->echo_route_x && y == map->echo_route_y) {
        set_message(message, message_size,
                    "You step through the newly opened hidden route.");
    }
}

static void echo_on_map_exit(GameMap *map)
{
    if (map != NULL && map->echo_trial_active) {
        map->echo_trial_active = 0;
        map->echo_progress = 0;
    }
}

const RuneOps *rune_echo_ops(void)
{
    static const RuneOps operations = {
        .command = echo_command,
        .after_move = echo_after_move,
        .effective_tile = echo_effective_tile,
        .on_enter = echo_on_enter,
        .on_map_exit = echo_on_map_exit
    };

    return &operations;
}
