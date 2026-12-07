#ifndef HK_CORRIDA_CORE_H
#define HK_CORRIDA_CORE_H

#include <stdint.h>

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
} corrida_result_t;

corrida_result_t corrida_detect(const volatile uint16_t *pixels,
                                uint16_t width, uint16_t height);

#endif
