# Phase-0 PoC for the C-Lua Runtime Mods tier (standalone; not linked into the game yet).
# Usage: make test | make bench | make clean
ROOT := ../..
LUA_SRC := $(ROOT)/third_party/lua/src
OUT ?= out
CC ?= cc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation
LUA_CFLAGS ?= -std=c99 -O2 -g -w
LDLIBS ?= -lm -lpthread

LUA_SRCS := $(filter-out $(LUA_SRC)/lua.c $(LUA_SRC)/luac.c,$(wildcard $(LUA_SRC)/*.c))
LUA_OBJS := $(patsubst $(LUA_SRC)/%.c,$(OUT)/lua/%.o,$(LUA_SRCS))
POCO := $(OUT)/rmod_poc.o
MAINO := $(OUT)/main.o
BIN := $(OUT)/rmod-poc

.PHONY: all test bench clean
all: $(BIN)

$(BIN): $(POCO) $(MAINO) $(LUA_OBJS)
	$(CC) $(CFLAGS) $(POCO) $(MAINO) $(LUA_OBJS) $(LDLIBS) -o $@

$(OUT)/lua/%.o: $(LUA_SRC)/%.c
	@mkdir -p $(OUT)/lua
	$(CC) $(LUA_CFLAGS) -I$(LUA_SRC) -c $< -o $@

$(POCO): rmod_poc.c rmod_poc.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -I$(LUA_SRC) -I. -c rmod_poc.c -o $@

$(MAINO): main.c rmod_poc.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -I. -c main.c -o $@

test: $(BIN)
	rm -rf $(OUT)/mods-test && cp -a mods $(OUT)/mods-test
	find $(OUT)/mods-test -name config.ini -delete
	./$(BIN) --mods $(OUT)/mods-test --self-test

bench: $(BIN)
	rm -rf $(OUT)/mods-bench && cp -a mods $(OUT)/mods-bench
	./$(BIN) --mods $(OUT)/mods-bench --bench

clean:
	rm -rf $(OUT)
