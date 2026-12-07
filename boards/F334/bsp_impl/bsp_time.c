/**
 * @file    bsp_time.c
 * @brief   时间基准与延时实现
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.2
 * @note    毫秒时间戳取自 SysTick 1kHz 计数器 (HAL_GetTick), 32 位, 约 49.7 天回绕,
 *          因此 "now - then" 的无符号差值在回绕点仍然正确。
 *          (旧实现用 DWT->CYCCNT/72000, 每 59.65s 回绕一次, 会污染所有超时判据)
 *          微秒级延时使用 DWT 周期计数器 (72MHz), 仅用于 1ms 以内的短延时。
 */
#include "main.h"
#include "bsp_time.h"
#include "system_param.h"

/**
 * @brief   时间基准初始化
 * @note    毫秒基准由 HAL_Init() 配置的 SysTick 提供, 这里只需使能 DWT 周期计数器
 */
void bsp_time_init(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/**
 * @brief   获取毫秒时间戳
 * @return  上电以来的毫秒数 (32 位, 约 49.7 天回绕)
 * @note    来源 SysTick, 中断上下文安全; 除零/回绕语义见文件头说明
 */
uint32_t bsp_time_get_ms(void)
{
  return HAL_GetTick();
}

/**
 * @brief   微秒级阻塞延时
 * @param   us 延时微秒数 (超出 32 位周期计数范围时自动截断)
 * @note    CYCCNT 为 32bit, 单次可表达的上限约 59.65s, 此处按 us 上限截断避免乘法溢出
 */
void bsp_time_delay_us(uint32_t us)
{
  const uint32_t us_max = 0xFFFFFFFFU / DWT_CYCLES_PER_US;
  uint32_t start;
  uint32_t ticks;

  if (us > us_max)
  {
    us = us_max;
  }

  start = DWT->CYCCNT;
  ticks = us * DWT_CYCLES_PER_US;

  while ((DWT->CYCCNT - start) < ticks)
  {
  }
}

/**
 * @brief   毫秒级阻塞延时
 * @param   ms 延时毫秒数
 * @note    基于 DWT 忙等, 不受 SysTick 中断影响; 不要在中断上下文调用长延时
 */
void bsp_time_delay_ms(uint32_t ms)
{
  while (ms--)
  {
    bsp_time_delay_us(1000U);
  }
}
