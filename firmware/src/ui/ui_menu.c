#include "hk_ui.h"
#include "menu_icons.h"

#include <stdio.h>
#include <string.h>

#include "../core/hk_app.h"
#include "../core/hk_app_registry.h"

#include "../config/display_config.h"
#include "../config/menu_layout.h"
#include "../ui/display_binding.h"

static uint8_t s_topbar_sd_mounted;

#define MENU_TITLE_LEFT (HK_DISPLAY_REQUIRED_WIDTH >= 320U ? 30U : 4U)
#define MENU_TITLE_RIGHT (HK_DISPLAY_REQUIRED_WIDTH >= 320U ? 24U : 4U)
#define MENU_TITLE_WIDTH (HK_DISPLAY_REQUIRED_WIDTH - MENU_TITLE_LEFT - MENU_TITLE_RIGHT)

static void menu_fit_text(const char *source, char *destination, size_t capacity,
                          uint16_t max_pixels)
{
    size_t max_chars = max_pixels / HACKYLENS_FONT_W;
    size_t length = source ? strlen(source) : 0U;

    if(capacity == 0U)
        return;
    if(max_chars >= capacity)
        max_chars = capacity - 1U;
    if(length <= max_chars)
    {
        memcpy(destination, source ? source : "", length + 1U);
        return;
    }

    if(max_chars <= 3U)
    {
        memset(destination, '.', max_chars);
        destination[max_chars] = '\\0';
        return;
    }

    size_t retained = max_chars - 3U;
    memcpy(destination, source, retained);
    memcpy(destination + retained, "...", 3U);
    destination[max_chars] = '\\0';
}

static void menu_draw_clipped_title(const char *title)
{
    char label[40];
    menu_fit_text(title, label, sizeof(label), MENU_TITLE_WIDTH);
    const uint16_t text_width = (uint16_t)(strlen(label) * HACKYLENS_FONT_W);
    const uint16_t x = MENU_TITLE_LEFT + (MENU_TITLE_WIDTH - text_width) / 2U;
    hk_ui_display_draw_text_clipped_at(x, 3U, text_width, label,
                                       hk_ui_accent(), COLOR_BLACK);
}

static void menu_draw_techlens_brand(void)
{
#if HK_DISPLAY_REQUIRED_WIDTH >= 320
    hk_ui_display_fill_rect(5U, 5U, 18U, 18U, hk_ui_accent());
    hk_ui_display_fill_rect(8U, 8U, 12U, 3U, COLOR_BLACK);
    hk_ui_display_fill_rect(12U, 8U, 4U, 11U, COLOR_BLACK);
    hk_ui_display_fill_rect(12U, 16U, 8U, 3U, COLOR_BLACK);
#endif
}

void topbar_set_sd_mounted(uint8_t mounted)
{
    s_topbar_sd_mounted = mounted ? 1 : 0;
}

uint8_t topbar_sd_mounted(void)
{
    return s_topbar_sd_mounted;
}

void topbar_draw_sd_status(void)
{
    uint16_t x = HK_DISPLAY_REQUIRED_WIDTH - 23;
    uint16_t y = 7;

    if(!s_topbar_sd_mounted)
        return;

    hk_ui_display_fill_rect(x + 2, y, 10, 2, hk_ui_accent());
    hk_ui_display_fill_rect(x + 12, y + 2, 2, 10, hk_ui_accent());
    hk_ui_display_fill_rect(x, y + 3, 2, 11, hk_ui_accent());
    hk_ui_display_fill_rect(x + 2, y + 12, 12, 2, hk_ui_accent());
    hk_ui_display_fill_rect(x + 9, y, 2, 5, hk_ui_accent());
    hk_ui_display_fill_rect(x + 11, y + 4, 3, 2, hk_ui_accent());
    for(uint8_t i = 0; i < 4; i++)
        hk_ui_display_fill_rect(x + 3 + i * 3, y + 9, 2, 3, hk_ui_accent());
}

void menu_draw_chrome(const char *title)
{
    hk_ui_display_fill_rect(0, 0, HK_DISPLAY_REQUIRED_WIDTH, HK_DISPLAY_REQUIRED_HEIGHT, COLOR_BLACK);
    hk_ui_display_draw_rect(0, 0, HK_DISPLAY_REQUIRED_WIDTH, HK_DISPLAY_REQUIRED_HEIGHT, MENU_LINE, hk_ui_accent());
    hk_ui_display_fill_rect(0, MENU_BAR_H - MENU_LINE, HK_DISPLAY_REQUIRED_WIDTH, MENU_LINE, hk_ui_accent());
    menu_draw_techlens_brand();
    menu_draw_clipped_title(title);
    topbar_draw_sd_status();
}

void menu_draw_title(const char *title)
{
    /* Clear the complete title slot, not only the old text's estimated bounds.
     * This prevents the first glyph of a previous app title remaining visible. */
    hk_ui_display_fill_rect(MENU_TITLE_LEFT, 2U, MENU_TITLE_WIDTH,
                            MENU_BAR_H - 4U - MENU_LINE, COLOR_BLACK);
    menu_draw_clipped_title(title);
}

