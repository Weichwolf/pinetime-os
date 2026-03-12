# PineTime OS

Bare-Metal-Betriebssystem für PineTime Smartwatch. Ersetzt InfiniTime: gleicher Funktionsumfang, kleiner, sparsamer, schöner.

## Hardware

PineTime: nRF52832 (ARM Cortex-M4F @ 64MHz), 64KB SRAM, 512KB Flash, 4MB ext. SPI NOR.
Display: ST7789 240×240 RGB565 SPI. Touch: CST816S I2C. HR: HRS3300 I2C. Accel: BMA421 I2C.

**Kein Framebuffer im RAM** — 240×240×2 = 112KB > 64KB SRAM. Tile-Rendering zwingend.

## Ziele

- **Kompakt**: Kein RTOS, kein LVGL, kein NimBLE-Monolith. Jedes Byte rechtfertigt sich.
- **Sparsam**: Cooperative Sleep, aggressive Idle-Modi, kein Polling. CPU schläft wenn nichts ansteht.
- **Schön**: RGB565 voll nutzen — Farbverläufe, Anti-Aliased Fonts, Animationen, weiche Übergänge.

## Architektur

```
pinetime-os/
├── src/
│   ├── main.c             # Event Loop, Sleep/Wake, Peripheral Init
│   ├── nrf52.h            # nRF52832 Register Map (MMIO-Konstanten)
│   ├── hal/               # Hardware-Zugriff
│   │   ├── startup.s      # Vector Table, Reset Handler, BSS/Data Init
│   │   ├── clock.c        # HFCLK/LFCLK Setup
│   │   ├── gpio.c         # GPIO, Button, Backlight PWM, Motor
│   │   ├── spi.c          # SPIM + EasyDMA (Display, ext. Flash)
│   │   ├── i2c.c          # TWIM + EasyDMA (Touch, HR, Accel)
│   │   ├── display.c      # ST7789 Init/Sleep/Wake, Command/Data
│   │   └── flash.c        # Ext. SPI NOR (Settings, Logs)
│   ├── drv/               # Device-Treiber
│   │   ├── touch.c        # CST816S Gesten-Erkennung
│   │   ├── hr.c           # HRS3300 PPG-Messung
│   │   ├── accel.c        # BMA421 Steps, Wrist-Wake
│   │   └── battery.c      # SAADC Batteriemessung
│   ├── gfx/               # Grafik-Pipeline
│   │   ├── render.c       # Tile-Renderer (240×N Strips, Double-Buffer)
│   │   ├── font.c         # Anti-Aliased Bitmap Fonts (4-bit Alpha)
│   │   ├── gradient.c     # RGB565 Farbverläufe, Interpolation
│   │   └── icons.c        # Prozedurale Icons (Battery, BT, Heart, Steps)
│   ├── ble/               # BLE-Stack
│   │   ├── ble.c          # RADIO direkt: ADV + Connection + Link Layer
│   │   └── ble_services.c # ATT/GATT Server, CTS, ANS, Music, HR, Battery, DIS
│   ├── app/               # UI + Apps
│   │   ├── ui.c           # Screen State Machine, Transitions
│   │   ├── watchface.c    # Digitale Uhr mit Gradient-Hintergrund
│   │   ├── watchface_analog.c # Analoge Uhr (Xiaolin Wu Anti-Aliasing)
│   │   ├── apps.c         # Launcher, Steps, HR, Flashlight, Settings
│   │   ├── notify.c       # Notification Queue + Anzeige
│   │   ├── music.c        # Music Control Screen
│   │   ├── paddle.c       # Pong-Spiel
│   │   └── paint.c        # Touch-Canvas mit Farbpalette
│   └── sys/               # System
│       ├── rtc.c          # Zeitverwaltung (UNIX-Epoch, Timezone)
│       └── libc.c         # memset, memcpy, memcmp, strlen
├── build/                 # Kompilate (.o) — nicht in Git
├── fonts/                 # Font-Daten (generiert, .c/.h)
├── link.ld                # Linker Script (512K Flash, 64K SRAM)
└── Makefile               # arm-none-eabi-gcc, -Os -flto
```

## Display-Rendering

