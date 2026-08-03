#include "kws_live_demo.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "ai_device_adaptor.h"
#include "bsp_ai.h"
#include "kws_audio_frontend.h"
#include "kws_max7219.h"
#include "network.h"

#define KWS_OUTPUT_CLASSES STAI_NETWORK_OUT_1_SIZE
#define KWS_OUTPUT_SCALE STAI_NETWORK_OUT_1_SCALE
#define KWS_OUTPUT_ZERO_POINT STAI_NETWORK_OUT_1_ZERO_POINT
#define KWS_SILENCE_INDEX 35
#define KWS_ACCEPT_MIN_PROBABILITY 0.75f
#define KWS_ACCEPT_MIN_MARGIN 3.0f
#define KWS_DUPLICATE_COOLDOWN_MS 3000U
#define KWS_LIVE_PRINT_INPUT_STATS 0
#define KWS_LIVE_PRINT_RAW_EVERY_LOOP 0
#define KWS_LIVE_PRINT_REJECTS 0

#if STAI_NETWORK_OUT_1_SIZE != 36
#error "The live demo label table expects the 35 Speech Commands words plus silence."
#endif

static const char *const s_kws_labels[KWS_OUTPUT_CLASSES] = {
    "yes", "no", "up", "down", "left", "right", "on", "off", "stop", "go",
    "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine",
    "bed", "bird", "cat", "dog", "happy", "house", "marvin", "sheila", "tree", "wow",
    "backward", "forward", "follow", "learn", "visual", "silence"};

static int s_last_accepted_index = -1;
static uint32_t s_last_accepted_tick = 0U;
static uint32_t s_accepted_event_count = 0U;
static uint32_t s_last_display_ms = 0U;

static float dequantize_output(int8_t raw)
{
  return ((float)((int32_t)raw - KWS_OUTPUT_ZERO_POINT)) * KWS_OUTPUT_SCALE;
}

static int fixed3_milli(float value)
{
  if (value < 0.0f) {
    value = -value;
  }
  return (int)((value * 1000.0f) + 0.5f);
}

static void print_fixed3(int milli)
{
  LC_PRINT("%d.%03d", milli / 1000, milli % 1000);
}

int KWS_LiveDemo_Init(void)
{
  LC_PRINT("KWS live demo ready: 36 classes, 49x40 log-mel input, accept prob>=");
  print_fixed3(fixed3_milli(KWS_ACCEPT_MIN_PROBABILITY));
  LC_PRINT(" margin>=");
  print_fixed3(fixed3_milli(KWS_ACCEPT_MIN_MARGIN));
  LC_PRINT(" duplicate_ms=%lu\r\n", (unsigned long)KWS_DUPLICATE_COOLDOWN_MS);
  return 0;
}

int KWS_LiveDemo_FillInput(int8_t *model_input, size_t model_input_len)
{
  if (KWS_AudioFrontend_FillModelInput(model_input, model_input_len) != 0) {
    LC_PRINT("KWS input fill failed\r\n");
    return -1;
  }

#if KWS_LIVE_PRINT_INPUT_STATS
  KWS_AudioFrontend_PrintInputStats(model_input, model_input_len);
#endif
  return 0;
}

KWS_Result KWS_LiveDemo_PostProcess(const int8_t *model_output, size_t output_len)
{
  KWS_Result result = {
      .top_index = -1,
      .second_index = -1,
      .top_label = "invalid",
      .second_label = "invalid",
      .top_probability = 0.0f,
      .margin = 0.0f,
      .top_raw = 0,
      .second_raw = 0,
  };

  if ((model_output == 0) || (output_len != KWS_OUTPUT_CLASSES)) {
    return result;
  }

  float max_logit = dequantize_output(model_output[0]);
  float top_logit = max_logit;
  float second_logit = -3.402823466e+38f;
  result.top_index = 0;
  result.second_index = 0;

  for (size_t i = 1; i < output_len; ++i) {
    const float logit = dequantize_output(model_output[i]);
    if (logit > max_logit) {
      max_logit = logit;
    }
    if (logit > top_logit) {
      second_logit = top_logit;
      result.second_index = result.top_index;
      top_logit = logit;
      result.top_index = (int)i;
    } else if (logit > second_logit) {
      second_logit = logit;
      result.second_index = (int)i;
    }
  }

  float exp_sum = 0.0f;
  for (size_t i = 0; i < output_len; ++i) {
    exp_sum += expf(dequantize_output(model_output[i]) - max_logit);
  }

  result.top_probability = expf(top_logit - max_logit) / exp_sum;
  result.margin = top_logit - second_logit;
  result.top_label = s_kws_labels[result.top_index];
  result.second_label = s_kws_labels[result.second_index];
  result.top_raw = model_output[result.top_index];
  result.second_raw = model_output[result.second_index];

  return result;
}

void KWS_LiveDemo_PrintResult(const KWS_Result *result)
{
  const char *reject_reason = 0;
  const uint32_t now = HAL_GetTick();
  const int prob_milli = fixed3_milli(result != 0 ? result->top_probability : 0.0f);
  const int margin_milli = fixed3_milli(result != 0 ? result->margin : 0.0f);

  if ((result == 0) || (result->top_index < 0)) {
    LC_PRINT("KWS result unavailable\r\n");
    return;
  }

#if KWS_LIVE_PRINT_RAW_EVERY_LOOP
  LC_PRINT("KWS_RAW top=%s raw=%d prob=",
           result->top_label,
           result->top_raw);
  print_fixed3(prob_milli);
  LC_PRINT(" second=%s raw=%d margin=",
           result->second_label,
           result->second_raw);
  print_fixed3(margin_milli);
  LC_PRINT("\r\n");
#endif

  if (result->top_index == KWS_SILENCE_INDEX) {
    reject_reason = "silence";
  } else if (result->top_probability < KWS_ACCEPT_MIN_PROBABILITY) {
    reject_reason = "low_conf";
  } else if (result->margin < KWS_ACCEPT_MIN_MARGIN) {
    reject_reason = "low_margin";
  } else if ((result->top_index == s_last_accepted_index) &&
             ((uint32_t)(now - s_last_accepted_tick) < KWS_DUPLICATE_COOLDOWN_MS)) {
    reject_reason = "duplicate";
  }

  if (reject_reason != 0) {
#if KWS_LIVE_PRINT_REJECTS
    LC_PRINT("KWS_REJECT reason=%s top=%s prob=", reject_reason, result->top_label);
    print_fixed3(prob_milli);
    LC_PRINT(" margin=");
    print_fixed3(margin_milli);
    LC_PRINT("\r\n");
#endif
    return;
  }

  s_last_accepted_index = result->top_index;
  s_last_accepted_tick = now;
  s_accepted_event_count++;
  s_last_display_ms = KWS_Max7219_ShowWord(result->top_label);

  LC_PRINT("KWS_ACCEPT event=%lu word=%s prob=",
           (unsigned long)s_accepted_event_count,
           result->top_label);
  print_fixed3(prob_milli);
  LC_PRINT(" margin=");
  print_fixed3(margin_milli);
  LC_PRINT(" display_ms=%lu\r\n", (unsigned long)s_last_display_ms);
}

uint32_t KWS_LiveDemo_LastDisplayMs(void)
{
  return s_last_display_ms;
}
