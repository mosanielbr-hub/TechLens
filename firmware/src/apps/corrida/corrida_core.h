#ifndef HK_CORRIDA_CORE_H
#define HK_CORRIDA_CORE_H

#include <stdint.h>

#define CORRIDA_SAMPLE_ROWS 9U

typedef struct
{
    uint16_t left_x;
    uint16_t right_x;
    uint16_t center_x;
    int16_t curvature_px;
    uint16_t confidence;
    uint16_t trajectory_x[4];
    uint8_t trajectory_valid_mask;
    uint8_t valid;
    uint16_t sample_y[CORRIDA_SAMPLE_ROWS];
    uint16_t left_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t right_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t center_rows[CORRIDA_SAMPLE_ROWS];
    uint16_t left_mask;
    uint16_t right_mask;
    uint16_t pair_mask;
} corrida_result_t;

corrida_result_t corrida_detect(const volatile uint16_t *pixels,
                                uint16_t width, uint16_t height);

#endif
