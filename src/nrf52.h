#ifndef NRF52_H
#define NRF52_H

#include <stdint.h>

/* --- Memory Map --- */
#define FLASH_BASE          0x00000000
#define FLASH_SIZE          0x00080000  /* 512K */
#define SRAM_BASE           0x20000000
#define SRAM_SIZE           0x00010000  /* 64K */

/* --- Helper --- */
#define REG(base, off)      (*(volatile uint32_t *)((base) + (off)))

/* --- CLOCK / POWER (0x40000000) --- */
#define CLOCK_BASE          0x40000000
#define POWER_BASE          0x40000000

#define CLOCK_TASKS_HFCLKSTART      REG(CLOCK_BASE, 0x000)
#define CLOCK_TASKS_HFCLKSTOP       REG(CLOCK_BASE, 0x004)
#define CLOCK_TASKS_LFCLKSTART      REG(CLOCK_BASE, 0x008)
#define CLOCK_TASKS_LFCLKSTOP       REG(CLOCK_BASE, 0x00C)
#define CLOCK_EVENTS_HFCLKSTARTED   REG(CLOCK_BASE, 0x100)
#define CLOCK_EVENTS_LFCLKSTARTED   REG(CLOCK_BASE, 0x104)
#define CLOCK_INTENSET              REG(CLOCK_BASE, 0x304)
#define CLOCK_INTENCLR              REG(CLOCK_BASE, 0x308)
#define CLOCK_HFCLKSTAT             REG(CLOCK_BASE, 0x408)
#define CLOCK_LFCLKSRC              REG(CLOCK_BASE, 0x518)
#define CLOCK_LFCLKSTAT             REG(CLOCK_BASE, 0x418)

#define POWER_RESETREAS             REG(POWER_BASE, 0x400)
#define POWER_SYSTEMOFF             REG(POWER_BASE, 0x500)
#define POWER_DCDCEN                REG(POWER_BASE, 0x578)

/* LFCLK sources */
#define LFCLK_SRC_RC        0
#define LFCLK_SRC_XTAL      1
#define LFCLK_SRC_SYNTH     2

/* --- GPIO P0 (0x50000000) --- */
#define GPIO_BASE           0x50000000

#define GPIO_OUT            REG(GPIO_BASE, 0x504)
#define GPIO_OUTSET         REG(GPIO_BASE, 0x508)
#define GPIO_OUTCLR         REG(GPIO_BASE, 0x50C)
#define GPIO_IN             REG(GPIO_BASE, 0x510)
#define GPIO_DIR            REG(GPIO_BASE, 0x514)
#define GPIO_DIRSET         REG(GPIO_BASE, 0x518)
#define GPIO_DIRCLR         REG(GPIO_BASE, 0x51C)
#define GPIO_LATCH          REG(GPIO_BASE, 0x520)
#define GPIO_PIN_CNF(n)     REG(GPIO_BASE, 0x700 + (n) * 4)

/* PIN_CNF bits */
#define PIN_CNF_DIR_INPUT   (0 << 0)
#define PIN_CNF_DIR_OUTPUT  (1 << 0)
#define PIN_CNF_INPUT_CONNECT    (0 << 1)
#define PIN_CNF_INPUT_DISCONNECT (1 << 1)
#define PIN_CNF_PULL_NONE   (0 << 2)
#define PIN_CNF_PULL_DOWN   (1 << 2)
#define PIN_CNF_PULL_UP     (3 << 2)
#define PIN_CNF_DRIVE_S0S1  (0 << 8)
#define PIN_CNF_DRIVE_H0S1  (1 << 8)
#define PIN_CNF_DRIVE_S0H1  (2 << 8)
#define PIN_CNF_DRIVE_H0H1  (3 << 8)
#define PIN_CNF_SENSE_NONE  (0 << 16)
#define PIN_CNF_SENSE_HIGH  (2 << 16)
#define PIN_CNF_SENSE_LOW   (3 << 16)

/* --- GPIOTE (0x40006000) --- */
#define GPIOTE_BASE         0x40006000

