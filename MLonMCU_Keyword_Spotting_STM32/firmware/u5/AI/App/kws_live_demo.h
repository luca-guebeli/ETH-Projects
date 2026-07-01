#ifndef KWS_LIVE_DEMO_H
#define KWS_LIVE_DEMO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

typedef struct {
  int top_index;
  int second_index;
  const char *top_label;
  const char *second_label;
  float top_probability;
  float margin;
  int8_t top_raw;
  int8_t second_raw;
} KWS_Result;

int KWS_LiveDemo_Init(void);
int KWS_LiveDemo_FillInput(int8_t *model_input, size_t model_input_len);
KWS_Result KWS_LiveDemo_PostProcess(const int8_t *model_output, size_t output_len);
void KWS_LiveDemo_PrintResult(const KWS_Result *result);
uint32_t KWS_LiveDemo_LastDisplayMs(void);

#ifdef __cplusplus
}
#endif

#endif
