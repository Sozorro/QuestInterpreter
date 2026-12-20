#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "parser.h"
#include "quest_reward.h"

static ast_token *make_token(tok_kind kind, const char *text) {
    ast_token *token = calloc(1, sizeof(*token));

    assert(token != NULL);
    token->kind = kind;

    if (text != NULL) {
        size_t size = strlen(text) + 1;
        token->text = malloc(size);
        assert(token->text != NULL);
        memcpy(token->text, text, size);
    }

    return token;
}

static void add_token(ast_section *section, tok_kind kind, const char *text) {
    ast_token *token = make_token(kind, text);

    if (section->tokens_tail == NULL) {
        section->tokens = token;
    } else {
        section->tokens_tail->next = token;
    }

    section->tokens_tail = token;
}

static void free_section(ast_section *section) {
    ast_token *token = section->tokens;

    while (token != NULL) {
        ast_token *next = token->next;
        free(token->text);
        free(token);
        token = next;
    }
}

int main(void) {
    game_state game;
    quest_reward reward;
    ast_section section = {0};
    int errors = 0;

    game_init(&game);
    quest_reward_init(&reward);

    add_token(&section, TOK_IDENT, "experience");
    add_token(&section, TOK_INT, "150");
    add_token(&section, TOK_EOL, NULL);

    add_token(&section, TOK_IDENT, "item");
    add_token(&section, TOK_STR, "Старый ключ");
    add_token(&section, TOK_INT, "2");
    add_token(&section, TOK_EOL, NULL);

    add_token(&section, TOK_IDENT, "item");
    add_token(&section, TOK_STR, "Меч героя");
    add_token(&section, TOK_INT, "1");
    add_token(&section, TOK_EOL, NULL);

    assert(quest_reward_parse(&reward, &section, &errors));
    assert(errors == 0);
    assert(reward.experience == 150);
    assert(quest_reward_apply(&reward, &game));

    assert(game.level == 2);
    assert(game.experience == 50);
    assert(game_get_item(&game, "Старый ключ") == 2);
    assert(game_get_item(&game, "Меч героя") == 1);

    quest_reward_free(&reward);
    free_section(&section);

    quest_reward_init(&reward);
    section.tokens = NULL;
    section.tokens_tail = NULL;
    errors = 0;

    add_token(&section, TOK_IDENT, "experience");
    add_token(&section, TOK_INT, "-10");
    add_token(&section, TOK_EOL, NULL);

    assert(!quest_reward_parse(&reward, &section, &errors));
    assert(errors > 0);

    quest_reward_free(&reward);
    free_section(&section);
    game_free(&game);

    return 0;
}