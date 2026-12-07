/**
 * @file    bsp_pwm.c
 * @brief   PWM 输出实现 —— HRTIM1 时基启动与双半桥输出使能
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    Timer A 电容侧 / Timer B 母线侧, 死区由 HRTIM 硬件插入
 */
#include "bsp_pwm.h"
#include "tim.h"

/**
 * @brief   PWM 时基启动
 * @note    调用时机: ADC 注入组启动之后 (HRTIM 比较事件触发 ADC)
 *          先启动 HRTIM 计数, 再启动 TIM15 慢速环中断
 */
void bsp_pwm_init(void)
{
  HAL_HRTIM_WaveformCountStart(&hhrtim1, HRTIM_TIMERID_TIMER_A + HRTIM_TIMERID_TIMER_B);
  HAL_TIM_Base_Start_IT(&htim15);
}

/**
 * @brief   使能双半桥 PWM 输出
 */
void bsp_pwm_output_enable(void)
{
  HAL_HRTIM_WaveformOutputStart(&hhrtim1,
    HRTIM_OUTPUT_TA1 + HRTIM_OUTPUT_TA2 + HRTIM_OUTPUT_TB1 + HRTIM_OUTPUT_TB2);
}

/**
 * @brief   关闭双半桥 PWM 输出
 */
void bsp_pwm_output_disable(void)
{
  HAL_HRTIM_WaveformOutputStop(&hhrtim1,
    HRTIM_OUTPUT_TA1 + HRTIM_OUTPUT_TA2 + HRTIM_OUTPUT_TB1 + HRTIM_OUTPUT_TB2);
}
