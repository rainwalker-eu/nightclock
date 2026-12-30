/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32u0xx_it.c
  * @brief   Interrupt Service Routines.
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

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "stm32u0xx_it.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
// Defined in App/power.c (App/ is not on this translation unit's include path,
// so forward-declare rather than include power.h).
extern bool power_usb_unplugged(void);
extern bool power_on_battery_raw(void);
// Defined in App/app.c; cleared each awake-loop iteration. Climbs only if the
// USB IRQ storms while the main loop is starved (see USB_DRD_FS_IRQHandler).
extern volatile uint32_t g_usb_isr_count;
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */

/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
extern PCD_HandleTypeDef hpcd_USB_DRD_FS;
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/******************************************************************************/
/*           Cortex Processor Interruption and Exception Handlers          */
/******************************************************************************/
/**
  * @brief This function handles Non maskable interrupt.
  */
void NMI_Handler(void)
{
  /* USER CODE BEGIN NonMaskableInt_IRQn 0 */

  /* USER CODE END NonMaskableInt_IRQn 0 */
  /* USER CODE BEGIN NonMaskableInt_IRQn 1 */
   while (1)
  {
  }
  /* USER CODE END NonMaskableInt_IRQn 1 */
}

/**
  * @brief This function handles Hard fault interrupt.
  */
void HardFault_Handler(void)
{
  /* USER CODE BEGIN HardFault_IRQn 0 */

  /* USER CODE END HardFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_HardFault_IRQn 0 */
    /* USER CODE END W1_HardFault_IRQn 0 */
  }
}

/**
  * @brief This function handles System service call via SVC instruction.
  */
void SVC_Handler(void)
{
  /* USER CODE BEGIN SVCall_IRQn 0 */

  /* USER CODE END SVCall_IRQn 0 */
  /* USER CODE BEGIN SVCall_IRQn 1 */

  /* USER CODE END SVCall_IRQn 1 */
}

/**
  * @brief This function handles Pendable request for system service.
  */
void PendSV_Handler(void)
{
  /* USER CODE BEGIN PendSV_IRQn 0 */

  /* USER CODE END PendSV_IRQn 0 */
  /* USER CODE BEGIN PendSV_IRQn 1 */

  /* USER CODE END PendSV_IRQn 1 */
}

/**
  * @brief This function handles System tick timer.
  */
void SysTick_Handler(void)
{
  /* USER CODE BEGIN SysTick_IRQn 0 */

  /* USER CODE END SysTick_IRQn 0 */
  HAL_IncTick();
  /* USER CODE BEGIN SysTick_IRQn 1 */

  /* USER CODE END SysTick_IRQn 1 */
}

/******************************************************************************/
/* STM32U0xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32u0xx.s).                    */
/******************************************************************************/

/**
  * @brief This function handles EXTI line 4 to 15 interrupts.
  */
void EXTI4_15_IRQHandler(void)
{
  /* USER CODE BEGIN EXTI4_15_IRQn 0 */
  // PA5 (POWER_STATE) falling edge = TPS2116 switched to battery = USB
  // unplugged. Armed at higher priority than the USB IRQ (see
  // power_enable_unplug_exti), so this preempts a hung USB ISR and reboots us
  // into the clean battery path.
  if (LL_EXTI_IsActiveFallingFlag_0_31(LL_EXTI_LINE_5) != RESET) {
    LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_5);
    NVIC_SystemReset();
  }
  // Buttons (PB4/5/8/9, lines 4/5/8/9, rising) wake the MCU from STOP in battery
  // mode; the wake itself is the effect, so just clear the pending flags.
  //
  // Clear UNCONDITIONALLY — do NOT gate on LL_EXTI_IsActiveRisingFlag_0_31(mask):
  // that macro tests READ_BIT(RPR1, mask) == mask, i.e. an EXACT match of ALL
  // bits in the mask. With a multi-line mask it returns false whenever only one
  // line is pending, so the flag is never cleared and this shared IRQ storms
  // forever (observed: RPR1=0x100, BTN2 alone, ISR spinning). Clearing an
  // already-clear line is a harmless write.
  LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_4 | LL_EXTI_LINE_5 |
                               LL_EXTI_LINE_8 | LL_EXTI_LINE_9);
  // OPT3001 INT (PA15, line 15) falling = ambient left the comparator window;
  // wakes us from STOP in battery mode. Clear the flag — the wake is the effect,
  // the main loop re-reads lux and re-arms the window. (Armed only on battery;
  // harmless to clear otherwise.)
  LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_15);
  /* USER CODE END EXTI4_15_IRQn 0 */
  if (LL_EXTI_IsActiveRisingFlag_0_31(LL_EXTI_LINE_15) != RESET)
  {
    LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_15);
    /* USER CODE BEGIN LL_EXTI_LINE_15_RISING */

    /* USER CODE END LL_EXTI_LINE_15_RISING */
  }
  /* USER CODE BEGIN EXTI4_15_IRQn 1 */

  /* USER CODE END EXTI4_15_IRQn 1 */
}

/**
  * @brief This function handles USB FS global interrupt.
  */
void USB_DRD_FS_IRQHandler(void)
{
  /* USER CODE BEGIN USB_DRD_FS_IRQn 0 */
  // On battery (PA5 low = TPS2116 on battery) VddUSB is dead and the unpowered
  // USB transceiver storms this IRQ — HAL_PCD_IRQHandler then hangs on it. This
  // is what trapped a battery boot (notably the one right after the unplug EXTI
  // reset). Bail before HAL_PCD_IRQHandler and mask the IRQ; app_main then
  // reaches battery mode and shuts USB down cleanly. On battery ST actively
  // drives PA5 low, so this reads correctly even without the awake pull-up.
  if (power_on_battery_raw()) {
    HAL_NVIC_DisableIRQ(USB_DRD_FS_IRQn);
    return;
  }
  // Belt-and-suspenders for an awake-mode unplug (primary path is the PA5 EXTI).
  if (power_usb_unplugged()) {
    NVIC_SystemReset();
  }
  if (++g_usb_isr_count > 5000u) {
    NVIC_SystemReset();
  }
  /* USER CODE END USB_DRD_FS_IRQn 0 */
  HAL_PCD_IRQHandler(&hpcd_USB_DRD_FS);
  /* USER CODE BEGIN USB_DRD_FS_IRQn 1 */

  /* USER CODE END USB_DRD_FS_IRQn 1 */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
