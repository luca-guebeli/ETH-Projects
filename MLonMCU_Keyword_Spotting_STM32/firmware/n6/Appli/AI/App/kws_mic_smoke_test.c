/**
  ******************************************************************************
  * @file    kws_mic_smoke_test.c
  * @brief   Blocking PDM capture smoke test for X-NUCLEO-CCA02M2 on STM32N6.
  ******************************************************************************
  */

#include "kws_mic_smoke_test.h"

#if (KWS_MIC_SMOKE_TEST_ENABLE == 1)

#include "main.h"
#include "ai_device_adaptor.h"
#include "stm32n6xx_hal_sai.h"

#include <limits.h>
#include <stdint.h>

#define KWS_MIC_PDM_CLOCK_KHZ          2048U
#define KWS_MIC_SAI_FRAME_LENGTH       16U
#define KWS_MIC_PDM_DECIMATION         128U
#define KWS_MIC_CAPTURE_WORDS          2048U
#define KWS_MIC_CAPTURE_TIMEOUT_MS     200U
#define KWS_MIC_PRINT_PERIOD_MS        250U
#define KWS_MIC_RAW_PRINT_BLOCKS       4U
#define KWS_MIC_RAW_PRINT_PERIOD_BLOCKS 16U
#define KWS_MIC_RAW_PRINT_WORDS        8U

/* Default wiring for the first N6 bring-up:
 *   CCA02M2 MIC_CLK_NUCLEO -> PE2, CN15 pin 30, SAI1 PDM clock 1
 *   CCA02M2 MIC_PDM12      -> PB2, CN15 pin 10, SAI1 PDM data 1
 */
#define KWS_MIC_CLK_GPIO_PORT          GPIOE
#define KWS_MIC_CLK_GPIO_PIN           GPIO_PIN_2
#define KWS_MIC_DATA_GPIO_PORT         GPIOB
#define KWS_MIC_DATA_GPIO_PIN          GPIO_PIN_2
#define KWS_MIC_CLK_GPIO_AF            GPIO_AF2_SAI1
#define KWS_MIC_DATA_GPIO_AF           GPIO_AF2_SAI1
#define KWS_MIC_SAI_PDM_CLOCK_ENABLE   SAI_PDM_CLOCK1_ENABLE

static SAI_HandleTypeDef hmic_sai;
static uint16_t pdm_words[KWS_MIC_CAPTURE_WORDS];

typedef struct
{
  const char *name;
  GPIO_TypeDef *port;
  uint16_t pin;
} MicProbePin;

static const MicProbePin mic_probe_pins[] =
{
  {"DATA_PB2_CN15_10", GPIOB, GPIO_PIN_2},
  {"CLK_PE2_CN15_30", GPIOE, GPIO_PIN_2},
  {"ALT_PE1_CN15_24", GPIOE, GPIO_PIN_1},
  {"ALT_PD12_CN15_21", GPIOD, GPIO_PIN_12},
  {"ALT_PB7_CN15_12", GPIOB, GPIO_PIN_7},
};

static uint32_t popcount16(uint16_t value)
{
  uint32_t count = 0U;

  while (value != 0U)
  {
    count += (uint32_t)(value & 1U);
    value >>= 1;
  }

  return count;
}

static void mic_probe_enable_gpio_clocks(void)
{
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
}

static uint32_t mic_count_high_reads(GPIO_TypeDef *port, uint16_t pin)
{
  uint32_t high_count = 0U;

  for (uint32_t i = 0U; i < 32U; ++i)
  {
    if (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_SET)
    {
      high_count++;
    }
    HAL_Delay(1U);
  }

  return high_count;
}

static void mic_probe_one_pin(const MicProbePin *probe)
{
  GPIO_InitTypeDef gpio = {0};
  uint32_t nopull_high;
  uint32_t pulldown_high;
  uint32_t pullup_high;

  HAL_GPIO_ConfigPinAttributes(probe->port, probe->pin, GPIO_PIN_SEC | GPIO_PIN_NPRIV);

  gpio.Pin = probe->pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;

  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(probe->port, &gpio);
  HAL_Delay(5U);
  nopull_high = mic_count_high_reads(probe->port, probe->pin);

  gpio.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(probe->port, &gpio);
  HAL_Delay(5U);
  pulldown_high = mic_count_high_reads(probe->port, probe->pin);

  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(probe->port, &gpio);
  HAL_Delay(5U);
  pullup_high = mic_count_high_reads(probe->port, probe->pin);

  LC_PRINT("MIC GPIO probe %-16s high/32: nopull=%lu pulldown=%lu pullup=%lu\r\n",
           probe->name,
           (unsigned long)nopull_high,
           (unsigned long)pulldown_high,
           (unsigned long)pullup_high);
}

static void mic_probe_gpio_levels(void)
{
  mic_probe_enable_gpio_clocks();

  LC_PRINT("MIC: GPIO probe before SAI alternate-function setup\r\n");
  for (uint32_t i = 0U; i < (uint32_t)(sizeof(mic_probe_pins) / sizeof(mic_probe_pins[0])); ++i)
  {
    mic_probe_one_pin(&mic_probe_pins[i]);
  }
}

