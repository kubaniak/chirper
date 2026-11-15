/* A stand-in for drivers/ssd1306.c: there is no display on a PC. */
#include "ssd1306.h"

bool ssd1306_init(void)
{
    return true;
}

void ssd1306_flush(const framebuffer_t *fb)
{
    (void)fb;
}
