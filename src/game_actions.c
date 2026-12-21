#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_actions.h"

static int read_number(game_actions *actions, const char *prompt, int *number) {
    char buffer[128];

    if (actions == NULL || actions->read_line == NULL || number == NULL) {
        return 0;
    }

    if (prompt != NULL) {
        printf("%s", prompt);
    }

    if (!actions->read_line(actions->context, buffer, sizeof(buffer))) {
        return 0;
    }

    char *start = buffer;

    while (*start == ' ' || *start == '\t') {
        start++;
    }

    if (*start == '\0' || *start == '\n') {
        return 0;
    }

    char *end = NULL;
    long value = strtol(start, &end, 10);

    if (end == start || value < 0 || value > INT_MAX) {
        return 0;
    }

    while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') {
        end++;
    }

    if (*end != '\0') {
        return 0;
    }

    *number = (int)value;
    return 1;
}

void game_actions_init(game_actions *actions, game_state *game, quest_list *quests,
                       game_read_line read_line, void *context) {
    if (actions == NULL) {
        return;
    }

    actions->game = game;
    actions->quests = quests;
    actions->read_line = read_line;
    actions->context = context;
}

static quest_progress *get_active_quest(game_actions *actions, const char *name) {
    if (actions == NULL || actions->quests == NULL || name == NULL) {
        return NULL;
    }

    quest_progress *quest = quest_find(actions->quests, name);

    if (quest == NULL || quest->status != QUEST_ACTIVE) {
        return NULL;
    }

    return quest;
}

static int damage_player(game_state *game, int enemy_attack) {
    if (game == NULL || enemy_attack < 0 ||
        game->health < 0 || game->max_health < 1 ||
        game->health > game->max_health || game->defense < 0) {
        return 0;
    }

    int damage = enemy_attack - game->defense;

    if (damage < 1) {
        damage = 1;
    }

    if (damage >= game->health) {
        game->health = 0;
    } else {
        game->health -= damage;
    }

    printf("Вы получили %d урона. Здоровье: %d/%d\n",
           damage, game->health, game->max_health);

    if (game->health == 0) {
        printf("Вы потеряли сознание. Восстановите здоровье перед следующим боем.\n");
    }

    return 1;
}

int game_fight(game_actions *actions, const char *quest_name, const char *enemy_name,
               int target, int enemy_attack) {
    if (actions == NULL || actions->game == NULL ||
        enemy_name == NULL || target < 1 || enemy_attack < 0 ||
        actions->game->health <= 0 || actions->game->attack < 0) {
        return 0;
    }

    quest_progress *quest = NULL;

    if (actions->quests != NULL && quest_name != NULL) {
        quest = quest_find(actions->quests, quest_name);

        if (quest != NULL && quest->status != QUEST_ACTIVE) {
            quest = NULL;
        }
    }

    int remaining = target;

    while (remaining > 0) {
        int choice = 0;
        char prompt[256];

        snprintf(prompt, sizeof(prompt),
                 "Враг: %s. Введите 1 для атаки или 0 для отступления:\n",
                 enemy_name);

        if (!read_number(actions, prompt, &choice) || choice > 1) {
            return 0;
        }

        if (choice == 0) {
            printf("Вы отступили.\n");
            return 1;
        }

        if (actions->game->attack > enemy_attack) {
            if (quest != NULL && quest->progress < quest->target) {
                if (!quest_advance(actions->quests, quest_name, 1)) {
                    return 0;
                }

                printf("Победа! Прогресс квеста: %d/%d\n",
                       quest->progress, quest->target);
            } else {
                printf("Победа!\n");
            }
        } else {
            if (!damage_player(actions->game, enemy_attack)) {
                return 0;
            }

            printf("Враг оказался сильнее. Бой проигран.\n");
            return 1;
        }

        remaining--;
    }

    return 1;
}

