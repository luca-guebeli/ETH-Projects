/**
  ******************************************************************************
  * @file    kws_mic_smoke_test.h
  * @brief   Minimal X-NUCLEO-CCA02M2 microphone smoke test for the N6 app.
  ******************************************************************************
  */

#ifndef KWS_MIC_SMOKE_TEST_H
#define KWS_MIC_SMOKE_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#ifndef KWS_MIC_SMOKE_TEST_ENABLE
#define KWS_MIC_SMOKE_TEST_ENABLE 1
#endif

int KWS_MicSmokeTest_Init(void);
void KWS_MicSmokeTest_RunForever(void);

#ifdef __cplusplus
}
#endif

#endif /* KWS_MIC_SMOKE_TEST_H */
