
/**
  ******************************************************************************
  * @file    app_x-cube-ai.c
  * @author  X-CUBE-AI C code generator
  * @brief   AI program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

  /**
    * Description
    * v1.0: Minimum template to show how to use the Embedded Client API ST-AI 
    *
        */

#ifdef __cplusplus
 extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/

#if defined ( __ICCARM__ )
#define AI_RAM   _Pragma("location=\"AI_RAM\"")
#elif defined ( __CC_ARM ) || ( __GNUC__ )
#define AI_RAM   __attribute__((section(".AI_RAM")))
#endif

/* System headers */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "app_x-cube-ai.h"
#include "bsp_ai.h"
#include "stai.h"



/* USER CODE BEGIN includes */
#include "kws_audio_capture_u5_bsp.h"
#include "kws_audio_frontend.h"
#include "kws_live_demo.h"
#include "kws_max7219.h"

#define KWS_PRINT_NET_TIMING 0
#define KWS_LIVE_USE_250MS_HOP 0

/* USER CODE END includes */

/* IO buffers ----------------------------------------------------------------*/


/* Input defs ----------------------------------------------------------------*/
#include "aiTestUtility.h"
/**
STAI_ALIGNED(32) static uint8_t data_in_1[STAI_NETWORK_IN_1_SIZE_BYTES];

// Array to store the data of the input tensor
stai_ptr data_ins[] = {
  data_in_1
}; 
*/

/* Output defs ----------------------------------------------------------------*/

/**
STAI_ALIGNED(32) 
static uint8_t data_out_1[STAI_NETWORK_OUT_1_SIZE_BYTES];

// c-array to store the data of the output tensor
stai_ptr data_outs[] = {
  data_out_1
}; 
*/




/* Global byte buffer to save instantiated C-model network context */
STAI_NETWORK_CONTEXT_DECLARE(network_context, STAI_NETWORK_CONTEXT_SIZE)

/* Activations buffers -------------------------------------------------------*/
STAI_ALIGNED(32) 
AI_RAM 
static uint8_t RAM[STAI_NETWORK_ACTIVATION_1_SIZE_BYTES];


/* Global c-array to handle the activations buffer */
stai_ptr data_activations[] = { RAM };

STAI_ALIGNED(32) static uint8_t states_1[4];
stai_ptr data_states[] = {
    states_1
};




/* Entry points --------------------------------------------------------------*/

/* Array of pointer to manage the model's input/output tensors */
static stai_size in_length, out_length;
static stai_ptr stai_input[STAI_NETWORK_IN_NUM];
static stai_ptr stai_output[STAI_NETWORK_OUT_NUM];

/* USER CODE BEGIN live_buffers */
#if KWS_LIVE_USE_250MS_HOP
static int16_t s_kws_pcm_window[KWS_FRONTEND_PCM_SAMPLES];
static int16_t s_kws_pcm_hop[KWS_FRONTEND_HOP_SAMPLES];
#else
static int16_t s_kws_pcm_a[KWS_FRONTEND_PCM_SAMPLES];
static int16_t s_kws_pcm_b[KWS_FRONTEND_PCM_SAMPLES];
#endif
/* USER CODE END live_buffers */


/* 
 * Bootstrap
 */
int aiInit(void) {
  stai_return_code ret_code;
  
  /* 1: Initialize runtime library */
  ret_code = stai_runtime_init();
  
  /* 2: Initialize network model context */
  ret_code = user_stai_network_init(network_context);
  /* 3: Set network activations buffers */
  ret_code = stai_network_set_activations(network_context, data_activations, STAI_NETWORK_ACTIVATIONS_NUM);
  

  /* 4: Update the AI input/output buffers */
  /** Set network input/output buffers 
    * If the model uses no-inputs-allocation or no-outputs-allocation, the addresses of the input/output buffers
    * must be set before running the inference.
    * See https://stedgeai-dc.com/assets/embedded-docs/embedded_client_stai_api.html#ref_api_set_io
    * for more details
    */

  // current model uses allocate-inputs, use this part to overwrite the addresses of the input buffers
  /**
  ret_code = stai_network_set_inputs(network_context, data_ins, STAI_NETWORK_IN_NUM);
   */
  // current model uses allocate-outputs, use this part to overwrite the addresses of the output buffers
  /** 
  ret_code = stai_network_set_outputs(network_context, data_outs, STAI_NETWORK_OUT_NUM);
   */

  ret_code = stai_network_get_inputs(network_context, stai_input, &in_length);
  
  ret_code = stai_network_get_outputs(network_context, stai_output, &out_length);
  
  return 0;
}

