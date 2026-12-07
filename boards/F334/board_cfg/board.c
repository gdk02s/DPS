/**
 * @file    board.c
 * @brief   板级初始化实现
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    无
 */
#include "board.h"

/**
 * @brief   板级外设初始化
 * @note    本板无 CAN 收发器使能引脚; 状态灯保持熄灭
 */
void Board_Init(void)
{
  Board_Led1(false);
  Board_Led2(false);
}
