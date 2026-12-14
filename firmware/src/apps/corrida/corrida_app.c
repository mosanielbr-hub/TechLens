#include <stdio.h>
#include <string.h>

#include <hackylens/app.h>
#include <hackylens/app/runtime.h>
#include <hackylens/capability/external_link.h>
#include <hackylens/capability/input.h>
#include <hackylens/capability/time.h>

#include "../../controllers/camera_runtime_controller.h"
#include "../../config/camera_layout.h"
#include "../../services/camera_session.h"
#include "../../services/vision_result_service.h"
#include "../../ui/menu_icons.h"
#include "../../ui/hk_font.h"
#include "corrida_core.h"

typedef struct
{
    const hk_input_t *input;
    const hk_time_t *time;
    hk_external_link_t *link;
    hk_external_link_op_t tx_operation;
    uint8_t tx_buffer[10U + 10U + VISION_RESULT_MAX_ITEMS * 16U];
    uint8_t rx_buffer[16];
    uint8_t rx_packet[10];
    uint8_t rx_used;
    uint8_t tx_pending;
    corrida_result_t result;
    uint32_t frames;
    uint32_t link_errors;
    uint32_t uart_rx_bytes;
    uint32_t uart_requests;
    uint32_t uart_tx_bytes;
    uint32_t uart_tx_frames;
    uint16_t tx_sequence;
} corrida_state_t;

/* Manifests currently reserve 1 KiB for every v2 app. The runtime rejects an
 * entry whose backing slot is smaller than that declared state limit, even
 * when this app's current struct itself is smaller. */
static _Alignas(HK_APP_STATE_ALIGNMENT) uint8_t s_storage[1024];
_Static_assert(sizeof(corrida_state_t) <= sizeof(s_storage), "Corrida state slot is too small");
static corrida_state_t *s_active;

