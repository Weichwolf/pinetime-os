    .syntax unified
    .thumb
    .cpu cortex-m4

/* --- Vector Table --- */
    .section .vectors, "a"
    .align 2
    .global vectors
vectors:
    .word _stack_top            /* 0x00: Initial SP */
    .word Reset_Handler         /* 0x04: Reset */
    .word NMI_Handler           /* 0x08 */
    .word HardFault_Handler     /* 0x0C */
    .word MemManage_Handler     /* 0x10 */
    .word BusFault_Handler      /* 0x14 */
    .word UsageFault_Handler    /* 0x18 */
    .word 0                     /* 0x1C: Reserved */
    .word 0                     /* 0x20: Reserved */
    .word 0                     /* 0x24: Reserved */
    .word 0                     /* 0x28: Reserved */
    .word SVC_Handler           /* 0x2C */
    .word 0                     /* 0x30: Reserved */
    .word 0                     /* 0x34: Reserved */
    .word PendSV_Handler        /* 0x38 */
    .word SysTick_Handler       /* 0x3C */

    /* nRF52832 IRQs (0-31) */
    .word POWER_CLOCK_IRQHandler    /*  0 */
    .word RADIO_IRQHandler          /*  1 */
    .word UARTE0_IRQHandler         /*  2 */
    .word SPIM0_TWIM0_IRQHandler    /*  3 */
    .word SPIM1_TWIM1_IRQHandler    /*  4 */
    .word 0                         /*  5 */
    .word GPIOTE_IRQHandler         /*  6 */
    .word SAADC_IRQHandler          /*  7 */
    .word TIMER0_IRQHandler         /*  8 */
    .word TIMER1_IRQHandler         /*  9 */
    .word TIMER2_IRQHandler         /* 10 */
    .word RTC0_IRQHandler           /* 11 */
    .word TEMP_IRQHandler           /* 12 */
    .word RNG_IRQHandler            /* 13 */
    .word ECB_IRQHandler            /* 14 */
    .word 0                         /* 15 */
    .word WDT_IRQHandler            /* 16 */
    .word RTC1_IRQHandler           /* 17 */
    .word 0                         /* 18 */
    .word 0                         /* 19 */
    .word 0                         /* 20 */
    .word 0                         /* 21 */
    .word SWI0_IRQHandler           /* 22 */
    .word SWI1_IRQHandler           /* 23 */
    .word SWI2_IRQHandler           /* 24 */
    .word SWI3_IRQHandler           /* 25 */
    .word TIMER3_IRQHandler         /* 26 */
    .word TIMER4_IRQHandler         /* 27 */
    .word 0                         /* 28 */
    .word 0                         /* 29 */
    .word 0                         /* 30 */
    .word 0                         /* 31 */

/* --- Reset Handler --- */
    .text
    .thumb_func
    .global Reset_Handler
Reset_Handler:
    /* Set VTOR to our vector table (required when MCUboot loads us at 0x8020) */
    ldr r0, =vectors
    ldr r1, =0xE000ED08       /* SCB->VTOR */
    str r0, [r1]
    dsb
    isb

    /* Enable FPU (CP10 + CP11 full access) */
    ldr r0, =0xE000ED88
    ldr r1, [r0]
    orr r1, r1, #(0xF << 20)
    str r1, [r0]
    dsb
    isb

    /* Zero BSS */
    ldr r0, =_bss_start
    ldr r1, =_bss_end
    movs r2, #0
.bss_loop:
    cmp r0, r1
    bge .bss_done
    str r2, [r0], #4
    b .bss_loop
.bss_done:

    /* Copy .data from Flash to SRAM */
    ldr r0, =_data_load
    ldr r1, =_data_start
    ldr r2, =_data_end
.data_loop:
    cmp r1, r2
    bge .data_done
    ldr r3, [r0], #4
    str r3, [r1], #4
    b .data_loop
.data_done:

    /* Jump to main */
    bl main

    /* Halt if main returns */
.halt:
    wfe
    b .halt

/* --- Default Handlers (weak, infinite loop) --- */
    .thumb_func
    .weak NMI_Handler
NMI_Handler:
    b .

    .thumb_func
    .weak HardFault_Handler
HardFault_Handler:
    b .

    .thumb_func
    .weak MemManage_Handler
MemManage_Handler:
    b .

    .thumb_func
    .weak BusFault_Handler
BusFault_Handler:
    b .

    .thumb_func
    .weak UsageFault_Handler
UsageFault_Handler:
    b .

    .thumb_func
    .weak SVC_Handler
SVC_Handler:
    b .

    .thumb_func
    .weak PendSV_Handler
PendSV_Handler:
    b .

    .thumb_func
    .weak SysTick_Handler
SysTick_Handler:
    b .

    /* IRQ handlers — all weak, default to infinite loop */
    .macro def_irq name
    .thumb_func
    .weak \name
\name:
    b .
    .endm

    def_irq POWER_CLOCK_IRQHandler
    def_irq RADIO_IRQHandler
    def_irq UARTE0_IRQHandler
    def_irq SPIM0_TWIM0_IRQHandler
    def_irq SPIM1_TWIM1_IRQHandler
    def_irq GPIOTE_IRQHandler
    def_irq SAADC_IRQHandler
    def_irq TIMER0_IRQHandler
    def_irq TIMER1_IRQHandler
    def_irq TIMER2_IRQHandler
    def_irq RTC0_IRQHandler
    def_irq TEMP_IRQHandler
    def_irq RNG_IRQHandler
    def_irq ECB_IRQHandler
    def_irq WDT_IRQHandler
    def_irq RTC1_IRQHandler
    def_irq SWI0_IRQHandler
    def_irq SWI1_IRQHandler
    def_irq SWI2_IRQHandler
    def_irq SWI3_IRQHandler
    def_irq TIMER3_IRQHandler
    def_irq TIMER4_IRQHandler

    .pool
