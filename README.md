# PineTime OS

Bare-metal operating system for the [PineTime](https://wiki.pine64.org/wiki/PineTime) smartwatch. A from-scratch replacement for InfiniTime — same functionality, smaller, leaner, prettier.

## Stats

| | |
|---|---|
| **Binary** | ~37 KB (7% of 512 KB flash) |
| **RAM** | ~30 KB BSS (47% of 64 KB SRAM) |
| **RTOS** | None — cooperative event loop with WFE |
| **GUI toolkit** | None — custom tile renderer |
| **BLE stack** | None — bare RADIO peripheral |
| **libc** | None — minimal built-in (`memset`, `memcpy`, `strlen`) |

## Features

- **Digital & analog watchface** with anti-aliased fonts and Xiaolin Wu line drawing
- **Tile-based renderer** — 240x16 double-buffered strips, no framebuffer needed
- **4-bit alpha-blended fonts** — large digits for watchface, small for UI
- **RGB565 gradients** — linear interpolation, per-tile-row computation
- **Procedural icons** — battery, bluetooth, heart, steps, app launcher icons
- **Touch navigation** — swipe gestures (CST816S), screen state machine
- **App launcher** — 3x2 icon grid, multi-page with swipe paging
- **Notifications** — BLE push via ANS, scrollable list with smooth scrolling
- **Step counter** — BMA421 hardware pedometer
- **Heart rate** — HRS3300 PPG with background measurement, peak detection at 25 Hz
- **Music control** — play/pause/skip via BLE (InfiniTime-compatible)
- **Pong game** — ball physics, CPU opponent, score tracking
- **Paint app** — touch canvas with 7-color palette
- **Flashlight** — full white screen at max brightness
- **Settings** — brightness, watchface selection, persisted to external flash
- **BLE stack** — custom link layer on nRF52 RADIO, GATT server with 7 services
- **Companion app support** — Gadgetbridge compatible (CTS, ANS, Music, HR, Battery, DIS)
- **MCUboot support** — OTA firmware update with automatic rollback
- **Power management** — display sleep after timeout, wrist-wake, watchdog

## Hardware

| Component | Chip | Interface |
|-----------|------|-----------|
| SoC | nRF52832 (Cortex-M4F @ 64 MHz) | — |
| Display | ST7789 240x240 RGB565 | SPI |
| Touch | CST816S | I2C |
| Heart rate | HRS3300 | I2C |
| Accelerometer | BMA421 | I2C |
| Flash | 4 MB SPI NOR | SPI |

## Building

Requires `arm-none-eabi-gcc`.

```bash
make                  # Emulator build → build/pinetime-os.bin
make mcuboot          # Hardware build → build/pinetime-os-mcuboot.img (MCUboot-compatible)
make test             # Run all tests
```

## Testing

Tests run on the host (pure C logic) and in the [PineTime emulator](https://github.com/Weichwolf/pinetime-emu).

```bash
make test
```

| Layer | What | How |
|-------|------|-----|
| Host unit tests | Gradient math, RTC decompose, UI state machine, BLE ATT protocol | `gcc` on host, `assert()` |
| Boot test | Firmware starts, display initializes | Emulator headless with timeout |
| Screenshot test | Watchface renders correctly | PPM output vs reference image, 0-pixel tolerance |
| Peripheral tests | GPIO, SPI, I2C, Timer, RTC | Small binaries with BKPT termination |
| BLE test | GATT services respond correctly | Emulator companion mode |

## Architecture

```
src/
├── main.c             Event loop, sleep/wake, peripheral init
├── nrf52.h            nRF52832 register map (MMIO constants)
├── hal/               Hardware abstraction
│   ├── startup.s      Vector table, reset handler, BSS/data init
│   ├── clock.c        HFCLK/LFCLK setup
│   ├── gpio.c         GPIO, button, backlight PWM, motor
│   ├── spi.c          SPIM + EasyDMA (display, ext. flash)
│   ├── i2c.c          TWIM + EasyDMA (touch, HR, accel)
│   ├── display.c      ST7789 init/sleep/wake
│   └── flash.c        External SPI NOR (settings, logs)
├── drv/               Device drivers
│   ├── touch.c        CST816S gesture recognition
│   ├── hr.c           HRS3300 PPG measurement
│   ├── accel.c        BMA421 steps, wrist-wake
│   └── battery.c      SAADC battery measurement
├── gfx/               Graphics pipeline
│   ├── render.c       Tile renderer (240×16 strips, double-buffer)
│   ├── font.c         Anti-aliased bitmap fonts (4-bit alpha)
│   ├── gradient.c     RGB565 gradients
│   └── icons.c        Procedural icons
├── ble/               BLE stack
│   ├── ble.c          RADIO direct: advertising + connection + link layer
│   └── ble_services.c ATT/GATT server (CTS, ANS, Music, HR, Battery, DIS)
├── app/               UI + apps
│   ├── ui.c           Screen state machine, transitions
│   ├── watchface.c    Digital clock + analog dispatcher
│   ├── watchface_analog.c  Analog clock (Xiaolin Wu anti-aliasing)
│   ├── apps.c         Launcher, steps, HR, flashlight, settings
│   ├── notify.c       Notification queue + display
│   ├── music.c        Music control screen
│   ├── paddle.c       Pong game
│   └── paint.c        Touch canvas with color palette
└── sys/               System
    ├── rtc.c          Time management (UNIX epoch, timezone)
    └── libc.c         memset, memcpy, memcmp, strlen
```

## Display Rendering

The 240x240 RGB565 framebuffer would require 112 KB — more than the 64 KB SRAM available. Instead, the screen is rendered in 15 horizontal strips of 240x16 pixels (7680 bytes each).

Two tile buffers ping-pong: the CPU renders into buffer A while DMA sends buffer B to the display over SPI. At 8 MHz SPI this yields ~35 FPS theoretical maximum.

## Flashing to Hardware

PineTime must have MCUboot installed. Then:

1. `make mcuboot` produces `build/pinetime-os-mcuboot.img`
2. Send via Gadgetbridge or nRF Connect as a DFU update
3. MCUboot swaps the image, PineTime OS boots and confirms itself
4. If it crashes before confirmation: watchdog resets, MCUboot rolls back

## License

MIT
