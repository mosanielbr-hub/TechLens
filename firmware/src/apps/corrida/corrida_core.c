#include "corrida_core.h"

#define MIN_RUN 5U
#define WHITE_R 17U
#define WHITE_G 35U
#define WHITE_B 17U

typedef struct { uint16_t x; uint8_t found; } edge_sample_t;

static uint8_t is_white(uint16_t pixel)
{
    return ((pixel >> 11) & 31U) >= WHITE_R &&
           ((pixel >> 5) & 63U) >= WHITE_G &&
           (pixel & 31U) >= WHITE_B;
}

static edge_sample_t find_run(const volatile uint16_t *pixels, uint16_t width,
                              uint16_t y, uint16_t begin, uint16_t end,
                              uint8_t reverse)
{
    edge_sample_t sample = {0U, 0U};
    uint16_t run_start = 0U, run_length = 0U;
    for(uint16_t step = 0U; step < (uint16_t)(end - begin); step++)
    {
        const uint16_t x = reverse ? (uint16_t)(end - 1U - step) :
                                     (uint16_t)(begin + step);
        if(is_white(pixels[(uint32_t)y * width + x]))
        {
            if(!run_length) run_start = x;
            run_length++;
        }
        else
        {
            if(run_length >= MIN_RUN)
            {
                sample.x = (uint16_t)(run_start + (run_length - 1U) / 2U);
                sample.found = 1U;
                return sample;
            }
            run_length = 0U;
        }
    }
    if(run_length >= MIN_RUN)
    {
        sample.x = (uint16_t)(run_start + (run_length - 1U) / 2U);
        sample.found = 1U;
    }
    return sample;
}

