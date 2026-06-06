/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "eeprom.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define EE_VADDR_MAGIC      0x0001
#define EE_VADDR_VOLT_LOW   0x0002
#define EE_VADDR_VOLT_HIGH  0x0003
#define EE_CAL_MAGIC        0xCA1B

extern uint16_t VirtAddVarTab[NB_OF_VAR];
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */

int rx_c = 0;
uint8_t rx_b = 0;
uint8_t rx_buff[100];


uint16_t ADC_Value;
uint32_t ADC_VAL[5];
float VREF = 0;
float voltagech0 = 0 , voltagech2 = 0 , voltagech3 = 0 , Volt_cal = 0 , vmax = 0 , vmin = 0 , Clamp_I = 0;
float Voltage;
float Current , Current_Cal , Current_m;

_Bool MB_MSG_end_Flag = 0;
_Bool tim1_ft = 0;

float VA = 0 , RN = 0;
int32_t RN_i = 0;

float Beta = 0 , gama = 0;
float temp_ntc = 0 , teta = 0;
_Bool onetime_vref = 0;

int32_t NTC_Resistance[33] = {329500 , 247700 , 188500 , 144100 , 111300 , 86430 , 67770 , 53410 , 42470 , 33900 , 27280 , 22050 , 17960 , 14690 , 12090 , 10000 , 8313 , 6940 , 5827 , 4911 , 4160 , 3536 , 3020 , 2588 , 2228 , 1924 , 1668 , 1451 , 1266 , 1108 , 973 , 857 , 757};
int32_t NTC_Temperature[33] = {-50 , -45 , -40 , -35 , -30 , -25 , -20 , -15 , -10 , -5 , 0 , 5 , 10 , 15 , 20 , 25 , 30 , 35 , 40 , 45 , 50 , 55 , 60 , 65 , 70 , 75 , 80 , 85 , 90 , 95 , 100 , 105 , 110};

uint32_t ntc_temp_int = 0 , batt_voltage_int = 0;

uint8_t My_ADD = 0;

uint8_t rx_msg_len = 0;
uint16_t holding_regs[2] = {0};

typedef enum {
	CAL_IDLE = 0,
	CAL_STEP1,
	CAL_STEP2,
} CalibState;

CalibState cal_state = CAL_IDLE;

_Bool cal_capture_low_flag = 0;
_Bool cal_capture_high_flag = 0;

float cal_volt_low  = 0.0f;
float cal_volt_high = 0.0f;

float cal_slope     = 1.0f;
float cal_intercept = 0.0f;

_Bool    key_raw_state    = 0;
_Bool    key_stable_state = 0;
uint8_t  key_debounce_cnt = 0;
uint16_t key_press_ticks  = 0;
_Bool    key_long_fired   = 0;

uint8_t led_tick_cnt = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM3_Init(void);
/* USER CODE BEGIN PFP */

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	if(GPIO_Pin == key_Pin)
	{

	}
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if(huart == &huart1)
	{
		HAL_TIM_Base_Stop_IT(&htim1);

		rx_c++;
		HAL_UART_Receive_IT(&huart1, &rx_buff[rx_c], 1);
		//rx_buff[rx_c] = rx_b;

		tim1_ft = 0;
		HAL_TIM_Base_Start_IT(&htim1);
	}
}