#define GPIOTE_TASKS_OUT(n) REG(GPIOTE_BASE, 0x000 + (n) * 4)
#define GPIOTE_TASKS_SET(n) REG(GPIOTE_BASE, 0x030 + (n) * 4)
#define GPIOTE_TASKS_CLR(n) REG(GPIOTE_BASE, 0x060 + (n) * 4)
#define GPIOTE_EVENTS_IN(n) REG(GPIOTE_BASE, 0x100 + (n) * 4)
#define GPIOTE_EVENTS_PORT  REG(GPIOTE_BASE, 0x17C)
#define GPIOTE_INTENSET     REG(GPIOTE_BASE, 0x304)
#define GPIOTE_INTENCLR     REG(GPIOTE_BASE, 0x308)
#define GPIOTE_CONFIG(n)    REG(GPIOTE_BASE, 0x510 + (n) * 4)

/* GPIOTE CONFIG bits */
#define GPIOTE_MODE_DISABLED 0
#define GPIOTE_MODE_EVENT    1
#define GPIOTE_MODE_TASK     3
#define GPIOTE_POLARITY_LOTOHI  (1 << 16)
#define GPIOTE_POLARITY_HITOLO  (2 << 16)
#define GPIOTE_POLARITY_TOGGLE  (3 << 16)

/* --- SPIM (0x40003000 / 0x40004000) --- */
#define SPIM0_BASE          0x40003000
#define SPIM1_BASE          0x40004000
#define SPIM2_BASE          0x40023000

#define SPIM_TASKS_START(b)     REG(b, 0x010)
#define SPIM_TASKS_STOP(b)      REG(b, 0x014)
#define SPIM_EVENTS_STOPPED(b)  REG(b, 0x104)
#define SPIM_EVENTS_ENDRX(b)    REG(b, 0x110)
#define SPIM_EVENTS_END(b)      REG(b, 0x118)
#define SPIM_EVENTS_ENDTX(b)    REG(b, 0x120)
#define SPIM_EVENTS_STARTED(b)  REG(b, 0x14C)
#define SPIM_SHORTS(b)          REG(b, 0x200)
#define SPIM_INTENSET(b)        REG(b, 0x304)
#define SPIM_INTENCLR(b)        REG(b, 0x308)
#define SPIM_ENABLE(b)          REG(b, 0x500)
#define SPIM_PSEL_SCK(b)        REG(b, 0x508)
#define SPIM_PSEL_MOSI(b)       REG(b, 0x50C)
#define SPIM_PSEL_MISO(b)       REG(b, 0x510)
#define SPIM_FREQUENCY(b)       REG(b, 0x524)
#define SPIM_RXD_PTR(b)         REG(b, 0x534)
#define SPIM_RXD_MAXCNT(b)      REG(b, 0x538)
#define SPIM_RXD_AMOUNT(b)      REG(b, 0x53C)
#define SPIM_TXD_PTR(b)         REG(b, 0x544)
#define SPIM_TXD_MAXCNT(b)      REG(b, 0x548)
#define SPIM_TXD_AMOUNT(b)      REG(b, 0x54C)
#define SPIM_CONFIG(b)          REG(b, 0x554)
#define SPIM_ORC(b)             REG(b, 0x5C0)

/* SPIM ENABLE values */
#define SPIM_ENABLE_DISABLED 0
#define SPIM_ENABLE_ENABLED  7

/* SPIM FREQUENCY values */
#define SPIM_FREQ_125K      0x02000000
#define SPIM_FREQ_250K      0x04000000
#define SPIM_FREQ_500K      0x08000000
#define SPIM_FREQ_1M        0x10000000
#define SPIM_FREQ_2M        0x20000000
#define SPIM_FREQ_4M        0x40000000
#define SPIM_FREQ_8M        0x80000000

/* --- TWIM (0x40003000 shared / 0x40004000 shared) --- */
#define TWIM0_BASE          0x40003000
#define TWIM1_BASE          0x40004000

