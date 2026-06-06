/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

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
#define ADC_N_Pin GPIO_PIN_2
#define ADC_N_GPIO_Port GPIOA
#define ADC_V_Pin GPIO_PIN_3
#define ADC_V_GPIO_Port GPIOA
#define MCU_LED_Pin GPIO_PIN_0
#define MCU_LED_GPIO_Port GPIOB
#define DE_Pin GPIO_PIN_8
#define DE_GPIO_Port GPIOA
#define key_Pin GPIO_PIN_15
#define key_GPIO_Port GPIOA
#define key_EXTI_IRQn EXTI15_10_IRQn
#define dip7_Pin GPIO_PIN_3
#define dip7_GPIO_Port GPIOB
#define dip6_Pin GPIO_PIN_4
#define dip6_GPIO_Port GPIOB
#define dip5_Pin GPIO_PIN_5
#define dip5_GPIO_Port GPIOB
#define dip4_Pin GPIO_PIN_6
#define dip4_GPIO_Port GPIOB
#define dip3_Pin GPIO_PIN_7
#define dip3_GPIO_Port GPIOB
#define dip2_Pin GPIO_PIN_8
#define dip2_GPIO_Port GPIOB
#define dip1_Pin GPIO_PIN_9
#define dip1_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
