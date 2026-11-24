#include "runes.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    RuneType type;
    const RuneOps *(*register_ops)(void);
} RuneRegistration;

static const RuneRegistration registrations[] = {
    { "MIRROR", RUNE_TYPE_MIRROR, rune_mirror_ops },
    { "ECHO", RUNE_TYPE_ECHO, rune_echo_ops },
    { "TIDE", RUNE_TYPE_TIDE, rune_tide_ops },
    { "WEIGH", RUNE_TYPE_WEIGH, rune_weigh_ops }
};

static const RuneOps *const *all_ops(size_t *count)
{
    static const RuneOps *operations[
        sizeof(registrations) / sizeof(registrations[0])];

    for (size_t i = 0; i < sizeof(registrations) / sizeof(registrations[0]);
         i++) {
        operations[i] = registrations[i].register_ops();
    }
    *count = sizeof(registrations) / sizeof(registrations[0]);
    return operations;
}

static const char *command_word(const char *command, const char **tail,
                                size_t *word_length)
{
    const char *cursor = command;

    if (cursor == NULL) {
        return NULL;
    }
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    if (*cursor == '/') {
        cursor++;
    }
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    const char *word = cursor;
    while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
        cursor++;
    }
    *word_length = (size_t)(cursor - word);
    while (isspace((unsigned char)*cursor)) {
        cursor++;
    }
    *tail = cursor;
    return word;
}

static int word_matches(const char *word, size_t word_length,
                       const char *expected)
{
    if (strlen(expected) != word_length) {
        return 0;
    }
    for (size_t i = 0; i < word_length; i++) {
        if (toupper((unsigned char)word[i]) != expected[i]) {
            return 0;
        }
    }
    return 1;
}

const char *rune_type_name(RuneType type)
{
    switch (type) {
    case RUNE_TYPE_MIRROR: return "MIRROR";
    case RUNE_TYPE_ECHO: return "ECHO";
    case RUNE_TYPE_TIDE: return "TIDE";
    case RUNE_TYPE_WEIGH: return "WEIGH";
    case RUNE_TYPE_ULTO:
    default: return "ULTO";
    }
}

RuneCommandResult runes_command(GameMap *map, const char *command,
                                char *message, size_t message_size)
{
    const char *tail;
    size_t word_length;
    const char *word = command_word(command, &tail, &word_length);

    if (word == NULL || word_length == 0) {
        return RUNE_CMD_NOT_HANDLED;
    }
    for (size_t i = 0; i < sizeof(registrations) / sizeof(registrations[0]);
         i++) {
        const RuneRegistration *registration = &registrations[i];
        if (!word_matches(word, word_length, registration->name)) {
            continue;
        }
        if (map == NULL || map->rune_type != registration->type) {
            return RUNE_CMD_NOT_HANDLED;
        }
        if (!map->rune_found) {
            if (message != NULL && message_size > 0) {
                (void)snprintf(message, message_size,
                               "Find the %s rune before speaking /%s.",
                               registration->name, registration->name);
            }
            return RUNE_CMD_HANDLED;
        }
        const RuneOps *ops = registration->register_ops();
        if (ops == NULL || ops->command == NULL) {
            return RUNE_CMD_NOT_HANDLED;
        }
        /* WEIGH's module accepts its optional argument, not the command word. */
        return ops->command(map,
                            registration->type == RUNE_TYPE_WEIGH ? tail
                                                                  : command,
                            message, message_size);
    }
    return RUNE_CMD_NOT_HANDLED;
}

void runes_after_move(GameMap *map, int dx, int dy,
                      char *message, size_t message_size)
{
    size_t count;
    const RuneOps *const *operations = all_ops(&count);

    for (size_t i = 0; i < count; i++) {
        if (operations[i] != NULL && operations[i]->after_move != NULL) {
            operations[i]->after_move(map, dx, dy, message, message_size);
        }
    }
}

char runes_effective_tile(const GameMap *map, int x, int y, char base_tile)
{
    size_t count;
    const RuneOps *const *operations = all_ops(&count);
    char tile = base_tile;

    for (size_t i = 0; i < count; i++) {
        if (operations[i] != NULL &&
            operations[i]->effective_tile != NULL) {
            tile = operations[i]->effective_tile(map, x, y, tile);
        }
    }
    return tile;
}

void runes_on_enter(GameMap *map, int x, int y,
                    char *message, size_t message_size)
{
    size_t count;
    const RuneOps *const *operations = all_ops(&count);

    for (size_t i = 0; i < count; i++) {
        if (operations[i] != NULL && operations[i]->on_enter != NULL) {
            operations[i]->on_enter(map, x, y, message, message_size);
        }
    }
}

void runes_on_map_exit(GameMap *map)
{
    size_t count;
    const RuneOps *const *operations = all_ops(&count);

    for (size_t i = 0; i < count; i++) {
        if (operations[i] != NULL && operations[i]->on_map_exit != NULL) {
            operations[i]->on_map_exit(map);
        }
    }
}