#define TWIM_TASKS_STARTRX(b)   REG(b, 0x000)
#define TWIM_TASKS_STARTTX(b)   REG(b, 0x008)
#define TWIM_TASKS_STOP(b)      REG(b, 0x014)
#define TWIM_TASKS_SUSPEND(b)   REG(b, 0x01C)
#define TWIM_TASKS_RESUME(b)    REG(b, 0x020)
#define TWIM_EVENTS_STOPPED(b)  REG(b, 0x104)
#define TWIM_EVENTS_ERROR(b)    REG(b, 0x124)
#define TWIM_EVENTS_SUSPENDED(b) REG(b, 0x148)
#define TWIM_EVENTS_RXSTARTED(b) REG(b, 0x14C)
#define TWIM_EVENTS_TXSTARTED(b) REG(b, 0x150)
#define TWIM_EVENTS_LASTRX(b)   REG(b, 0x15C)
#define TWIM_EVENTS_LASTTX(b)   REG(b, 0x160)
#define TWIM_SHORTS(b)          REG(b, 0x200)
#define TWIM_INTENSET(b)        REG(b, 0x304)
#define TWIM_INTENCLR(b)        REG(b, 0x308)
#define TWIM_ERRORSRC(b)        REG(b, 0x4C4)
#define TWIM_ENABLE(b)          REG(b, 0x500)
#define TWIM_PSEL_SCL(b)        REG(b, 0x508)
#define TWIM_PSEL_SDA(b)        REG(b, 0x50C)
#define TWIM_FREQUENCY(b)       REG(b, 0x524)
#define TWIM_RXD_PTR(b)         REG(b, 0x534)
#define TWIM_RXD_MAXCNT(b)      REG(b, 0x538)
#define TWIM_RXD_AMOUNT(b)      REG(b, 0x53C)
#define TWIM_TXD_PTR(b)         REG(b, 0x544)
#define TWIM_TXD_MAXCNT(b)      REG(b, 0x548)
#define TWIM_TXD_AMOUNT(b)      REG(b, 0x54C)
#define TWIM_ADDRESS(b)         REG(b, 0x588)

/* TWIM ENABLE values */
#define TWIM_ENABLE_DISABLED 0
#define TWIM_ENABLE_ENABLED  6

/* TWIM FREQUENCY values */
#define TWIM_FREQ_100K      0x01980000
#define TWIM_FREQ_250K      0x04000000
#define TWIM_FREQ_400K      0x06680000

/* --- TIMER (0x40008000 / 0x40009000 / 0x4000A000) --- */
#define TIMER0_BASE         0x40008000
#define TIMER1_BASE         0x40009000
#define TIMER2_BASE         0x4000A000
#define TIMER3_BASE         0x4001A000
#define TIMER4_BASE         0x4001B000

#define TIMER_TASKS_START(b)        REG(b, 0x000)
#define TIMER_TASKS_STOP(b)         REG(b, 0x004)
#define TIMER_TASKS_COUNT(b)        REG(b, 0x008)
#define TIMER_TASKS_CLEAR(b)        REG(b, 0x00C)
#define TIMER_TASKS_CAPTURE(b, n)   REG(b, 0x040 + (n) * 4)
#define TIMER_EVENTS_COMPARE(b, n)  REG(b, 0x140 + (n) * 4)
#define TIMER_SHORTS(b)             REG(b, 0x200)
#define TIMER_INTENSET(b)           REG(b, 0x304)
#define TIMER_INTENCLR(b)           REG(b, 0x308)
#define TIMER_MODE(b)               REG(b, 0x504)
#define TIMER_BITMODE(b)            REG(b, 0x508)
#define TIMER_PRESCALER(b)          REG(b, 0x510)
#define TIMER_CC(b, n)              REG(b, 0x540 + (n) * 4)

/* TIMER modes */
#define TIMER_MODE_TIMER    0
#define TIMER_MODE_COUNTER  1

/* TIMER bitmodes */
#define TIMER_BITMODE_16    0
#define TIMER_BITMODE_08    1
#define TIMER_BITMODE_24    2
#define TIMER_BITMODE_32    3

/* --- RTC (0x4000B000 / 0x40011000) --- */
#define RTC0_BASE           0x4000B000
#define RTC1_BASE           0x40011000
#define RTC2_BASE           0x40024000

