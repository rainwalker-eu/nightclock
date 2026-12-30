/* USER CODE BEGIN Header */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "rtc.h"
#include "usb.h"
#include "app_usbx_device.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "app.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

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
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  // Clocking is now set entirely by SystemClock_Config: SYSCLK = MSI range 8
  // (16 MHz), FLASH latency 1, PCLK1 = 16 MHz. This replaces the earlier
  // "MSI 400 kHz, then override to HSI16" workaround. Driving the core from a
  // single oscillator keeps the CubeMX clock tree honest, so the generated
  // I2C1 TIMINGR (0x00303D5B = 100 kHz @ 16 MHz) is correct without a manual
  // override, and HSI16 is no longer needed. USB still clocks from HSI48 + CRS.

  // The board uses a separate +3V3USB LDO (powered from VBUS) to feed the
  // USB transceiver's VDDUSB pin. By default PWR_CR2.USV=0 keeps the
  // transceiver power-gated; without this bit set, the USB peripheral
  // produces no D+/D- activity at all. CubeMX doesn't emit this for U0.
  HAL_PWREx_EnableVddUSB();

  // HSI48 alone has ~2% drift which exceeds USB FS clock spec (~0.25%).
  // Enable CRS to lock HSI48 to USB SOF packets, so enumeration is reliable.
  // Must run before MX_USB_PCD_Init.
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_CRS);
  LL_CRS_ConfigSynchronization(LL_CRS_HSI48CALIBRATION_DEFAULT,
                               LL_CRS_ERRORLIMIT_DEFAULT,
                               LL_CRS_RELOADVALUE_DEFAULT,
                               LL_CRS_SYNC_DIV_1 |
                               LL_CRS_SYNC_SOURCE_USB |
                               LL_CRS_SYNC_POLARITY_RISING);
  LL_CRS_EnableAutoTrimming();
  LL_CRS_EnableFreqErrorCounter();
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_RTC_Init();
  MX_USB_PCD_Init();
  MX_USBX_Device_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
  // Blank the segment display as early as possible. MX_GPIO_Init drove SR_OE
  // low (74AC596 outputs enabled) over random power-on latch contents, which
  // shows as bright garbage; keep it dark until app_main has set the brightness
  // rail and loaded the first real frame.
  LL_GPIO_SetOutputPin(SR_OE_GPIO_Port, SR_OE_Pin);

  // OPT3001 INT (PA15) is open-drain with NO pull-up on the board, so the pin
  // floats. MX_GPIO_Init enabled a rising-edge EXTI15 interrupt on it, which
  // then storms on the floating input and starves the main loop — the symptom
  // is a completely dead board (blank display, no USB, no buttons).
  //
  // Phase 1 polls the OPT3001 and does not use the interrupt, so define the
  // line with an internal pull-up (matching the open-drain idle-high INT) and
  // mask the EXTI line. Re-enable it (with a handler and the right INT polarity)
  // when moving to interrupt-driven ambient sensing — better yet, fix this in
  // CubeMX (PA15 = input + pull-up, drop EXTI).
  LL_GPIO_SetPinPull(OPT_INT_GPIO_Port, OPT_INT_Pin, LL_GPIO_PULL_UP);
  LL_EXTI_DisableIT_0_31(LL_EXTI_LINE_15);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	while (1)
	{
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		app_main();
	}
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  LL_FLASH_SetLatency(LL_FLASH_LATENCY_1);
  while(LL_FLASH_GetLatency() != LL_FLASH_LATENCY_1)
  {
  }

  LL_PWR_SetRegulVoltageScaling(LL_PWR_REGU_VOLTAGE_SCALE2);
  while (LL_PWR_IsActiveFlag_VOS() != 0)
  {
  }
  LL_PWR_EnableBkUpAccess();
  while (LL_PWR_IsEnabledBkUpAccess () == 0U)
  {
  }

  LL_RCC_HSI48_Enable();

   /* Wait till HSI48 is ready */
  while(LL_RCC_HSI48_IsReady() != 1)
  {
  }

  LL_RCC_MSI_Enable();

   /* Wait till MSI is ready */
  while(LL_RCC_MSI_IsReady() != 1)
  {
  }

  LL_RCC_MSI_EnableRangeSelection();
  LL_RCC_MSI_SetRange(LL_RCC_MSIRANGE_8);
  LL_RCC_LSE_Enable();

   /* Wait till LSE is ready */
  while(LL_RCC_LSE_IsReady() != 1)
  {
  }

  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_MSI);

   /* Wait till System clock is ready */
  while(LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_MSI)
  {
  }

  LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
  LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_1);
  LL_SetSystemCoreClock(16000000);

   /* Update the time base */
  if (HAL_InitTick (TICK_INT_PRIORITY) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
	  /* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1)
	{
	}
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
	  /* User can add his own implementation to report the file name and line number,
	     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