**Tile-Renderer**: Bildschirm in horizontale Strips (240×16px = 7680 Bytes) zerlegen.
Double-Buffer: Strip N per DMA an SPI senden, währenddessen Strip N+1 CPU-seitig rendern.
15 Strips = 1 Frame. Bei 8MHz SPI: ~28ms pro Frame → 35 FPS theoretisch.

```
Tile-Buffer A [240×16×2 = 7680B]  ←── CPU rendert
Tile-Buffer B [240×16×2 = 7680B]  ←── DMA sendet an SPI
                                       (Ping-Pong)
```

RAM-Budget: 2×7680 = 15360B Tile-Buffer + ~16KB Stack + ~16KB Heap/State ≈ 48KB von 64KB.

**Anti-Aliased Fonts**: 4-bit Alpha pro Pixel, in Flash gespeichert. Beim Rendern: Alpha-Blending gegen Hintergrund-Farbe im Tile-Buffer. Große Ziffern für Watchface (48px+), kleine für UI (16px).

**Gradients**: Linear/Radial, berechnet pro Tile-Zeile. RGB565-Interpolation: R5, G6, B5 getrennt interpolieren, zusammensetzen.

## Event-Modell

Cooperative Main Loop mit WFE/WFI:

```c
while (1) {
    uint32_t events = pending_events;
    pending_events = 0;
    if (events & EV_TICK)    rtc_tick();
    if (events & EV_TOUCH)   touch_handle();
    if (events & EV_BUTTON)  button_handle();
    if (events & EV_BLE)     ble_handle();
    if (events & EV_RENDER)  render_frame();
    if (!pending_events)     __WFE();
}
```

Interrupts setzen `pending_events` Bits + `__SEV()`. Kein Polling, kein Scheduler-Overhead.

## BLE-Strategie

Minimaler eigener Stack direkt auf nRF52 RADIO:
- Advertiser (ADV_IND mit Scan Response)
- Single Connection (Peripheral Role)
- GATT Server mit ATT-Protokoll
- Services: CTS (Zeit), ANS (Notifications), Music, HR, Battery, DIS

Kein NimBLE, kein SoftDevice. Direkter RADIO-Zugriff. Der Emulator (pinetime-emu) emuliert den RADIO bereits korrekt — gleicher Code läuft auf Hardware und im Emulator.

## Stil

- C (kein C++). `static` für Modul-Scope. Keine dynamische Allokation nach Init.
- MMIO via `volatile uint32_t*`. Keine HAL-Wrapper-Objekte.
- Kompakte Datenstrukturen. Bitfields wo sinnvoll.
- Jede Datei ist ein Modul mit `xxx_init()`, internem State, minimaler API.
- Kommentare nur für Warum. Register-Referenzen als Kommentar bei Magic Numbers.

## Build

```bash
make                    # → build/pinetime-os.bin (Emulator, 0x00000000)
make mcuboot            # → build/pinetime-os-mcuboot.img (Hardware, MCUboot-kompatibel)
make test               # Alle Tests
```

Test im Emulator:
```bash
~/Git/pinetime-emu/build/pinetime-emu build/pinetime-os.bin
~/Git/pinetime-emu/build/pinetime-emu --companion build/pinetime-os.bin  # Mit BLE-Host
```

Hardware-Flash via OTA (MCUboot auf PineTime vorausgesetzt):
1. `make mcuboot` → `build/pinetime-os-mcuboot.img`
2. Per Gadgetbridge/nRF Connect als DFU-Update senden
3. MCUboot swappt, pinetime-os bootet, boot_confirm() bestätigt Image
4. Bei Crash vor Bestätigung: WDT Reset → MCUboot Rollback zu InfiniTime

## Tests

Der Emulator ist das Testbed. Das OS testet den Emulator, der Emulator testet das OS.

```bash
make test                # Alle Tests
```

**Schichten:**

