#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_actions.h"

static game_input_result read_choice(game_actions *actions, const char *prompt, int *choice) {
    if (actions == NULL || actions->read_choice == NULL || choice == NULL) {
        return GAME_INPUT_EOF;
    }
    return actions->read_choice(actions->context, prompt, choice);
}

void game_actions_init(game_actions *actions, game_state *game, quest_list *quests, game_read_choice read_choice_callback, void *context) {
    if (actions == NULL) {
        return;
    }

    actions->game = game;
    actions->quests = quests;
    actions->read_choice = read_choice_callback;
    actions->context = context;
}

static int damage_player(game_state *game, int enemy_attack) {
    if (game == NULL || enemy_attack < 0 ||
        game->health < 0 || game->max_health < 1 ||
        game->health > game->max_health) {
        return 0;
    }

    int defense = game_effective_defense(game);
    int damage = enemy_attack - defense;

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

    game_wear_equipment(game, 0, 1);
    return 1;
}

static void advance_matching_quests(game_actions *actions, quest_action_flags action, const char *target) {
    if (actions == NULL || actions->quests == NULL || target == NULL || target[0] == '\0') {
        return;
    }

    for (quest_progress *quest = actions->quests->quests; quest != NULL; quest = quest->next) {
        if (quest->status != QUEST_ACTIVE) {
            continue;
        }

        if (!quest_advance_action(actions->quests, quest->name, action, target)) {
            continue;
        }

        printf("Прогресс квеста «%s»: %d/%d\n",  quest->name, quest->progress, quest->target);

        if (quest->progress >= quest->target) {
            if (!game_complete_reward(actions, quest->name)) {
                printf("Не удалось выдать награду за квест «%s».\n", quest->name);
            }
        }
    }
}

static int add_experience(game_state *game, int experience);

int game_fight(game_actions *actions, const char *enemy_name) {
    if (actions == NULL || actions->game == NULL ||
        actions->quests == NULL || actions->read_choice == NULL ||
        enemy_name == NULL || enemy_name[0] == '\0' ||
        actions->game->attack < 0) {
        return 0;
    }

    if (actions->game->health <= 0) {
        printf("Вы мертвы и не можете сражаться. Восстановите здоровье.\n");
        return 0;
    }

    const quest_monster *monster = quest_find_monster(actions->quests, enemy_name);

    if (monster == NULL || monster->health <= 0 ||
        monster->attack < 0 || monster->defense < 0) {
        printf("Монстр «%s» отсутствует в каталоге или имеет некорректные характеристики.\n", enemy_name);
        return 0;
    }

    int enemy_health = monster->health;

    int player_init = actions->game->initiative > 0 ? actions->game->initiative : 1;
    int enemy_init = monster->attack > 0 ? monster->attack : 1;
    int player_first = (rand() % (player_init + enemy_init)) < player_init;

    printf("\nНачался бой с монстром «%s»!\n", monster->name);
    printf("Инициатива: вы %d, противник %d → ", player_init, enemy_init);

    if (player_first) {
        printf("вы ходите первым.\n");
    } else {
        printf("противник ходит первым!\n");

        if (!damage_player(actions->game, monster->attack)) {
            return 0;
        }

        if (actions->game->health == 0) {
            printf("Вы проиграли бой с монстром «%s».\n", monster->name);
            return 1;
        }
    }

    for (;;) {
        int choice = 0;
        char prompt[256];

        snprintf(prompt, sizeof(prompt),
                 "\n%s — здоровье: %d\n"
                 "Ваше здоровье: %d/%d\n"
                 "1 — атаковать\n"
                 "0 — отступить\n"
                 "e/exit — закончить сражение\n"
                 "Выбор: ",
                 monster->name, enemy_health,
                 actions->game->health, actions->game->max_health);

        game_input_result result = read_choice(actions, prompt, &choice);

        if (result == GAME_INPUT_EXIT || result == GAME_INPUT_EOF) {
            printf("Сражение прервано.\n");
            return 1;
        }

        if (result == GAME_INPUT_INVALID || choice < 0 || choice > 1) {
            printf("Некорректный выбор. Введите 1 или 0.\n");
            continue;
        }

        if (choice == 0) {
            printf("Вы отступили от монстра «%s».\n", monster->name);
            return 1;
        }

        int player_damage = game_effective_attack(actions->game) - monster->defense;

        if (player_damage < 1) {
            player_damage = 1;
        }

        {
            int luck = actions->game->luck > 0 ? actions->game->luck : 0;
            int crit_chance = 5 + luck * 2;

            if (crit_chance > 50) {
                crit_chance = 50;
            }

            if (rand() % 100 < crit_chance) {
                player_damage *= 2;
                printf("Критический удар!\n");
            }
        }

        if (player_damage >= enemy_health) {
            enemy_health = 0;
        } else {
            enemy_health -= player_damage;
        }

        printf("Вы нанесли %d урона. Здоровье монстра: %d/%d\n",
               player_damage, enemy_health, monster->health);
        game_wear_equipment(actions->game, 1, 0);

        if (enemy_health == 0) {
            printf("Победа! Монстр «%s» побеждён!\n", monster->name);

            if (monster->experience > 0) {
                printf("Получено опыта: %d\n", monster->experience);
                if (!add_experience(actions->game, monster->experience)) {
                    return 0;
                }
            }

            advance_matching_quests(actions, QUEST_ACTION_FIGHT, monster->name);
            return 1;
        }

        if (!damage_player(actions->game, monster->attack)) {
            return 0;
        }

        if (actions->game->health == 0) {
            printf("Вы проиграли бой с монстром «%s».\n", monster->name);
            return 1;
        }
    }
}

