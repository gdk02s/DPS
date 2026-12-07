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
#include "stm32f3xx_hal.h"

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
/*
 * 引脚定义以原理图 STM32F334C6T6TR 为准 (2026-12 校核):
 *
 *  pin 10  PA0   reserved
 *  pin 11  PA1   reserved
 *  pin 12  PA2   UART_TX   (当前未使用, BOARD_ENABLE_USART2=0)
 *  pin 13  PA3   UART_RX   (当前未使用)
 *  pin 16  PA6   LED2      <- 注意: 旧版本把 PA6 当 LED1, 已按原理图更正
 *  pin 17  PA7   LED1
 *  pin 18  PB0   ADC_VCAP        (ADC1_IN11)
 *  pin 19  PB1   ADC_VBUS        (ADC1_IN12)
 *  pin 20  PB2   ADC_IBAT        (ADC2_IN12)
 *  pin 25  PB12  ADC_IMOTOR_AVG  (ADC2_IN13)
 *  pin 26  PB13  ADC_IMOTOR      (ADC1_IN13)
 *  pin 27  PB14  ADC_ICAP_AVG    (ADC2_IN14)
 *  pin 28  PB15  ADC_ICAP        (ADC2_IN15)
 *  pin 29  PA8   HRTIM1_CHA1 = VBUS_LI   (母线侧低边)
 *  pin 30  PA9   HRTIM1_CHA2 = VBUS_HI   (母线侧高边)
 *  pin 31  PA10  HRTIM1_CHB1 = VCAP_LI   (电容侧低边)
 *  pin 32  PA11  HRTIM1_CHB2 = VCAP_HI   (电容侧高边)
 *  pin 34  PA13  SWDIO (图中标注 SDIO)
 *  pin 37  PA14  SWCLK (图中标注 SCLK)
 *  pin 42  PB6   I2C_SCL    (当前未使用, BOARD_ENABLE_I2C1=0)
 *  pin 43  PB7   I2C_SDA    (当前未使用)
 *  pin 45  PB8   CAN_RX
 *  pin 46  PB9   CAN_TX
 */
#define LED2_Pin GPIO_PIN_6
#define LED2_GPIO_Port GPIOA
#define LED1_Pin GPIO_PIN_7
#define LED1_GPIO_Port GPIOA
#define ADC_VCAP_Pin GPIO_PIN_0
#define ADC_VCAP_GPIO_Port GPIOB
#define ADC_VBUS_Pin GPIO_PIN_1
#define ADC_VBUS_GPIO_Port GPIOB
#define ADC_IBAT_Pin GPIO_PIN_2
#define ADC_IBAT_GPIO_Port GPIOB
#define ADC_IMOTOR_AVG_Pin GPIO_PIN_12
#define ADC_IMOTOR_AVG_GPIO_Port GPIOB
#define ADC_IMOTOR_Pin GPIO_PIN_13
#define ADC_IMOTOR_GPIO_Port GPIOB
#define ADC_ICAP_AVG_Pin GPIO_PIN_14
#define ADC_ICAP_AVG_GPIO_Port GPIOB
#define ADC_ICAP_Pin GPIO_PIN_15
#define ADC_ICAP_GPIO_Port GPIOB

/* HRTIM 输出: PA8/PA9 = Timer A = 母线侧半桥; PA10/PA11 = Timer B = 电容侧半桥 */
#define VBUS_LI_Pin GPIO_PIN_8
#define VBUS_LI_GPIO_Port GPIOA
#define VBUS_HI_Pin GPIO_PIN_9
#define VBUS_HI_GPIO_Port GPIOA
#define VCAP_LI_Pin GPIO_PIN_10
#define VCAP_LI_GPIO_Port GPIOA
#define VCAP_HI_Pin GPIO_PIN_11
#define VCAP_HI_GPIO_Port GPIOA

/* 兼容旧命名 (hrtim.c 中的 MspPostInit 使用), 语义与新名称一致 */
#define CHA1_BUSL_Pin VBUS_LI_Pin
#define CHA2_BUSH_Pin VBUS_HI_Pin
#define CHB1_CAPL_Pin VCAP_LI_Pin
#define CHB2_CAPH_Pin VCAP_HI_Pin

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