| Schicht | Was | Wie | Wo läuft |
|---------|-----|-----|----------|
| Host Unit-Tests | Pure-C-Logik (Gradient, Zeit-Format, Font-Metrics, UI State) | gcc auf Host, assert() | Linux nativ |
| Boot-Test | Firmware startet, Display wird initialisiert | `pinetime-emu --headless --timeout 3000` exit code | Emulator |
| Screenshot-Test | Watchface korrekt gerendert | PPM-Output gegen Referenzbild (Pixel-Diff) | Emulator |
| Peripheral-Tests | GPIO, SPI, I2C, Timer, RTC einzeln | Kleine .bin mit BKPT-Terminierung (R0=0 PASS) | Emulator |
| BLE-Test | GATT-Services antworten korrekt | `--companion` Mode, Sync-Vollständigkeit prüfen | Emulator |
| Integrations-Test | Touch → Screen-Wechsel, Notification-Anzeige | Emulator mit Input-Injection (TODO) | Emulator |

**Konvention**: ARM-Tests terminieren via `BKPT`. R0=0 = PASS, R0=N = Test N fehlgeschlagen. (Gleich wie pinetime-emu ARM-Tests.)

**Referenzbilder**: `tests/ref/` — PPM-Screenshots der erwarteten Ausgabe. Diff-Toleranz: 0 Pixel (deterministische Rendering-Pipeline).

## Toolchain

`arm-none-eabi-gcc` mit `-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -Os -flto`.
Kein Startup-Code aus Vendor-SDK. Kein newlib (eigene Minimalimplementierung wo nötig).

## Phasen

Fortschritt wird kontinuierlich in dieser Datei aktualisiert. Commit nach jedem substantiellen Fortschritt.

### Phase 1: Boot + HAL ✓
Ziel: Firmware bootet im Emulator, Peripherals initialisiert.
- ✓ startup.s (Vector Table, Reset Handler, BSS/Data Init)
- ✓ link.ld (512K Flash, 64K SRAM)
- ✓ Makefile (arm-none-eabi-gcc, -Os -flto)
- ✓ nrf52.h (Register Map: GPIO, CLOCK, POWER, SPIM, TWIM, TIMER, RTC, SAADC, WDT, RADIO)
- ✓ clock.c (HFCLK/LFCLK Start)
- ✓ gpio.c (Pin Config, Button, Backlight, Motor, Touch, Flash CS)
- ✓ spi.c (SPIM0 Init + EasyDMA Transfer, blocking + async DMA)
- ✓ i2c.c (TWIM1 Init + EasyDMA, write/read/write_read)
- ✓ main.c (Event Loop Skeleton mit WFE)
- ✓ Boot-Test: `pinetime-emu --headless --timeout 1000` ohne Crash (584 Bytes)

### Phase 2: Display + Tile-Renderer ✓
Ziel: ST7789 zeigt Farbe auf dem Bildschirm.
- ✓ display.c (ST7789 Init-Sequenz, Sleep/Wake, Command/Data, Window Set)
- ✓ render.c (Tile-Buffer 240×16 Double-Buffering, Byte-Swap, fill_rect)
- ✓ gradient.c (RGB565 Linear-Interpolation, vertikale/horizontale Verläufe)
- ✓ libc.c (memset, memcpy, memcmp, strlen — kein newlib)
- ✓ Gradient auf Display (vertikaler Blau→Violett-Verlauf, 57600 Pixel, 15 Tiles)
- ✓ Screenshot-Test gegen Referenzbild (tests/ref/gradient.ppm, 0 Pixel Differenz)
- ✓ Host-Tests: gradient_lerp Endpoints/Midpoint, gradient_fill_v Uniformität
- Binary: 1148 Bytes Code + 15KB BSS (Tile-Buffer)

### Phase 3: Fonts + Watchface ✓
Ziel: Digitale Uhr mit Uhrzeit auf dem Display.
- ✓ font.c (4-bit Alpha-Blending, find_glyph, measure/draw_big/small)
- ✓ fonts/ (48px Ziffern+Doppelpunkt für Uhr, 16px Alphanumerisch für UI — tools/genfont.py)
- ✓ rtc.c (RTC1 @ 1Hz Tick, UNIX-Epoch, Decompose Y/M/D/H/M/S/Weekday, IRQ Handler)
- ✓ watchface.c (HH:MM groß zentriert, Datum klein, Batterie oben-rechts, Gradient-Hintergrund)
- ✓ battery.c (SAADC 12-bit, Spannungsteiler → Prozent-Mapping)
- ✓ Uhrzeit tickt korrekt (24 Frames in 3s Emulator-Lauf)
- ✓ Screenshot-Test: Watchface deterministisch (tests/ref/watchface.ppm)
- ✓ Host-Tests: rtc_decompose (Epoch 0, 2026-03-12, Schaltjahr, Jahresende)
- Binary: 17296 Bytes Code + 15KB BSS

