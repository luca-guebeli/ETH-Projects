#pragma once

#define KWS_EXPERIMENT_ID "exp_001_baseline"
#define KWS_MODEL_NAME "kws_u5_baseline_int8"
#define KWS_SAMPLE_RATE 16000
#define KWS_CLIP_SAMPLES 16000
#define KWS_INPUT_FRAMES 49
#define KWS_INPUT_MFCCS 10
#define KWS_INPUT_CHANNELS 1
#define KWS_NUM_CLASSES 12
#define KWS_MODEL_SIZE_BYTES 9360
#define KWS_FLOAT_ACCURACY 0.85579937f
#define KWS_TRAINABLE_PARAMS 1788
#define KWS_ESTIMATED_MACS 119664

// Fill these from your local TFLite interpreter or STM32 serial log.
// Earlier parsed run found approximately input scale=0.07176598, zero_point=68.
#define KWS_INPUT_SCALE 0.07176598f
#define KWS_INPUT_ZERO_POINT 68
#define KWS_OUTPUT_SCALE 0.17634888f
#define KWS_OUTPUT_ZERO_POINT 69
