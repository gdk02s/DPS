/**
 * @file    bsp_watchdog.c
 * @brief   看门狗与死机检测实现
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    检测两路控制中断是否停摆 (快速环 100kHz / 母线环 25kHz), 停摆即复位
 *
 *          关于 ADC 冻结检测: 原实现比较 JDR1 与 DR (两个不同通道) 是否等于上一拍,
 *          逻辑本身不成立; 而且主循环读 JDR1 会清掉 JEOC, 可能抢走快速环中断。
 *          由于 "ADC 停转" 必然导致 ADC1_2 中断不再进入, 用快速环时间戳即可完整覆盖,
 *          故此处只保留中断存活检测, 不再访问 ADC 数据寄存器。
 */
#include "main.h"
#include "bsp_watchdog.h"
#include "system_param.h"
#include "data_types.h"
#include "bsp_time.h"

#define COLLAPSE_TIMEOUT_MS      (20U)    // 中断停摆判定时间

/**
 * @brief   看门狗初始化与启动
 * @note    直接操作 IWDG 寄存器, 不依赖 CubeMX 生成的 MX_IWDG_Init
 *          顺序: 先解锁 -> 写 PR/RLR -> 等 SR -> 喂狗 -> 最后启动。
 *          (原实现先 START, 在写入 RLR 之前会以默认 0.41s 超时运行, 存在上电复位风险)
 *          调用时机: 上电稳定等待结束后, 避免等待期间被复位
 */
void bsp_watchdog_init(void)
{
  IWDG->KR = IWDG_KEY_WRITE_ENABLE;                                        // 允许修改预分频与重装值
  IWDG->PR = IWDG_PRESCALER_CODE;
  IWDG->RLR = IWDG_RELOAD_VALUE;

  while (IWDG->SR != 0U)                                                   // 等待 SR 更新完成
  {
  }

  IWDG->KR = IWDG_KEY_REFRESH;                                             // 先装一次计数器
  IWDG->KR = IWDG_KEY_START;                                               // 最后启动看门狗
}

/**
 * @brief   死机检测与喂狗
 * @note    调用时机: 主循环 1kHz 调度
 *          两路控制中断任一时间戳超过 20ms 未更新即判定死机
 */
void bsp_watchdog_poll(void)
{
  uint32_t now = bsp_time_get_ms();

  if (((now - CollapseDetect._100kHz_IR_Running_uwTick) > COLLAPSE_TIMEOUT_MS)
   || ((now - CollapseDetect._10kHz_IR_Running_uwTick) > COLLAPSE_TIMEOUT_MS))
  {
#if (DEBUG_DISABLE_AUTORESET == 0U)
    NVIC_SystemReset();
#endif
  }

  IWDG->KR = IWDG_KEY_REFRESH;                                             // 喂狗
}
