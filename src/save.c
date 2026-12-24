
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "save.h"

#define SAVE_LINE_SIZE 4096

static int write_text(FILE *file, const char *text) {
    static const char digits[] = "0123456789ABCDEF";

    if (file == NULL || text == NULL || text[0] == '\0') {
        return 0;
    }

    for (const unsigned char *p = (const unsigned char *)text; *p != '\0'; p++) {
        if (fprintf(file, "%c%c", digits[*p >> 4], digits[*p & 15]) < 0) {
            return 0;
        }
    }

    return 1;
}

static int hex_value(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    return -1;
}

static char *read_text(const char *text) {
    size_t length = strlen(text);

    if (length == 0 || length % 2 != 0) {
        return NULL;
    }

    char *result = malloc(length / 2 + 1);

    if (result == NULL) {
        return NULL;
    }

    for (size_t i = 0; i < length; i += 2) {
        int high = hex_value(text[i]);
        int low = hex_value(text[i + 1]);

        if (high < 0 || low < 0 || (high == 0 && low == 0)) {
            free(result);
            return NULL;
        }

        result[i / 2] = (char)((high << 4) | low);

        if (result[i / 2] == '\0') {
            free(result);
            return NULL;
        }
    }

    result[length / 2] = '\0';
    return result;
}

static int parse_values(char *text, int *values, int count) {
    char *position = text;

    for (int i = 0; i < count; i++) {
        while (*position == ' ' || *position == '\t') {
            position++;
        }

        if (*position == '\0' || *position == '\n' ||
            *position == '\r' || *position == '-') {
            return 0;
        }

        char *end = NULL;
        long value = strtol(position, &end, 10);

        if (end == position || value < 0 || value > INT_MAX) {
            return 0;
        }

        values[i] = (int)value;
        position = end;

        if (i + 1 < count && *position != ' ') {
            return 0;
        }
    }

    while (*position == ' ' || *position == '\t') {
        position++;
    }

    return *position == '\0' || *position == '\n' || *position == '\r';
}

static int write_player(FILE *file, const game_state *game) {
    if (game->gold < 0) {
        return 0;
    }

    if (game->initiative < 0 || game->luck < 0) {
        return 0;
    }

    return fprintf(file, "PLAYER %d %d %d %d %d %d %d %d %d\n",
                   game->level, game->experience, game->health,
                   game->max_health, game->attack, game->defense,
                   game->gold, game->initiative, game->luck) >= 0;
}

static int write_items(FILE *file, const game_state *game) {
    for (const game_item *item = game->items; item != NULL; item = item->next) {
        if (item->name == NULL || item->count < 1 ||
            item->kind < ITEM_MISC || item->kind > ITEM_WEAPON ||
            item->price < 0 || item->required_level < 0 ||
            item->durability < 0 || item->attack < 0 || item->defense < 0 ||
            fprintf(file, "ITEM ") < 0 ||
            !write_text(file, item->name) ||
            fprintf(file, " %d %d %d %d %d %d %d %d\n",
                    item->count, (int)item->kind, item->price,
                    item->required_level, item->durability,
                    item->attack, item->defense, item->heal) < 0) {
            return 0;
        }
    }

    return 1;
}

static int write_equipment(FILE *file, const game_state *game) {
    if (game->equipped_weapon != NULL) {
        if (fprintf(file, "EQUIP_WEAPON ") < 0 ||
            !write_text(file, game->equipped_weapon) ||
            fprintf(file, "\n") < 0) {
            return 0;
        }
    }

    if (game->equipped_armor != NULL) {
        if (fprintf(file, "EQUIP_ARMOR ") < 0 ||
            !write_text(file, game->equipped_armor) ||
            fprintf(file, "\n") < 0) {
            return 0;
        }
    }

    return 1;
}

static int write_requirements(FILE *file, const quest_progress *quest) {
    for (const quest_requirement *requirement = quest->requirements;
         requirement != NULL; requirement = requirement->next) {
        if (requirement->kind < QUEST_NEED_LEVEL ||
            requirement->kind > QUEST_NEED_ITEM ||
            requirement->compare < QUEST_COMPARE_GREATER_EQUAL ||
            requirement->compare > QUEST_COMPARE_LESS ||
            requirement->number < 0 || requirement->line < 0) {
            return 0;
        }

        if (fprintf(file, "NEED %d %d %d %d ",
                    requirement->kind, requirement->compare,
                    requirement->number, requirement->line) < 0) {
            return 0;
        }

        if (requirement->item == NULL) {
            if (requirement->kind == QUEST_NEED_ITEM ||
                fprintf(file, "-\n") < 0) {
                return 0;
            }
        } else if (!write_text(file, requirement->item) ||
                   fprintf(file, "\n") < 0) {
            return 0;
        }
    }

    return 1;
}

