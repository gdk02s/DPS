/**
 * @file    bsp_storage.h
 * @brief   参数存储接口 —— 片内 Flash 标定参数区读写
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    可移植接口: 只依赖 <stdint.h>/<stdbool.h>, 不包含任何板级头文件
 *
 *          STM32F334C8T6: 64KB Flash, 2KB/页 (32 页), 标定区位于最后一页 (0x0800F800)
 */
#ifndef __BSP_STORAGE_H
#define __BSP_STORAGE_H

#include <stdbool.h>
#include <stdint.h>

void bsp_storage_init(void);
bool bsp_storage_read(uint32_t offset, void *data, uint32_t len);
bool bsp_storage_write(uint32_t offset, const void *data, uint32_t len);
bool bsp_storage_erase(uint32_t offset);

#endif