static void menu_draw_tile(uint8_t index, uint8_t selected, uint16_t *x, uint16_t *y)
{
    const uint8_t col = (uint8_t)(index % MENU_GRID_COLS);
    const uint8_t row = (uint8_t)(index / MENU_GRID_COLS);
    *x = MENU_TILE_X0 + col * (MENU_TILE_W + MENU_TILE_GAP_X);
    *y = MENU_TILE_Y0 + row * (MENU_TILE_H + MENU_TILE_GAP_Y);

    const uint16_t background = selected ? hk_ui_accent() : COLOR_BLACK;
    const uint16_t border = selected ? COLOR_WHITE : hk_ui_accent_dim();
    hk_ui_display_fill_rect(*x, *y, MENU_TILE_W, MENU_TILE_H, background);
    hk_ui_display_draw_rect(*x, *y, MENU_TILE_W, MENU_TILE_H, 2U, border);
}

static void menu_draw_label(uint16_t x, uint16_t y, const char *name,
                            uint16_t foreground, uint16_t background)
{
    const uint16_t max_width = MENU_TILE_W - 10U;
    char label[32];
    menu_fit_text(name, label, sizeof(label), max_width);
    const uint16_t width = (uint16_t)(strlen(label) * HACKYLENS_FONT_W);
    const uint16_t text_x = x + (MENU_TILE_W - width) / 2U;
    hk_ui_display_draw_text_clipped_at(text_x, y + MENU_TILE_LABEL_Y_OFFSET,
                                       width, label, foreground, background);
}

void menu_draw_item_at(uint8_t index, const hk_app_t *app, uint8_t selected)
{
    uint16_t x, y;
    const uint16_t foreground = selected ? COLOR_BLACK : hk_ui_accent();
    const uint16_t background = selected ? hk_ui_accent() : COLOR_BLACK;
    menu_draw_tile(index, selected, &x, &y);

    const uint16_t icon_x = x + MENU_ICON_X_OFFSET;
    const uint16_t icon_y = y + MENU_ICON_Y_OFFSET;
    if(app && app->draw_icon)
        app->draw_icon(icon_x, icon_y, foreground, background);

    if(app && app->title)
        menu_draw_label(x, y, app->title,
                        selected ? COLOR_BLACK : COLOR_WHITE, background);
    else if(app)
        menu_draw_label(x, y, app->id, foreground, background);
}

void menu_draw_shortcut_at(uint8_t index, const char *name, uint8_t selected)
{
    uint16_t x, y;
    const uint16_t foreground = selected ? COLOR_BLACK : hk_ui_accent();
    const uint16_t background = selected ? hk_ui_accent() : COLOR_BLACK;
    menu_draw_tile(index, selected, &x, &y);
    menu_draw_label(x, y, name, foreground, background);
}

void menu_draw_page(uint8_t page, uint8_t pages)
{
    const char *hint = "ESQ/DIR: NAVEGAR   OK: ABRIR";
    hk_ui_display_fill_rect(0U, MENU_FOOTER_Y - 2U,
                            HK_DISPLAY_REQUIRED_WIDTH, HACKYLENS_FONT_H + 4U,
                            COLOR_BLACK);
    hk_ui_display_draw_text_centered(MENU_FOOTER_Y, hint,
                                     hk_ui_accent(), COLOR_BLACK);
    if(pages <= 1U)
        return;

    const uint16_t dots_width = (uint16_t)(pages * 10U);
    const uint16_t start_x = (HK_DISPLAY_REQUIRED_WIDTH - dots_width) / 2U;
    for(uint8_t index = 0U; index < pages; index++)
    {
        const uint16_t x = start_x + index * 10U;
        hk_ui_display_draw_rect(x, MENU_PAGE_DOT_Y, 6U, 3U, 1U, hk_ui_accent());
        if(index == page)
            hk_ui_display_fill_rect(x, MENU_PAGE_DOT_Y, 6U, 3U, hk_ui_accent());
    }
}

void buttons_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_buttons);
}

void pong_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_pong);
}

void sky_glide_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    (void)bg;
    hk_ui_display_fill_rect(x + 14U, y + 19U, 5U, 4U, color);
    hk_ui_display_fill_rect(x + 19U, y + 22U, 8U, 4U, color);
    hk_ui_display_fill_rect(x + 17U, y + 25U, 29U, 4U, color);
    hk_ui_display_fill_rect(x + 23U, y + 29U, 17U, 4U, color);
    hk_ui_display_fill_rect(x + 30U, y + 33U, 6U, 4U, color);
}

void terminal_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_terminal);
}

void settings_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_settings);
}

void sleep_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    (void)bg;
    hk_ui_display_draw_rect(x + 20, y + 10, 20, 30, 2, color);
    hk_ui_display_fill_rect(x + 28, y + 6, 4, 14, color);
    hk_ui_display_fill_rect(x + 22, y + 44, 16, 2, color);
    hk_ui_display_fill_rect(x + 18, y + 49, 24, 2, color);
}

void power_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_power);
}

void files_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_files);
}

void recorder_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_ui_display_draw_rect(x + 24U, y + 10U, 12U, 24U, 2U, color);
    hk_ui_display_draw_rect(x + 18U, y + 25U, 24U, 16U, 2U, color);
    hk_ui_display_fill_rect(x + 18U, y + 25U, 24U, 2U, bg);
    hk_ui_display_fill_rect(x + 29U, y + 40U, 2U, 10U, color);
    hk_ui_display_fill_rect(x + 22U, y + 49U, 16U, 2U, color);
}

void accelerometer_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_accelerometer);
}

void qr_camera_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_qr_camera);
}
