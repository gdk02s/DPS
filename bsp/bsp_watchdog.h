/**
 * @file    bsp_watchdog.h
 * @brief   看门狗与死机检测接口
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    可移植接口: 只依赖 <stdint.h>, 不包含任何板级头文件
 */
#ifndef __BSP_WATCHDOG_H
#define __BSP_WATCHDOG_H

#include <stdint.h>

void bsp_watchdog_init(void);
void bsp_watchdog_poll(void);

#endif
