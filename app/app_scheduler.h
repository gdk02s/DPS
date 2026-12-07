/**
 * @file    app_scheduler.h
 * @brief   应用调度入口 —— 系统初始化与主循环调度
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    主循环 1kHz 时基由 SysTick 毫秒节拍驱动
 */
#ifndef __APP_SCHEDULER_H
#define __APP_SCHEDULER_H

#include "main.h"

void App_Init(void);
void App_Run(void);

#endif