int aiDeinit(void) {
  stai_return_code ret_code;

  /* 1: Deinitialize network model context */
  ret_code = stai_network_deinit(network_context);
  
  /* 2: Deinitialize runtime library */
  ret_code = stai_runtime_deinit();

  return 0;
}

/* 
 * Run inference
 */
stai_return_code aiRun() {
  stai_return_code ret_code;

#if KWS_PRINT_NET_TIMING
  /** Profiling code to calculate the inference time of the model. You can remove it if not needed */
  static uint32_t inference_nb = 0;
  static uint64_t total_cycles = 0;
  uint32_t start_tick, end_tick, end_dwt = 0;
  struct dwtTime t;
  cyclesCounterInit();

  cyclesCounterStart();
  start_tick = HAL_GetTick();
#endif

  /* Perform the inference */
  ret_code = stai_network_run(network_context, STAI_MODE_SYNC);
  if (ret_code != STAI_SUCCESS) {
      ret_code = stai_network_get_error(network_context);
      LC_PRINT("Inference failed with error code %s\r\n", stai_get_return_code_name(ret_code));
  };
#if KWS_PRINT_NET_TIMING
  /** Continue profiling */
  end_dwt = cyclesCounterEnd();
  total_cycles += end_dwt;
  end_tick = HAL_GetTick();
  dwtCyclesToTime(end_dwt, &t);
  inference_nb++;

  LC_PRINT("KWS_NET n=%" PRIu32 " dwt_ms=%d.%03d systick_ms=%" PRIu32 " cycles=%" PRIu32 " avg_cycles=%" PRIu32 "\r\n",
           inference_nb,
           t.s * 1000 + t.ms,
           t.us,
           end_tick - start_tick,
           end_dwt,
           (uint32_t)(total_cycles / inference_nb));
#endif
  return ret_code;
}


int acquire_and_process_data()
{
  /* USER CODE BEGIN acquire_and_process_data */
  if ((in_length != STAI_NETWORK_IN_NUM) || (stai_input[0] == NULL)) {
    LC_PRINT("KWS input buffer unavailable\r\n");
    return -1;
  }

  return KWS_LiveDemo_FillInput((int8_t *)stai_input[0], STAI_NETWORK_IN_1_SIZE_BYTES);
  
  /* USER CODE END acquire_and_process_data */
}

int post_process()
{
  /* USER CODE BEGIN post_process */
  if ((out_length != STAI_NETWORK_OUT_NUM) || (stai_output[0] == NULL)) {
    LC_PRINT("KWS output buffer unavailable\r\n");
    return -1;
  }

  KWS_Result result = KWS_LiveDemo_PostProcess((const int8_t *)stai_output[0], STAI_NETWORK_OUT_1_SIZE);
  KWS_LiveDemo_PrintResult(&result);
  return 0;
  
  /* USER CODE END post_process */
}



/* 
 * Example of main loop function
 */
