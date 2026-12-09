/**
 * @file    bsp_storage.c
 * @brief   参数存储实现 —— 片内 Flash 标定参数区读写与擦除
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    STM32F334C8T6: 64KB Flash, 2KB/页; 标定区占用最后一页 (0x0800F800..0x0800FFFF)
 *          Flash 编程粒度为字 (32bit), 本层不管理数据结构与磨损均衡
 *
 *          写入要求: offset 与 len 均按 4 字节对齐 (Flash 字编程)。
 *          原实现试图处理非对齐写入, 但 HAL_FLASH_Program(WORD) 对非对齐地址行为未定义,
 *          现改为明确拒绝非对齐请求。
 */
#include "main.h"
#include "bsp_storage.h"
#include "system_param.h"
#include <string.h>

#define STORAGE_PROG_GRANULARITY   (4U)    // 字编程粒度

/**
 * @brief   存储初始化
 * @note    片内 Flash 读写无需额外时钟配置, 保留接口用于后续扩展
 */
void bsp_storage_init(void)
{
}

/**
 * @brief   读取标定参数区
 * @param   offset 区内存偏移
 * @param   data   输出缓冲区
 * @param   len    读取长度 (字节)
 * @return  true=参数合法 (注意: 只能证明地址范围合法, 内容有效性由调用方校验)
 */
bool bsp_storage_read(uint32_t offset, void *data, uint32_t len)
{
  if ((data == NULL) || (len == 0U) || (offset > CALI_STORAGE_SIZE)
   || (len > (CALI_STORAGE_SIZE - offset)))
  {
    return false;
  }

  memcpy(data, (const void *)(CALI_FLASH_BASE_ADDR + offset), len);
  return true;
}

/**
 * @brief   写入标定参数区
 * @param   offset 区内存偏移 (必须 4 字节对齐)
 * @param   data   数据指针 (必须位于 RAM, 长度必须 4 字节对齐)
 * @param   len    写入长度 (字节)
 * @return  true=成功
 * @note    调用前必须先擦除目标页 (NOR Flash 只能 1->0), 并逐字回读校验
 */
bool bsp_storage_write(uint32_t offset, const void *data, uint32_t len)
{
  const uint8_t *src = (const uint8_t *)data;
  uint32_t phys;
  uint32_t remain;

  if ((data == NULL) || (len == 0U)
   || ((offset & (STORAGE_PROG_GRANULARITY - 1U)) != 0U)
   || ((len & (STORAGE_PROG_GRANULARITY - 1U)) != 0U)
   || (offset > CALI_STORAGE_SIZE)
   || (len > (CALI_STORAGE_SIZE - offset)))
  {
    return false;
  }

  phys = CALI_FLASH_BASE_ADDR + offset;
  remain = len;

  if (HAL_FLASH_Unlock() != HAL_OK)
  {
    return false;
  }

  while (remain > 0U)
  {
    uint32_t word;
    uint32_t chunk = (remain < STORAGE_PROG_GRANULARITY) ? remain : STORAGE_PROG_GRANULARITY;

    memcpy(&word, src, chunk);

    if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, phys, word) != HAL_OK)
    {
      HAL_FLASH_Lock();
      return false;
    }

    if (memcmp((const void *)phys, src, chunk) != 0)
    {
      HAL_FLASH_Lock();
      return false;
    }

    src += chunk;
    phys += chunk;
    remain -= chunk;
  }

  HAL_FLASH_Lock();
  return true;
}

/**
 * @brief   擦除标定参数所在页
 * @param   offset 区内存偏移 (仅用于定位页号)
 * @return  true=成功
 * @note    页擦除耗时毫秒级, 调用方应确保此时不处于实时控制关键路径
 */
bool bsp_storage_erase(uint32_t offset)
{
  FLASH_EraseInitTypeDef erase = {0};
  uint32_t page_error = 0;
  HAL_StatusTypeDef status;

  if (offset >= CALI_STORAGE_SIZE)
  {
    return false;
  }

  erase.TypeErase = FLASH_TYPEERASE_PAGES;
  erase.PageAddress = CALI_FLASH_BASE_ADDR + (offset / CALI_FLASH_PAGE_SIZE) * CALI_FLASH_PAGE_SIZE;
  erase.NbPages = 1;

  if (HAL_FLASH_Unlock() != HAL_OK)
  {
    return false;
  }

  status = HAL_FLASHEx_Erase(&erase, &page_error);
  HAL_FLASH_Lock();

  return (status == HAL_OK);
}
