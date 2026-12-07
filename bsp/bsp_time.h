/**
 * @file    bsp_time.h
 * @brief   时间基准与延时接口
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.2
 * @note    可移植接口: 只依赖 <stdint.h>, 不包含任何板级头文件
 *
 *          毫秒基准 = SysTick 1kHz 计数器 (HAL_GetTick, 32 位, 49.7 天回绕),
 *          因此"无符号差值"语义成立, 所有超时判据可安全跨回绕点。
 *          微秒级延时 = DWT 周期计数器 (仅用于 < 1ms 的短延时)。
 */
#ifndef __BSP_TIME_H
#define __BSP_TIME_H

#include <stdint.h>

void bsp_time_init(void);

/**
 * @brief   获取毫秒时间戳
 * @return  上电以来的毫秒数 (32 位, 约 49.7 天回绕)
 * @note    来源 SysTick, 可在中断上下文调用; 与 bsp_time_delay_* 使用不同时基
 */
uint32_t bsp_time_get_ms(void);

void bsp_time_delay_us(uint32_t us);
void bsp_time_delay_ms(uint32_t ms);

#endif