void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
	if(htim->Instance == TIM1)
	{
		if(tim1_ft == 1)
		{
			MB_MSG_end_Flag = 1;

			//MB_MSG_BUF_Flag = ((MB_MSG_BUF_Flag) | (1 << MB_MSG_row));

			//MB_MSG_col = 0;
//			MB_MSG_row++;
//			if(MB_MSG_row == 9)
//			{
//				MB_MSG_row = 0;
//			}
			rx_msg_len = rx_c;
			rx_buff[rx_c] = 0;
			rx_c = 0;
			HAL_UART_AbortReceive_IT(&huart1);
			HAL_UART_Receive_IT(&huart1, &rx_buff[0], 1);
			HAL_TIM_Base_Stop_IT(&htim1);
		}
		else
		{
			tim1_ft = 1;
		}

	}
	else if(htim->Instance == TIM3)
	{
		_Bool raw = (HAL_GPIO_ReadPin(key_GPIO_Port, key_Pin) == GPIO_PIN_RESET);
		if (raw == key_raw_state)
		{
			if (key_debounce_cnt < 2) key_debounce_cnt++;
			if (key_debounce_cnt >= 2 && raw != key_stable_state)
			{
				key_stable_state = raw;
				if (raw)
				{
					key_press_ticks = 0;
					key_long_fired  = 0;
				}
				else
				{
					if (!key_long_fired)
					{
						if (cal_state == CAL_STEP1)       cal_capture_low_flag  = 1;
						else if (cal_state == CAL_STEP2)  cal_capture_high_flag = 1;
					}
					key_press_ticks = 0;
				}
			}
		}
		else
		{
			key_raw_state    = raw;
			key_debounce_cnt = 0;
		}

		if (key_stable_state && cal_state == CAL_IDLE && !key_long_fired)
		{
			if (key_press_ticks < 0xFFFF) key_press_ticks++;
			if (key_press_ticks >= 60)
			{
				cal_state      = CAL_STEP1;
				key_long_fired = 1;
				led_tick_cnt   = 0;
				HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_SET);
			}
		}

		if (cal_state == CAL_STEP1 || cal_state == CAL_STEP2)
		{
			led_tick_cnt++;
			uint8_t half_period = (cal_state == CAL_STEP1) ? 12 : 4;
			if (led_tick_cnt >= half_period)
			{
				led_tick_cnt = 0;
				HAL_GPIO_TogglePin(MCU_LED_GPIO_Port, MCU_LED_Pin);
			}
		}
	}

}
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
short Read_NTC(void);
uint16_t CRC16_Modbus(uint8_t *buf, uint16_t len);
void MB_Process(void);
void Cal_Load(void);
void Cal_Save(void);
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

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */

  My_ADD = (((HAL_GPIO_ReadPin(dip7_GPIO_Port, dip7_Pin)==GPIO_PIN_RESET)<<6)|((HAL_GPIO_ReadPin(dip6_GPIO_Port, dip6_Pin)==GPIO_PIN_RESET)<<5)|((HAL_GPIO_ReadPin(dip5_GPIO_Port, dip5_Pin)==GPIO_PIN_RESET)<<4)|((HAL_GPIO_ReadPin(dip4_GPIO_Port, dip4_Pin)==GPIO_PIN_RESET)<<3)|((HAL_GPIO_ReadPin(dip3_GPIO_Port, dip3_Pin)==GPIO_PIN_RESET)<<2)|((HAL_GPIO_ReadPin(dip2_GPIO_Port, dip2_Pin)==GPIO_PIN_RESET)<<1)|(HAL_GPIO_ReadPin(dip1_GPIO_Port, dip1_Pin)==GPIO_PIN_RESET));
  //My_ADD = 2;

  HAL_TIM_Base_Start_IT(&htim3);

  VirtAddVarTab[0] = EE_VADDR_MAGIC;
  VirtAddVarTab[1] = EE_VADDR_VOLT_LOW;
  VirtAddVarTab[2] = EE_VADDR_VOLT_HIGH;

  HAL_FLASH_Unlock();
  EE_Init();
  HAL_FLASH_Lock();

  Cal_Load();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  HAL_UART_Receive_IT(&huart1, &rx_buff[0], 1);
  uint32_t last_meas = 0;
  while (1)
  {
	  if (MB_MSG_end_Flag) {
		  MB_MSG_end_Flag = 0;
		  MB_Process();
	  }

	  if ((HAL_GetTick() - last_meas) >= 1000) {
		  last_meas = HAL_GetTick();

		  HAL_ADCEx_Calibration_Start(&hadc1);
		  ADC_Select_VREF();
		  HAL_ADC_Start(&hadc1);
		  HAL_Delay(3);
		  HAL_ADC_PollForConversion(&hadc1, 1000);
		  ADC_VAL[4] = HAL_ADC_GetValue(&hadc1);
		  HAL_ADC_Stop(&hadc1);
		  HAL_ADCEx_Calibration_Start(&hadc1);
		  VREF = (1.20 / (double)ADC_VAL[4]) * 4095.0;

		  ADC_Select_V();
		  HAL_ADC_Start(&hadc1);
		  HAL_Delay(3);
		  HAL_ADC_PollForConversion(&hadc1, 1000);
		  ADC_VAL[0] = HAL_ADC_GetValue(&hadc1);
		  HAL_ADC_Stop(&hadc1);
		  voltagech0 = (VREF * ADC_VAL[0] / 4095.0) * 4;

		  if (cal_capture_low_flag)
		  {
			  cal_capture_low_flag = 0;
			  cal_volt_low = voltagech0;
			  cal_state    = CAL_STEP2;
			  led_tick_cnt = 0;
		  }
		  else if (cal_capture_high_flag)
		  {
			  cal_capture_high_flag = 0;
			  cal_volt_high = voltagech0;
			  if (cal_volt_high > cal_volt_low + 0.1f)
			  {
				  cal_slope     = (12.0f - 9.0f) / (cal_volt_high - cal_volt_low);
				  cal_intercept = 9.0f - cal_slope * cal_volt_low;
				  Cal_Save();
			  }
			  cal_state = CAL_IDLE;
			  HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_RESET);
		  }

		  float voltagech0_cal = cal_slope * voltagech0 + cal_intercept;
		  batt_voltage_int = (uint32_t)(voltagech0_cal * 100.0f);

		  ntc_temp_int = Read_NTC();

		  holding_regs[0] = (uint16_t)batt_voltage_int;
		  holding_regs[1] = (uint16_t)(int16_t)ntc_temp_int;
	  }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_ENABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