static int write_action_requirements(FILE *file, const quest_progress *quest) {
    for (const quest_action_requirement *req = quest->action_requirements;
         req != NULL; req = req->next) {
        if (req->action < QUEST_ACTION_FIGHT ||
            req->action > QUEST_ACTION_GUESS ||
            req->target == NULL || req->target[0] == '\0' ||
            req->count < 1 || req->progress < 0 ||
            req->progress > req->count) {
            return 0;
        }

        if (fprintf(file, "ACTION %d %d %d ", req->action, req->count, req->progress) < 0 ||
            !write_text(file, req->target) ||
            fprintf(file, "\n") < 0) {
            return 0;
        }
    }

    return 1;
}

static int write_quests(FILE *file, const quest_list *quests) {
    for (const quest_progress *quest = quests->quests; quest != NULL; quest = quest->next) {
        int has_description = quest->description != NULL && quest->description[0] != '\0';

        if (quest->name == NULL || quest->progress < 0 ||
            quest->target < 1 || quest->progress > quest->target ||
            quest->status < QUEST_AVAILABLE ||
            quest->status > QUEST_COMPLETED ||
            (quest->repeatable != 0 && quest->repeatable != 1) ||
            quest->reward.experience < 0) {
            return 0;
        }

        if (quest->status == QUEST_COMPLETED && (quest->repeatable || quest->progress != quest->target)) {
            return 0;
        }

        if (fprintf(file, "QUEST ") < 0 ||
            !write_text(file, quest->name) ||
            fprintf(file, " ") < 0 ||
            (has_description ? !write_text(file, quest->description) : fprintf(file, "-") < 0) ||
            fprintf(file, " %d %d %d %d\n", quest->progress, quest->target, quest->status, quest->repeatable) < 0 ||
            !write_requirements(file, quest) ||
            !write_action_requirements(file, quest) ||
            fprintf(file, "REWARD %d\n", quest->reward.experience) < 0) {
            return 0;
        }

        for (const quest_reward_item *item = quest->reward.items; item != NULL; item = item->next) {
            if (item->name == NULL || item->count < 1 ||
                fprintf(file, "REWARD_ITEM ") < 0 ||
                !write_text(file, item->name) ||
                fprintf(file, " %d\n", item->count) < 0) {
                return 0;
            }
        }

        if (fprintf(file, "QUEST_END\n") < 0) {
            return 0;
        }
    }

    return 1;
}

int game_save(const char *filename, const game_state *game, const quest_list *quests) {
    if (filename == NULL || game == NULL || quests == NULL ||
        game->level < 1 || game->level > 10 || game->experience < 0 ||
        game->health < 0 || game->max_health < 1 ||
        game->health > game->max_health || game->attack < 0 ||
        game->defense < 0) {
        return 0;
    }

    FILE *file = fopen(filename, "w");

    if (file == NULL) {
        return 0;
    }

    int success = fprintf(file, "QUEST_SAVE_8\n") >= 0 &&
                  write_player(file, game) &&
                  write_items(file, game) &&
                  write_equipment(file, game) &&
                  write_quests(file, quests) &&
                  fprintf(file, "END\n") >= 0;

    if (fclose(file) != 0) {
        success = 0;
    }

    return success;
}

static int read_line(FILE *file, char *line, size_t size) {
    if (fgets(line, (int)size, file) == NULL) {
        return 0;
    }

    size_t length = strlen(line);

    if (length > 0 && line[length - 1] != '\n' && !feof(file)) {
        return 0;
    }

    return 1;
}

static int read_player(FILE *file, game_state *game) {
    char line[SAVE_LINE_SIZE];
    int values[9];

    if (!read_line(file, line, sizeof(line)) ||
        strncmp(line, "PLAYER ", 7) != 0 ||
        !parse_values(line + 7, values, 9)) {
        return 0;
    }

    if (values[0] < 1 || values[0] > 10 || values[3] < 1 ||
        values[2] > values[3] || values[6] < 0 || values[7] < 0 ||
        values[8] < 0) {
        return 0;
    }

    game->level = values[0];
    game->experience = values[1];
    game->health = values[2];
    game->max_health = values[3];
    game->attack = values[4];
    game->defense = values[5];
    game->gold = values[6];
    game->initiative = values[7];
    game->luck = values[8];

    return 1;
}

