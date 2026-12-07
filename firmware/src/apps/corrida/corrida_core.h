#ifndef HK_CORRIDA_CORE_H
#define HK_CORRIDA_CORE_H

#include <stdint.h>

#define CORRIDA_SAMPLE_ROWS 9U

enum
{
    CORRIDA_LINES_NONE = 0U,
    CORRIDA_LINES_FULL = 1U,
    CORRIDA_LINES_LEFT_CENTER = 2U,
    CORRIDA_LINES_CENTER_RIGHT = 3U,
    CORRIDA_LINES_EDGES = 4U,
    CORRIDA_LINES_LEFT_ONLY = 5U,
    CORRIDA_LINES_RIGHT_ONLY = 6U,
};

typedef struct
{
    uint16_t left_x;
    uint16_t right_x;
    uint16_t center_x;
    uint16_t dash_x;
    int16_t curvature_px;
    uint16_t confidence;
    uint16_t trajectory_x[4];
    uint8_t trajectory_valid_mask;
    uint8_t valid;
    uint8_t line_state;
    uint16_t sample_y[CORRIDA_SAMPLE_ROWS];
    uint16_t left_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t right_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t center_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t dash_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t left_mask;
    uint16_t right_mask;
    uint16_t pair_mask;
    uint16_t dash_mask;
} corrida_result_t;

corrida_result_t corrida_detect(const volatile uint16_t *pixels,
                                uint16_t width, uint16_t height);

#endif
