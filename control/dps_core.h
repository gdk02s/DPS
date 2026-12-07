/**
 * @file    dps_core.h
 * @brief   DPS 实时控制核心 —— 快速电流环、慢速电流/电压环、母线占空比环
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    快速环在 ADC1_2 注入中断执行 (100kHz), 母线环在 TIM15 中断执行 (25kHz)
 *
 *          故障处理模型 (2026-12 重构):
 *          - 其余上下文 (快速环 / 主循环) 只能调用 DPS_RequestFault() 置位请求,
 *            不直接改写 SlowLoopPara.SoftStartCount_SlowLoop
 *          - 母线环是 SoftStartCount_SlowLoop 的唯一写入者: 取走请求 -> 记录时间戳
 *            -> 置故障计数 -> 立即封锁输出
 *          这样避免了两个中断对同一个读改写量的覆盖问题 (原实现的故障可能被丢弃)
 */
#ifndef __DPS_CORE_H
#define __DPS_CORE_H

#include <stdint.h>

// 故障请求位
#define DPS_FAULT_NONE      (0x00000000U)
#define DPS_FAULT_OC        (1U << 0)   // 过流
#define DPS_FAULT_OV        (1U << 1)   // 过压
#define DPS_FAULT_UV        (1U << 2)   // 欠压
#define DPS_FAULT_SURGE     (1U << 3)   // 电容浪涌
#define DPS_FAULT_OT        (1U << 4)   // 过温

void DPS_FastLoop_Run(void);
void DPS_SlowLoop_Run(void);

/**
 * @brief   置位故障请求 (任意上下文可调用, 内部关中断保序)
 * @param   fault_mask DPS_FAULT_xxx 组合
 */
void DPS_RequestFault(uint32_t fault_mask);

/**
 * @brief   取走并清空当前故障请求 (仅供母线环调用)
 * @return  DPS_FAULT_xxx 组合
 */
uint32_t DPS_TakeFaultRequest(void);

#endif
