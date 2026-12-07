/**
 * @file    bsp_comm.h
 * @brief   CAN 通讯接口 —— 标准帧收发
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    可移植接口: 只依赖 <stdint.h>/<stdbool.h>, 不包含任何板级头文件
 *          过滤所有标准帧到 RX FIFO0, 1Mbps
 */
#ifndef __BSP_COMM_H
#define __BSP_COMM_H

#include <stdbool.h>
#include <stdint.h>

void bsp_comm_init(void);
bool bsp_comm_send(uint32_t id, const uint8_t *data, uint8_t len);

#endif
