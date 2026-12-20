#include <assert.h>
#include <stddef.h>

#include "quest_state.h"

int main(void) {
    quest_list list;
    quest_progress *rats;
    quest_progress *key;

    quest_list_init(&list);

    assert(quest_add(&list, "Крысы", 20));
    assert(quest_add(&list, "Ключ", 1));
    assert(!quest_add(&list, "Крысы", 20));

    rats = quest_find(&list, "Крысы");
    key = quest_find(&list, "Ключ");

    assert(rats != NULL);
    assert(key != NULL);
    assert(rats->status == QUEST_AVAILABLE);
    assert(rats->progress == 0);

    assert(quest_start(&list, "Крысы"));
    assert(quest_advance(&list, "Крысы", 7));

    assert(quest_start(&list, "Ключ"));
    assert(rats->status == QUEST_INTERRUPTED);
    assert(key->status == QUEST_ACTIVE);

    assert(quest_cancel(&list, "Ключ"));
    assert(quest_switch(&list, "Крысы"));

    assert(rats->progress == 7);
    assert(rats->status == QUEST_ACTIVE);
    assert(key->status == QUEST_CANCELLED);

    assert(quest_advance(&list, "Крысы", 13));
    assert(quest_complete(&list, "Крысы"));

    assert(rats->progress == 20);
    assert(rats->status == QUEST_COMPLETED);

    assert(!quest_switch(&list, "Крысы"));
    assert(!quest_start(&list, "Крысы"));
    assert(!quest_resume(&list, "Крысы"));

    assert(quest_resume(&list, "Ключ"));
    assert(key->status == QUEST_ACTIVE);

    quest_list_free(&list);
    return 0;
}