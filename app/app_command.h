/**
 * @file    app_command.h
 * @brief   通讯层 —— 超级电容板 CAN 协议收发
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    发送: 0x120 状态帧; 接收: 0x130 主控指令帧 / 0x140 无线充电帧
 */
#ifndef __APP_COMMAND_H
#define __APP_COMMAND_H

#include "main.h"
#include "data_types.h"
#include <stdint.h>

void App_Command_Init(void);
void App_Command_Poll(void);
void App_Command_OnRx(CAN_HandleTypeDef *hcan);

#endif
