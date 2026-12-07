/**
 * @file    bsp_comm.c
 * @brief   CAN 通讯实现 —— 过滤器配置、启动与标准帧发送
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    标准帧全部接收至 RX FIFO0, 波特率 1Mbps (采样点 77.8%, 见 can.c)
 *          接收路径: CAN_RX0 中断 -> HAL_CAN_IRQHandler -> HAL_CAN_RxFifo0MsgPendingCallback
 */
#include "main.h"
#include "bsp_comm.h"
#include "can.h"

/**
 * @brief   CAN 通讯初始化
 * @note    配置过滤器并使能 RX FIFO0 中断, 随后启动 CAN
 *          过滤器 ID/Mask 全 0 -> 32bit 掩码模式下接收全部标准/扩展帧
 */
void bsp_comm_init(void)
{
  CAN_FilterTypeDef filter = {0};

  filter.FilterActivation = CAN_FILTER_ENABLE;
  filter.FilterBank = 0;
  filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
  filter.FilterMode = CAN_FILTERMODE_IDMASK;
  filter.FilterScale = CAN_FILTERSCALE_32BIT;
  filter.FilterIdHigh = 0x0000;
  filter.FilterIdLow = 0x0000;
  filter.FilterMaskIdHigh = 0x0000;
  filter.FilterMaskIdLow = 0x0000;

  if (HAL_CAN_ConfigFilter(&hcan, &filter) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_CAN_ActivateNotification(&hcan, CAN_IT_RX_FIFO0_MSG_PENDING) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_CAN_Start(&hcan) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
 * @brief   发送一帧 CAN 标准数据帧
 * @param   id   标准帧标识符 (11bit)
 * @param   data 数据指针
 * @param   len  数据长度 (0~8)
 * @return  true=已写入发送邮箱
 * @note    邮箱满 (总线异常/无节点应答) 时返回 false, 由调用方决定是否统计丢帧
 */
bool bsp_comm_send(uint32_t id, const uint8_t *data, uint8_t len)
{
  CAN_TxHeaderTypeDef tx = {0};
  uint32_t mailbox = 0;

  if (len > 8U)
  {
    return false;
  }

  tx.StdId = id;
  tx.IDE = CAN_ID_STD;
  tx.RTR = CAN_RTR_DATA;
  tx.DLC = len;
  tx.TransmitGlobalTime = DISABLE;

  return (HAL_CAN_AddTxMessage(&hcan, &tx, (uint8_t *)data, &mailbox) == HAL_OK);
}
