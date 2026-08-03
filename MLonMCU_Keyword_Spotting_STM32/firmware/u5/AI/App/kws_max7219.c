#include "kws_max7219.h"

#include <stddef.h>
#include <stdint.h>

#include "ai_device_adaptor.h"
#include "bsp_ai.h"
#include "main.h"

#define KWS_MAX7219_DEVICES 4U
#define KWS_MAX7219_COLS (KWS_MAX7219_DEVICES * 8U)

/* User wiring:
 * CN16 pin 1 = Arduino A0 = PC0 -> DIN
 * CN16 pin 2 = Arduino A1 = PC2 -> CS
 * CN16 pin 3 = Arduino A2 = PC4 -> CLK
 */
#define KWS_MAX7219_DIN_GPIO_Port GPIOC
#define KWS_MAX7219_DIN_Pin GPIO_PIN_0
#define KWS_MAX7219_CS_GPIO_Port GPIOC
#define KWS_MAX7219_CS_Pin GPIO_PIN_2
#define KWS_MAX7219_CLK_GPIO_Port GPIOC
#define KWS_MAX7219_CLK_Pin GPIO_PIN_4

#define MAX7219_REG_NOOP 0x00U
#define MAX7219_REG_DIGIT0 0x01U
#define MAX7219_REG_DECODE_MODE 0x09U
#define MAX7219_REG_INTENSITY 0x0AU
#define MAX7219_REG_SCAN_LIMIT 0x0BU
#define MAX7219_REG_SHUTDOWN 0x0CU
#define MAX7219_REG_DISPLAY_TEST 0x0FU

static uint32_t s_last_update_ms = 0U;

static const uint8_t font_blank[5] = {0, 0, 0, 0, 0};
static const uint8_t font_0[5] = {0x3e, 0x51, 0x49, 0x45, 0x3e};
static const uint8_t font_1[5] = {0x00, 0x42, 0x7f, 0x40, 0x00};
static const uint8_t font_2[5] = {0x42, 0x61, 0x51, 0x49, 0x46};
static const uint8_t font_3[5] = {0x21, 0x41, 0x45, 0x4b, 0x31};
static const uint8_t font_4[5] = {0x18, 0x14, 0x12, 0x7f, 0x10};
static const uint8_t font_5[5] = {0x27, 0x45, 0x45, 0x45, 0x39};
static const uint8_t font_6[5] = {0x3c, 0x4a, 0x49, 0x49, 0x30};
static const uint8_t font_7[5] = {0x01, 0x71, 0x09, 0x05, 0x03};
static const uint8_t font_8[5] = {0x36, 0x49, 0x49, 0x49, 0x36};
static const uint8_t font_9[5] = {0x06, 0x49, 0x49, 0x29, 0x1e};
static const uint8_t font_a[5] = {0x7e, 0x11, 0x11, 0x11, 0x7e};
static const uint8_t font_b[5] = {0x7f, 0x49, 0x49, 0x49, 0x36};
static const uint8_t font_c[5] = {0x3e, 0x41, 0x41, 0x41, 0x22};
static const uint8_t font_d[5] = {0x7f, 0x41, 0x41, 0x22, 0x1c};
static const uint8_t font_e[5] = {0x7f, 0x49, 0x49, 0x49, 0x41};
static const uint8_t font_f[5] = {0x7f, 0x09, 0x09, 0x09, 0x01};
static const uint8_t font_g[5] = {0x3e, 0x41, 0x49, 0x49, 0x7a};
static const uint8_t font_h[5] = {0x7f, 0x08, 0x08, 0x08, 0x7f};
static const uint8_t font_i[5] = {0x00, 0x41, 0x7f, 0x41, 0x00};
static const uint8_t font_j[5] = {0x20, 0x40, 0x41, 0x3f, 0x01};
static const uint8_t font_k[5] = {0x7f, 0x08, 0x14, 0x22, 0x41};
static const uint8_t font_l[5] = {0x7f, 0x40, 0x40, 0x40, 0x40};
static const uint8_t font_m[5] = {0x7f, 0x02, 0x0c, 0x02, 0x7f};
static const uint8_t font_n[5] = {0x7f, 0x04, 0x08, 0x10, 0x7f};
static const uint8_t font_o[5] = {0x3e, 0x41, 0x41, 0x41, 0x3e};
static const uint8_t font_p[5] = {0x7f, 0x09, 0x09, 0x09, 0x06};
static const uint8_t font_q[5] = {0x3e, 0x41, 0x51, 0x21, 0x5e};
static const uint8_t font_r[5] = {0x7f, 0x09, 0x19, 0x29, 0x46};
static const uint8_t font_s[5] = {0x46, 0x49, 0x49, 0x49, 0x31};
static const uint8_t font_t[5] = {0x01, 0x01, 0x7f, 0x01, 0x01};
static const uint8_t font_u[5] = {0x3f, 0x40, 0x40, 0x40, 0x3f};
static const uint8_t font_v[5] = {0x1f, 0x20, 0x40, 0x20, 0x1f};
static const uint8_t font_w[5] = {0x7f, 0x20, 0x18, 0x20, 0x7f};
static const uint8_t font_x[5] = {0x63, 0x14, 0x08, 0x14, 0x63};
static const uint8_t font_y[5] = {0x07, 0x08, 0x70, 0x08, 0x07};
static const uint8_t font_z[5] = {0x61, 0x51, 0x49, 0x45, 0x43};

