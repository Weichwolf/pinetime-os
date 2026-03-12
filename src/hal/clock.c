#include "nrf52.h"

void clock_init(void) {
    /* Enable DC-DC converter (much more efficient than LDO) */
    POWER_DCDCEN = 1;

    /* Start HFCLK (crystal) */
    CLOCK_EVENTS_HFCLKSTARTED = 0;
    CLOCK_TASKS_HFCLKSTART = 1;
    while (!CLOCK_EVENTS_HFCLKSTARTED)
        ;

    /* Start LFCLK from RC oscillator */
    CLOCK_LFCLKSRC = LFCLK_SRC_RC;
    CLOCK_EVENTS_LFCLKSTARTED = 0;
    CLOCK_TASKS_LFCLKSTART = 1;
    while (!CLOCK_EVENTS_LFCLKSTARTED)
        ;
}
