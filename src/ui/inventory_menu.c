#include <stdio.h>
#include <string.h>

#include "inventory_menu.h"
#include "game.h"
#include "quest_state.h"
#include "ui_input.h"

#define CLEAR_SCREEN "\033[2J\033[H"

static void print_catalog_item_details(const quest_item *item) {
    if (item == NULL) {
        return;
    }

    printf("\n=== ОСМОТР ===\n");
    printf("Название: %s\n", item->name);
    printf("Тип: %s\n", item_kind_name(item->kind));
    printf("Цена: %d зол.\n", item->price);

    switch (item->kind) {
        case ITEM_WEAPON:
            printf("Атака: %d\n", item->attack);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            break;
        case ITEM_ARMOR:
            printf("Защита: %d\n", item->defense);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            break;
        case ITEM_POTION:
            printf("Эффект: HP %+d\n", item->heal);
            break;
        default:
            break;
    }
}

static void print_inventory_item_details(const game_state *game, const game_item *item) {
    if (item == NULL) {
        return;
    }

    printf("\n=== ОСМОТР ===\n");
    printf("Название: %s\n", item->name);
    printf("Тип: %s\n", item_kind_name(item->kind));
    printf("Количество: %d\n", item->count);
    printf("Цена: %d зол. (продажа: %d)\n", item->price, item->price / 2);

    switch (item->kind) {
        case ITEM_WEAPON:
            printf("Атака: %d\n", item->attack);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            if (game->equipped_weapon != NULL &&
                strcmp(game->equipped_weapon, item->name) == 0) {
                printf("Статус: экипировано\n");
            } else {
                printf("Статус: в инвентаре\n");
            }
            break;
        case ITEM_ARMOR:
            printf("Защита: %d\n", item->defense);
            printf("Прочность: %d\n", item->durability);
            printf("Требуемый уровень: %d\n", item->required_level);
            if (game->equipped_armor != NULL &&
                strcmp(game->equipped_armor, item->name) == 0) {
                printf("Статус: экипировано\n");
            } else {
                printf("Статус: в инвентаре\n");
            }
            break;
        case ITEM_POTION:
            printf("Эффект: HP %+d\n", item->heal);
            break;
        default:
            break;
    }
}

void inventory_menu(game_state *game) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);
        printf("\n=== ИНВЕНТАРЬ ===\n");
        printf("Золото: %d\n", game->gold);

        if (game->items == NULL) {
            printf("Пусто.\n");
            printf("0. Назад\n");
            int result = ui_read_choice("Выбор: ", 0, 0, &choice);
            (void)result;
            return;
        }

        int count = 0;
        const game_item *items[64];

        for (const game_item *item = game->items;
             item != NULL && count < 64; item = item->next) {
            items[count] = item;
            int eq = 0;

            if (item->kind == ITEM_WEAPON && game->equipped_weapon != NULL &&
                strcmp(game->equipped_weapon, item->name) == 0) {
                eq = 1;
            }

            if (item->kind == ITEM_ARMOR && game->equipped_armor != NULL &&
                strcmp(game->equipped_armor, item->name) == 0) {
                eq = 1;
            }

            printf("%d. [%s] %s x%d%s\n",
                   count + 1, item_kind_name(item->kind),
                   item->name, item->count, eq ? " [экип.]" : "");
            count++;
        }

        printf("0. Назад\n");

        int result = ui_read_choice("Осмотреть предмет: ", 0, count, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!ui_wait_enter()) {
                return;
            }
            continue;
        }

        if (choice == 0) {
            return;
        }

        const game_item *selected = items[choice - 1];
        print_inventory_item_details(game, selected);

        int action_count = 0;

        if (selected->kind == ITEM_POTION) {
            printf("1. Выпить\n");
            action_count = 1;
        } else if (selected->kind == ITEM_WEAPON) {
            int is_eq = game->equipped_weapon != NULL &&
                        strcmp(game->equipped_weapon, selected->name) == 0;
            if (is_eq) {
                printf("1. Снять\n");
            } else {
                printf("1. Надеть\n");
            }
            action_count = 1;
        } else if (selected->kind == ITEM_ARMOR) {
            int is_eq = game->equipped_armor != NULL &&
                        strcmp(game->equipped_armor, selected->name) == 0;
            if (is_eq) {
                printf("1. Снять\n");
            } else {
                printf("1. Надеть\n");
            }
            action_count = 1;
        }

        printf("0. Назад к списку\n");

        int action;
        int ar = ui_read_choice("Действие: ", 0, action_count, &action);

        if (ar == 0) {
                    continue;
                }

                if (ar < 0) {
                    if (!ui_wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (action == 0) {
                    continue;
                }

        if (selected->kind == ITEM_POTION && action == 1) {
            int before = game->health;

            if (selected->kind == ITEM_POTION && action == 1) {
                int before = game->health;
                char name_copy[256];

                snprintf(name_copy, sizeof(name_copy), "%s", selected->name);

                if (game_use_potion(game, name_copy)) {
                    printf("Выпито «%s». HP: %d → %d/%d\n",
                        name_copy, before, game->health, game->max_health);
                } else {
                    printf("Не удалось использовать зелье.\n");
                }
            }

            if (game_use_potion(game, selected->name)) {
                printf("Выпито «%s». HP: %d → %d/%d\n",
                       selected->name, before, game->health, game->max_health);
            } else {
                printf("Не удалось использовать зелье.\n");
            }
        } else if (selected->kind == ITEM_WEAPON && action == 1) {
            int is_eq = game->equipped_weapon != NULL &&
                        strcmp(game->equipped_weapon, selected->name) == 0;

            if (is_eq) {
                if (game_unequip_weapon(game)) {
                    printf("Оружие «%s» снято.\n", selected->name);
                }
            } else if (game_equip_weapon(game, selected->name)) {
                printf("Надето оружие «%s».\n", selected->name);
            } else {
                printf("Не удалось надеть (нужен ур. %d, прочность > 0).\n",
                       selected->required_level);
            }
        } else if (selected->kind == ITEM_ARMOR && action == 1) {
            int is_eq = game->equipped_armor != NULL &&
                        strcmp(game->equipped_armor, selected->name) == 0;

            if (is_eq) {
                if (game_unequip_armor(game)) {
                    printf("Броня «%s» снята.\n", selected->name);
                }
            } else if (game_equip_armor(game, selected->name)) {
                printf("Надета броня «%s».\n", selected->name);
            } else {
                printf("Не удалось надеть (нужен ур. %d, прочность > 0).\n",
                       selected->required_level);
            }
        }

        if (!ui_wait_enter()) {
            return;
        }
    }
}