static const uint8_t *glyph_for_char(char c)
{
  if ((c >= 'a') && (c <= 'z')) {
    c = (char)(c - ('a' - 'A'));
  }
  switch (c) {
  case '0': return font_0;
  case '1': return font_1;
  case '2': return font_2;
  case '3': return font_3;
  case '4': return font_4;
  case '5': return font_5;
  case '6': return font_6;
  case '7': return font_7;
  case '8': return font_8;
  case '9': return font_9;
  case 'A': return font_a;
  case 'B': return font_b;
  case 'C': return font_c;
  case 'D': return font_d;
  case 'E': return font_e;
  case 'F': return font_f;
  case 'G': return font_g;
  case 'H': return font_h;
  case 'I': return font_i;
  case 'J': return font_j;
  case 'K': return font_k;
  case 'L': return font_l;
  case 'M': return font_m;
  case 'N': return font_n;
  case 'O': return font_o;
  case 'P': return font_p;
  case 'Q': return font_q;
  case 'R': return font_r;
  case 'S': return font_s;
  case 'T': return font_t;
  case 'U': return font_u;
  case 'V': return font_v;
  case 'W': return font_w;
  case 'X': return font_x;
  case 'Y': return font_y;
  case 'Z': return font_z;
  default: return font_blank;
  }
}

static void max7219_delay(void)
{
  __NOP();
  __NOP();
}

static void max7219_write_pin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
  HAL_GPIO_WritePin(port, pin, state);
}

