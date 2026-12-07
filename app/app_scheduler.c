/**
 * @file    app_scheduler.c
 * @brief   应用调度实现 —— 上电初始化流程与 1kHz 主循环任务
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    无
 */
#include "app_scheduler.h"
#include "app_calib.h"
#include "app_command.h"
#include "app_mode.h"
#include "system_param.h"
#include "data_types.h"
#include "bsp_adc.h"
#include "bsp_comm.h"
#include "bsp_pwm.h"
#include "bsp_storage.h"
#include "bsp_time.h"
#include "bsp_watchdog.h"
#include "board.h"

// 浮点观测参数
struct DPS_FloatParameters FloatParas = {0};

static uint32_t s_last_tick = 0;   // 主循环节拍时间戳

/**
 * @brief   应用初始化
 * @note    顺序要求:
 *          1) 模式参数先就位 (软启动计数 = 关闭保持值, 保证上电无输出)
 *          2) 标定值加载完成后再换算电压保护阈值, 且必须早于定时器启动
 *             (否则保护阈值恒为 0, 快速环会持续误报过压)
 *          3) ADC 注入组先于 HRTIM 启动, 避免首个触发丢失
 *          4) 稳定等待结束后再启动看门狗
 */
void App_Init(void)
{
  bsp_time_init();
  Board_Init();
  App_Mode_Init();
  bsp_storage_init();

  App_Calib_Load();                                                       // 1) 加载标定系数
  App_Mode_UpdateVoltageLimits();                                         // 2) 换算保护阈值

  bsp_adc_init();                                                         // 3) ADC 先就绪
  bsp_pwm_init();                                                         // 4) 再启动 HRTIM/TIM15

  bsp_comm_init();
  App_Command_Init();

  for (uint32_t n = 0; n < STARTUP_SETTLE_MS; n++)                         // 上电稳定等待
  {
    bsp_time_delay_ms(1);
    Board_Led1(true);
    Board_Led2(true);

#if (CALIB_ENABLE != 0U)
    if (CalliParas.Calli_Flag)
    {
      App_Calib_Run();
    }
#endif
  }

#if (CALIB_ENABLE != 0U)
  App_Mode_UpdateVoltageLimits();                                         // 标定流程可能改动系数
#endif

  bsp_watchdog_init();

  s_last_tick = bsp_time_get_ms();
}

/**
 * @brief   主循环任务 (1kHz)
 * @note    节拍间空闲时间用于统计 CPU 负载率
 */
void App_Run(void)
{
  uint32_t now = bsp_time_get_ms();

  if (now != s_last_tick)                                                  // 1ms 任务
  {
    s_last_tick = now;

    ControlParas.ProgramLoad_Duty =
      1.0f - (float)ControlParas.ProgramLoad_Count * (1.0f / PROGRAM_LOAD_SCALE);
    ControlParas.ProgramLoad_Count = 0;

    App_Command_Poll();
    App_Mode_Update();

    // 电流符号约定 (见 data_types.h): Ibat/Icap 取 bias-raw, Imotor 取 raw-bias
    FloatParas.Vbus = 0.9f * FloatParas.Vbus
      + (float)ADCValues.ADC_Vbus * ADCValues.Vbus_Calli * (1 / ADC_VOLTAGE_TO_COUNTS) * 0.1f;
    FloatParas.Vcap = 0.9f * FloatParas.Vcap
      + (float)ADCValues.ADC_Vcap * ADCValues.Vcap_Calli * (1 / ADC_VOLTAGE_TO_COUNTS) * 0.1f;
    FloatParas.Ibat = 0.9f * FloatParas.Ibat
      + (float)(ADCValues.ADC_Ibat_bias - (int32_t)ADCValues.ADC_Ibat)
      * ADCValues.Ibat_Calli * (1 / ADC_CURRENT_TO_COUNTS / CURRENT_CHANNEL_DIV) * 0.1f;
    FloatParas.Icap = 0.9f * FloatParas.Icap
      + (float)(ADCValues.ADC_Icap_bias - (int32_t)ADCValues.ADC_IJ_ICAP)
      * (1 / ADC_CURRENT_TO_COUNTS) * 0.1f;
    FloatParas.Imotor = 0.9f * FloatParas.Imotor
      + (float)((int32_t)ADCValues.ADC_IJ_IM - ADCValues.ADC_Imotor_bias)
      * (1 / ADC_CURRENT_TO_COUNTS) * 0.1f;
    FloatParas.ChasisPower = FloatParas.Vbus * FloatParas.Ibat;
    FloatParas.MotorPower = FloatParas.Vbus * FloatParas.Imotor;

    bsp_watchdog_poll();
  }
  else
  {
    ControlParas.ProgramLoad_Count++;
  }
}
