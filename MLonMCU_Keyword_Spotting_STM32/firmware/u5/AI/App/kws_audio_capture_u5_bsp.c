#include "kws_audio_capture_u5_bsp.h"

#include <limits.h>
#include <stdint.h>

#include "b_u585i_iot02a_audio.h"
#include "ai_device_adaptor.h"
#include "bsp_ai.h"
#include "main.h"

#define KWS_AUDIO_INSTANCE 0U
#define KWS_AUDIO_DEVICE AUDIO_IN_DEVICE_DIGITAL_MIC1
#define KWS_AUDIO_SAMPLE_RATE AUDIO_FREQUENCY_16K
#define KWS_AUDIO_BITS AUDIO_RESOLUTION_16B
#define KWS_AUDIO_CHANNELS 1U
#define KWS_AUDIO_VOLUME 80U

static volatile uint32_t s_audio_full = 0U;
static volatile uint32_t s_audio_error = 0U;
static volatile uint32_t s_audio_complete_tick = 0U;
static int s_audio_ready = 0;
static int s_audio_recording = 0;

int KWS_AudioCapture_Init(void)
{
  BSP_AUDIO_Init_t init = {0};

  if (s_audio_ready != 0) {
    return 0;
  }

  init.Device = KWS_AUDIO_DEVICE;
  init.SampleRate = KWS_AUDIO_SAMPLE_RATE;
  init.BitsPerSample = KWS_AUDIO_BITS;
  init.ChannelsNbr = KWS_AUDIO_CHANNELS;
  init.Volume = KWS_AUDIO_VOLUME;

  if (BSP_AUDIO_IN_Init(KWS_AUDIO_INSTANCE, &init) != BSP_ERROR_NONE) {
    LC_PRINT("U5 mic init failed\r\n");
    return -1;
  }

  s_audio_ready = 1;
  LC_PRINT("U5 mic init OK: integrated MIC1, 16 kHz, mono, 16-bit PCM\r\n");
  return 0;
}

int KWS_AudioCapture_StartPcm16(int16_t *pcm, size_t pcm_sample_count)
{
  const uint32_t byte_count = (uint32_t)(pcm_sample_count * sizeof(int16_t));

  if ((pcm == 0) || (pcm_sample_count == 0U) || (s_audio_ready == 0) ||
      (s_audio_recording != 0)) {
    return -1;
  }

  s_audio_full = 0U;
  s_audio_error = 0U;
  s_audio_complete_tick = 0U;

  if (BSP_AUDIO_IN_Record(KWS_AUDIO_INSTANCE, (uint8_t *)pcm, byte_count) != BSP_ERROR_NONE) {
    LC_PRINT("U5 mic record start failed\r\n");
    return -1;
  }

  s_audio_recording = 1;
  return 0;
}

int KWS_AudioCapture_WaitComplete(uint32_t timeout_ms)
{
  const uint32_t start_tick = HAL_GetTick();

  if (s_audio_recording == 0) {
    return -1;
  }

  while ((s_audio_full == 0U) && (s_audio_error == 0U)) {
    if ((HAL_GetTick() - start_tick) > timeout_ms) {
      (void)BSP_AUDIO_IN_Stop(KWS_AUDIO_INSTANCE);
      s_audio_recording = 0;
      LC_PRINT("U5 mic capture timeout\r\n");
      return -1;
    }
  }

  (void)BSP_AUDIO_IN_Stop(KWS_AUDIO_INSTANCE);
  s_audio_recording = 0;

  if (s_audio_error != 0U) {
    LC_PRINT("U5 mic capture error\r\n");
    return -1;
  }

  return 0;
}

int KWS_AudioCapture_CapturePcm16(int16_t *pcm, size_t pcm_sample_count, uint32_t timeout_ms)
{
  if (KWS_AudioCapture_StartPcm16(pcm, pcm_sample_count) != 0) {
    return -1;
  }
  return KWS_AudioCapture_WaitComplete(timeout_ms);
}

int KWS_AudioCapture_CaptureHopPcm16(int16_t *pcm, size_t pcm_sample_count, uint32_t timeout_ms)
{
  return KWS_AudioCapture_CapturePcm16(pcm, pcm_sample_count, timeout_ms);
}

uint32_t KWS_AudioCapture_LastCompleteTick(void)
{
  return s_audio_complete_tick;
}

void KWS_AudioCapture_PrintPcmStats(const int16_t *pcm, size_t pcm_sample_count)
{
  int16_t min_value = INT16_MAX;
  int16_t max_value = INT16_MIN;
  int64_t sum = 0;
  int64_t abs_sum = 0;

  if ((pcm == 0) || (pcm_sample_count == 0U)) {
    LC_PRINT("U5 PCM stats unavailable\r\n");
    return;
  }

  for (size_t i = 0; i < pcm_sample_count; ++i) {
    const int16_t value = pcm[i];
    if (value < min_value) {
      min_value = value;
    }
    if (value > max_value) {
      max_value = value;
    }
    sum += value;
    abs_sum += (value >= 0) ? value : -(int32_t)value;
  }

  LC_PRINT("U5 PCM min=%d max=%d mean=%ld mean_abs=%ld\r\n",
           min_value,
           max_value,
           (int32_t)(sum / (int64_t)pcm_sample_count),
           (int32_t)(abs_sum / (int64_t)pcm_sample_count));
}

void BSP_AUDIO_IN_TransferComplete_CallBack(uint32_t Instance)
{
  if (Instance == 0U) {
    s_audio_complete_tick = HAL_GetTick();
    s_audio_full = 1U;
  }
}

void BSP_AUDIO_IN_HalfTransfer_CallBack(uint32_t Instance)
{
  (void)Instance;
}

void BSP_AUDIO_IN_Error_CallBack(uint32_t Instance)
{
  (void)Instance;
  s_audio_error = 1U;
}