static void max7219_send_byte(uint8_t value)
{
  for (uint8_t mask = 0x80U; mask != 0U; mask >>= 1U) {
    max7219_write_pin(KWS_MAX7219_CLK_GPIO_Port, KWS_MAX7219_CLK_Pin, GPIO_PIN_RESET);
    max7219_write_pin(KWS_MAX7219_DIN_GPIO_Port, KWS_MAX7219_DIN_Pin,
                      ((value & mask) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    max7219_delay();
    max7219_write_pin(KWS_MAX7219_CLK_GPIO_Port, KWS_MAX7219_CLK_Pin, GPIO_PIN_SET);
    max7219_delay();
  }
}

static void max7219_send_all(uint8_t reg, uint8_t data)
{
  max7219_write_pin(KWS_MAX7219_CS_GPIO_Port, KWS_MAX7219_CS_Pin, GPIO_PIN_RESET);
  for (uint32_t device = 0; device < KWS_MAX7219_DEVICES; ++device) {
    max7219_send_byte(reg);
    max7219_send_byte(data);
  }
  max7219_write_pin(KWS_MAX7219_CS_GPIO_Port, KWS_MAX7219_CS_Pin, GPIO_PIN_SET);
}

static void max7219_send_row(const uint8_t row_bytes[KWS_MAX7219_DEVICES], uint8_t row)
{
  max7219_write_pin(KWS_MAX7219_CS_GPIO_Port, KWS_MAX7219_CS_Pin, GPIO_PIN_RESET);
  for (int32_t device = (int32_t)KWS_MAX7219_DEVICES - 1; device >= 0; --device) {
    max7219_send_byte((uint8_t)(MAX7219_REG_DIGIT0 + row));
    max7219_send_byte(row_bytes[device]);
  }
  max7219_write_pin(KWS_MAX7219_CS_GPIO_Port, KWS_MAX7219_CS_Pin, GPIO_PIN_SET);
}

static void max7219_clear(void)
{
  for (uint8_t row = 0; row < 8U; ++row) {
    max7219_send_all((uint8_t)(MAX7219_REG_DIGIT0 + row), 0x00U);
  }
}

static const char *short_label(const char *word)
{
  if (word == 0) {
    return "";
  }
  if (word[0] == 'b' && word[1] == 'a') { return "BACK"; }
  if (word[0] == 'f' && word[1] == 'o' && word[2] == 'r') { return "FORW"; }
  if (word[0] == 'f' && word[1] == 'o' && word[2] == 'l') { return "FOLL"; }
  if (word[0] == 'v') { return "VIS"; }
  return word;
}

static void render_text_columns(const char *word, uint8_t columns[KWS_MAX7219_COLS])
{
  const char *label = short_label(word);
  uint32_t col = 1U;

  for (uint32_t i = 0U; (label[i] != '\0') && (col + 5U < KWS_MAX7219_COLS); ++i) {
    const uint8_t *glyph = glyph_for_char(label[i]);
    for (uint32_t g = 0U; g < 5U; ++g) {
      columns[col++] = glyph[g];
    }
    if (col < KWS_MAX7219_COLS) {
      columns[col++] = 0x00U;
    }
  }
}

int KWS_Max7219_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOC, KWS_MAX7219_DIN_Pin | KWS_MAX7219_CS_Pin | KWS_MAX7219_CLK_Pin,
                    GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = KWS_MAX7219_DIN_Pin | KWS_MAX7219_CS_Pin | KWS_MAX7219_CLK_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  max7219_write_pin(KWS_MAX7219_CS_GPIO_Port, KWS_MAX7219_CS_Pin, GPIO_PIN_SET);
  max7219_send_all(MAX7219_REG_DISPLAY_TEST, 0x00U);
  max7219_send_all(MAX7219_REG_DECODE_MODE, 0x00U);
  max7219_send_all(MAX7219_REG_SCAN_LIMIT, 0x07U);
  max7219_send_all(MAX7219_REG_INTENSITY, 0x01U);
  max7219_send_all(MAX7219_REG_SHUTDOWN, 0x01U);
  max7219_clear();

  LC_PRINT("MAX7219 ready: DIN=PC0/CN16-1 CS=PC2/CN16-2 CLK=PC4/CN16-3 devices=%lu\r\n",
           (unsigned long)KWS_MAX7219_DEVICES);
  return 0;
}

uint32_t KWS_Max7219_ShowWord(const char *word)
{
  uint8_t columns[KWS_MAX7219_COLS] = {0};
  const uint32_t start = HAL_GetTick();

  render_text_columns(word, columns);

  for (uint8_t row = 0U; row < 8U; ++row) {
    uint8_t row_bytes[KWS_MAX7219_DEVICES] = {0};
    for (uint32_t col = 0U; col < KWS_MAX7219_COLS; ++col) {
      if ((columns[col] & (1U << row)) != 0U) {
        const uint32_t mapped_col = (KWS_MAX7219_COLS - 1U) - col;
        row_bytes[mapped_col / 8U] |= (uint8_t)(1U << (mapped_col % 8U));
      }
    }
    max7219_send_row(row_bytes, row);
  }

  s_last_update_ms = HAL_GetTick() - start;
  return s_last_update_ms;
}

uint32_t KWS_Max7219_LastUpdateMs(void)
{
  return s_last_update_ms;
}
