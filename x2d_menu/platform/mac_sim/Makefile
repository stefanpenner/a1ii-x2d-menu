CC      := clang
CFLAGS  := -std=c99 -O2 -Wall -Wextra -Werror -I../../core
SDL_CFG := $(shell sdl2-config --cflags --libs 2>/dev/null || pkg-config --cflags --libs sdl2)
LDFLAGS := $(SDL_CFG) -lz

ZIG     := $(shell command -v zig 2>/dev/null)
PYTHON  := /Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python
ZIG_CC  := $(if $(ZIG),$(ZIG) cc,$(PYTHON) -m ziglang cc)

CORE_SRCS := \
	../../core/hui_gfx.c \
	../../core/hui_icons.c \
	../../core/hui_state.c \
	../../core/hui_render.c \
	../../core/hui_input.c

SIM_BIN   := hui_sim
TEST_BIN  := test_hui_core
SHOTS_DIR := ../../screenshots

.PHONY: all sim test dump aarch64-check clean

all: sim test

sim: $(SIM_BIN)

$(SIM_BIN): hui_sim_main.c hui_png.h $(CORE_SRCS) ../../core/*.h
	$(CC) $(CFLAGS) hui_sim_main.c $(CORE_SRCS) -o $(SIM_BIN) $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): ../../tests/test_hui_core.c $(CORE_SRCS) ../../core/*.h
	$(CC) $(CFLAGS) ../../tests/test_hui_core.c $(CORE_SRCS) -o $(TEST_BIN)

dump: $(SIM_BIN)
	./$(SIM_BIN) --dump-all-screens $(SHOTS_DIR)

aarch64-check:
	@mkdir -p build_aarch64
	@for f in $(CORE_SRCS); do \
		base=$$(basename $$f .c); \
		$(ZIG_CC) -target aarch64-linux-gnu -std=c99 -O2 -ffreestanding -fno-builtin \
			-Wall -Wextra -Werror -I../../core -c $$f -o build_aarch64/$$base.o || exit 1; \
	done
	@ls -lh build_aarch64/*.o
	@rm -rf build_aarch64

clean:
	rm -rf $(SIM_BIN) $(TEST_BIN) build_aarch64