void main_loop() {
  /* USER CODE BEGIN main_loop */
#if KWS_LIVE_USE_250MS_HOP
  if ((in_length != STAI_NETWORK_IN_NUM) || (stai_input[0] == NULL)) {
    LC_PRINT("KWS input buffer unavailable\r\n");
    return;
  }

  LC_PRINT("KWS live sliding window: 1000 ms model window, 250 ms capture hop\r\n");
  if (KWS_AudioCapture_CapturePcm16(s_kws_pcm_window, KWS_FRONTEND_PCM_SAMPLES, 2000U) != 0) {
    LC_PRINT("KWS live sliding window prime capture failed\r\n");
    return;
  }

  while (1) {
    const uint32_t loop_start_ms = HAL_GetTick();
    uint32_t hop_done_ms;
    uint32_t loop_total_ms;
    uint32_t audio_gap_ms;

    if (KWS_AudioCapture_StartPcm16(s_kws_pcm_hop, KWS_FRONTEND_HOP_SAMPLES) != 0) {
      LC_PRINT("KWS hop capture start failed\r\n");
      HAL_Delay(250);
      continue;
    }

    /* Process the current 1s model window while the next 250ms audio hop records. */
    if (KWS_AudioFrontend_ProcessPcm16(s_kws_pcm_window, KWS_FRONTEND_PCM_SAMPLES,
                                       (int8_t *)stai_input[0],
                                       STAI_NETWORK_IN_1_SIZE_BYTES) != 0) {
      (void)KWS_AudioCapture_WaitComplete(1000U);
      HAL_Delay(250);
      continue;
    }
    const uint32_t input_ready_ms = HAL_GetTick();

    if (aiRun() != STAI_SUCCESS) {
      (void)KWS_AudioCapture_WaitComplete(1000U);
      HAL_Delay(250);
      continue;
    }
    const uint32_t inference_done_ms = HAL_GetTick();

    post_process();
    const uint32_t post_done_ms = HAL_GetTick();

    if (KWS_AudioCapture_WaitComplete(1000U) != 0) {
      HAL_Delay(250);
      continue;
    }
    hop_done_ms = KWS_AudioCapture_LastCompleteTick();
    if (hop_done_ms == 0U) {
      hop_done_ms = HAL_GetTick();
    }

    memmove(s_kws_pcm_window,
            &s_kws_pcm_window[KWS_FRONTEND_HOP_SAMPLES],
            (KWS_FRONTEND_PCM_SAMPLES - KWS_FRONTEND_HOP_SAMPLES) * sizeof(s_kws_pcm_window[0]));
    memcpy(&s_kws_pcm_window[KWS_FRONTEND_PCM_SAMPLES - KWS_FRONTEND_HOP_SAMPLES],
           s_kws_pcm_hop,
           KWS_FRONTEND_HOP_SAMPLES * sizeof(s_kws_pcm_hop[0]));

    loop_total_ms = ((uint32_t)(hop_done_ms - loop_start_ms) > (uint32_t)(post_done_ms - loop_start_ms)) ?
                    (uint32_t)(hop_done_ms - loop_start_ms) :
                    (uint32_t)(post_done_ms - loop_start_ms);
    audio_gap_ms = ((uint32_t)(post_done_ms - loop_start_ms) > (uint32_t)(hop_done_ms - loop_start_ms)) ?
                   (uint32_t)((post_done_ms - loop_start_ms) - (hop_done_ms - loop_start_ms)) :
                   0U;

    LC_PRINT("KWS_TIMING input_ms=%" PRIu32 " inference_ms=%" PRIu32 " post_ms=%" PRIu32 " total_ms=%" PRIu32 " capture_ms=%" PRIu32 " preprocess_ms=%" PRIu32 " hop_ms=%" PRIu32 " window_ms=1000 audio_gap_ms=%" PRIu32 "\r\n",
             input_ready_ms - loop_start_ms,
             inference_done_ms - input_ready_ms,
             post_done_ms - inference_done_ms,
             loop_total_ms,
             hop_done_ms - loop_start_ms,
             input_ready_ms - loop_start_ms,
             (uint32_t)KWS_FRONTEND_HOP_MS,
             audio_gap_ms);
  }
#else
  int16_t *current_pcm = s_kws_pcm_a;
  int16_t *next_pcm = s_kws_pcm_b;

  if ((in_length != STAI_NETWORK_IN_NUM) || (stai_input[0] == NULL)) {
    LC_PRINT("KWS input buffer unavailable\r\n");
    return;
  }

  LC_PRINT("KWS live pipeline: priming first 1s audio buffer\r\n");
  if (KWS_AudioCapture_CapturePcm16(current_pcm, KWS_FRONTEND_PCM_SAMPLES, 2000U) != 0) {
    LC_PRINT("KWS live pipeline prime capture failed\r\n");
    return;
  }

  while (1) {
    const uint32_t loop_start_ms = HAL_GetTick();
    uint32_t capture_done_ms;
    uint32_t loop_total_ms;
    int16_t *finished_pcm;

    if (KWS_AudioCapture_StartPcm16(next_pcm, KWS_FRONTEND_PCM_SAMPLES) != 0) {
      LC_PRINT("KWS next capture start failed\r\n");
      HAL_Delay(250);
      continue;
    }

    /* 1 - Pre-process the previous audio window while DMA records the next one */
    if (KWS_AudioFrontend_ProcessPcm16(current_pcm, KWS_FRONTEND_PCM_SAMPLES,
                                       (int8_t *)stai_input[0],
                                       STAI_NETWORK_IN_1_SIZE_BYTES) != 0) {
      (void)KWS_AudioCapture_WaitComplete(2000U);
      HAL_Delay(250);
      continue;
    }
    const uint32_t input_ready_ms = HAL_GetTick();

    /* 2 - Call inference engine */
    if (aiRun() != STAI_SUCCESS) {
      (void)KWS_AudioCapture_WaitComplete(2000U);
      HAL_Delay(250);
      continue;
    }
    const uint32_t inference_done_ms = HAL_GetTick();

    /* 3 - Post-process the predictions */
    post_process();
    const uint32_t post_done_ms = HAL_GetTick();

    if (KWS_AudioCapture_WaitComplete(2000U) != 0) {
      HAL_Delay(250);
      continue;
    }
    capture_done_ms = KWS_AudioCapture_LastCompleteTick();
    if (capture_done_ms == 0U) {
      capture_done_ms = HAL_GetTick();
    }
    loop_total_ms = ((uint32_t)(capture_done_ms - loop_start_ms) > (uint32_t)(post_done_ms - loop_start_ms)) ?
                    (uint32_t)(capture_done_ms - loop_start_ms) :
                    (uint32_t)(post_done_ms - loop_start_ms);

    LC_PRINT("KWS_TIMING input_ms=%" PRIu32 " inference_ms=%" PRIu32 " post_ms=%" PRIu32 " total_ms=%" PRIu32 " capture_ms=%" PRIu32 " preprocess_ms=%" PRIu32 " display_ms=%" PRIu32 "\r\n",
             input_ready_ms - loop_start_ms,
             inference_done_ms - input_ready_ms,
             post_done_ms - inference_done_ms,
             loop_total_ms,
             capture_done_ms - loop_start_ms,
             input_ready_ms - loop_start_ms,
             KWS_LiveDemo_LastDisplayMs());

    finished_pcm = current_pcm;
    current_pcm = next_pcm;
    next_pcm = finished_pcm;
  }
#endif
  
  /* USER CODE END main_loop */
}


/* Entry points --------------------------------------------------------------*/


void STM32CubeAI_Studio_AI_Init(void)
{
    MX_UARTx_Init();
    aiInit();  
    /* USER CODE BEGIN init */
    if (KWS_AudioCapture_Init() != 0) {
      LC_PRINT("KWS live init failed: audio capture\r\n");
    }
    if (KWS_AudioFrontend_Init() != 0) {
      LC_PRINT("KWS live init failed: frontend constants or FFT\r\n");
    }
    if (KWS_LiveDemo_Init() != 0) {
      LC_PRINT("KWS live init failed: post-processing\r\n");
    }
    if (KWS_Max7219_Init() != 0) {
      LC_PRINT("KWS live init failed: MAX7219 display\r\n");
    }
    /* USER CODE END init */
}

void STM32CubeAI_Studio_AI_Process(void)
{
    main_loop();
} 

void STM32CubeAI_Studio_AI_Deinit(void)
{
    aiDeinit();
} 


#ifdef __cplusplus
}
#endif
