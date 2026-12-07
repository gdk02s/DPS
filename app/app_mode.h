/**
 * @file    app_mode.h
 * @brief   运行模式与保护状态管理 —— 使能控制、故障标志、电压阈值换算
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    保护标志由中断时间戳在主循环中裁决, 控制层只负责记录故障时刻
 */
#ifndef __APP_MODE_H
#define __APP_MODE_H

#include "main.h"
#include "data_types.h"
#include <stdbool.h>
#include <stdint.h>

extern DPS_State_e App_State;   // 当前运行状态 (J-Link 观测)

void App_Mode_Init(void);
void App_Mode_Update(void);
void App_Mode_UpdateVoltageLimits(void);
void App_Mode_RequestImmediate(void);

#endif
