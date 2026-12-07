/**
 * @file    bsp_adc.h
 * @brief   ADC 采样接口 —— ADC1/ADC2 规则组 DMA + 注入组同步采样
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    【板级依赖】本头文件直接使用 hadc1/hadc2 与 ADC 寄存器宏,
 *          属于 F334 平台实现的一部分, 不属于可移植接口
 *
 *          通道映射 (F334, 与原理图一致):
 *          ADC1 规则组: C11=PB0=Vcap, C12=PB1=Vbus    注入组: C13=PB13=Imotor (HRTIM TRG2)
 *          ADC2 规则组: C12=PB2=Ibat, C13=PB12=Imotor_avg, C14=PB14=Icap_avg
 *                      注入组: C15=PB15=Icap (HRTIM TRG2)
 *          规则组分别由 HRTIM TRG1(ADC1)/TRG3(ADC2) 触发, 结果经 DMA 循环搬运到 ADCValues
 *
 *          注入组同步性说明: ADC1/ADC2 由同一个 HRTIM TRG2 事件触发, 共用 ADC12 时钟,
 *          采样时间/分辨率相同, 因此两组 JEOC 的偏差在 1 个 ADC 周期 (~14ns) 量级,
 *          远小于中断入口延迟 (>170ns)。中断服务函数内先读 JDR1 再处理即可, 无需忙等。
 */
#ifndef __BSP_ADC_H
#define __BSP_ADC_H

#include "main.h"
#include "adc.h"
#include "data_types.h"

void bsp_adc_init(void);

/**
 * @brief   清除注入组中断标志
 * @note    static inline: 快速环末尾调用, 避免 HAL 采样回调的额外分发开销
 */
static inline void bsp_adc_clear_injected_flags(void)
{
  hadc1.Instance->ISR = (ADC_FLAG_JEOC | ADC_FLAG_JEOS);
  hadc2.Instance->ISR = (ADC_FLAG_JEOC | ADC_FLAG_JEOS);
}

/**
 * @brief   更新注入组观测值 (供慢速环/主循环/J-Link 使用)
 * @note    static inline: 慢速环 25kHz 调用
 *          读 JDR1 会同时清除对应的 JEOC 标志
 */
static inline void bsp_adc_update_injected_observation(void)
{
  ADCValues.ADC_IJ_ICAP = hadc2.Instance->JDR1;
  ADCValues.ADC_IJ_IM = hadc1.Instance->JDR1;
}

#endif
