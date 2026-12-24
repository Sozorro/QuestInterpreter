CC       = gcc
CFLAGS   = -Wall -Wextra -Wpedantic -std=c11
CPPFLAGS = -Isrc/engine -Isrc/game -Isrc/session -Isrc/io -Isrc/ui -Isrc/app
TARGET   = compile_quest
BUILD    = build

SRCS = src/app/main.c \
       src/engine/ast.c \
       src/engine/scan.c \
       src/engine/parser.c \
       src/engine/script.c \
       src/engine/vm.c \
       src/engine/quest_runner.c \
       src/engine/scan_output.c \
       src/game/game.c \
       src/game/quest_state.c \
       src/game/game_actions.c \
       src/game/quest_loader.c \
       src/game/quest_reward.c \
       src/game/quest_menu.c \
       src/game/save.c \
       src/session/game_session.c \
       src/io/file_utils.c \
       src/ui/ui_input.c \
       src/ui/quests_menu.c \
       src/ui/actions_menu.c \
       src/ui/inventory_menu.c \
       src/ui/main_menu.c

OBJS = $(SRCS:%.c=$(BUILD)/%.o)
DEPS = $(OBJS:.o=.d)

.PHONY: all debug test clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(DEPS)

debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) -g -fsanitize=address,undefined" all

test: $(TARGET)
	sh tests/run.sh

clean:
	rm -rf $(BUILD) $(TARGET)