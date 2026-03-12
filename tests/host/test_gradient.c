#include <assert.h>
#include <stdint.h>
#include <stdio.h>

/* Pull in gradient implementation directly */
#include "../../src/gfx/gradient.c"

static void test_lerp_endpoints(void) {
    /* t=0 → c0, t=255 → c1 */
    assert(gradient_lerp(0x0000, 0xFFFF, 0) == 0x0000);
    assert(gradient_lerp(0x0000, 0xFFFF, 255) == 0xFFFF);
    assert(gradient_lerp(0xF800, 0xF800, 128) == 0xF800);
}

static void test_lerp_midpoint(void) {
    /* Pure red to pure blue at midpoint */
    uint16_t mid = gradient_lerp(0xF800, 0x001F, 128);
    uint16_t r = (mid >> 11) & 0x1F;
    uint16_t b = mid & 0x1F;
    /* Both should be approximately half */
    assert(r >= 14 && r <= 17);
    assert(b >= 14 && b <= 17);
}

static void test_fill_v(void) {
    uint16_t buf[10 * 4]; /* 10 wide, 4 tall */
    gradient_fill_v(buf, 10, 4, 0x0000, 0xFFFF, 0, 4);
    /* First row should be darkest, last row brightest */
    assert(buf[0] != buf[30]); /* row 0 col 0 vs row 3 col 0 */
    /* Each row should be uniform */
    for (int x = 1; x < 10; x++)
        assert(buf[x] == buf[0]);
}

int main(void) {
    test_lerp_endpoints();
    test_lerp_midpoint();
    test_fill_v();
    printf("gradient: all tests passed\n");
    return 0;
}