### Phase 4: Touch + UI Navigation ✓
Ziel: Swipe-Gesten wechseln zwischen Screens.
- ✓ touch.c (CST816S I2C 0x15, GPIOTE IRQ auf Pin 28, Gesture/Koordinaten-Readout)
- ✓ ui.c (Screen State Machine: Watchface/Launcher/QuickSettings, Gesture-Routing)
- ✓ main.c (Event Loop: EV_TOUCH via GPIOTE IRQ, RTC Tick, ui_render)
- ✓ Watchface → Swipe Up → App-Launcher (Placeholder)
- ✓ Swipe Down → Quick Settings (Placeholder)
- ✓ Swipe Down/Up zum Zurückkehren
- ✓ Host-Test: UI State Machine (6 Testfälle, Gesture-Navigation + No-Ops)
- Button/Swipe Left/Right → Phase 8 (Watchface-Wechsel, Transitions)
- Binary: 17988 Bytes Code

### Phase 5: Kern-Apps ✓
Ziel: Grundfunktionen über Touch erreichbar.
- ✓ accel.c (BMA421 I2C 0x18, Step Counter aus Register 0x1E-0x21)
- ✓ hr.c (HRS3300 I2C 0x44, PPG Enable/Sample, Peak-Detection BPM)
- ✓ notify.c (Notification Queue 8 Slots, Push/Scroll/Draw)
- ✓ apps.c (Steps-Screen, HR-Screen mit BPM, Flashlight, Settings mit Brightness)
- ✓ ui.c erweitert: 8 Screens (Watchface/Launcher/QSettings/Notify/Steps/HR/Flash/Settings)
- ✓ App-Launcher mit Selektion (Swipe Up/Down = Scroll, Tap = Select)
- ✓ Quick Settings: Swipe Left/Right = Brightness
- ✓ Alle Apps: Swipe Down = Zurück zum Launcher
- ✓ Host-Tests: UI Navigation mit Launcher-Selection (5 Testfälle)
- Binary: 19668 Bytes Code

