#!/bin/sh

set -eu

ACTUAL="tests/.actual"
EOF_TEST="tests/.eof_test"
PARSER_TEST="tests/.parser_test"
ERROR_TEST="tests/.errors_test"
ERROR_LOG="tests/.errors_log"
SCRIPT_TEST="tests/.script_test"
VM_TEST="tests/.vm_test"
QUEST_STATE_TEST="tests/.quest_state_test"
QUEST_MENU_TEST="tests/.quest_menu_test"
GAME_ACTIONS_TEST="tests/.game_actions_test"
QUEST_LOADER_TEST="tests/.quest_loader_test"
SAVE_TEST="tests/.save_test"
SAVE_ERRORS_TEST="tests/.save_errors_test"
REWARD_TEST="tests/.quest_reward_test"
REWARD_FLOW_TEST="tests/.quest_reward_flow_test"
REPEATABLE_TEST="tests/game/.repeatable_test"
EQUIP_TEST="tests/.equipment_test"

trap 'rm -f "$ACTUAL" "$EOF_TEST" "$PARSER_TEST" "$ERROR_TEST" "$ERROR_LOG" "$SCRIPT_TEST" "$VM_TEST" "$QUEST_STATE_TEST" "$QUEST_MENU_TEST" "$GAME_ACTIONS_TEST" "$QUEST_LOADER_TEST" "$SAVE_TEST" "$SAVE_ERRORS_TEST" "$REWARD_TEST" "$REWARD_FLOW_TEST" "$REPEATABLE_TEST" tests/game/.save_test tests/game/repeatable.save tests/game/.equip_save "$EQUIP_TEST"' EXIT HUP INT TERM

TESTS="
first
unclosed_string
lone_dollar
bad_char
empty_file
comments_only
multiple_errors
"

for NAME in $TESTS
do
    DIR="tests/scanner/$NAME"

    set +e
    ./compile_quest --scan "$DIR/quest" < "$DIR/input" > "$ACTUAL" 2>&1
    RESULT=$?
    set -e

    EXPECTED_EXIT=$(cat "$DIR/exit")

    if [ "$RESULT" -ne "$EXPECTED_EXIT" ]; then
        echo "FAIL: $NAME — неверный код завершения"
        echo "Ожидался: $EXPECTED_EXIT, получен: $RESULT"
        exit 1
    fi

    if ! diff -u "$DIR/expected" "$ACTUAL"; then
        echo "FAIL: $NAME — вывод отличается"
        exit 1
    fi

    echo "PASS: $NAME"
done

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/engine \
    tests/scanner/eof_repeat.c src/engine/scan.c -o "$EOF_TEST"

"$EOF_TEST"
echo "PASS: eof_repeat"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/engine \
    tests/parser/structure.c src/engine/parser.c src/engine/scan.c src/engine/ast.c \
    -o "$PARSER_TEST"

"$PARSER_TEST"
echo "PASS: parser_structure"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/engine \
    tests/parser/errors.c src/engine/parser.c src/engine/scan.c src/engine/ast.c \
    -o "$ERROR_TEST"

"$ERROR_TEST" 2> "$ERROR_LOG"
echo "PASS: parser_errors"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/engine \
    tests/script/commands.c src/engine/script.c src/engine/parser.c \
    src/engine/scan.c src/engine/ast.c \
    -o "$SCRIPT_TEST"

"$SCRIPT_TEST" 2> "$ERROR_LOG"
echo "PASS: script_commands"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/engine -Isrc/game -Isrc/engine \
    tests/vm/execute.c src/engine/vm.c src/game/game.c \
    src/engine/script.c src/engine/parser.c src/engine/scan.c src/engine/ast.c \
    -o "$VM_TEST"

"$VM_TEST"
echo "PASS: vm_execute"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/quest_state.c src/game/quest_state.c src/game/quest_reward.c src/game/game.c \
    -o "$QUEST_STATE_TEST"

"$QUEST_STATE_TEST"
echo "PASS: quest_state"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/quest_menu.c src/game/quest_menu.c src/game/quest_state.c \
    src/game/quest_reward.c src/game/game.c \
    -o "$QUEST_MENU_TEST"

"$QUEST_MENU_TEST"
echo "PASS: quest_menu"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/game_actions.c src/game/game_actions.c src/game/quest_state.c \
    src/game/quest_reward.c src/game/game.c \
    -o "$GAME_ACTIONS_TEST"

"$GAME_ACTIONS_TEST"
echo "PASS: game_actions"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/engine -Isrc/game -Isrc/engine \
    tests/game/quest_loader.c src/game/quest_loader.c src/game/quest_state.c \
    src/game/quest_reward.c src/engine/parser.c src/engine/scan.c \
    src/engine/ast.c src/game/game.c \
    -o "$QUEST_LOADER_TEST"

"$QUEST_LOADER_TEST"
echo "PASS: quest_loader"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/save_load.c src/game/save.c src/game/quest_state.c \
    src/game/quest_reward.c src/game/game.c \
    -o "$SAVE_TEST"

"$SAVE_TEST"
echo "PASS: save_load"

./compile_quest tests/vm/first.quest > "$ACTUAL" 2>&1

if ! diff -u tests/vm/first.expected "$ACTUAL"; then
    echo "FAIL: quest_run"
    exit 1
fi

echo "PASS: quest_run"

./compile_quest --game tests/game/loader.quest > "$ACTUAL" <<EOF
1
0
EOF

if ! grep -q "Шум в подвале" "$ACTUAL" || ! grep -q "Ржавый ключ" "$ACTUAL"; then
    echo "FAIL: game_loader"
    exit 1
fi

echo "PASS: game_loader"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/save_errors.c src/game/save.c src/game/quest_state.c \
    src/game/quest_reward.c src/game/game.c \
    -o "$SAVE_ERRORS_TEST"

"$SAVE_ERRORS_TEST"
echo "PASS: save_errors"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/quest_reward.c src/game/quest_reward.c \
    src/game/quest_state.c src/game/game.c \
    -o "$REWARD_TEST"

"$REWARD_TEST"
echo "PASS: quest_reward"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/quest_reward_flow.c src/game/game_actions.c \
    src/game/quest_state.c src/game/quest_reward.c src/game/game.c \
    -o "$REWARD_FLOW_TEST"

"$REWARD_FLOW_TEST"
echo "PASS: quest_reward_flow"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/repeatable.c src/game/game.c src/game/quest_state.c \
    src/game/quest_reward.c src/game/save.c \
    -o "$REPEATABLE_TEST"

"$REPEATABLE_TEST"
echo "PASS: repeatable"

gcc -Wall -Wextra -Wpedantic -std=c11 -Isrc/game -Isrc/engine \
    tests/game/equipment.c src/game/game.c src/game/quest_state.c \
    src/game/quest_reward.c src/game/save.c \
    -o "$EQUIP_TEST"

"$EQUIP_TEST"
echo "PASS: equipment"

echo "Все тесты завершены успешно"