CC       = gcc
CFLAGS   = -Wall -Wextra -Wpedantic -std=c11
CPPFLAGS = -Isrc
TARGET   = compile_quest
BUILD    = build


SRCS = main.c src/scan.c src/parser.c src/script.c \
       src/game.c src/vm.c src/quest_state.c src/quest_menu.c \
       src/game_actions.c src/quest_loader.c src/save.c \
       src/quest_reward.c src/ui_input.c \
       src/ui/quests_menu.c src/ui/actions_menu.c \
       src/ui/inventory_menu.c src/ui/main_menu.c \
	   src/file_utils.c src/game_session.c \
	   src/quest_runner.c src/scan_output.c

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