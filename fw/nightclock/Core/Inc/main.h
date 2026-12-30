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
#include "stm32u0xx_hal.h"

#include "stm32u0xx_ll_pwr.h"
#include "stm32u0xx_ll_crs.h"
#include "stm32u0xx_ll_rcc.h"
#include "stm32u0xx_ll_bus.h"
#include "stm32u0xx_ll_system.h"
#include "stm32u0xx_ll_exti.h"
#include "stm32u0xx_ll_cortex.h"
#include "stm32u0xx_ll_utils.h"
#include "stm32u0xx_ll_dma.h"
#include "stm32u0xx_ll_rtc.h"
#include "stm32u0xx_ll_gpio.h"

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
#define POWER_STATE_Pin LL_GPIO_PIN_5
#define POWER_STATE_GPIO_Port GPIOA
#define SR_CLK_Pin LL_GPIO_PIN_0
#define SR_CLK_GPIO_Port GPIOB
#define SR_DATA_Pin LL_GPIO_PIN_1
#define SR_DATA_GPIO_Port GPIOB
#define SR_OE_Pin LL_GPIO_PIN_15
#define SR_OE_GPIO_Port GPIOB
#define OPT_INT_Pin LL_GPIO_PIN_15
#define OPT_INT_GPIO_Port GPIOA
#define OPT_INT_EXTI_IRQn EXTI4_15_IRQn
#define BTN0_Pin LL_GPIO_PIN_4
#define BTN0_GPIO_Port GPIOB
#define BTN1_Pin LL_GPIO_PIN_5
#define BTN1_GPIO_Port GPIOB
#define SR_LOCK_Pin LL_GPIO_PIN_6
#define SR_LOCK_GPIO_Port GPIOB
#define SR_CLR_Pin LL_GPIO_PIN_7
#define SR_CLR_GPIO_Port GPIOB
#define BTN2_Pin LL_GPIO_PIN_8
#define BTN2_GPIO_Port GPIOB
#define BTN3_Pin LL_GPIO_PIN_9
#define BTN3_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
