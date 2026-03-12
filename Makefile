PREFIX   := arm-none-eabi-
CC       := $(PREFIX)gcc
AS       := $(PREFIX)gcc
OBJCOPY  := $(PREFIX)objcopy
OBJDUMP  := $(PREFIX)objdump
SIZE     := $(PREFIX)size

ARCH     := -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16
CFLAGS   := $(ARCH) -Os -flto -ffreestanding -nostdlib -Wall -Wextra -Werror \
            -ffunction-sections -fdata-sections -Isrc
ASFLAGS  := $(ARCH) -c
LDFLAGS  := $(ARCH) -T link.ld -nostdlib -Wl,--gc-sections -flto -Os
LDLIBS   := -lgcc

TARGET   := pinetime-os
EMU      := ~/Git/pinetime-emu/build/pinetime-emu

SRC_S    := $(wildcard src/*.s)
SRC_C    := $(wildcard src/*.c) $(wildcard fonts/*.c)
OBJ      := $(SRC_S:.s=.o) $(SRC_C:.c=.o)

all: $(TARGET).bin

$(TARGET).elf: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@
	@$(SIZE) $<

%.o: %.s
	$(AS) $(ASFLAGS) -o $@ $<

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

dump: $(TARGET).elf
	$(OBJDUMP) -d $<

run: $(TARGET).bin
	$(EMU) $<

headless: $(TARGET).bin
	$(EMU) --headless --timeout 3000 $<

# --- Tests ---
TEST_HOST_CC := gcc
TEST_HOST_CFLAGS := -Wall -Wextra -Werror -Isrc -DTEST_HOST -g -fsanitize=address,undefined

TESTS_HOST_SRC := $(wildcard tests/host/*.c)
TESTS_HOST_BIN := $(TESTS_HOST_SRC:.c=)

tests/host/%: tests/host/%.c
	$(TEST_HOST_CC) $(TEST_HOST_CFLAGS) -o $@ $<

test-host: $(TESTS_HOST_BIN)
	@for t in $(TESTS_HOST_BIN); do echo "  TEST $$t"; ./$$t || exit 1; done
	@echo "All host tests passed."

test-boot: $(TARGET).bin
	@echo "  BOOT $(TARGET).bin"
	@$(EMU) --headless --timeout 1000 $< ; \
	rc=$$?; \
	if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then echo "  PASS (exit $$rc)"; \
	else echo "  FAIL (exit $$rc)"; exit 1; fi

test-screenshot: $(TARGET).bin
	@echo "  SCREENSHOT $(TARGET).bin"
	@$(EMU) --headless --timeout 3000 $< 2>/dev/null; \
	if [ -f screenshot.ppm ] && [ -f tests/ref/watchface.ppm ]; then \
		if cmp -s screenshot.ppm tests/ref/watchface.ppm; then echo "  PASS watchface"; \
		else echo "  FAIL watchface (screenshot differs)"; exit 1; fi; \
	else echo "  SKIP (no reference)"; fi

test: test-host test-boot test-screenshot
	@echo "All tests passed."

clean:
	rm -f $(OBJ) $(TARGET).elf $(TARGET).bin $(TESTS_HOST_BIN)
	rm -f screenshot.ppm snap_*.ppm fonts/*.o

.PHONY: all clean dump run headless test test-host test-boot