void shop_menu(game_state *game, quest_list *quests) {
    int choice;

    for (;;) {
        printf(CLEAR_SCREEN);
        printf("\n=== МАГАЗИН ===\n");
        printf("Золото: %d\n", game->gold);
        printf("1. Купить\n");
        printf("2. Продать\n");
        printf("0. Назад\n");

        int result = ui_read_choice("Выбор: ", 0, 2, &choice);

        if (result == 0) {
            return;
        }

        if (result < 0) {
            if (!ui_wait_enter()) {
                return;
            }
            continue;
        }

        if (choice == 0) {
            return;
        }

        if (choice == 1) {
            for (;;) {
                if (quests->items == NULL) {
                    printf("В каталоге нет товаров.\n");
                    if (!ui_wait_enter()) {
                        return;
                    }
                    break;
                }

                printf(CLEAR_SCREEN);
                printf("\n=== КУПИТЬ ===\n");
                printf("Золото: %d\n", game->gold);

                int count = 0;
                const quest_item *list[64];

                for (const quest_item *item = quests->items;
                     item != NULL && count < 64; item = item->next) {
                    list[count] = item;
                    printf("%d. [%s] %s — %d зол.\n",
                           count + 1, item_kind_name(item->kind),
                           item->name, item->price);
                    count++;
                }

                printf("0. Назад\n");

                int pick;
                int pr = ui_read_choice("Осмотреть товар: ", 0, count, &pick);

                if (pr == 0) {
                    break;
                }

                if (pr < 0) {
                    if (!ui_wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (pick == 0) {
                    break;
                }

                const quest_item *item = list[pick - 1];
                print_catalog_item_details(item);
                printf("1. Купить\n");
                printf("0. Назад к списку\n");

                int action;
                int ar = ui_read_choice("Действие: ", 0, 1, &action);

                if (ar == 0) {
                    continue;
                }

                if (ar < 0) {
                    if (!ui_wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (action == 0) {
                    continue;
                }

                if (!game_spend_gold(game, item->price)) {
                    printf("Не хватает золота (нужно %d, есть %d).\n",
                           item->price, game->gold);
                } else if (!game_add_item(
                               game, item->name, 1, item->kind, item->price,
                               item->required_level, item->durability,
                               item->attack, item->defense, item->heal)) {
                    game_add_gold(game, item->price);
                    printf("Не удалось добавить предмет.\n");
                } else {
                    printf("Куплено «%s» за %d. Осталось золота: %d\n",
                           item->name, item->price, game->gold);
                }

                if (!ui_wait_enter()) {
                    return;
                }
            }
        } else if (choice == 2) {
            for (;;) {
                if (game->items == NULL) {
                    printf("Инвентарь пуст.\n");
                    if (!ui_wait_enter()) {
                        return;
                    }
                    break;
                }

                printf(CLEAR_SCREEN);
                printf("\n=== ПРОДАТЬ ===\n");
                printf("Золото: %d\n", game->gold);

                int count = 0;
                const game_item *list[64];

                for (const game_item *item = game->items;
                     item != NULL && count < 64; item = item->next) {
                    list[count] = item;
                    printf("%d. [%s] %s x%d — %d зол. за шт.\n",
                           count + 1, item_kind_name(item->kind),
                           item->name, item->count, item->price / 2);
                    count++;
                }

                printf("0. Назад\n");

                int pick;
                int pr = ui_read_choice("Осмотреть предмет: ", 0, count, &pick);

                if (pr == 0) {
                    break;
                }

                if (pr < 0) {
                    if (!ui_wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (pick == 0) {
                    break;
                }

                const game_item *item = list[pick - 1];
                print_inventory_item_details(game, item);
                printf("1. Продать 1 шт.\n");
                printf("0. Назад к списку\n");

                int action;
                int ar = ui_read_choice("Действие: ", 0, 1, &action);

                if (ar == 0) {
                    continue;
                }

                if (ar < 0) {
                    if (!ui_wait_enter()) {
                        return;
                    }
                    continue;
                }

                if (action == 0) {
                    continue;
                }

                int sell = item->price / 2;
                char name_copy[256];
                snprintf(name_copy, sizeof(name_copy), "%s", item->name);

                if (!game_remove_item(game, name_copy, 1)) {
                    printf("Не удалось продать.\n");
                } else {
                    game_add_gold(game, sell);
                    printf("Продано «%s» за %d. Золото: %d\n",
                           name_copy, sell, game->gold);
                }

                if (!ui_wait_enter()) {
                    return;
                }
            }
        }
    }
}
