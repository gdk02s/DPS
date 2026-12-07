/**
 * @file    app_calib.c
 * @brief   采样标定实现
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    Flash 布局: 0x00 Vbus_Calli / 0x04 Vcap_Calli / 0x08 Ibat_Calli
 *                       0x0C Ibat_bias / 0x10 Icap_bias / 0x14 Imotor_bias
 *          电流符号约定见 data_types.h (Ibat/Icap = bias-raw, Imotor = raw-bias)
 */
#include "app_calib.h"
#include "system_param.h"
#include "bsp_storage.h"
#include "bsp_time.h"
#include "board.h"

// 标定参数
struct DPS_CallibrateParameters CalliParas = {0};

/**
 * @brief   用默认值填充标定系数
 * @note    任何"标定值无效"路径都必须走这里。原实现在读取失败时直接 return,
 *          会让 Vbus_Calli/Vcap_Calli 保持 0.0f, 导致后续阈值换算除零、电流环路误判过流。
 */
static void App_Calib_UseDefault(void)
{
  ADCValues.ADC_Ibat_bias = CALI_DEFAULT_BIAS;
  ADCValues.ADC_Icap_bias = CALI_DEFAULT_BIAS;
  ADCValues.ADC_Imotor_bias = CALI_DEFAULT_BIAS;

  ADCValues.Ibat_Calli = CALI_DEFAULT_SCALE;
  ADCValues.Vbus_Calli = CALI_DEFAULT_SCALE;
  ADCValues.Vcap_Calli = CALI_DEFAULT_SCALE;

  CalliParas.Calli_Flag = 1U;                                              // 提示需要在线标定
}

/**
 * @brief   从 Flash 加载标定值
 * @note    数值越界 (含擦除态 0xFFFFFFFF -> NaN) 时使用默认值并置位 Calli_Flag
 */
void App_Calib_Load(void)
{
  uint32_t words[6] = {0};
  float_u32_conv conv1;
  float_u32_conv conv2;
  float_u32_conv conv3;
  bool valid;

  valid = bsp_storage_read(0U, words, sizeof(words));

  if (valid)
  {
    conv1.u = words[0];
    conv2.u = words[1];
    conv3.u = words[2];

    valid = (conv1.f > CALI_SCALE_MIN) && (conv1.f < CALI_SCALE_MAX)
         && (conv2.f > CALI_SCALE_MIN) && (conv2.f < CALI_SCALE_MAX)
         && (conv3.f > CALI_SCALE_MIN) && (conv3.f < CALI_SCALE_MAX)
         && (words[3] > CALI_BIAS_MIN) && (words[3] < CALI_BIAS_MAX)
         && (words[4] > CALI_BIAS_MIN) && (words[4] < CALI_BIAS_MAX)
         && (words[5] > CALI_BIAS_MIN) && (words[5] < CALI_BIAS_MAX);

    if (valid)
    {
      ADCValues.ADC_Ibat_bias = (int32_t)words[3];
      ADCValues.ADC_Icap_bias = (int32_t)words[4];
      ADCValues.ADC_Imotor_bias = (int32_t)words[5];

      ADCValues.Ibat_Calli = conv3.f;
      ADCValues.Vbus_Calli = conv1.f;
      ADCValues.Vcap_Calli = conv2.f;

      CalliParas.Calli_Flag = 0U;
    }
  }

  if (!valid)                                                              // 标定数据无效
  {
    App_Calib_UseDefault();
  }
}

/**
 * @brief   在线标定流程 (不返回)
 * @note    标定过程中关闭输出并保持关闭保持计数
 *          通过 J-Link 设置 CalliParas 各触发位完成校正, 保存后自动复位
 *          注意: 本流程必须在 bsp_watchdog_init() 之前调用, 否则擦除页时的
 *          毫秒级阻塞会触发看门狗复位
 */
