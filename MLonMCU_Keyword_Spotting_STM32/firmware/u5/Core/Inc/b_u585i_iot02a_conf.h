/**
  ******************************************************************************
  * @file    b_u585i_iot02a_conf.h
  * @brief   Local BSP configuration for the B-U585I-IOT02A audio input driver.
  ******************************************************************************
  */

#ifndef B_U585I_IOT02A_CONF_H
#define B_U585I_IOT02A_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32u5xx_hal.h"

#define USE_BSP_COM_FEATURE            0U
#define USE_COM_LOG                    0U
#define EEPROM_MAX_TRIALS              3000U
#define BSP_BUTTON_USER_IT_PRIORITY    15U
#define BSP_AUDIO_IN_IT_PRIORITY       15U
#define BSP_CAMERA_IT_PRIORITY         14U
#define BUS_I2C1_FREQUENCY             100000UL
#define BUS_I2C2_FREQUENCY             100000UL
#define USE_BSP_USBPD_PWR_TRACE        0U

#ifdef __cplusplus
}
#endif

#endif /* B_U585I_IOT02A_CONF_H */
