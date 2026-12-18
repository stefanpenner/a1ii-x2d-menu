ZIG      ?= zig
OUT_WASM := ../../../docs/hui_menu.wasm

CORE_SRCS := \
	../../core/hui_gfx.c \
	../../core/hui_icons.c \
	../../core/hui_state.c \
	../../core/hui_render.c \
	../../core/hui_input.c

CFLAGS := \
	-target wasm32-freestanding \
	-std=c99 \
	-Os \
	-ffreestanding \
	-fno-builtin \
	-Wall -Wextra -Werror \
	-I../../core

LDFLAGS := \
	-Wl,--no-entry \
	-Wl,--export-dynamic \
	-Wl,--strip-all \
	-Wl,--initial-memory=8388608

.PHONY: all test tla clean

all: $(OUT_WASM)

$(OUT_WASM): hui_web_wasm.c $(CORE_SRCS) ../../core/*.h
	@mkdir -p $(dir $(OUT_WASM))
	$(ZIG) cc $(CFLAGS) hui_web_wasm.c $(CORE_SRCS) $(LDFLAGS) -o $(OUT_WASM)
	@sha=$$(shasum -a 256 $(OUT_WASM) | cut -c1-12); \
	sed -i '' -E "s|hui_menu\.wasm(\?v=[a-zA-Z0-9]+)?|hui_menu.wasm?v=$$sha|g" ../../../docs/index.html
	@ls -lh $(OUT_WASM)

tla: $(OUT_WASM)
	cd ../../tla && tlc HUI_UI_FSM.tla
	cd ../../tla && tlc A1II_HUI.tla
	cd ../../tla && tlc -c A1II_HUI_HW.cfg A1II_HUI.tla
	cd ../../tla && tlc A1II_HUI_Simple.tla
	cd ../../tla && tlc -c A1II_OverlayConcurrency_Fixed.cfg A1II_OverlayConcurrency.tla
	@echo "Verifying buggy concurrency model produces a TLC counterexample..."
	@cd ../../tla && ! tlc -c A1II_OverlayConcurrency_Buggy.cfg A1II_OverlayConcurrency.tla >/dev/null
	@rm -f ../../tla/*_TTrace_*
	@echo "✓ Buggy concurrency model rejected by TLC as expected"
	node trace_refine.mjs

test: $(OUT_WASM)
	node test_invariants.mjs

clean:
	rm -f $(OUT_WASM)