int game_search(game_actions *actions, const char *quest_name, const char *item_name,
                int target) {
    quest_progress *quest = get_active_quest(actions, quest_name);

    if (quest == NULL || actions->game == NULL || item_name == NULL ||
        item_name[0] == '\0' || target < 1) {
        return 0;
    }

    for (int attempt = 0; attempt < target && quest->progress < quest->target; attempt++) {
        int found = 0;

        if (!read_number(actions, "Введите 1, если нашли, или 0, если нет:\n", &found) ||
            found > 1) {
            return 0;
        }

        if (found == 0) {
            printf("Ничего не найдено.\n");
            continue;
        }

        if (!game_add_item(actions->game, item_name, 1, 0, 0)) {
            return 0;
        }

        if (!quest_advance(actions->quests, quest_name, 1)) {
            game_remove_item(actions->game, item_name, 1);
            return 0;
        }

        printf("Предмет найден: %s. Прогресс: %d/%d\n",
               item_name, quest->progress, quest->target);
    }

    return 1;
}

int game_guess(game_actions *actions, const char *quest_name, int answer) {
    quest_progress *quest = get_active_quest(actions, quest_name);
    int guess = 0;

    if (quest == NULL || answer < 0 || actions->quests == NULL) {
        return 0;
    }

    if (!read_number(actions, "Угадайте число:\n", &guess)) {
        return 0;
    }

    if (guess != answer) {
        printf("Неверно.\n");
        return 1;
    }

    if (!quest_advance(actions->quests, quest_name, 1)) {
        return 0;
    }

    printf("Верно! Прогресс: %d/%d\n", quest->progress, quest->target);
    return 1;
}

static int add_experience(game_state *game, int experience) {
    if (game == NULL || experience < 0 || game->level < 1 ||
        game->level > 5 || game->experience < 0 ||
        game->experience > INT_MAX - experience) {
        return 0;
    }

    game->experience += experience;

    while (game->level < 5 && game->experience >= game->level * 100) {
        game->experience -= game->level * 100;
        game->level++;
        printf("Новый уровень: %d\n", game->level);
    }

    return 1;
}

int game_complete(game_actions *actions, const char *quest_name, int experience) {
    if (actions == NULL || actions->game == NULL || actions->quests == NULL ||
        experience < 0) {
        return 0;
    }

    quest_progress *quest = get_active_quest(actions, quest_name);

    if (quest == NULL || quest->progress < quest->target) {
        return 0;
    }

    if (!add_experience(actions->game, experience)) {
        return 0;
    }

    return quest_complete(actions->quests, quest_name);
}

int game_complete_reward(game_actions *actions, const char *quest_name) {
    if (actions == NULL || actions->game == NULL || actions->quests == NULL) {
        return 0;
    }

    quest_progress *quest = get_active_quest(actions, quest_name);

    if (quest == NULL || quest->progress < quest->target) {
        return 0;
    }

    if (!quest_reward_apply(&quest->reward, actions->game)) {
        return 0;
    }

    if (!quest_complete(actions->quests, quest_name)) {
        return 0;
    }

    printf("Квест завершён: %s\n", quest->name);
    printf("Получено опыта: %d\n", quest->reward.experience);

    for (quest_reward_item *item = quest->reward.items;
         item != NULL; item = item->next) {
        printf("Получен предмет: %s x%d\n", item->name, item->count);
    }

    return 1;
}

void game_actions_print(FILE *output, const game_actions *actions) {
    if (output == NULL || actions == NULL || actions->game == NULL) {
        return;
    }

    fprintf(output, "Уровень: %d\n", actions->game->level);
    fprintf(output, "Опыт: %d\n", actions->game->experience);
    fprintf(output, "Здоровье: %d/%d\n",
            actions->game->health, actions->game->max_health);
    fprintf(output, "Атака: %d\n", actions->game->attack);
    fprintf(output, "Защита: %d\n", actions->game->defense);

    fprintf(output, "Инвентарь:\n");

    if (actions->game->items == NULL) {
        fprintf(output, "  Пусто\n");
    }

    for (const game_item *item = actions->game->items;
         item != NULL; item = item->next) {
        fprintf(output, "  %s x%d", item->name, item->count);

        if (item->damage > 0) {
            fprintf(output, " (урон: %d)", item->damage);
        }

        if (item->durability > 0) {
            fprintf(output, " (прочность: %d)", item->durability);
        }

        fprintf(output, "\n");
    }
}