corrida_result_t corrida_detect(const volatile uint16_t *pixels,
                                uint16_t width, uint16_t height)
{
    edge_sample_t left[CORRIDA_SAMPLE_ROWS] = {{0}}, right[CORRIDA_SAMPLE_ROWS] = {{0}};
    edge_sample_t dash[CORRIDA_SAMPLE_ROWS] = {{0}};
    uint16_t center[CORRIDA_SAMPLE_ROWS] = {0};
    uint8_t pairs = 0U;
    corrida_result_t result = {0};
    const uint16_t left_limit = (uint16_t)(width * 44U / 100U);
    const uint16_t right_start = (uint16_t)(width * 56U / 100U);
    const uint16_t dash_begin = (uint16_t)(width * 32U / 100U);
    const uint16_t dash_end = (uint16_t)(width * 68U / 100U);
    uint8_t left_count = 0U, right_count = 0U, dash_count = 0U;
    uint8_t left_dash_rows = 0U, dash_right_rows = 0U;
    uint8_t edge_rows = 0U, full_rows = 0U;

    if(!pixels || width < 32U || height < 24U || left_limit <= MIN_RUN ||
       right_start >= width)
        return result;
    for(uint8_t i = 0U; i < CORRIDA_SAMPLE_ROWS; i++)
    {
        const uint16_t y = (uint16_t)(height * (25U + i * 8U) / 100U);
        result.sample_y[i] = y;
        /* Choose the outermost road markings, away from the center dash. */
        left[i] = find_run(pixels, width, y, 0U, left_limit, 0U);
        right[i] = find_run(pixels, width, y, right_start, width, 1U);
        dash[i] = find_run(pixels, width, y, dash_begin, dash_end, 0U);
        if(dash[i].found && ((left[i].found &&
           (dash[i].x > left[i].x ? dash[i].x - left[i].x : left[i].x - dash[i].x) < width * 10U / 100U) ||
           (right[i].found &&
           (dash[i].x > right[i].x ? dash[i].x - right[i].x : right[i].x - dash[i].x) < width * 10U / 100U)))
            dash[i].found = 0U;
        if(left[i].found)
        {
            result.left_rows[i] = left[i].x;
            result.left_mask |= (uint16_t)(1U << i);
            left_count++;
        }
        if(right[i].found)
        {
            result.right_rows[i] = right[i].x;
            result.right_mask |= (uint16_t)(1U << i);
            right_count++;
        }
        if(dash[i].found)
        {
            result.dash_rows[i] = dash[i].x;
            result.dash_mask |= (uint16_t)(1U << i);
            dash_count++;
        }
        if(left[i].found && right[i].found &&
           right[i].x > left[i].x + width * 32U / 100U &&
           right[i].x < left[i].x + width * 90U / 100U)
        {
            center[i] = (uint16_t)((left[i].x + right[i].x) / 2U);
            result.center_rows[i] = center[i];
            result.pair_mask |= (uint16_t)(1U << i);
            pairs++;
        }
        if(left[i].found && dash[i].found) left_dash_rows++;
        if(dash[i].found && right[i].found) dash_right_rows++;
        if(left[i].found && right[i].found) edge_rows++;
        if(left[i].found && dash[i].found && right[i].found) full_rows++;
    }
    if(full_rows >= 3U)
        result.line_state = CORRIDA_LINES_FULL;
    else if(left_dash_rows >= 3U)
        result.line_state = CORRIDA_LINES_LEFT_CENTER;
    else if(dash_right_rows >= 3U)
        result.line_state = CORRIDA_LINES_CENTER_RIGHT;
    else if(edge_rows >= 3U)
        result.line_state = CORRIDA_LINES_EDGES;
    else if(left_count >= 3U)
        result.line_state = CORRIDA_LINES_LEFT_ONLY;
    else if(right_count >= 3U)
        result.line_state = CORRIDA_LINES_RIGHT_ONLY;

    if(result.line_state == CORRIDA_LINES_NONE)
        return result;

    /* Publish the nearest-to-vehicle scan row for each visible marking. */
    for(int i = (int)CORRIDA_SAMPLE_ROWS - 1; i >= 0; i--)
    {
        if(result.left_mask & (uint16_t)(1U << i)) { result.left_x = left[i].x; break; }
    }
    for(int i = (int)CORRIDA_SAMPLE_ROWS - 1; i >= 0; i--)
    {
        if(result.right_mask & (uint16_t)(1U << i)) { result.right_x = right[i].x; break; }
    }
    for(int i = (int)CORRIDA_SAMPLE_ROWS - 1; i >= 0; i--)
    {
        if(result.dash_mask & (uint16_t)(1U << i)) { result.dash_x = result.dash_rows[i]; break; }
    }

    if(pairs < 3U)
    {
        if(result.line_state == CORRIDA_LINES_LEFT_CENTER)
            result.center_x = (uint16_t)((result.left_x + result.dash_x) / 2U);
        else if(result.line_state == CORRIDA_LINES_CENTER_RIGHT)
            result.center_x = (uint16_t)((result.right_x + result.dash_x) / 2U);
        else
            result.center_x = result.dash_x;
        result.confidence = (uint16_t)(((left_count + right_count + dash_count) * 1000U) /
                                       (CORRIDA_SAMPLE_ROWS * 3U));
        result.valid = 1U;
        return result;
    }

    for(int i = (int)CORRIDA_SAMPLE_ROWS - 1; i >= 0; i--)
        if(result.pair_mask & (uint16_t)(1U << i))
        {
            result.left_x = left[i].x;
            result.right_x = right[i].x;
            result.center_x = center[i];
            break;
        }

    /* Second difference of lane center versus image depth approximates bend. */
    uint8_t first = 0U, middle = CORRIDA_SAMPLE_ROWS / 2U, last = CORRIDA_SAMPLE_ROWS - 1U;
    while(first < CORRIDA_SAMPLE_ROWS &&
          !(result.pair_mask & (uint16_t)(1U << first))) first++;
    while(last && !(result.pair_mask & (uint16_t)(1U << last))) last--;
    if(first < middle && last > middle &&
       (result.pair_mask & (uint16_t)(1U << middle)))
    {
        int32_t bend = (int32_t)center[first] - 2 * (int32_t)center[middle] + center[last];
        if(bend > 32767) bend = 32767;
        if(bend < -32768) bend = -32768;
        result.curvature_px = (int16_t)bend;
    }
    {
        static const uint8_t sample_row[4] = {1U, 3U, 5U, 7U};
        for(uint8_t point = 0U; point < 4U; point++)
        {
            const uint8_t row = sample_row[point];
            if(result.pair_mask & (uint16_t)(1U << row))
            {
                result.trajectory_x[point] = center[row];
                result.trajectory_valid_mask |= (uint8_t)(1U << point);
            }
        }
    }
    result.confidence = (uint16_t)(pairs * 1000U / CORRIDA_SAMPLE_ROWS);
    result.valid = 1U;
    return result;
}
