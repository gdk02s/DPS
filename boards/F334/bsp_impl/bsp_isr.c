/**
 * @file    bsp_isr.c
 * @brief   中断服务程序 —— HAL 外设回调
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    快速环/慢速环在 stm32f3xx_it.c 中直接调用 control 层, 以降低中断开销
 */
#include "main.h"
#include "app_command.h"

/**
 * @brief   CAN RX FIFO0 新报文回调
 * @param   hcan CAN 句柄
 * @note    仅在 CAN_RX0 中断上下文中执行, 报文解析见 app_command.c
 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
  App_Command_OnRx(hcan);
}