int game_search(game_actions *actions, const char *item_name, int target) {
    if (actions == NULL || actions->game == NULL || 
        actions->read_choice == NULL || item_name == NULL ||
        item_name[0] == '\0' || target < 1) {
        return 0;
    }

    for (int attempt = 0; attempt < target; attempt++) {
        int found = 0;

        game_input_result result = read_choice(
            actions,
            "Введите 1, если нашли, или 0, если нет:\n",
            &found
        );

        if (result == GAME_INPUT_EXIT || result == GAME_INPUT_EOF) {
            return 1;
        }

        if (result == GAME_INPUT_INVALID || found < 0 || found > 1) {
            printf("Некорректный выбор. Введите 1 или 0.\n");
            continue;
        }

        if (found == 0) {
            printf("Ничего не найдено.\n");
            continue;
        }

        {
            const quest_item *def = quest_find_item(actions->quests, item_name);

            int ok;
            if (def != NULL) {
                ok = game_add_item(
                    actions->game, item_name, 1, def->kind, def->price,
                    def->required_level, def->durability,
                    def->attack, def->defense, def->heal
                );
            } else {
                ok = game_add_item(
                    actions->game, item_name, 1, ITEM_MISC, 0, 0, 0, 0, 0, 0
                );
            }

            if (!ok) {
                return 0;
            }
        }

        printf("Предмет найден: %s.\n", item_name);
        advance_matching_quests(actions, QUEST_ACTION_SEARCH, item_name);
    }

    return 1;
}

int game_guess(game_actions *actions, int answer) {
    if (actions == NULL || actions->game == NULL ||
        actions->quests == NULL || actions->read_choice == NULL ||
        answer < 1 || answer > 10) {
        return 0;
    }

    for (;;) {
        int guess = 0;

        game_input_result result = read_choice(
            actions,
            "Угадайте число от 1 до 10 (e/exit — выход):\n",
            &guess
        );

        if (result == GAME_INPUT_EXIT || result == GAME_INPUT_EOF) {
            return 0;
        }

        if (result == GAME_INPUT_INVALID || guess < 1 || guess > 10) {
            printf("Введите число от 1 до 10 или e/exit.\n");
            continue;
        }

        if (guess != answer) {
            printf("Неверно!\n");

            {
                int luck = actions->game->luck > 0 ? actions->game->luck : 0;
                int hint_chance = luck * 10;

                if (hint_chance > 90) {
                    hint_chance = 90;
                }

                if (rand() % 100 < hint_chance) {
                    if (guess < answer) {
                        printf("Подсказка удачи: загаданное число больше.\n");
                    } else {
                        printf("Подсказка удачи: загаданное число меньше.\n");
                    }
                } else {
                    printf("Попробуйте ещё раз.\n");
                }
            }

            continue;
        }

        printf("Правильно! Вы угадали число!\n");

        char answer_target[32];
        snprintf(answer_target, sizeof(answer_target), "%d", answer);

        advance_matching_quests(actions, QUEST_ACTION_GUESS, answer_target);

        return 1;
    }
}

