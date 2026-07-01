#ifndef KWS_AUDIO_FRONTEND_H
#define KWS_AUDIO_FRONTEND_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "network.h"

#define KWS_FRONTEND_INPUT_BYTES STAI_NETWORK_IN_1_SIZE_BYTES
#define KWS_FRONTEND_SAMPLE_RATE_HZ 16000U
#define KWS_FRONTEND_PCM_SAMPLES 16000U
#define KWS_FRONTEND_HOP_MS 250U
#define KWS_FRONTEND_HOP_SAMPLES ((KWS_FRONTEND_SAMPLE_RATE_HZ * KWS_FRONTEND_HOP_MS) / 1000U)

int KWS_AudioFrontend_Init(void);
int KWS_AudioFrontend_ProcessPcm16(const int16_t *pcm, size_t pcm_sample_count,
                                   int8_t *model_input, size_t model_input_len);
int KWS_AudioFrontend_FillModelInput(int8_t *model_input, size_t model_input_len);
void KWS_AudioFrontend_PrintInputStats(const int8_t *model_input, size_t model_input_len);

#ifdef __cplusplus
}
#endif

#endif
