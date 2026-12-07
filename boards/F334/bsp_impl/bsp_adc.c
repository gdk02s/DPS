/**
 * @file    bsp_adc.c
 * @brief   ADC 采样实现 —— 标定、注入组启动与规则组 DMA 启动
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    ADC1/ADC2 由 HRTIM1 触发, 规则组结果由 DMA 循环搬运到 ADCValues
 *          规则组触发: ADC1 <- HRTIM TRG1 (Timer A CMP3), ADC2 <- HRTIM TRG3 (Timer A CMP4)
 *          注入组触发: ADC1/ADC2 <- HRTIM TRG2 (Timer B CMP2)
 */
#include "bsp_adc.h"
#include <stddef.h>

// ADC 采样结果 (由 DMA 异步写入, 因此声明为 volatile)
volatile struct DPS_ADCValues_Regular ADCValues = {0};

/*
 * 编译期布局约束: DMA 直接按连续地址搬运, 成员顺序/间距不可变。
 * 一旦有人调整 data_types.h 中的成员顺序, 这里会立刻编译失败。
 */
typedef char dps_layout_check_adc1_dma[
  ((offsetof(struct DPS_ADCValues_Regular, ADC_Vbus)
    == (offsetof(struct DPS_ADCValues_Regular, ADC_Vcap) + 4)) ? 1 : -1)];

typedef char dps_layout_check_adc2_dma[
  (((offsetof(struct DPS_ADCValues_Regular, ADC_Imotor_avg)
     == (offsetof(struct DPS_ADCValues_Regular, ADC_Ibat) + 4))
    && (offsetof(struct DPS_ADCValues_Regular, ADC_Icap_avg)
        == (offsetof(struct DPS_ADCValues_Regular, ADC_Ibat) + 8))) ? 1 : -1)];

/**
 * @brief   ADC 采样初始化
 * @note    调用时机: 时钟与外设初始化完成后, HRTIM 启动前
 *          先执行自校准, 再启动注入组 (快速环) 与规则组 DMA (慢速观测)
 *          pData 需要 uint32_t*, 而目标成员为 volatile (DMA 异步写), 此处显式去限定
 */
void bsp_adc_init(void)
{
  HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
  HAL_ADCEx_Calibration_Start(&hadc2, ADC_SINGLE_ENDED);

  HAL_ADCEx_InjectedStart_IT(&hadc1);
  HAL_ADCEx_InjectedStart(&hadc2);

  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)&ADCValues.ADC_Vcap, 2U);
  HAL_ADC_Start_DMA(&hadc2, (uint32_t *)&ADCValues.ADC_Ibat, 3U);
}
