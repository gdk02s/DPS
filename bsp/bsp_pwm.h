/**
 * @file    bsp_pwm.h
 * @brief   PWM 输出接口 —— HRTIM1 双半桥比较值设置与输出使能
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    【板级依赖】本头文件直接使用 HRTIM1/hhrtim1 与 system_param.h 中的定时器索引,
 *          属于 F334 平台实现的一部分, 不属于可移植接口
 *
 *          半桥归属 (以原理图为准):
 *            Timer A = CHA1/CHA2 = PA8/PA9   = VBUS_LI/VBUS_HI = 母线侧半桥 (PWM_BUS_TIMER_INDEX)
 *            Timer B = CHB1/CHB2 = PA10/PA11 = VCAP_LI/VCAP_HI = 电容侧半桥 (PWM_CAP_TIMER_INDEX)
 *
 *          预装载与更新方式:
 *            Timer A (母线桥): ResetUpdate 使能, 由 Timer B 的 CMP4 复位时自动搬移预装载值
 *            Timer B (电容桥): ResetUpdate 关闭, 需要软件置 UPDATE 位立即搬移 (本文件负责)
 */
#ifndef __BSP_PWM_H
#define __BSP_PWM_H

#include "main.h"
#include "hrtim.h"
#include "tim.h"
#include "system_param.h"

// 编译期一致性检查: 快速环写入的定时器与 UPDATE 位必须匹配
#if (PWM_CAP_TIMER_INDEX == 0U)
#define BSP_PWM_CAP_UPDATE   (HRTIM_TIMERUPDATE_A)
#elif (PWM_CAP_TIMER_INDEX == 1U)
#define BSP_PWM_CAP_UPDATE   (HRTIM_TIMERUPDATE_B)
#else
#error "PWM_CAP_TIMER_INDEX 只支持 Timer A/B, 请同步修改 BSP_PWM_CAP_UPDATE"
#endif

void bsp_pwm_init(void);
void bsp_pwm_output_enable(void);
void bsp_pwm_output_disable(void);

/**
 * @brief   设置电容侧半桥的高边占空比 (Timer B)
 * @param   duty 高边导通时间 (以 PWM_PERIOD 为 100%, 单位 = HRTIM 计数)
 * @note    static inline: 100kHz 快速环热路径调用
 *
 *          【极性说明】本板 CHB1(PA10)=VCAP_LI 是【低边】, CHB2(PA11)=VCAP_HI 是高边的
 *          死区互补输出。OUT1 在 CNT=CMP1 置位、周期末复位, 所以 低边导通 = PERIOD - CMP1。
 *          要让本函数的参数表示"高边导通时间", 必须直接写 CMP1 = duty (不再取补)。
 *          (V1.1 板 CHB1 是高边, 所以那边是 CMP1 = PERIOD - duty; 本板相反)
 *
 *          写入后置位 UPDATE_B, 使预装载值立即生效
 */
static inline void bsp_pwm_set_cap_compare(uint32_t duty)
{
  if (duty > PWM_PERIOD)                                                   // 防御: 超过周期会导致比较永不匹配 => 高边恒通
  {
    duty = PWM_PERIOD;
  }

  HRTIM1->sTimerxRegs[PWM_CAP_TIMER_INDEX].CMP1xR = duty;
  HRTIM1->sCommonRegs.CR2 |= BSP_PWM_CAP_UPDATE;
}

/**
 * @brief   设置母线侧半桥的高边占空比 (Timer A)
 * @param   duty 高边导通时间 (以 PWM_PERIOD 为 100%, 单位 = HRTIM 计数)
 * @note    static inline: 25kHz 慢速环调用
 *          极性说明同 bsp_pwm_set_cap_compare (CHA1/PA8 = VBUS_LI = 低边)
 *          Timer A 的预装载值在复位事件 (Timer B CMP4) 时自动搬移, 无需置 UPDATE
 */
static inline void bsp_pwm_set_bus_compare(uint32_t duty)
{
  if (duty > PWM_PERIOD)
  {
    duty = PWM_PERIOD;
  }

  HRTIM1->sTimerxRegs[PWM_BUS_TIMER_INDEX].CMP1xR = duty;
}

/**
 * @brief   清除母线环定时器更新标志
 * @note    static inline: 25kHz 慢速环末尾调用, 直接写 SR 避免 HAL 分发开销
 *          写 ~UIF: UIF 位写 0 清除, 其余位写 1 无效 (rc_w0 语义)
 */
static inline void bsp_pwm_clear_loop_flag(void)
{
  TIM15->SR = ~TIM_SR_UIF;
}

/**
 * @brief   紧急封锁输出 (中断上下文安全, 无 HAL 调用/无锁)
 * @note    用于故障路径: 清 OENR 立即关断四路输出, 并把两个比较值推到"永不匹配"位置,
 *          保证任何使能路径在重新编程比较值之前都不会产生脉冲。
 *          - 不使用 HAL_HRTIM_WaveformOutputStop(): 其内部 __HAL_LOCK 在中断抢占时
 *            可能返回 HAL_BUSY 而不真正关断
 *          - 若 HRTIM 时钟尚未使能 (初始化早期 Error_Handler) 则直接返回
 */
static inline void bsp_pwm_emergency_off(void)
{
  if ((RCC->APB2ENR & RCC_APB2ENR_HRTIM1EN) == 0U)
  {
    return;
  }

  HRTIM1->sCommonRegs.OENR = 0U;
  HRTIM1->sTimerxRegs[PWM_CAP_TIMER_INDEX].CMP1xR = PWM_COMPARE_INACTIVE;
  HRTIM1->sTimerxRegs[PWM_BUS_TIMER_INDEX].CMP1xR = PWM_COMPARE_INACTIVE;
}

#endif