static uint16_t read_u16(const uint8_t *data)
{
    return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

static void put_u16(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *data, uint32_t value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
    data[2] = (uint8_t)(value >> 16);
    data[3] = (uint8_t)(value >> 24);
}

static uint16_t crc16(const uint8_t *data, uint16_t size)
{
    uint16_t crc = 0xffffU;
    for(uint16_t i = 0U; i < size; i++)
    {
        crc ^= (uint16_t)data[i] << 8;
        for(uint8_t bit = 0U; bit < 8U; bit++)
            crc = (crc & 0x8000U) ?
                  (uint16_t)((crc << 1) ^ 0x1021U) : (uint16_t)(crc << 1);
    }
    return crc;
}

static void poll_transmit(corrida_state_t *state)
{
    hk_external_link_op_progress_t progress = {
        sizeof(progress), HK_EXTERNAL_LINK_OP_PROGRESS_VERSION, 0U, 0U, 0U, 0U,
        HK_OK, 0U,
    };
    hk_result_t result;
    if(!state->tx_pending)
        return;
    result = hk_external_link_poll(state->link, &state->tx_operation, &progress);
    if(result == HK_PENDING)
        return;
    state->tx_pending = 0U;
    if(result != HK_OK)
        state->link_errors++;
}

static void send_results(corrida_state_t *state, uint16_t request_sequence,
                         uint64_t now_us)
{
    vision_result_snapshot_t snapshot;
    hk_deadline_t deadline;
    hk_buffer_view_t tx;
    uint16_t payload_size, packet_size, crc;
    uint8_t *payload = state->tx_buffer + 8U;

    if(state->tx_pending || !state->link)
        return;
    hk_vision_read(&snapshot);
    if(snapshot.source != VISION_SOURCE_CORRIDA ||
       snapshot.count > VISION_RESULT_MAX_ITEMS)
    {
        snapshot.frame_id = 0U;
        snapshot.source = VISION_SOURCE_CORRIDA;
        snapshot.count = 0U;
        snapshot.width = snapshot.height = 0U;
    }
    put_u32(payload, snapshot.frame_id);
    payload[4] = snapshot.source;
    payload[5] = snapshot.count;
    put_u16(payload + 6U, snapshot.width);
    put_u16(payload + 8U, snapshot.height);
    for(uint8_t i = 0U; i < snapshot.count; i++)
    {
        const vision_result_item_t *item = &snapshot.items[i];
        uint8_t *encoded = payload + 10U + (uint16_t)i * 16U;
        encoded[0] = item->kind;
        encoded[1] = item->flags;
        put_u16(encoded + 2U, item->id);
        put_u16(encoded + 4U, item->x0);
        put_u16(encoded + 6U, item->y0);
        put_u16(encoded + 8U, item->x1);
        put_u16(encoded + 10U, item->y1);
        put_u16(encoded + 12U, item->confidence);
        put_u16(encoded + 14U, item->reserved);
    }
    payload_size = (uint16_t)(10U + (uint16_t)snapshot.count * 16U);
    state->tx_buffer[0] = 'H';
    state->tx_buffer[1] = 'K';
    state->tx_buffer[2] = 1U;
    state->tx_buffer[3] = 0x82U;
    put_u16(state->tx_buffer + 4U, request_sequence);
    put_u16(state->tx_buffer + 6U, payload_size);
    packet_size = (uint16_t)(10U + payload_size);
    crc = crc16(state->tx_buffer + 2U, (uint16_t)(6U + payload_size));
    put_u16(state->tx_buffer + 8U + payload_size, crc);

    if(hk_time_deadline_after_us(state->time, 200000U, &deadline) != HK_OK ||
       deadline.at_us <= now_us)
    {
        state->link_errors++;
        return;
    }
    tx = (hk_buffer_view_t){
        state->tx_buffer, packet_size, 0U, HK_BUFFER_ACCESS_READABLE,
    };
    hk_result_t result = hk_external_link_uart_write_begin(
        state->link, &tx, deadline, NULL, &state->tx_operation);
    if(result == HK_PENDING)
    {
        state->tx_pending = 1U;
        state->uart_tx_frames++;
        state->uart_tx_bytes += packet_size;
    }
    else if(result != HK_OK)
        state->link_errors++;
}

static void push_latest_results(corrida_state_t *state)
{
    uint64_t now_us;
    if(hk_time_now_us(state->time, &now_us) != HK_OK)
    {
        state->link_errors++;
        return;
    }
    send_results(state, state->tx_sequence++, now_us);
}

static void accept_request_byte(corrida_state_t *state, uint8_t value,
                                uint64_t now_us)
{
    if(state->rx_used == 0U)
    {
        if(value == 'H') state->rx_packet[state->rx_used++] = value;
        return;
    }
    if(state->rx_used == 1U && value != 'K')
    {
        state->rx_used = value == 'H' ? 1U : 0U;
        if(state->rx_used) state->rx_packet[0] = value;
        return;
    }
    state->rx_packet[state->rx_used++] = value;
    if(state->rx_used < 10U)
        return;

    uint8_t *request = state->rx_packet;
    const uint16_t expected_crc = read_u16(request + 8U);
    const uint16_t actual_crc = crc16(request + 2U, 6U);
    if(request[2] == 1U && request[3] == 2U &&
       read_u16(request + 6U) == 0U && expected_crc == actual_crc)
    {
        state->uart_requests++;
        send_results(state, read_u16(request + 4U), now_us);
    }
    else
        state->link_errors++;
    state->rx_used = 0U;
}

static void service_uart(corrida_state_t *state, uint64_t now_us)
{
    poll_transmit(state);
    for(uint8_t step = 0U; step < 4U; step++)
    {
        hk_buffer_view_t rx = {
            state->rx_buffer, sizeof(state->rx_buffer), 0U,
            HK_BUFFER_ACCESS_WRITABLE,
        };
        uint32_t received = 0U;
        if(hk_external_link_uart_read(state->link, &rx, &received) != HK_OK)
        {
            state->rx_used = 0U;
            state->link_errors++;
            return;
        }
        state->uart_rx_bytes += received;
        for(uint32_t i = 0U; i < received; i++)
            accept_request_byte(state, state->rx_buffer[i], now_us);
        if(received < sizeof(state->rx_buffer))
            break;
    }
}

static uint16_t blend_purple(uint16_t pixel)
{
    const uint16_t red = (uint16_t)(((((pixel >> 11) & 31U) * 3U) + 21U * 1U) / 4U);
    const uint16_t green = (uint16_t)(((((pixel >> 5) & 63U) * 3U) + 21U * 1U) / 4U);
    const uint16_t blue = (uint16_t)((((pixel & 31U) * 3U) + 30U) / 4U);
    return (uint16_t)((red << 11) | (green << 5) | blue);
}

static void shade_source_row(camera_view_present_t *present,
                             const camera_view_frame_t *frame,
                             uint16_t y, uint16_t left, uint16_t right)
{
    camera_view_rect_t source, mapped;
    if(right <= left + 1U)
        return;
    source = (camera_view_rect_t){(int16_t)(left + 1U), (int16_t)y,
                                  (int16_t)(right - left - 1U), 1};
    if(!camera_view_map_rect(frame, &source, &mapped))
        return;
    for(int16_t row = mapped.y; row < mapped.y + mapped.h; row++)
    {
        uint8_t *dst = present->rgb565_be + (uint32_t)row * present->stride_bytes +
                       (uint32_t)mapped.x * 2U;
        for(int16_t column = 0; column < mapped.w; column++, dst += 2U)
        {
            const uint16_t pixel = (uint16_t)((uint16_t)dst[0] << 8) | dst[1];
            const uint16_t mixed = blend_purple(pixel);
            dst[0] = (uint8_t)(mixed >> 8);
            dst[1] = (uint8_t)mixed;
        }
    }
}

static uint8_t map_point(const camera_view_frame_t *frame, uint16_t x,
                         uint16_t y, int16_t *mapped_x, int16_t *mapped_y)
{
    const camera_view_rect_t source = {(int16_t)x, (int16_t)y, 1, 1};
    camera_view_rect_t mapped;
    if(!camera_view_map_rect(frame, &source, &mapped))
        return 0U;
    *mapped_x = mapped.x;
    *mapped_y = mapped.y;
    return 1U;
}

static void plot_point(camera_view_present_t *present, int16_t x, int16_t y,
                       uint16_t color)
{
    for(int16_t dy = 0; dy < 2; dy++)
        for(int16_t dx = 0; dx < 2; dx++)
        {
            const int16_t px = x + dx, py = y + dy;
            if(px < 0 || py < 0 || px >= present->width || py >= present->height)
                continue;
            uint8_t *dst = present->rgb565_be + (uint32_t)py * present->stride_bytes +
                           (uint32_t)px * 2U;
            dst[0] = (uint8_t)(color >> 8);
            dst[1] = (uint8_t)color;
        }
}

static void draw_line(camera_view_present_t *present, int16_t x0, int16_t y0,
                      int16_t x1, int16_t y1, uint16_t color)
{
    const int16_t dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    const int16_t sx = x0 < x1 ? 1 : -1;
    const int16_t dy = (int16_t)-(y1 >= y0 ? y1 - y0 : y0 - y1);
    const int16_t sy = y0 < y1 ? 1 : -1;
    int16_t error = (int16_t)(dx + dy);
    for(;;)
    {
        plot_point(present, x0, y0, color);
        if(x0 == x1 && y0 == y1)
            break;
        const int16_t twice = (int16_t)(2 * error);
        if(twice >= dy) { error += dy; x0 += sx; }
        if(twice <= dx) { error += dx; y0 += sy; }
    }
}

static void draw_edge(camera_view_present_t *present,
                      const camera_view_frame_t *frame,
                      const uint16_t x[CORRIDA_SAMPLE_ROWS], uint16_t mask,
                      const uint16_t y[CORRIDA_SAMPLE_ROWS], uint16_t color)
{
    int16_t previous_x = 0, previous_y = 0;
    int8_t previous_row = -1;
    for(uint8_t row = 0U; row < CORRIDA_SAMPLE_ROWS; row++)
    {
        int16_t current_x, current_y;
        if(!(mask & (uint16_t)(1U << row)) ||
           !map_point(frame, x[row], y[row], &current_x, &current_y))
            continue;
        if(previous_row >= 0 && row - (uint8_t)previous_row <= 2U)
            draw_line(present, previous_x, previous_y, current_x, current_y, color);
        plot_point(present, current_x, current_y, color);
        previous_x = current_x;
        previous_y = current_y;
        previous_row = (int8_t)row;
    }
}

static void corrida_hud_fill(camera_view_present_t *present,
                              uint16_t x, uint16_t y,
                              uint16_t width, uint16_t height,
                              uint16_t color)
{
    if(!present || !present->rgb565_be || x >= present->width || y >= present->height)
        return;
    if(x + width > present->width) width = present->width - x;
    if(y + height > present->height) height = present->height - y;
    for(uint16_t row = 0U; row < height; row++)
    {
        uint8_t *dst = present->rgb565_be +
            (uint32_t)(y + row) * present->stride_bytes + (uint32_t)x * 2U;
        for(uint16_t column = 0U; column < width; column++)
        {
            dst[column * 2U] = (uint8_t)(color >> 8);
            dst[column * 2U + 1U] = (uint8_t)color;
        }
    }
}

static void corrida_hud_frame(camera_view_present_t *present,
                              uint16_t x, uint16_t y,
                              uint16_t width, uint16_t height,
                              uint16_t color)
{
    corrida_hud_fill(present, x, y, width, 2U, color);
    corrida_hud_fill(present, x, y + height - 2U, width, 2U, color);
    corrida_hud_fill(present, x, y, 2U, height, color);
    corrida_hud_fill(present, x + width - 2U, y, 2U, height, color);
}

/*
 * Compact 7x12 telemetry font: the native LCD glyph is 14x24, so each
 * output pixel samples a 2x2 source block. This keeps the live camera view
 * visible and places all race values directly below the FPS badge.
 */
static void corrida_draw_small_text(camera_view_present_t *present,
                                    uint16_t x, uint16_t y,
                                    const char *text,
                                    uint16_t foreground)
{
    if(!present || !present->rgb565_be || !text)
        return;

    while(*text && x + 7U <= present->width)
    {
        const uint8_t *glyph = hk_font_glyph((uint8_t)*text++);
        for(uint8_t row = 0U; row < 12U; row++)
        {
            uint8_t *dst = present->rgb565_be +
                (uint32_t)(y + row) * present->stride_bytes + (uint32_t)x * 2U;
            for(uint8_t column = 0U; column < 7U; column++)
            {
                const uint8_t source_x = (uint8_t)(column * 2U);
                const uint8_t source_y = (uint8_t)(row * 2U);
                const uint8_t mask = (uint8_t)(0x80U >> (source_x & 7U));
                const uint8_t *source = glyph +
                    source_y * HACKYLENS_FONT_ROW_BYTES + source_x / 8U;
                if((*source & mask) != 0U)
                {
                    dst[column * 2U] = (uint8_t)(foreground >> 8);
                    dst[column * 2U + 1U] = (uint8_t)foreground;
                }
            }
        }
        x = (uint16_t)(x + 7U);
    }
}

static void draw_corrida_hud(camera_view_present_t *present,
                             const corrida_result_t *result)
{
    char left[3][12];
    char right[3][12];
    const uint16_t accent = 0xAABEU;
    const uint16_t light = 0xC41FU;
    const uint16_t panel = 0x0000U;
    int16_t curvature = result->curvature_px;
    unsigned confidence = result->confidence / 10U;

    if(curvature > 999) curvature = 999;
    if(curvature < -99) curvature = -99;
    if(confidence > 100U) confidence = 100U;

    (void)snprintf(left[0], sizeof(left[0]), "ESQ %03u", result->left_x);
    (void)snprintf(left[1], sizeof(left[1]), "TRC %03u", result->dash_x);
    (void)snprintf(left[2], sizeof(left[2]), "DIR %03u", result->right_x);
    (void)snprintf(right[0], sizeof(right[0]), "CTR %03u", result->center_x);
    (void)snprintf(right[1], sizeof(right[1]), "CUR %+d", (int)curvature);
    (void)snprintf(right[2], sizeof(right[2]), "Q %u%%", confidence);

    /* Small telemetry card directly below the FPS overlay (x=2, y=2). */
    corrida_hud_fill(present, 2U, 31U, 112U, 47U, panel);
    corrida_hud_fill(present, 2U, 31U, 112U, 1U, accent);
    corrida_hud_fill(present, 2U, 31U, 1U, 47U, accent);
    corrida_hud_fill(present, 113U, 31U, 1U, 47U, accent);
    corrida_hud_fill(present, 2U, 77U, 112U, 1U, accent);
    corrida_hud_fill(present, 57U, 33U, 1U, 43U, 0x630CU);

    for(uint8_t row = 0U; row < 3U; row++)
    {
        const uint16_t y = (uint16_t)(34U + row * 14U);
        corrida_draw_small_text(present, 6U, y, left[row], accent);
        corrida_draw_small_text(present, 62U, y, right[row], light);
    }
}

static void draw_overlay(camera_view_present_t *present, uint16_t width,
                         uint16_t height, uint32_t sequence, void *context)
{
    corrida_state_t *state = context;
    const corrida_result_t *result = &state->result;
    const camera_view_frame_t frame = {
        .width = width, .height = height, .rotate = CAMERA_PREVIEW_ROTATE,
        .fit = CAMERA_PREVIEW_FIT,
    };
    int8_t previous_pair = -1;
    uint8_t paired_rows = 0U;
    char status[32];
    (void)sequence;

    for(uint8_t row = 0U; row < CORRIDA_SAMPLE_ROWS; row++)
    {
        if(!(result->pair_mask & (uint16_t)(1U << row)))
            continue;
        paired_rows++;
        if(previous_pair >= 0 && row - (uint8_t)previous_pair <= 2U)
        {
            const uint8_t first = (uint8_t)previous_pair;
            const uint16_t y0 = result->sample_y[first];
            const uint16_t y1 = result->sample_y[row];
            const uint16_t span = y1 - y0;
            for(uint16_t y = y0; y <= y1; y++)
            {
                const int32_t offset = (int32_t)(y - y0);
                const int32_t left = result->left_rows[first] +
                    ((int32_t)result->left_rows[row] - result->left_rows[first]) * offset / span;
                const int32_t right = result->right_rows[first] +
                    ((int32_t)result->right_rows[row] - result->right_rows[first]) * offset / span;
                if(left >= 0 && right > left && right <= width)
                    shade_source_row(present, &frame, y, (uint16_t)left,
                                     (uint16_t)right);
            }
        }
        previous_pair = (int8_t)row;
    }

    draw_edge(present, &frame, result->left_rows, result->left_mask,
              result->sample_y, 0xAABEU); /* roxo TechLens: borda esquerda */
    draw_edge(present, &frame, result->right_rows, result->right_mask,
              result->sample_y, 0xC41FU); /* roxo claro: borda direita */
    draw_edge(present, &frame, result->center_rows, result->pair_mask,
              result->sample_y, 0xFFFFU); /* branco: trajetória central */

    if(result->line_state == CORRIDA_LINES_FULL)
        snprintf(status, sizeof(status), "L%u R%u C%u K%d",
                 result->left_x, result->right_x, result->center_x,
                 result->curvature_px);
    else if(result->line_state == CORRIDA_LINES_LEFT_CENTER)
        snprintf(status, sizeof(status), "ESQ+CENTRO: CORRIGIR DIREITA");
    else if(result->line_state == CORRIDA_LINES_CENTER_RIGHT)
        snprintf(status, sizeof(status), "CENTRO+DIR: CORRIGIR ESQUERDA");
    else if(result->line_state == CORRIDA_LINES_EDGES)
        snprintf(status, sizeof(status), "BORDAS; TRACEJADA AUSENTE");
    else if(result->line_state == CORRIDA_LINES_LEFT_ONLY)
        snprintf(status, sizeof(status), "SO ESQUERDA: CORRIGIR DIREITA");
    else if(result->line_state == CORRIDA_LINES_RIGHT_ONLY)
        snprintf(status, sizeof(status), "SO DIREITA: CORRIGIR ESQUERDA");
    else
        snprintf(status, sizeof(status), "LINHAS %u/5", paired_rows);
    /* The FPS overlay remains at the top; telemetry is grouped in a compact
     * bottom HUD so the camera view and line-detection overlay stay visible. */
    (void)status;
    draw_corrida_hud(present, result);
}

static void process_frame(const volatile uint16_t *pixels, uint16_t width,
                          uint16_t height, uint32_t sequence, void *context)
{
    corrida_state_t *state = context;
    vision_result_item_t items[VISION_RESULT_MAX_ITEMS] = {{0}};
    uint8_t count = 0U;
    (void)sequence;
    state->result = corrida_detect(pixels, width, height);
    state->frames++;
    if(!state->result.valid)
    {
        vision_result_publish(VISION_SOURCE_CORRIDA, width, height, NULL, 0U);
        push_latest_results(state);
        return;
    }
    if(state->result.left_mask)
        items[count++] = (vision_result_item_t){
            .kind = VISION_ITEM_BLOCK, .id = 1U,
            .x0 = state->result.left_x, .y0 = (uint16_t)(height * 89U / 100U),
            .x1 = state->result.left_x, .y1 = (uint16_t)(height * 25U / 100U),
            .confidence = state->result.confidence,
        };
    if(state->result.right_mask)
        items[count++] = (vision_result_item_t){
            .kind = VISION_ITEM_BLOCK, .id = 2U,
            .x0 = state->result.right_x, .y0 = (uint16_t)(height * 89U / 100U),
            .x1 = state->result.right_x, .y1 = (uint16_t)(height * 25U / 100U),
            .confidence = state->result.confidence,
        };
    if(state->result.dash_mask)
        items[count++] = (vision_result_item_t){
            .kind = VISION_ITEM_BLOCK, .id = 3U,
            .x0 = state->result.dash_x,
            .y0 = (uint16_t)(height * 89U / 100U),
            .x1 = state->result.dash_x,
            .y1 = (uint16_t)(height * 25U / 100U),
            .confidence = state->result.confidence,
        };
    items[count++] = (vision_result_item_t){
        .kind = VISION_ITEM_BLOCK, .id = 4U, .flags = state->result.line_state,
        .x0 = state->result.center_x,
        .reserved = (uint16_t)state->result.curvature_px,
        .confidence = state->result.confidence,
    };
    for(uint8_t point = 0U; point < 4U; point++)
    {
        if(!(state->result.trajectory_valid_mask & (1U << point)))
            continue;
        const uint8_t sample_row = (uint8_t)(1U + point * 2U);
        const uint16_t y = (uint16_t)(height * (25U + sample_row * 8U) / 100U);
        items[count++] = (vision_result_item_t){
            .kind = VISION_ITEM_BLOCK, .id = (uint16_t)(5U + point),
            .x0 = state->result.trajectory_x[point], .y0 = y,
            .x1 = state->result.trajectory_x[point], .y1 = y,
            .confidence = state->result.confidence,
        };
    }
    vision_result_publish(VISION_SOURCE_CORRIDA, width, height, items, count);
    /* Stream the latest state at camera frame rate; no ESP32 request is needed. */
    push_latest_results(state);
}

static hk_result_t corrida_start(const hk_app_context_t *ctx)
{
    void *memory = NULL;
    uint32_t capacity = 0U, buttons = 0U;
    hk_result_t result = hk_app_context_state(ctx, &memory, &capacity);
    if(result != HK_OK || !memory || capacity < sizeof(corrida_state_t))
        return result == HK_OK ? HK_ERR_LIMIT : result;
    corrida_state_t *state = memory;
    memset(state, 0, sizeof(*state));
    if(hk_app_context_input(ctx, &state->input) != HK_OK ||
       hk_input_get_state(state->input, &buttons) != HK_OK ||
       hk_app_context_time(ctx, &state->time) != HK_OK ||
       hk_app_context_external_link(ctx, HK_EXTERNAL_LINK_FEATURE_UART,
                                    &state->link) != HK_OK)
        return HK_ERR_INTERNAL;
    const hk_external_link_uart_config_t uart = {
        sizeof(uart), HK_EXTERNAL_LINK_UART_CONFIG_VERSION, 115200U, 0U,
    };
    if(hk_external_link_configure_uart(state->link, &uart) != HK_OK)
        return HK_ERR_IO;
    hk_input_snapshot_t initial = {.state = buttons};
    s_active = state;
    vision_result_clear(VISION_SOURCE_CORRIDA);
    camera_runtime_enter(CAMERA_RUNTIME_PHOTO, &initial);
    return HK_OK;
}

static hk_result_t corrida_event(const hk_app_context_t *ctx, const hk_app_event_t *event)
{
    hk_input_snapshot_t input = {0};
    if(!event || !s_active)
        return HK_ERR_INVALID_ARGUMENT;
    if(event->kind == HK_APP_EVENT_INPUT)
    {
        input.state = event->data.input.state;
        input.changed = event->data.input.changed;
        input.pressed = input.state & input.changed;
        if(camera_runtime_handle_input(&input) == CAMERA_RUNTIME_INPUT_EXIT)
            return hk_app_context_request_close(ctx);
    }
    else if(event->kind == HK_APP_EVENT_TIMER)
    {
        if(hk_input_get_state(s_active->input, &input.state) != HK_OK)
            return HK_ERR_INTERNAL;
        (void)camera_runtime_tick_with_pipeline(&input, process_frame, s_active,
                                                draw_overlay, s_active);
        service_uart(s_active, event->timestamp_us);
    }
    return HK_OK;
}

static hk_result_t corrida_stop(const hk_app_context_t *ctx)
{
    (void)ctx;
    s_active = NULL;
    vision_result_clear(VISION_SOURCE_CORRIDA);
    camera_stop();
    camera_service_clear_mode();
    return HK_OK;
}

uint8_t corrida_handle_debug_command(const char *command)
{
    if(strcmp(command, "HKRACEINFO") != 0)
        return 0U;
    if(!s_active)
        puts("HKRACEINFO active=0");
    else
        printf("HKRACEINFO active=1 valid=%u state=%u left=%u dash=%u right=%u center=%u curve_px=%d confidence=%u frames=%lu link_errors=%lu uart_rx=%lu requests=%lu uart_tx=%lu tx_frames=%lu\r\n",
               s_active->result.valid, s_active->result.line_state,
               s_active->result.left_x, s_active->result.dash_x,
               s_active->result.right_x, s_active->result.center_x,
               s_active->result.curvature_px, s_active->result.confidence,
               (unsigned long)s_active->frames, (unsigned long)s_active->link_errors,
               (unsigned long)s_active->uart_rx_bytes,
               (unsigned long)s_active->uart_requests,
               (unsigned long)s_active->uart_tx_bytes,
               (unsigned long)s_active->uart_tx_frames);
    return 1U;
}

const hk_app_v2_entry_t corrida_v2_entry = {
    .state_storage = s_storage, .state_capacity_bytes = sizeof(s_storage),
    .start = corrida_start, .event = corrida_event, .render = NULL,
    .stop = corrida_stop,
};

void corrida_draw_icon(uint16_t x, uint16_t y, uint16_t color, uint16_t bg)
{
    hk_menu_icon_draw(x, y, color, bg, hk_menu_icon_camera);
}