#define RTC_TASKS_START(b)          REG(b, 0x000)
#define RTC_TASKS_STOP(b)           REG(b, 0x004)
#define RTC_TASKS_CLEAR(b)          REG(b, 0x008)
#define RTC_EVENTS_TICK(b)          REG(b, 0x100)
#define RTC_EVENTS_OVRFLW(b)       REG(b, 0x104)
#define RTC_EVENTS_COMPARE(b, n)    REG(b, 0x140 + (n) * 4)
#define RTC_SHORTS(b)               REG(b, 0x200)
#define RTC_INTENSET(b)             REG(b, 0x304)
#define RTC_INTENCLR(b)             REG(b, 0x308)
#define RTC_EVTEN(b)                REG(b, 0x340)
#define RTC_EVTENSET(b)             REG(b, 0x344)
#define RTC_EVTENCLR(b)             REG(b, 0x348)
#define RTC_COUNTER(b)              REG(b, 0x504)
#define RTC_PRESCALER(b)            REG(b, 0x508)
#define RTC_CC(b, n)                REG(b, 0x540 + (n) * 4)

/* RTC INTENSET/EVTEN bits */
#define RTC_INT_TICK        (1 << 0)
#define RTC_INT_OVRFLW      (1 << 1)
#define RTC_INT_COMPARE(n)  (1 << (16 + (n)))

/* --- SAADC (0x40007000) --- */
#define SAADC_BASE          0x40007000

#define SAADC_TASKS_START       REG(SAADC_BASE, 0x000)
#define SAADC_TASKS_SAMPLE      REG(SAADC_BASE, 0x004)
#define SAADC_TASKS_STOP        REG(SAADC_BASE, 0x008)
#define SAADC_EVENTS_STARTED    REG(SAADC_BASE, 0x100)
#define SAADC_EVENTS_END        REG(SAADC_BASE, 0x104)
#define SAADC_EVENTS_DONE       REG(SAADC_BASE, 0x108)
#define SAADC_EVENTS_RESULTDONE REG(SAADC_BASE, 0x10C)
#define SAADC_INTENSET          REG(SAADC_BASE, 0x304)
#define SAADC_INTENCLR          REG(SAADC_BASE, 0x308)
#define SAADC_ENABLE            REG(SAADC_BASE, 0x500)
#define SAADC_CH_PSELP(n)       REG(SAADC_BASE, 0x510 + (n) * 16)
#define SAADC_CH_PSELN(n)       REG(SAADC_BASE, 0x514 + (n) * 16)
#define SAADC_CH_CONFIG(n)      REG(SAADC_BASE, 0x518 + (n) * 16)
#define SAADC_RESOLUTION        REG(SAADC_BASE, 0x5F0)
#define SAADC_RESULT_PTR        REG(SAADC_BASE, 0x62C)
#define SAADC_RESULT_MAXCNT     REG(SAADC_BASE, 0x630)
#define SAADC_RESULT_AMOUNT     REG(SAADC_BASE, 0x634)

/* --- WDT (0x40010000) --- */
#define WDT_BASE            0x40010000

#define WDT_TASKS_START     REG(WDT_BASE, 0x000)
#define WDT_EVENTS_TIMEOUT  REG(WDT_BASE, 0x100)
#define WDT_INTENSET        REG(WDT_BASE, 0x304)
#define WDT_INTENCLR        REG(WDT_BASE, 0x308)
#define WDT_RUNSTATUS       REG(WDT_BASE, 0x400)
#define WDT_REQSTATUS       REG(WDT_BASE, 0x404)
#define WDT_CRV             REG(WDT_BASE, 0x504)
#define WDT_RREN            REG(WDT_BASE, 0x508)
#define WDT_CONFIG           REG(WDT_BASE, 0x50C)
#define WDT_RR(n)           REG(WDT_BASE, 0x600 + (n) * 4)

/* --- RADIO (0x40001000) --- */
#define RADIO_BASE          0x40001000
/* Radio registers defined in ble.c when needed */

/* --- NVIC / SCB (0xE000E000) --- */
#define SCS_BASE            0xE000E000