static void mic_gpio_init(void)
{
  GPIO_InitTypeDef gpio = {0};

  mic_probe_enable_gpio_clocks();

  HAL_GPIO_ConfigPinAttributes(KWS_MIC_CLK_GPIO_PORT, KWS_MIC_CLK_GPIO_PIN, GPIO_PIN_SEC | GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(KWS_MIC_DATA_GPIO_PORT, KWS_MIC_DATA_GPIO_PIN, GPIO_PIN_SEC | GPIO_PIN_NPRIV);

  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;

  gpio.Pin = KWS_MIC_CLK_GPIO_PIN;
  gpio.Alternate = KWS_MIC_CLK_GPIO_AF;
  HAL_GPIO_Init(KWS_MIC_CLK_GPIO_PORT, &gpio);

  gpio.Pin = KWS_MIC_DATA_GPIO_PIN;
  gpio.Alternate = KWS_MIC_DATA_GPIO_AF;
  HAL_GPIO_Init(KWS_MIC_DATA_GPIO_PORT, &gpio);
}

static uint32_t mic_get_gpio_af(GPIO_TypeDef *port, uint16_t pin)
{
  uint32_t pin_index = 0U;

  while (((uint32_t)pin & (1UL << pin_index)) == 0U)
  {
    pin_index++;
  }

  return (port->AFR[pin_index >> 3U] >> ((pin_index & 7U) * 4U)) & 0x0fU;
}

static void mic_sai_clock_init(void)
{
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_SAI1, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV);
  __HAL_RCC_SAI1_CONFIG(RCC_SAI1CLKSOURCE_PCLK2);
  __HAL_RCC_SAI1_CLK_ENABLE();
}

int KWS_MicSmokeTest_Init(void)
{
  mic_probe_gpio_levels();
  mic_sai_clock_init();
  mic_gpio_init();

  hmic_sai.Instance = SAI1_Block_A;
  hmic_sai.Init.Protocol = SAI_FREE_PROTOCOL;
  hmic_sai.Init.AudioMode = SAI_MODEMASTER_RX;
  hmic_sai.Init.DataSize = SAI_DATASIZE_16;
  hmic_sai.Init.FirstBit = SAI_FIRSTBIT_MSB;
  hmic_sai.Init.ClockStrobing = SAI_CLOCKSTROBING_FALLINGEDGE;
  hmic_sai.Init.Synchro = SAI_ASYNCHRONOUS;
  hmic_sai.Init.SynchroExt = SAI_SYNCEXT_DISABLE;
  hmic_sai.Init.MckOutput = SAI_MCK_OUTPUT_DISABLE;
  hmic_sai.Init.OutputDrive = SAI_OUTPUTDRIVE_DISABLE;
  hmic_sai.Init.NoDivider = SAI_MASTERDIVIDER_DISABLE;
  hmic_sai.Init.FIFOThreshold = SAI_FIFOTHRESHOLD_EMPTY;
  hmic_sai.Init.AudioFrequency = ((KWS_MIC_PDM_CLOCK_KHZ * 1000U) / KWS_MIC_SAI_FRAME_LENGTH) * 2U;
  hmic_sai.Init.MckOverSampling = SAI_MCK_OVERSAMPLING_DISABLE;
  hmic_sai.Init.MonoStereoMode = SAI_STEREOMODE;
  hmic_sai.Init.CompandingMode = SAI_NOCOMPANDING;
  hmic_sai.Init.TriState = SAI_OUTPUT_NOTRELEASED;
  hmic_sai.Init.PdmInit.Activation = ENABLE;
  hmic_sai.Init.PdmInit.MicPairsNbr = 1U;
  hmic_sai.Init.PdmInit.ClockEnable = KWS_MIC_SAI_PDM_CLOCK_ENABLE;

  hmic_sai.FrameInit.FrameLength = KWS_MIC_SAI_FRAME_LENGTH;
  hmic_sai.FrameInit.ActiveFrameLength = 1U;
  hmic_sai.FrameInit.FSDefinition = SAI_FS_STARTFRAME;
  hmic_sai.FrameInit.FSPolarity = SAI_FS_ACTIVE_HIGH;
  hmic_sai.FrameInit.FSOffset = SAI_FS_FIRSTBIT;

  hmic_sai.SlotInit.FirstBitOffset = 0U;
  hmic_sai.SlotInit.SlotSize = SAI_SLOTSIZE_DATASIZE;
  hmic_sai.SlotInit.SlotNumber = 1U;
  hmic_sai.SlotInit.SlotActive = 0x00000003U;

  if (HAL_SAI_Init(&hmic_sai) != HAL_OK)
  {
    LC_PRINT("MIC: HAL_SAI_Init failed, error=0x%08lx\r\n", hmic_sai.ErrorCode);
    return -1;
  }

  LC_PRINT("MIC: SAI1/PDM smoke test ready, PDM clock target=%lu kHz, clk_af=%lu, data_af=%lu, PDMCR=0x%08lx\r\n",
           (unsigned long)KWS_MIC_PDM_CLOCK_KHZ,
           (unsigned long)mic_get_gpio_af(KWS_MIC_CLK_GPIO_PORT, KWS_MIC_CLK_GPIO_PIN),
           (unsigned long)mic_get_gpio_af(KWS_MIC_DATA_GPIO_PORT, KWS_MIC_DATA_GPIO_PIN),
           (unsigned long)SAI1->PDMCR);
  LC_PRINT("MIC: wiring expected: CLK=PE2/CN15-30, DATA=PB2/CN15-10, GND+3V3 common\r\n");
  return 0;
}

