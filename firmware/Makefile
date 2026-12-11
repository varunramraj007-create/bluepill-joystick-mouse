# firmware/Makefile - build and flash the Blue Pill firmware.
#
#   make deps     download libopencm3 at a fixed commit and build it (once)
#   make          build build/mouse.bin
#   make flash    flash it through a USB-serial adapter (stm32flash, BOOT0=1)
#   make flash-stlink   or through an ST-Link (st-flash)
#   make size     flash and RAM used
#   make clean
#
# Needs arm-none-eabi-gcc (Ubuntu: sudo apt install gcc-arm-none-eabi).

PORT        ?= /dev/ttyUSB0
OPENCM3_DIR ?= libopencm3
# Pinned so every build uses the same USB stack. Change deliberately.
OPENCM3_REV := a3977e14519e4cff8d1feb96445655465797908b
OPENCM3_URL := https://github.com/libopencm3/libopencm3.git
PREFIX      ?= arm-none-eabi-

CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

BUILD := build
ELF   := $(BUILD)/mouse.elf
BIN   := $(BUILD)/mouse.bin

# Cortex-M3: Thumb only, no floating-point unit (floats are in software).
ARCH_FLAGS := -mcpu=cortex-m3 -mthumb -msoft-float -mfix-cortex-m3-ldrd

CFLAGS := $(ARCH_FLAGS) -Os -g -std=c11 \
	  -Wall -Wextra -Werror -Wshadow -Wundef -Wstrict-prototypes -Wdouble-promotion \
	  -ffunction-sections -fdata-sections \
	  -DSTM32F1 -I$(OPENCM3_DIR)/include -I. -I../core/include

LDFLAGS := $(ARCH_FLAGS) -T stm32f103c8.ld -L$(OPENCM3_DIR)/lib \
	   -nostartfiles -Wl,--gc-sections -Wl,-Map=$(BUILD)/mouse.map \
	   --specs=nano.specs --specs=nosys.specs
LDLIBS  := -lopencm3_stm32f1 -Wl,--start-group -lc -lm -lgcc -lnosys -Wl,--end-group

SRCS := main.c clock.c inputs.c usb_mouse.c $(wildcard ../core/src/*.c)
OBJS := $(patsubst %.c,$(BUILD)/%.o,$(notdir $(SRCS)))
OPENCM3_LIB := $(OPENCM3_DIR)/lib/libopencm3_stm32f1.a

vpath %.c . ../core/src

.PHONY: all flash flash-stlink deps size clean

all: $(BIN) size

$(OPENCM3_LIB):
	@echo "libopencm3 is missing: run 'make deps' first"; exit 1

deps:
	@[ -d $(OPENCM3_DIR)/.git ] || git init -q $(OPENCM3_DIR)
	git -C $(OPENCM3_DIR) fetch -q --depth 1 $(OPENCM3_URL) $(OPENCM3_REV)
	git -C $(OPENCM3_DIR) checkout -q FETCH_HEAD
	$(MAKE) -C $(OPENCM3_DIR) TARGETS=stm32/f1

$(BUILD)/%.o: %.c $(wildcard *.h ../core/include/*.h) | $(OPENCM3_LIB)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

size: $(ELF)
	$(SIZE) $<

flash: $(BIN)
	stm32flash -w $(BIN) -v -g 0x0 $(PORT)

flash-stlink: $(BIN)
	st-flash --reset write $(BIN) 0x08000000

clean:
	rm -rf $(BUILD)