//  sConfig.Channel = ADC_CHANNEL_3;
//  sConfig.Rank = ADC_REGULAR_RANK_1;
//  sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
//  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
//  {
//    Error_Handler();
//  }
//
//  /** Configure Regular Channel
//  */
//  sConfig.Channel = ADC_CHANNEL_2;
//  sConfig.Rank = ADC_REGULAR_RANK_2;
//  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
//  {
//    Error_Handler();
//  }
//
//  /** Configure Regular Channel
//  */
//  sConfig.Channel = ADC_CHANNEL_VREFINT;
//  sConfig.Rank = ADC_REGULAR_RANK_3;
//  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
//  {
//    Error_Handler();
//  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 71;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 270;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 7200;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 500;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DE_GPIO_Port, DE_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : MCU_LED_Pin */
  GPIO_InitStruct.Pin = MCU_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(MCU_LED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : DE_Pin */
  GPIO_InitStruct.Pin = DE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DE_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : key_Pin */
  GPIO_InitStruct.Pin = key_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(key_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : dip7_Pin dip6_Pin dip5_Pin dip4_Pin
                           dip3_Pin dip2_Pin dip1_Pin */
  GPIO_InitStruct.Pin = dip7_Pin|dip6_Pin|dip5_Pin|dip4_Pin
                          |dip3_Pin|dip2_Pin|dip1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void Cal_Load(void)
{
	uint16_t magic = 0, vlow = 0, vhigh = 0;

	if (EE_ReadVariable(EE_VADDR_MAGIC, &magic) != 0) return;
	if (magic != EE_CAL_MAGIC) return;
	if (EE_ReadVariable(EE_VADDR_VOLT_LOW,  &vlow)  != 0) return;
	if (EE_ReadVariable(EE_VADDR_VOLT_HIGH, &vhigh) != 0) return;

	cal_volt_low  = (float)vlow  / 100.0f;
	cal_volt_high = (float)vhigh / 100.0f;
	if (cal_volt_high > cal_volt_low + 0.1f)
	{
		cal_slope     = (12.0f - 9.0f) / (cal_volt_high - cal_volt_low);
		cal_intercept = 9.0f - cal_slope * cal_volt_low;
	}
}

void Cal_Save(void)
{
	HAL_FLASH_Unlock();
	EE_WriteVariable(EE_VADDR_VOLT_LOW,  (uint16_t)(cal_volt_low  * 100.0f));
	EE_WriteVariable(EE_VADDR_VOLT_HIGH, (uint16_t)(cal_volt_high * 100.0f));
	EE_WriteVariable(EE_VADDR_MAGIC,     EE_CAL_MAGIC);
	HAL_FLASH_Lock();
}

void ADC_Select_V (void)
{
	ADC_ChannelConfTypeDef sConfig = {0};
	  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
	  */
	  sConfig.Channel = ADC_CHANNEL_3;
	  sConfig.Rank = 1;
	  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
	  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
	  {
	    Error_Handler();
	  }
}

void ADC_Select_N (void)
{
	ADC_ChannelConfTypeDef sConfig = {0};
	  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
	  */
	  sConfig.Channel = ADC_CHANNEL_2;
	  sConfig.Rank = 1;
	  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
	  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
	  {
	    Error_Handler();
	  }
}


void ADC_Select_VREF (void)
{
	ADC_ChannelConfTypeDef sConfig = {0};
	  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
	  */
	  sConfig.Channel = ADC_CHANNEL_VREFINT;
	  sConfig.Rank = 1;
	  sConfig.SamplingTime = ADC_SAMPLETIME_28CYCLES_5;
	  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
	  {
	    Error_Handler();
	  }
}


short Read_NTC(void)
{
	ADC_Select_N();
	HAL_ADC_Start(&hadc1);
	HAL_Delay(3);
	HAL_ADC_PollForConversion(&hadc1, 1000);
	ADC_VAL[0] = HAL_ADC_GetValue(&hadc1);
	HAL_ADC_Stop(&hadc1);
	voltagech0 = (VREF * ADC_VAL[0] / 4095.0);// / 0.3061;

	VA = voltagech0;

	RN = (VA*9.31)/(3.3-VA);
	//RN = 11;
	RN_i = RN*1000;

	if(RN_i > 180000)// for detect sensor ERR  650000 Ohm
	{
		return 4095;
	}

	for(int i=0 ; i<33 ; i++)
	{
		if(RN_i > NTC_Resistance[i])
		{
			//ii = i;
			Beta = NTC_Resistance[i-1] - NTC_Resistance[i];
			teta = (NTC_Resistance[i-1] - RN_i)/Beta;

			gama = (NTC_Temperature[i] - NTC_Temperature[i-1])*teta;
			temp_ntc = NTC_Temperature[i-1] + gama;
			return temp_ntc*100;
			break;
		}
	}
	return 4095;
}
/* test comment for GitLens */
uint16_t CRC16_Modbus(uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    uint16_t i;
    uint8_t  j;
    for (i = 0; i < len; i++) {
        crc ^= (uint16_t)buf[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x0001)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }
    return crc;
}

void MB_Process(void)
{
	HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_RESET);
	uint8_t len = rx_msg_len;
	if (len < 8)                 return;
	if (rx_buff[0] != My_ADD)    return;
	if (rx_buff[1] != 0x03)      return;

	uint16_t recv_crc = ((uint16_t)rx_buff[len-1] << 8) | rx_buff[len-2];
	if (recv_crc != CRC16_Modbus(rx_buff, len - 2)) return;

	uint16_t start = ((uint16_t)rx_buff[2] << 8) | rx_buff[3];
	uint16_t count = ((uint16_t)rx_buff[4] << 8) | rx_buff[5];
	if (count == 0 || (start + count) > 2) return;

	uint8_t tx[9];
	uint8_t idx = 0;
	tx[idx++] = My_ADD;
	tx[idx++] = 0x03;
	tx[idx++] = (uint8_t)(count * 2);
	for (uint16_t i = start; i < start + count; i++) {
		tx[idx++] = (uint8_t)(holding_regs[i] >> 8);
		tx[idx++] = (uint8_t)(holding_regs[i] & 0xFF);
	}
	uint16_t resp_crc = CRC16_Modbus(tx, idx);
	tx[idx++] = (uint8_t)(resp_crc & 0xFF);
	tx[idx++] = (uint8_t)(resp_crc >> 8);

	HAL_GPIO_WritePin(DE_GPIO_Port, DE_Pin, GPIO_PIN_SET);
	for(int del=0 ; del<1000 ; del++){}
	HAL_UART_Transmit(&huart1, tx, idx, 100);
	HAL_GPIO_WritePin(DE_GPIO_Port, DE_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_SET);
}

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

#ifdef  USE_FULL_ASSERT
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