void App_Calib_Run(void)
{
  uint32_t words[6];

  while (1)
  {
    Board_Led1(true);
    Board_Led2(true);

    bsp_time_delay_ms(1);
    ControlParas.SC_Enable = 0;
    SlowLoopPara.SoftStartCount_SlowLoop = SOFT_START_COUNT_DISABLE;

    CalliParas.Ibat = 0.9f * CalliParas.Ibat + 0.1f * (1 / ADC_CURRENT_TO_COUNTS / CURRENT_CHANNEL_DIV)
      * ADCValues.Ibat_Calli * (float)(ADCValues.ADC_Ibat_bias - (int32_t)ADCValues.ADC_Ibat);
    CalliParas.Imotor = 0.9f * CalliParas.Imotor + 0.1f * (1 / ADC_CURRENT_TO_COUNTS)
      * (float)((int32_t)ADCValues.ADC_IJ_IM - ADCValues.ADC_Imotor_bias);
    CalliParas.Icap = 0.9f * CalliParas.Icap + 0.1f * (1 / ADC_CURRENT_TO_COUNTS)
      * (float)(ADCValues.ADC_Icap_bias - (int32_t)ADCValues.ADC_IJ_ICAP);
    CalliParas.Vbus = 0.9f * CalliParas.Vbus + 0.1f * (1 / ADC_VOLTAGE_TO_COUNTS)
      * ADCValues.Vbus_Calli * (float)ADCValues.ADC_Vbus;
    CalliParas.Vcap = 0.9f * CalliParas.Vcap + 0.1f * (1 / ADC_VOLTAGE_TO_COUNTS)
      * ADCValues.Vcap_Calli * (float)ADCValues.ADC_Vcap;

    if (CalliParas.Target != 0)
    {
      if (CalliParas.Calli_Vbus)
      {
        ADCValues.Vbus_Calli *= (CalliParas.Target / CalliParas.Vbus);
        CalliParas.Calli_Vbus = 0;
      }
      if (CalliParas.Calli_Vcap)
      {
        ADCValues.Vcap_Calli *= (CalliParas.Target / CalliParas.Vcap);
        CalliParas.Calli_Vcap = 0;
      }
      if (CalliParas.Calli_Ibat)
      {
        ADCValues.Ibat_Calli *= (CalliParas.Target / CalliParas.Ibat);
        CalliParas.Calli_Ibat = 0;
      }
    }

    if (CalliParas.Calli_CS_ZeroPoint)                                     // 电流零漂标定 (须无电流)
    {
      // Ibat: 测量值 = bias-raw => 需要 bias += -Ibat
      ADCValues.ADC_Ibat_bias += (int32_t)(-CalliParas.Ibat * ADC_CURRENT_TO_COUNTS
        * CURRENT_CHANNEL_DIV / ADCValues.Ibat_Calli);
      // Icap: 测量值 = bias-raw => 需要 bias -= Icap
      ADCValues.ADC_Icap_bias -= (int32_t)(CalliParas.Icap * ADC_CURRENT_TO_COUNTS);
      // Imotor: 测量值 = raw-bias => 需要 bias += Imotor
      ADCValues.ADC_Imotor_bias += (int32_t)(CalliParas.Imotor * ADC_CURRENT_TO_COUNTS);
      CalliParas.Calli_CS_ZeroPoint = 0;
    }

    if (CalliParas.Calli_Done_and_Save)                                    // 保存并复位
    {
      float_u32_conv conv1;
      float_u32_conv conv2;
      float_u32_conv conv3;

      Board_Led1(false);
      Board_Led2(false);

      conv1.f = ADCValues.Vbus_Calli;
      conv2.f = ADCValues.Vcap_Calli;
      conv3.f = ADCValues.Ibat_Calli;

      words[0] = conv1.u;
      words[1] = conv2.u;
      words[2] = conv3.u;
      words[3] = (uint32_t)ADCValues.ADC_Ibat_bias;
      words[4] = (uint32_t)ADCValues.ADC_Icap_bias;
      words[5] = (uint32_t)ADCValues.ADC_Imotor_bias;

      __disable_irq();
      (void)bsp_storage_erase(0U);
      (void)bsp_storage_write(0U, words, sizeof(words));
      __enable_irq();

      bsp_time_delay_ms(200);
      Board_Led1(true);
      Board_Led2(true);

      NVIC_SystemReset();
    }
  }
}
