#ifndef KWS_AUDIO_CAPTURE_U5_BSP_H
#define KWS_AUDIO_CAPTURE_U5_BSP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

int KWS_AudioCapture_Init(void);
int KWS_AudioCapture_StartPcm16(int16_t *pcm, size_t pcm_sample_count);
int KWS_AudioCapture_WaitComplete(uint32_t timeout_ms);
uint32_t KWS_AudioCapture_LastCompleteTick(void);
int KWS_AudioCapture_CapturePcm16(int16_t *pcm, size_t pcm_sample_count, uint32_t timeout_ms);
int KWS_AudioCapture_CaptureHopPcm16(int16_t *pcm, size_t pcm_sample_count, uint32_t timeout_ms);
void KWS_AudioCapture_PrintPcmStats(const int16_t *pcm, size_t pcm_sample_count);

#ifdef __cplusplus
}
#endif

#endif