static int xp_needed_for_level(int level) {
    static const int table[10] = {
        0,
        80,   /* 1 → 2 */
        110,  /* 2 → 3 */
        150,  /* 3 → 4 */
        200,  /* 4 → 5 */
        260,  /* 5 → 6 */
        330,  /* 6 → 7 */
        410,  /* 7 → 8 */
        500,  /* 8 → 9 */
        600   /* 9 → 10 */
    };

    if (level < 1 || level > 9) {
        return 0;
    }

    return table[level];
}

static int add_experience(game_state *game, int experience) {
    if (game == NULL || experience < 0 || game->level < 1 ||
        game->level > 10 || game->experience < 0 ||
        game->experience > INT_MAX - experience) {
        return 0;
    }

    game->experience += experience;

    while (game->level < 10 &&
           game->experience >= xp_needed_for_level(game->level)) {
        game->experience -= xp_needed_for_level(game->level);
        game->level++;
        game->max_health += 15;
        game->attack += 1;
        game->defense += 1;
        if (game->level % 2 == 0) {
            game->initiative += 1;
        }
        if (game->level % 3 == 0) {
            game->luck += 1;
        }
        game->health = game->max_health;
        printf("\n");
        printf("------НОВЫЙ УРОВЕНЬ: %-2d----\n", game->level);
        printf("------HP+15  ATK+1  DEF+1------\n");
        printf("\n");
    }

    return 1;
}

int game_complete(game_actions *actions, const char *quest_name, int experience) {
    if (actions == NULL || actions->game == NULL || actions->quests == NULL ||
        experience < 0) {
        return 0;
    }

    quest_progress *quest = quest_find(actions->quests, quest_name);

    if (quest == NULL || quest->status != QUEST_ACTIVE || quest->progress < quest->target) {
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

    quest_progress *quest = quest_find(actions->quests, quest_name);

    if (quest == NULL || quest->status != QUEST_ACTIVE || quest->progress < quest->target) {
        return 0;
    }

    if (!quest_reward_apply(&quest->reward, actions->game, actions->quests)) {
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

    {
        int need = game_xp_to_next(actions->game);

        if (need <= 0) {
            fprintf(output, "Опыт: %d (макс. уровень)\n", actions->game->experience);
        } else {
            fprintf(output, "Опыт: %d/%d\n", actions->game->experience, need);
        }
    }

    fprintf(output, "Золото: %d\n", actions->game->gold);
    fprintf(output, "Здоровье: %d/%d\n",
            actions->game->health, actions->game->max_health);
    fprintf(output, "Атака: %d (с оружием: %d)\n",
            actions->game->attack, game_effective_attack(actions->game));
    fprintf(output, "Защита: %d (с бронёй: %d)\n",
            actions->game->defense, game_effective_defense(actions->game));
    fprintf(output, "Инициатива: %d\n", actions->game->initiative);
    fprintf(output, "Удача: %d\n", actions->game->luck);

    if (actions->game->equipped_weapon != NULL) {
        fprintf(output, "Оружие: %s\n", actions->game->equipped_weapon);
    } else {
        fprintf(output, "Оружие: нет\n");
    }

    if (actions->game->equipped_armor != NULL) {
        fprintf(output, "Броня: %s\n", actions->game->equipped_armor);
    } else {
        fprintf(output, "Броня: нет\n");
    }

    fprintf(output, "Инвентарь:\n");

    if (actions->game->items == NULL) {
        fprintf(output, "  Пусто\n");
    }

    for (const game_item *item = actions->game->items;
         item != NULL; item = item->next) {
        fprintf(output, "  [%s] %s x%d",
                item_kind_name(item->kind), item->name, item->count);

        if (item->kind == ITEM_WEAPON && item->attack > 0) {
            fprintf(output, " (атака: %d)", item->attack);
        }

        if (item->kind == ITEM_ARMOR && item->defense > 0) {
            fprintf(output, " (защита: %d)", item->defense);
        }

        if ((item->kind == ITEM_WEAPON || item->kind == ITEM_ARMOR) &&
            item->durability > 0) {
            fprintf(output, " (прочность: %d)", item->durability);
        }

        if ((item->kind == ITEM_WEAPON || item->kind == ITEM_ARMOR) &&
            item->required_level > 0) {
            fprintf(output, " (ур: %d)", item->required_level);
        }

        if (item->kind == ITEM_POTION) {
            fprintf(output, " (HP: %+d)", item->heal);
        }

        if (item->price > 0) {
            fprintf(output, " [%d зол.]", item->price);
        }

        fprintf(output, "\n");
    }
}