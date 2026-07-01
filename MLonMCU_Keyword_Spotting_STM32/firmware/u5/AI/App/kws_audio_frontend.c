#include "kws_audio_frontend.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "arm_math.h"
#include "ai_device_adaptor.h"
#include "bsp_ai.h"
#include "kws_audio_capture_u5_bsp.h"
#include "network.h"

#if defined(__has_include)
#if __has_include("kws_frontend_constants.h")
#include "kws_frontend_constants.h"
#define KWS_FRONTEND_HAVE_CONSTANTS 1
#endif
#endif

#ifndef KWS_FRONTEND_HAVE_CONSTANTS
#define KWS_FRONTEND_HAVE_CONSTANTS 0
#endif

#define KWS_FRONTEND_FRAME_LENGTH 640U
#define KWS_FRONTEND_FRAME_STEP 320U
#define KWS_FRONTEND_FFT_LENGTH 1024U
#define KWS_FRONTEND_FFT_BINS 513U
#define KWS_FRONTEND_FRAME_COUNT 49U
#define KWS_FRONTEND_MEL_BINS 40U
#define KWS_FRONTEND_RMS_TARGET 0.08f
#define KWS_FRONTEND_RMS_FLOOR 0.02f
#define KWS_FRONTEND_LOG_EPSILON 1.0e-6f
#define KWS_FRONTEND_INPUT_SCALE STAI_NETWORK_IN_1_SCALE
#define KWS_FRONTEND_INPUT_ZERO_POINT STAI_NETWORK_IN_1_ZERO_POINT
#define KWS_FRONTEND_PRINT_CAPTURE_STATS 0

static int16_t s_pcm[KWS_FRONTEND_PCM_SAMPLES];
static float32_t s_wave[KWS_FRONTEND_PCM_SAMPLES];
static float32_t s_fft_input[KWS_FRONTEND_FFT_LENGTH];
static float32_t s_fft_output[KWS_FRONTEND_FFT_LENGTH];
static float32_t s_power[KWS_FRONTEND_FFT_BINS];
static arm_rfft_fast_instance_f32 s_rfft;
static int s_frontend_ready = 0;

static int32_t round_to_i32(float value)
{
  return (int32_t)((value >= 0.0f) ? (value + 0.5f) : (value - 0.5f));
}

static int8_t quantize_feature(float normalized)
{
  int32_t q = round_to_i32(normalized / KWS_FRONTEND_INPUT_SCALE) + KWS_FRONTEND_INPUT_ZERO_POINT;
  if (q > 127) {
    q = 127;
  }
  if (q < -128) {
    q = -128;
  }
  return (int8_t)q;
}

static void pcm_to_normalized_wave(const int16_t *pcm)
{
  float mean = 0.0f;
  float rms = 0.0f;

  for (size_t i = 0; i < KWS_FRONTEND_PCM_SAMPLES; ++i) {
    s_wave[i] = ((float)pcm[i]) / 32768.0f;
    mean += s_wave[i];
  }
  mean /= (float)KWS_FRONTEND_PCM_SAMPLES;

  for (size_t i = 0; i < KWS_FRONTEND_PCM_SAMPLES; ++i) {
    s_wave[i] -= mean;
    rms += s_wave[i] * s_wave[i];
  }
  rms = sqrtf((rms / (float)KWS_FRONTEND_PCM_SAMPLES) + 1.0e-9f);

  if (rms > KWS_FRONTEND_RMS_FLOOR) {
    const float scale = KWS_FRONTEND_RMS_TARGET / rms;
    for (size_t i = 0; i < KWS_FRONTEND_PCM_SAMPLES; ++i) {
      float value = s_wave[i] * scale;
      if (value > 1.0f) {
        value = 1.0f;
      } else if (value < -1.0f) {
        value = -1.0f;
      }
      s_wave[i] = value;
    }
  }
}