#define NVIC_ISER(n)        REG(SCS_BASE, 0x100 + (n) * 4)
#define NVIC_ICER(n)        REG(SCS_BASE, 0x180 + (n) * 4)
#define NVIC_ISPR(n)        REG(SCS_BASE, 0x200 + (n) * 4)
#define NVIC_ICPR(n)        REG(SCS_BASE, 0x280 + (n) * 4)
#define NVIC_IPR(n)         REG(SCS_BASE, 0x400 + (n) * 4)

#define SCB_CPUID           REG(SCS_BASE, 0xD00)
#define SCB_ICSR            REG(SCS_BASE, 0xD04)
#define SCB_VTOR            REG(SCS_BASE, 0xD08)
#define SCB_AIRCR           REG(SCS_BASE, 0xD0C)
#define SCB_SCR             REG(SCS_BASE, 0xD10)
#define SCB_CPACR           REG(SCS_BASE, 0xD88)

/* SCB_SCR bits */
#define SCR_SEVONPEND       (1 << 4)
#define SCR_SLEEPDEEP       (1 << 2)
#define SCR_SLEEPONEXIT     (1 << 1)

/* --- nRF52 IRQ numbers --- */
#define IRQ_POWER_CLOCK     0
#define IRQ_RADIO           1
#define IRQ_UARTE0          2
#define IRQ_SPIM0_TWIM0     3
#define IRQ_SPIM1_TWIM1     4
#define IRQ_GPIOTE          6
#define IRQ_SAADC           7
#define IRQ_TIMER0          8
#define IRQ_TIMER1          9
#define IRQ_TIMER2          10
#define IRQ_RTC0            11
#define IRQ_TEMP            12
#define IRQ_RNG             13
#define IRQ_ECB             14
#define IRQ_WDT             16
#define IRQ_RTC1            17
#define IRQ_TIMER3          26
#define IRQ_TIMER4          27

/* --- PineTime Pin Assignments --- */
#define PIN_LCD_SCK         2
#define PIN_LCD_MOSI        3
#define PIN_LCD_CS          25
#define PIN_LCD_DC          18
#define PIN_LCD_RST         26
#define PIN_LCD_BL_LO       14
#define PIN_LCD_BL_MID      22
#define PIN_LCD_BL_HI       23
#define PIN_BUTTON          13
#define PIN_CHARGE_IND      12
#define PIN_POWER_PRES      19
#define PIN_MOTOR           16
#define PIN_TWI_SDA         6
#define PIN_TWI_SCL         7
#define PIN_TOUCH_RST       10
#define PIN_TOUCH_IRQ       28
#define PIN_SPI_FLASH_CS    5
#define PIN_ACCEL_IRQ       8

/* --- Inline helpers --- */
static inline void __WFE(void) { __asm volatile("wfe"); }
static inline void __WFI(void) { __asm volatile("wfi"); }
static inline void __SEV(void) { __asm volatile("sev"); }
static inline void __DSB(void) { __asm volatile("dsb" ::: "memory"); }
static inline void __ISB(void) { __asm volatile("isb" ::: "memory"); }
static inline void __DMB(void) { __asm volatile("dmb" ::: "memory"); }
static inline void __NOP(void) { __asm volatile("nop"); }
static inline void __BKPT(uint8_t val) { __asm volatile("bkpt %0" :: "i"(val)); }

static inline void __disable_irq(void) { __asm volatile("cpsid i" ::: "memory"); }
static inline void __enable_irq(void)  { __asm volatile("cpsie i" ::: "memory"); }

static inline uint32_t __get_PRIMASK(void) {
    uint32_t r;
    __asm volatile("mrs %0, primask" : "=r"(r));
    return r;
}

/* --- NVMC (0x4001E000) --- */
#define NVMC_BASE           0x4001E000
#define NVMC_READY          REG(NVMC_BASE, 0x400)
#define NVMC_CONFIG         REG(NVMC_BASE, 0x504)
#define NVMC_ERASEPAGE      REG(NVMC_BASE, 0x508)

#endif /* NRF52_H */
