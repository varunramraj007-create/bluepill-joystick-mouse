# Host tools: replay the scripted thumb movements through core/.
#   make            build ./replay
#   make run        one line per scenario
#   make pictures   cursor paths as SVG into ../docs/replay/
CC       ?= gcc
CFLAGS   ?= -std=c11 -O2 -Wall -Wextra -Werror -Wshadow -Wdouble-promotion
CPPFLAGS := -I../core/include -I.
SRCS     := replay.c thumb.c scenarios.c sim.c $(wildcard ../core/src/*.c)
PICTURES := square circle drag scroll clicks
OUT      := out

.PHONY: all run pictures clean
all: replay

replay: $(SRCS) $(wildcard *.h ../core/include/*.h)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRCS) -lm

run: replay
	./replay

pictures: replay
	@mkdir -p $(OUT) ../docs/replay
	@for s in $(PICTURES); do ./replay $$s -o $(OUT)/$$s && cp $(OUT)/$$s.svg ../docs/replay/; done

clean:
	rm -f replay
	rm -rf $(OUT)