### Phase 6: BLE Stack ✓
Ziel: Verbindung mit Companion-App (Gadgetbridge), Zeit-Sync.
- ✓ ble.c (RADIO direkt: ADV_IND Advertising auf CH 37/38/39, CONNECT_IND Accept, Data Channel)
- ✓ ble.c (Link Layer: SN/NESN, LL Control PDUs — VERSION_IND, FEATURE_REQ/RSP, PING, PHY→UNKNOWN_RSP)
- ✓ ble.c (Channel Selection Algorithm #1, Remap, Timeout-Guards auf allen RADIO-Polls)
- ✓ ble_services.c (ATT Server: MTU Exchange, Read By Group Type, Read By Type, Find Info, Read, Write)
- ✓ ble_services.c (GATT: 20 Attribute Handles, 4 Services — GAP, DIS, Battery, CTS)
- ✓ ble_services.c (CTS — Current Time Service, Write→rtc_set_time, Read→rtc_decompose)
- ✓ ble_services.c (DIS — Device Information: "PINE64"/"PineTime"/"0.1.0")
- ✓ ble_services.c (Battery Service — Level Read + CCC für Notification)
- ✓ i2c.c Fix: LASTTX_STARTRX war Bit 8 (LASTTX_SUSPEND), korrekt Bit 7
- ✓ Host-Test: ATT-Protokoll (8 Testfälle: MTU, Service Discovery, Read/Write CTS, Battery, DIS)
- ✓ Emulator: RADIO txen=263 rxen=525, Advertising läuft
- Binary: 22504 Bytes Code

### Phase 7: Erweiterte BLE-Services + Apps ✓
Ziel: Vollständige Companion-Integration.
- ✓ ble_services.c (ANS 0x1811 — New Alert Write → notify_push, Companion schickt Notifications)
- ✓ ble_services.c (Music Service — InfiniTime Custom UUID, Track/Artist/Status Write-Handles)
- ✓ ble_services.c (HR Service 0x180D — HR Measurement Read, CCC für Notification)
- ✓ music.c (Music Control Screen: Play/Pause/Skip via BLE Notify, Track/Artist-Anzeige)
- ✓ ui.c erweitert: SCREEN_MUSIC als 9. Screen, Launcher mit 6 Items, Music-Gesture-Routing
- ✓ GATT: 38 Attribute Handles, 7 Services (GAP, DIS, Battery, CTS, ANS, Music, HR)
- ✓ Host-Tests: ATT-Protokoll (11 Testfälle: +ANS Write, +Music Track/Artist/Status, +HR Read)
- ✓ libc.c: memcpy mit __attribute__((used)) für LTO-Kompatibilität
- Weather Service → Phase 9 (benötigt UI-Screen)
- Timer/Stopwatch/Alarm/Navigation → Phase 9 (nice-to-have)
- Binary: 24064 Bytes Code

### Phase 8: Watchfaces + Animationen ✓
Ziel: Schön. RGB565 voll ausnutzen.
- ✓ watchface_analog.c (Analog-Uhr: Sin/Cos-Tabelle 60×1024, Anti-Aliased Linien, Xiaolin Wu)
- ✓ Stunden-/Minuten-/Sekundenzeiger (60/90/100px, Weiß/Weiß/Rot, Dicke 2/1/0)
- ✓ 12 Stundenmarkierungen (größer bei 12/3/6/9), Zentral-Punkt, Datum+Batterie
- ✓ watchface.c als Dispatcher: Digital/Analog per watchface_set_face/watchface_next_face
- ✓ Swipe Left/Right auf Watchface → Watchface-Wechsel (ui.c)
- ✓ Watchface-Auswahl in Settings angezeigt (apps.c)
- ✓ Host-Test: Watchface-Cycling (test_ui.c)
- ✓ Screen-Transitions (Vertikale Slide-Animation, 48px/Frame = 5 Zwischenframes, tile-aligned)
- ✓ Smooth Scrolling (Notification-Liste: Pixel-Offset mit 10px/Frame Animation)
- ✓ icons.c (Prozedurale Icons: Battery mit Level-Bars, Bluetooth-Rune, Heart, Steps)
- ✓ Watchface: Battery-Icon + BLE-Icon, HR-Screen: Heart-Icon, Steps-Screen: Steps-Icon
- Binary: 27016 Bytes Code

### Phase 9: Power + Polish ✓
Ziel: Produktionsreif. Sparsam. Robust.
- ✓ Display Sleep (ST7789 Sleep-In + Backlight Off nach 60s Idle, Touch-IRQ als Wakeup)
- ✓ WDT (Watchdog 5s, Reload im Event Loop, Run during Sleep)
- ✓ Wrist-Wake (BMA421 Gesture-IRQ → GPIOTE CH1, Wake bei Anheben)
- ✓ flash.c (Ext. SPI NOR: Settings-Struct mit Magic, Erase/Write/Read, Brightness+Watchface persistent)
- ✓ Laufzeit-Messung (TIMER1 @ 1MHz, Frame-Zeit in µs, Anzeige auf Watchface)
- ✓ Binary Size: 28032 Bytes (5.4% von 512KB Flash, ~5% von InfiniTime)
- ✓ paddle.c (Pong-Spiel: Ball-Physik, CPU-AI, Score bis 5, Pause/Restart, Swipe-Steuerung)
- ✓ paint.c (Touch-Canvas: 240×240 1-bit Bitmap, 7-Farben-Palette, Swipe L/R = Farbwechsel, Up = Clear)
- ✓ Launcher: 8 Apps (Notifications, Steps, HR, Music, Paddle, Paint, Flashlight, Settings)
- ✓ HR always-on (Background-Messung, Peak-Detection bei 25Hz, BPM über 15s Zeitfenster)
- ✓ Steps/HR-Screen: Live-Update jeden Frame
- Binary: 29464 Bytes Code (5.7% Flash, 23.8KB BSS)

### Phase 10: UI Overhaul
Ziel: Launcher, Settings, Navigation wie InfiniTime. Icons statt Text.

**Navigation (InfiniTime-Referenz):**
- ✓ Watchface → Swipe Up → App-Launcher
- ✓ Watchface → Swipe Down → Notifications
- ✓ Watchface → Swipe Right → Quick Settings
- ✓ Watchface → Swipe Left → Watchface-Wechsel

**App-Launcher:**
- ✓ 3×2 Icon-Grid pro Seite (6 Apps/Seite, 2 Seiten)
- ✓ Prozedurale Icons: Bell, Steps, Heart, Music, Paddle, Paint, Flash, Gear (20×20px)
- ✓ Swipe Up/Down = Seitenwechsel (Page-by-Page)
- ✓ Tap = App starten (Touch-Koordinaten → Grid-Position)
- ✓ Seiten-Indikator (Punkte)
- ✓ Host-Tests: Navigation, Paging, Tap-Selektion (6 Testfälle)

**Quick Settings (aktuell: nur Brightness-Text):**
- Swipe Right vom Watchface (aktuell Swipe Down → ändern)
- 2×2 Button-Grid: Brightness, Flashlight, Notifications-Toggle, Settings-Zugang
- Tap auf Settings-Button → Full Settings

**Settings (aktuell: Brightness + Watchface auf einem Screen):**
- Eigener Multi-Page-Screen (4 Items/Seite, Swipe Up/Down = Seitenwechsel)
- Seite 1: Display (Timeout), Wake Up, Time Format, Watchface
- Seite 2: Steps (Ziel), Battery Info, About (Version/BLE)
- Sub-Screens mit Radio-Buttons/Checkboxen für Optionen
- Swipe Down = Zurück

**Button:**
- ✓ Space/Pin 13 → GPIOTE CH2, zurück zum Watchface oder Wake from Sleep

**BLE Companion:**
- ✓ ATT-Response-Bug gefixt (tx_buf Overwrite → tx_data_ready Flag)
- ✓ ATT MTU auf 33 gekappt (MAXLEN=37 - L2CAP=4)
- ✓ CTS Zeit-Sync funktioniert
- ✓ ANS Notifications kommen an
- ✓ BLE-Icon nur bei aktiver Verbindung

**Fehlende Apps:**
- Timer (Countdown mit Alarm/Motor-Vibration)
- Stopwatch (Lap-Zeiten)
- Alarm (täglicher Wecker, Motor-Vibration)

### Phase 11: MCUboot + Hardware ✓
Ziel: Sicher auf echte PineTime flashbar via BLE OTA.
- ✓ link_mcuboot.ld (ORIGIN=0x00008020, Primary Slot 464KB)
- ✓ VTOR-Setup in startup.s (Vector Table Relocation für MCUboot)
- ✓ boot_confirm() (NVMC Write 0x01 → 0x7BFE8, MCUboot image_ok)
- ✓ nrf52.h: NVMC Register (READY, CONFIG, ERASEPAGE)
- ✓ `make mcuboot` → pinetime-os-mcuboot.img (imgtool, 32B Header, SHA256)
- ✓ Emulator-Build unverändert (`make` → 0x00000000)
- OTA/DFU im OS (BLE Firmware-Update ohne Rückfall auf InfiniTime)
- I2C Bus-Recovery (Clock-Stretching, SDA-Stuck)
- Low-Battery-Cutoff (SAADC < 3.3V → SYSTEMOFF)
- Binary: 31760 Bytes Code (6.2% Flash)

## Referenzen

- **Emulator**: `~/Git/pinetime-emu/` — nRF52832 Emulator mit RADIO, alle Peripherals
- **InfiniTime**: `~/Git/InfiniTime/` — Referenz-Firmware für Feature-Parität
- **COSMO-32**: `~/Git/COSMO-32/` — Bare-Metal-OS-Patterns (Boot, Display, Event Loop)
- **nRF52832 Product Spec**: Register-Definitionen, Peripheral-Verhalten
- **ST7789 Datasheet**: Display-Kommandos, Timing

## Ralph Loop

```
/ralph-loop:ralph-loop Lies CLAUDE.md. Bestimme die aktuelle Phase und den nächsten offenen Punkt. Implementiere ihn, schreib Tests, aktualisiere den Fortschritt in CLAUDE.md, commit. Wenn eine Phase komplett ist, markiere sie als ✓ und beginne die nächste. --completion-promise Watchface
```
