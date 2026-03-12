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
LDFLAGS  := $(ARCH) -T src/link.ld -nostdlib -Wl,--gc-sections -flto -Os
LDLIBS   := -lgcc

TARGET   := pinetime-os
EMU      := ~/Git/pinetime-emu/build/pinetime-emu
BUILDDIR := build

SRC_S    := $(wildcard src/hal/*.s)
SRC_C    := $(wildcard src/*.c) $(wildcard src/hal/*.c) $(wildcard src/drv/*.c) \
            $(wildcard src/gfx/*.c) $(wildcard src/ble/*.c) $(wildcard src/app/*.c) \
            $(wildcard src/sys/*.c) $(wildcard fonts/*.c)
OBJ      := $(patsubst %,$(BUILDDIR)/%.o,$(SRC_S)) $(patsubst %,$(BUILDDIR)/%.o,$(SRC_C))

all: $(BUILDDIR)/$(TARGET).bin

$(BUILDDIR)/$(TARGET).elf: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILDDIR)/$(TARGET).bin: $(BUILDDIR)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@
	@$(SIZE) $<

$(BUILDDIR)/%.s.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -o $@ $<

$(BUILDDIR)/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# MCUboot image (for PineTime hardware via OTA)
MCUBOOT_LDFLAGS := $(ARCH) -T src/link_mcuboot.ld -nostdlib -Wl,--gc-sections -flto -Os
SLOT_SIZE       := 475136
IMGTOOL         := imgtool

$(BUILDDIR)/$(TARGET)-mcuboot.elf: $(OBJ)
	$(CC) $(MCUBOOT_LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILDDIR)/$(TARGET)-mcuboot.bin: $(BUILDDIR)/$(TARGET)-mcuboot.elf
	$(OBJCOPY) -O binary $< $@
	@$(SIZE) $<

$(BUILDDIR)/$(TARGET)-mcuboot.img: $(BUILDDIR)/$(TARGET)-mcuboot.bin
	$(IMGTOOL) create --align 4 --version 0.1.0 --header-size 32 \
		--slot-size $(SLOT_SIZE) --pad-header $< $@
	@echo "  MCUboot image: $@ ($$(wc -c < $@) bytes)"

mcuboot: $(BUILDDIR)/$(TARGET)-mcuboot.img

dump: $(BUILDDIR)/$(TARGET).elf
	$(OBJDUMP) -d $<

run: $(BUILDDIR)/$(TARGET).bin
	$(EMU) $<

headless: $(BUILDDIR)/$(TARGET).bin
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

test-boot: $(BUILDDIR)/$(TARGET).bin
	@echo "  BOOT $(BUILDDIR)/$(TARGET).bin"
	@$(EMU) --headless --timeout 1000 $< ; \
	rc=$$?; \
	if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then echo "  PASS (exit $$rc)"; \
	else echo "  FAIL (exit $$rc)"; exit 1; fi

test-screenshot: $(BUILDDIR)/$(TARGET).bin
	@echo "  SCREENSHOT $(BUILDDIR)/$(TARGET).bin"
	@$(EMU) --headless --timeout 3000 $< 2>/dev/null; \
	if [ -f screenshot.ppm ] && [ -f tests/ref/watchface.ppm ]; then \
		if cmp -s screenshot.ppm tests/ref/watchface.ppm; then echo "  PASS watchface"; \
		else echo "  FAIL watchface (screenshot differs)"; exit 1; fi; \
	else echo "  SKIP (no reference)"; fi

test: test-host test-boot test-screenshot
	@echo "All tests passed."

clean:
	rm -rf $(BUILDDIR) $(TESTS_HOST_BIN)
	rm -f screenshot.ppm snap_*.ppm

.PHONY: all clean dump run headless mcuboot test test-host test-boot test-screenshot