void KWS_MicSmokeTest_RunForever(void)
{
  uint32_t block = 0U;

  LC_PRINT("\r\nMIC: smoke-test firmware booted; starting SAI/PDM setup\r\n");
  LC_PRINT("MIC: waiting 4s before GPIO probe so the serial terminal can attach\r\n");
  HAL_Delay(4000);

  if (KWS_MicSmokeTest_Init() != 0)
  {
    LC_PRINT("MIC: init failed; stopping before AI loop\r\n");
    while (1)
    {
      HAL_Delay(1000);
    }
  }

  while (1)
  {
    const HAL_StatusTypeDef status = HAL_SAI_Receive(&hmic_sai,
                                                     (uint8_t *)pdm_words,
                                                     KWS_MIC_CAPTURE_WORDS,
                                                     KWS_MIC_CAPTURE_TIMEOUT_MS);
    if (status != HAL_OK)
    {
      LC_PRINT("MIC: capture failed, hal=%d, sai_error=0x%08lx\r\n", (int)status, hmic_sai.ErrorCode);
      HAL_Delay(1000);
      continue;
    }

    if ((block < KWS_MIC_RAW_PRINT_BLOCKS) || ((block % KWS_MIC_RAW_PRINT_PERIOD_BLOCKS) == 0U))
    {
      LC_PRINT("MIC raw[%lu]:", (unsigned long)block);
      for (uint32_t i = 0U; (i < KWS_MIC_RAW_PRINT_WORDS) && (i < KWS_MIC_CAPTURE_WORDS); ++i)
      {
        LC_PRINT(" %04x", (unsigned int)pdm_words[i]);
      }
      LC_PRINT("\r\n");
    }

    int32_t min_sample = INT32_MAX;
    int32_t max_sample = INT32_MIN;
    int64_t sum_abs = 0;
    int64_t sum_sample = 0;
    uint32_t pdm_ones = 0U;
    uint32_t full_ones_words = 0U;
    uint32_t pcm_count = 0U;
    uint32_t bit_bucket = 0U;
    uint32_t bit_count = 0U;

    for (uint32_t i = 0U; i < KWS_MIC_CAPTURE_WORDS; ++i)
    {
      const uint32_t ones = popcount16(pdm_words[i]);
      pdm_ones += ones;
      if (pdm_words[i] == 0xffffU)
      {
        full_ones_words++;
      }
      bit_bucket += ones;
      bit_count += 16U;

      if (bit_count >= KWS_MIC_PDM_DECIMATION)
      {
        const int32_t centered = ((int32_t)bit_bucket - (int32_t)(bit_count / 2U)) * 512;
        const int32_t abs_centered = (centered < 0) ? -centered : centered;

        if (centered < min_sample)
        {
          min_sample = centered;
        }
        if (centered > max_sample)
        {
          max_sample = centered;
        }

        sum_abs += abs_centered;
        sum_sample += centered;
        pcm_count++;
        bit_bucket = 0U;
        bit_count = 0U;
      }
    }

    if (pcm_count == 0U)
    {
      pcm_count = 1U;
    }

    const uint32_t total_bits = KWS_MIC_CAPTURE_WORDS * 16U;
    const int32_t dc = (int32_t)(sum_sample / (int64_t)pcm_count);
    const int32_t mean_abs = (int32_t)(sum_abs / (int64_t)pcm_count);
    const uint32_t density_permille = (pdm_ones * 1000U) / total_bits;

    LC_PRINT("MIC[%lu]: density=%lu/1000 dc=%ld mean_abs=%ld min=%ld max=%ld samples=%lu\r\n",
             (unsigned long)block++,
             (unsigned long)density_permille,
             (long)dc,
             (long)mean_abs,
             (long)min_sample,
             (long)max_sample,
             (unsigned long)pcm_count);

    if (full_ones_words == KWS_MIC_CAPTURE_WORDS)
    {
      LC_PRINT("MIC warn[%lu]: every raw PDM word is ffff; DATA line is stuck high or wrong pin/source route\r\n",
               (unsigned long)block);
    }

    HAL_Delay(KWS_MIC_PRINT_PERIOD_MS);
  }
}

#endif /* KWS_MIC_SMOKE_TEST_ENABLE */
