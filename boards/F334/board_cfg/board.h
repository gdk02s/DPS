/**
 * @file    board.h
 * @brief   板级初始化 —— CAN 收发器使能与状态灯驱动
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    启动分工:
 *          - Board_Init:   CAN 收发器使能 (本文件)
 *          - bsp_adc_init: ADC 采样与注入中断启动
 *          - bsp_pwm_init: HRTIM/TIM15 时基启动
 *
 *          引脚以原理图为准: PA7 = LED1 (故障灯), PA6 = LED2 (通讯/心跳灯)
 */
#ifndef __BOARD_H
#define __BOARD_H

#include "main.h"
#include <stdbool.h>

void Board_Init(void);

/**
 * @brief   状态灯 1 控制 (故障指示, PA7)
 * @param   on true=点亮
 * @note    static inline: 主循环 1kHz 调用, 内联消除函数调用开销
 */
static inline void Board_Led1(bool on)
{
  HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief   状态灯 2 控制 (通讯/心跳指示, PA6)
 * @param   on true=点亮
 * @note    static inline: 主循环 1kHz 调用, 内联消除函数调用开销
 */
static inline void Board_Led2(bool on)
{
  HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

#endif
