CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2 -g
WARN = -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-unused-function -Wno-unused-result -Wno-missing-field-initializers
SRC = main.c ui.c store.c discs.c game.c screens.c off.c policy.c brand.c
HDR = $(wildcard *.h)

kidgloves: $(SRC) plat_linux.c $(HDR)
	$(CC) $(CFLAGS) $(WARN) -o $@ $(SRC) plat_linux.c \
		$$($(PKG_CONFIG) --cflags --libs libdrm alsa) $(LDFLAGS) -lz -lm -ldl

# The same launcher on a pretend handheld, driven by a script. See tests/.
kidgloves-test: $(SRC) plat_test.c $(HDR)
	$(CC) -O1 -g -fsanitize=address,undefined $(WARN) -o $@ $(SRC) plat_test.c -lz -lm -ldl

test-policy: tests/policy_test.c policy.c policy.h
	$(CC) -g -Wall -Wextra -I. -o $@ tests/policy_test.c policy.c

check: kidgloves-test test-policy
	./test-policy
	python3 tests/run.py

clean:
	rm -f kidgloves kidgloves-test test-policy
.PHONY: check clean