static int read_item(game_state *game, char *line) {
    char *position = line + 5;
    char *end = strchr(position, ' ');

    if (end == NULL) {
        return 0;
    }

    *end = '\0';

    char *name = read_text(position);

    if (name == NULL) {
        return 0;
    }

    int values[8];
    int success = parse_values(end + 1, values, 8) &&
                  values[0] > 0 &&
                  values[1] >= ITEM_MISC && values[1] <= ITEM_WEAPON &&
                  values[2] >= 0 && values[3] >= 0 &&
                  values[4] >= 0 && values[5] >= 0 && values[6] >= 0 &&
                  game_add_item(
                      game, name, values[0],
                      (item_kind)values[1], values[2], values[3],
                      values[4], values[5], values[6], values[7]
                  );

    free(name);
    return success;
}

static int read_quest_header(char *line, char **name, char **description, int *values) {
    if (strncmp(line, "QUEST ", 6) != 0) {
        return 0;
    }

    char *position = line + 6;
    char *end = strchr(position, ' ');

    if (end == NULL) {
        return 0;
    }

    *end = '\0';
    *name = read_text(position);

    if (*name == NULL) {
        return 0;
    }

    char *desc_start = end + 1;
    char *desc_end = strchr(desc_start, ' ');

    if (desc_end == NULL) {
        free(*name);
        *name = NULL;
        return 0;
    }

    *desc_end = '\0';

    if (strcmp(desc_start, "-") == 0) {
        *description = NULL;
    } else {
        *description = read_text(desc_start);

        if (*description == NULL) {
            free(*name);
            *name = NULL;
            return 0;
        }
    }

    if (!parse_values(desc_end + 1, values, 4)) {
        free(*name);
        free(*description);
        *name = NULL;
        *description = NULL;
        return 0;
    }

    return 1;
}

static int read_requirement(quest_progress *quest, const char *line) {
    int kind;
    int compare;
    int number;
    int source_line;
    char encoded[SAVE_LINE_SIZE];

    if (sscanf(line, "NEED %d %d %d %d %4095s",
               &kind, &compare, &number, &source_line, encoded) != 5) {
        return 0;
    }

    if (kind < QUEST_NEED_LEVEL || kind > QUEST_NEED_ITEM ||
        compare < QUEST_COMPARE_GREATER_EQUAL ||
        compare > QUEST_COMPARE_LESS || number < 0 || source_line < 0) {
        return 0;
    }

    char *item = NULL;

    if (strcmp(encoded, "-") != 0) {
        item = read_text(encoded);

        if (item == NULL) {
            return 0;
        }
    }

    int valid = (kind != QUEST_NEED_ITEM || item != NULL) &&
                quest_add_requirement(quest, (quest_need_kind)kind,
                                      (quest_compare_kind)compare, item,
                                      number, source_line);

    free(item);
    return valid;
}

static int read_action_requirement(quest_progress *quest, const char *line) {
    int action;
    int count;
    int progress;
    char encoded[SAVE_LINE_SIZE];

    if (sscanf(line, "ACTION %d %d %d %4095s", &action, &count, &progress, encoded) != 4) {
        return 0;
    }

    if (action < QUEST_ACTION_FIGHT ||
        action > QUEST_ACTION_GUESS ||
        count < 1 || progress < 0 || progress > count) {
        return 0;
    }

    char *target = read_text(encoded);

    if (target == NULL) {
        return 0;
    }

    int valid = quest_add_action_requirement(quest, (quest_action_flags)action, target, count);

    free(target);

    if (!valid) return 0;

    quest_action_requirement *req = quest->action_requirements_tail;

    if (req == NULL) return 0;

    req->progress = progress;
    return 1;
}

static int read_reward(FILE *file, quest_progress *quest, char *line) {
    int values[1];

    if (strncmp(line, "REWARD ", 7) != 0 ||
        !parse_values(line + 7, values, 1)) {
        return 0;
    }

    quest->reward.experience = values[0];

    while (read_line(file, line, SAVE_LINE_SIZE)) {
        if (strcmp(line, "QUEST_END\n") == 0 || strcmp(line, "QUEST_END") == 0) {
            return 1;
        }

        if (strncmp(line, "REWARD_ITEM ", 12) != 0) {
            return 0;
        }

        char *position = line + 12;
        char *end = strchr(position, ' ');

        if (end == NULL) {
            return 0;
        }

        *end = '\0';

        char *name = read_text(position);

        if (name == NULL) {
            return 0;
        }

        int count[1];
        int valid = parse_values(end + 1, count, 1) && count[0] > 0;

        if (valid) {
            quest_reward_item *item = calloc(1, sizeof(*item));

            if (item == NULL) {
                valid = 0;
            } else {
                item->name = name;
                item->count = count[0];

                if (quest->reward.items_tail == NULL) {
                    quest->reward.items = item;
                } else {
                    quest->reward.items_tail->next = item;
                }

                quest->reward.items_tail = item;
                name = NULL;
            }
        }

        free(name);

        if (!valid) {
            return 0;
        }
    }

    return 0;
}

