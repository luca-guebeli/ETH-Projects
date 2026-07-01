#pragma once
#include <stdint.h>

// Normalization constants used before int8 quantization.
// Current shapes from Python: mean=[1, 1, 1, 1], std=[1, 1, 1, 1]
#define KWS_NORM_LEN 1

static const float KWS_MEAN[KWS_NORM_LEN] = { -0.92065984f };
static const float KWS_STD[KWS_NORM_LEN] = { 8.7387476f };

static inline float kws_normalize_feature(float x, int index) {
    // index is ignored for scalar normalization. It is kept so the same API works
    // if you later switch to per-MFCC normalization with KWS_NORM_LEN = 10.
    int norm_index = (KWS_NORM_LEN == 1) ? 0 : index;
    return (x - KWS_MEAN[norm_index]) / KWS_STD[norm_index];
}