static void compute_power_spectrum(uint32_t frame_index)
{
  const uint32_t frame_start = frame_index * KWS_FRONTEND_FRAME_STEP;

  memset(s_fft_input, 0, sizeof(s_fft_input));
  for (uint32_t n = 0; n < KWS_FRONTEND_FRAME_LENGTH; ++n) {
#if KWS_FRONTEND_HAVE_CONSTANTS
    s_fft_input[n] = s_wave[frame_start + n] * KWS_HANN_WINDOW[n];
#else
    s_fft_input[n] = s_wave[frame_start + n];
#endif
  }

  arm_rfft_fast_f32(&s_rfft, s_fft_input, s_fft_output, 0);

  s_power[0] = s_fft_output[0] * s_fft_output[0];
  s_power[KWS_FRONTEND_FFT_BINS - 1U] = s_fft_output[1] * s_fft_output[1];

  for (uint32_t bin = 1; bin < (KWS_FRONTEND_FFT_BINS - 1U); ++bin) {
    const float real = s_fft_output[2U * bin];
    const float imag = s_fft_output[(2U * bin) + 1U];
    s_power[bin] = (real * real) + (imag * imag);
  }
}

int KWS_AudioFrontend_Init(void)
{
#if KWS_FRONTEND_HAVE_CONSTANTS
  if (arm_rfft_fast_init_f32(&s_rfft, KWS_FRONTEND_FFT_LENGTH) != ARM_MATH_SUCCESS) {
    return -1;
  }
  s_frontend_ready = 1;
  return 0;
#else
  s_frontend_ready = 0;
  return -1;
#endif
}

int KWS_AudioFrontend_ProcessPcm16(const int16_t *pcm, size_t pcm_sample_count,
                                   int8_t *model_input, size_t model_input_len)
{
  if ((pcm == 0) || (model_input == 0) ||
      (pcm_sample_count != KWS_FRONTEND_PCM_SAMPLES) ||
      (model_input_len != KWS_FRONTEND_INPUT_BYTES) ||
      (s_frontend_ready == 0)) {
    return -1;
  }

#if KWS_FRONTEND_HAVE_CONSTANTS
  pcm_to_normalized_wave(pcm);

  for (uint32_t frame = 0; frame < KWS_FRONTEND_FRAME_COUNT; ++frame) {
    compute_power_spectrum(frame);

    for (uint32_t mel = 0; mel < KWS_FRONTEND_MEL_BINS; ++mel) {
      float mel_energy = 0.0f;
      const uint32_t feature_index = (frame * KWS_FRONTEND_MEL_BINS) + mel;

      for (uint32_t bin = 0; bin < KWS_FRONTEND_FFT_BINS; ++bin) {
        mel_energy += s_power[bin] * KWS_MEL_WEIGHTS[mel][bin];
      }

      const float log_mel = logf(mel_energy + KWS_FRONTEND_LOG_EPSILON);
      const float normalized = (log_mel - KWS_FEATURE_MEAN[feature_index]) /
                               KWS_FEATURE_STD[feature_index];
      model_input[feature_index] = quantize_feature(normalized);
    }
  }

  return 0;
#else
  return -1;
#endif
}

int KWS_AudioFrontend_FillModelInput(int8_t *model_input, size_t model_input_len)
{
  if (KWS_AudioCapture_CapturePcm16(s_pcm, KWS_FRONTEND_PCM_SAMPLES, 2000U) != 0) {
    return -1;
  }

#if KWS_FRONTEND_PRINT_CAPTURE_STATS
  KWS_AudioCapture_PrintPcmStats(s_pcm, KWS_FRONTEND_PCM_SAMPLES);
#endif

  return KWS_AudioFrontend_ProcessPcm16(s_pcm, KWS_FRONTEND_PCM_SAMPLES,
                                        model_input, model_input_len);
}

void KWS_AudioFrontend_PrintInputStats(const int8_t *model_input, size_t model_input_len)
{
  int8_t min_value = 127;
  int8_t max_value = -128;
  int32_t sum = 0;

  if ((model_input == 0) || (model_input_len == 0U)) {
    LC_PRINT("KWS input stats unavailable\r\n");
    return;
  }

  for (size_t i = 0; i < model_input_len; ++i) {
    const int8_t value = model_input[i];
    if (value < min_value) {
      min_value = value;
    }
    if (value > max_value) {
      max_value = value;
    }
    sum += value;
  }

  LC_PRINT("KWS input min=%d max=%d mean=%ld\r\n",
           min_value,
           max_value,
           (int32_t)(sum / (int32_t)model_input_len));
}
