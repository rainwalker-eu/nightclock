/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l0xx_hal.h"

#include "stm32l0xx_ll_adc.h"
#include "stm32l0xx_ll_i2c.h"
#include "stm32l0xx_ll_crs.h"
#include "stm32l0xx_ll_rcc.h"
#include "stm32l0xx_ll_bus.h"
#include "stm32l0xx_ll_system.h"
#include "stm32l0xx_ll_exti.h"
#include "stm32l0xx_ll_cortex.h"
#include "stm32l0xx_ll_utils.h"
#include "stm32l0xx_ll_pwr.h"
#include "stm32l0xx_ll_dma.h"
#include "stm32l0xx_ll_rtc.h"
#include "stm32l0xx_ll_gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define POWER_STATE_Pin LL_GPIO_PIN_13
#define POWER_STATE_GPIO_Port GPIOC
#define SEG_E4_Pin LL_GPIO_PIN_0
#define SEG_E4_GPIO_Port GPIOH
#define VLED_SENSE_Pin LL_GPIO_PIN_0
#define VLED_SENSE_GPIO_Port GPIOC
#define SEG_F4_Pin LL_GPIO_PIN_1
#define SEG_F4_GPIO_Port GPIOC
#define SEG_G4_Pin LL_GPIO_PIN_2
#define SEG_G4_GPIO_Port GPIOC
#define BTN1_Pin LL_GPIO_PIN_3
#define BTN1_GPIO_Port GPIOC
#define SEG_A1_Pin LL_GPIO_PIN_0
#define SEG_A1_GPIO_Port GPIOA
#define SEG_B1_Pin LL_GPIO_PIN_1
#define SEG_B1_GPIO_Port GPIOA
#define SEG_C1_Pin LL_GPIO_PIN_2
#define SEG_C1_GPIO_Port GPIOA
#define SEG_D1_Pin LL_GPIO_PIN_3
#define SEG_D1_GPIO_Port GPIOA
#define SEG_E1_Pin LL_GPIO_PIN_4
#define SEG_E1_GPIO_Port GPIOA
#define SEG_F1_Pin LL_GPIO_PIN_5
#define SEG_F1_GPIO_Port GPIOA
#define SEG_G1_Pin LL_GPIO_PIN_6
#define SEG_G1_GPIO_Port GPIOA
#define SEG_A2_Pin LL_GPIO_PIN_7
#define SEG_A2_GPIO_Port GPIOA
#define BTN2_Pin LL_GPIO_PIN_4
#define BTN2_GPIO_Port GPIOC
#define BTN3_Pin LL_GPIO_PIN_5
#define BTN3_GPIO_Port GPIOC
#define SEG_E2_Pin LL_GPIO_PIN_0
#define SEG_E2_GPIO_Port GPIOB
#define SEG_F2_Pin LL_GPIO_PIN_1
#define SEG_F2_GPIO_Port GPIOB
#define SEG_G2_Pin LL_GPIO_PIN_2
#define SEG_G2_GPIO_Port GPIOB
#define SEG_F3_Pin LL_GPIO_PIN_10
#define SEG_F3_GPIO_Port GPIOB
#define SEG_G3_Pin LL_GPIO_PIN_11
#define SEG_G3_GPIO_Port GPIOB
#define SEG_A4_Pin LL_GPIO_PIN_12
#define SEG_A4_GPIO_Port GPIOB
#define SEG_B4_Pin LL_GPIO_PIN_13
#define SEG_B4_GPIO_Port GPIOB
#define SEG_C4_Pin LL_GPIO_PIN_14
#define SEG_C4_GPIO_Port GPIOB
#define SEG_D4_Pin LL_GPIO_PIN_15
#define SEG_D4_GPIO_Port GPIOB
#define FB_B2_Pin LL_GPIO_PIN_6
#define FB_B2_GPIO_Port GPIOC
#define FB_B1_Pin LL_GPIO_PIN_7
#define FB_B1_GPIO_Port GPIOC
#define FB_B0_Pin LL_GPIO_PIN_8
#define FB_B0_GPIO_Port GPIOC
#define FB_B3_Pin LL_GPIO_PIN_9
#define FB_B3_GPIO_Port GPIOC
#define SEG_B2_Pin LL_GPIO_PIN_8
#define SEG_B2_GPIO_Port GPIOA
#define SEG_C2_Pin LL_GPIO_PIN_9
#define SEG_C2_GPIO_Port GPIOA
#define SEG_D2_Pin LL_GPIO_PIN_10
#define SEG_D2_GPIO_Port GPIOA
#define OPT_INT_Pin LL_GPIO_PIN_15
#define OPT_INT_GPIO_Port GPIOA
#define OPT_INT_EXTI_IRQn EXTI4_15_IRQn
#define FB_B4_Pin LL_GPIO_PIN_10
#define FB_B4_GPIO_Port GPIOC
#define FB_B5_Pin LL_GPIO_PIN_11
#define FB_B5_GPIO_Port GPIOC
#define FB_B6_Pin LL_GPIO_PIN_12
#define FB_B6_GPIO_Port GPIOC
#define BTN0_Pin LL_GPIO_PIN_2
#define BTN0_GPIO_Port GPIOD
#define SEG_A3_Pin LL_GPIO_PIN_3
#define SEG_A3_GPIO_Port GPIOB
#define SEG_B3_Pin LL_GPIO_PIN_4
#define SEG_B3_GPIO_Port GPIOB
#define SEG_C3_Pin LL_GPIO_PIN_5
#define SEG_C3_GPIO_Port GPIOB
#define SEG_D3_Pin LL_GPIO_PIN_8
#define SEG_D3_GPIO_Port GPIOB
#define SEG_E3_Pin LL_GPIO_PIN_9
#define SEG_E3_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