static int read_quest(FILE *file, quest_list *quests, char *line) {
    char *name = NULL;
    char *description = NULL;
    int values[4];

    if (!read_quest_header(line, &name, &description, values)) {
        return 0;
    }

    if (values[1] < 1 || values[0] > values[1] ||
        values[2] > QUEST_COMPLETED || values[3] > 1 ||
        (values[2] == QUEST_COMPLETED && values[3] != 0) ||
        !quest_add(quests, name, values[1])) {
        free(name);
        free(description);
        return 0;
    }

    quest_progress *quest = quest_find(quests, name);
    free(name);

    if (quest == NULL) {
        free(description);
        return 0;
    }

    quest->description = description;
    quest->progress = values[0];
    quest->status = (quest_status)values[2];
    quest->repeatable = values[3];

    while (read_line(file, line, SAVE_LINE_SIZE)) {
        if (strncmp(line, "NEED ", 5) == 0) {
            if (!read_requirement(quest, line)) {
                return 0;
            }

            continue;
        }

        if (strncmp(line, "ACTION ", 7) == 0) {
            if (!read_action_requirement(quest, line)) {
                return 0;
            }

            continue;
        }

        /*
         * Восстанавливаем сохранённую общую цель.
         * Добавление DO-требований может менять quest->target.
         */
        quest->target = values[1];
        quest->progress = values[0];

        if (quest->status == QUEST_COMPLETED &&
            quest->progress != quest->target) {
            return 0;
        }

        return read_reward(file, quest, line);
    }

    return 0;
}

int game_load(const char *filename, game_state *game, quest_list *quests) {
    if (filename == NULL || game == NULL || quests == NULL) {
        return 0;
    }

    FILE *file = fopen(filename, "r");

    if (file == NULL) {
        return 0;
    }

    game_state loaded_game;
    quest_list loaded_quests;

    game_init(&loaded_game);
    quest_list_init(&loaded_quests);

    char line[SAVE_LINE_SIZE];
    int success = read_line(file, line, sizeof(line)) && strcmp(line, "QUEST_SAVE_8\n") == 0;

    if (success) {
        success = read_player(file, &loaded_game);
    }

    int ended = 0;

    while (success && read_line(file, line, sizeof(line))) {
        if (strcmp(line, "END\n") == 0 || strcmp(line, "END") == 0) {
            ended = 1;
            break;
        }

        if (strncmp(line, "ITEM ", 5) == 0) {
            success = read_item(&loaded_game, line);
        } else if (strncmp(line, "EQUIP_WEAPON ", 13) == 0) {
            line[strcspn(line, "\r\n")] = '\0';
            char *name = read_text(line + 13);
            if (name == NULL || game_find_item(&loaded_game, name) == NULL) {
                free(name);
                success = 0;
            } else {
                free(loaded_game.equipped_weapon);
                loaded_game.equipped_weapon = name;
            }
        } else if (strncmp(line, "EQUIP_ARMOR ", 12) == 0) {
            line[strcspn(line, "\r\n")] = '\0';
            char *name = read_text(line + 12);
            if (name == NULL || game_find_item(&loaded_game, name) == NULL) {
                free(name);
                success = 0;
            } else {
                free(loaded_game.equipped_armor);
                loaded_game.equipped_armor = name;
            }
        } else if (strncmp(line, "QUEST ", 6) == 0) {
            success = read_quest(file, &loaded_quests, line);
        } else {
            success = 0;
        }
    }

    if (!ended) {
        success = 0;
    }

    while (success && fgets(line, sizeof(line), file) != NULL) {
        for (char *p = line; *p != '\0'; p++) {
            if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
                success = 0;
                break;
            }
        }
    }

    if (ferror(file)) {
        success = 0;
    }

    if (fclose(file) != 0) {
        success = 0;
    }

    if (success) {
        game_free(game);
        quest_list_free(quests);
        *game = loaded_game;
        *quests = loaded_quests;
    } else {
        game_free(&loaded_game);
        quest_list_free(&loaded_quests);
    }

    return success;
}
