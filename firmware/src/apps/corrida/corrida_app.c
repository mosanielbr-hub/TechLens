#include <stdio.h>
#include <string.h>

#include <hackylens/app.h>
#include <hackylens/app/runtime.h>
#include <hackylens/capability/external_link.h>
#include <hackylens/capability/input.h>
#include <hackylens/capability/time.h>

#include "../../controllers/camera_runtime_controller.h"
#include "../../services/camera_session.h"
#include "../../services/vision_result_service.h"
#include "../../ui/menu_icons.h"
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
        state->tx_pending = 1U;
    else if(result != HK_OK)
        state->link_errors++;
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
        send_results(state, read_u16(request + 4U), now_us);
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
        for(uint32_t i = 0U; i < received; i++)
            accept_request_byte(state, state->rx_buffer[i], now_us);
        if(received < sizeof(state->rx_buffer))
            break;
    }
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
        return;
    }
    const uint16_t x[3] = {state->result.left_x, state->result.right_x,
                           state->result.center_x};
    for(uint16_t i = 0U; i < 3U; i++)
        items[count++] = (vision_result_item_t){
            .kind = VISION_ITEM_BLOCK, .id = (uint16_t)(i + 1U),
            .x0 = x[i], .y0 = (uint16_t)(height * 89U / 100U),
            .x1 = x[i], .y1 = (uint16_t)(height * 25U / 100U),
            .confidence = state->result.confidence,
        };
    items[count++] = (vision_result_item_t){
        .kind = VISION_ITEM_BLOCK, .id = 4U, .x0 = state->result.center_x,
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
        (void)camera_runtime_tick_with_consumer(&input, process_frame, s_active);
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
        printf("HKRACEINFO active=1 valid=%u left=%u right=%u center=%u curve_px=%d confidence=%u frames=%lu link_errors=%lu\r\n",
               s_active->result.valid, s_active->result.left_x,
               s_active->result.right_x, s_active->result.center_x,
               s_active->result.curvature_px, s_active->result.confidence,
               (unsigned long)s_active->frames, (unsigned long)s_active->link_errors);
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
