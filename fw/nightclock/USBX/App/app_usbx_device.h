/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    app_usbx_device.h
  * @author  MCD Application Team
  * @brief   USBX Device applicative header file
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
#ifndef __APP_USBX_DEVICE_H__
#define __APP_USBX_DEVICE_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "ux_api.h"
#include "ux_device_cdc_acm.h"
#include "ux_device_descriptors.h"
#include "ux_dcd_stm32.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
#define UX_DEVICE_APP_MEM_POOL_SIZE         1024
#define USBX_DEVICE_MEMORY_STACK_SIZE       512

/* USER CODE BEGIN EC */
// CubeMX regenerates these USBX pool sizes to small defaults (1024 / 512). The
// 512-byte pool passed to ux_system_initialize() is far too small for the CDC
// ACM device: the class allocation fails, leaving a NULL task function that
// _ux_device_stack_tasks_run() then calls -> HardFault at 0x00000000 (dead USB,
// the loop never progresses). Restore the known-good 8 KB pool here so it
// survives regeneration; the .ioc does not carry this setting. The buffer size
// and the size handed to ux_system_initialize() must match.
#undef UX_DEVICE_APP_MEM_POOL_SIZE
#define UX_DEVICE_APP_MEM_POOL_SIZE         8192
#undef USBX_DEVICE_MEMORY_STACK_SIZE
#define USBX_DEVICE_MEMORY_STACK_SIZE       8192
/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
UINT MX_USBX_Device_Init(VOID);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

#ifdef __cplusplus
}
#endif
#endif /* __APP_USBX_DEVICE_H__ */
