CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -std=c11
TARGET = compile_quest

SRCS = main.c src/scan.c src/parser.c src/script.c src/game.c src/vm.c src/quest_state.c src/quest_menu.c src/game_actions.c src/quest_loader.c src/save.c src/quest_reward.c


BUILD = build
OBJS = $(SRCS:%.c=$(BUILD)/%.o)
CPPFLAGS = -Isrc

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) -g -fsanitize=address,undefined" all

test: $(TARGET)
	sh tests/run.sh

clean:
	rm -rf $(BUILD) $(TARGET)

.PHONY: all debug test clean