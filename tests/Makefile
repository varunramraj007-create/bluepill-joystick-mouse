# Host tests for core/ and the host tools (no Blue Pill needed).
#   make           build and run every test with AddressSanitizer + UBSan
#   make coverage  line/branch coverage of core/ (needs gcovr)
#   make clean
CC       ?= gcc
CFLAGS   ?= -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow -Wdouble-promotion \
            -Wfloat-conversion -Wstrict-prototypes -Wmissing-prototypes
SAN      := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
CORE     := ../core
HOST     := ../host
CPPFLAGS := -I$(abspath $(CORE)/include) -I$(abspath $(HOST))
SRCS     := $(wildcard $(CORE)/src/*.c) $(wildcard $(HOST)/thumb.c $(HOST)/scenarios.c $(HOST)/sim.c)
TESTS    := $(patsubst %.c,%,$(wildcard test_*.c))
BIN      := bin
COV      := $(BIN)/cov

.PHONY: all test coverage clean
all test: $(addprefix $(BIN)/,$(TESTS))
	@fail=0; for t in $^; do ./$$t || fail=1; done; \
	if [ $$fail -eq 0 ]; then echo "ALL HOST TESTS PASSED"; else echo "SOME TESTS FAILED"; exit 1; fi

$(BIN)/%: %.c $(SRCS) $(wildcard $(CORE)/include/*.h $(HOST)/*.h) test_util.h | $(BIN)
	$(CC) $(CFLAGS) $(SAN) $(CPPFLAGS) -o $@ $< $(SRCS) -lm

$(BIN) $(COV):
	mkdir -p $@

# One instrumented build per test; gcovr merges the counts. --delete resets
# them after reading, so each run starts from zero.
$(COV)/%: %.c $(SRCS) $(wildcard $(CORE)/include/*.h $(HOST)/*.h) test_util.h | $(COV)
	$(CC) $(CFLAGS) -O0 --coverage $(CPPFLAGS) -o $@ $(abspath $< $(SRCS)) -lm

coverage: $(addprefix $(COV)/,$(TESTS))
	@for t in $^; do ./$$t > /dev/null || exit 1; done
	gcovr --root .. --filter '../core/src/' --object-directory $(COV) \
	      --delete --print-summary --txt

clean:
	rm -rf $(BIN)
