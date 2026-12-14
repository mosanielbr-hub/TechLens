#include "hk_ui_colors.h"

/* TechLens uses a fixed purple identity; user-selectable UI themes are disabled. */
#define TECHLENS_PURPLE 0xAABEU

uint16_t hk_ui_accent(void)
{
    return TECHLENS_PURPLE;
}

uint16_t hk_ui_accent_dim(void)
{
    return (uint16_t)((TECHLENS_PURPLE & 0xf7deU) >> 1);
}

void hk_ui_preview_color(uint8_t color)
{
    (void)color;
}
