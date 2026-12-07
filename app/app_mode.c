/**
 * @file    app_mode.c
 * @brief   运行模式与保护状态管理实现
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    无
 */
#include "app_mode.h"
#include "dps_core.h"
#include "system_param.h"
#include "bsp_time.h"
#include "board.h"

// 标志与控制参数
struct Flags_And_Control_Parameters ControlParas = {0};
// 调试参数 (默认占空比 0.5, 调试模式关闭)
struct DPS_DebugParameters DebugParas = {23040U, 23040U, 0U, 0U};

DPS_State_e App_State = DPS_STATE_INIT;

static volatile uint16_t s_led_count = 0;   // 状态灯心跳计数 (CAN 中断会改写)

/**
 * @brief   模式管理初始化
 * @note    调用时机: 外设初始化完成后、PWM 时基启动前
 *          软启动计数直接停在关闭保持值, 保证上电不输出
 */
void App_Mode_Init(void)
{
  SlowLoopPara.SoftStartCount_SlowLoop = SOFT_START_COUNT_DISABLE;
  ControlParas.SC_Enable = 0;
  App_State = DPS_STATE_READY;
}

/**
 * @brief   电压保护阈值换算
 * @note    依赖 Flash 标定系数, 必须在标定值加载后、HRTIM 启动前调用
 */
void App_Mode_UpdateVoltageLimits(void)
{
  if ((ADCValues.Vcap_Calli < CALI_SCALE_MIN) || (ADCValues.Vbus_Calli < CALI_SCALE_MIN))
  {
    return;                                                                // 标定系数无效, 不使用阈值
  }

  SlowLoopPara.Vcap_VoltageLimit =
    (int32_t)(VCAP_VOLTAGE_LIMIT_V * ADC_VOLTAGE_TO_COUNTS / ADCValues.Vcap_Calli);
  SlowLoopPara.Vcap_VoltageSet =
    (int32_t)(VCAP_VOLTAGE_SET_V * ADC_VOLTAGE_TO_COUNTS / ADCValues.Vcap_Calli);
  SlowLoopPara.Vcap_VoltageSurge =
    (int32_t)(VCAP_VOLTAGE_SURGE_V * ADC_VOLTAGE_TO_COUNTS / ADCValues.Vcap_Calli);
  SlowLoopPara.Vbus_VoltageLimit =
    (int32_t)(VBUS_VOLTAGE_LIMIT_V * ADC_VOLTAGE_TO_COUNTS / ADCValues.Vbus_Calli);
  SlowLoopPara.Vbus_UnderVoltageLimit =
    (int32_t)(VBUS_UNDER_VOLTAGE_LIMIT_V * ADC_VOLTAGE_TO_COUNTS / ADCValues.Vbus_Calli);
}

/**
 * @brief   请求立即刷新状态灯 (CAN 收到报文时调用)
 * @note    把心跳计数直接跳到"熄灭点", 使下一次 1kHz 调度立刻熄灭心跳灯,
 *          用于表示 CAN 通讯活跃。s_led_count 在 0..498 之间循环, 旧实现判断 >509
 *          永远不成立, 属于空函数。
 */
void App_Mode_RequestImmediate(void)
{
  if (s_led_count < 166U)
  {
    s_led_count = 166U;
  }
}

/**
 * @brief   保护状态更新与状态灯刷新
 * @note    调用时机: 主循环 1kHz 调度
 */
void App_Mode_Update(void)
{
  uint32_t now = bsp_time_get_ms();

#if (ADC_TEMP_CHANNEL_ENABLED != 0U)
  if (ADCValues.ADC_Temp > TEMPERATURE_LIMIT_ADC)                          // 过温保护
  {
    DPS_RequestFault(DPS_FAULT_OT);                                        // 时间戳由母线环记录
  }
#endif

  ControlParas.Flag_OverCurrent =                                          // 过流标志
    ((now - ControlParas.OC_uwtick) < PROTECT_FLAG_TIMEOUT_MS) ? 1U : 0U;
  ControlParas.Flag_OverVoltage =                                          // 过压标志
    ((now - ControlParas.OV_uwtick) < PROTECT_FLAG_TIMEOUT_MS) ? 1U : 0U;
  ControlParas.Flag_UnderVoltageLock =                                     // 欠压标志
    ((now - ControlParas.UVL_uwtick) < PROTECT_FLAG_TIMEOUT_MS) ? 1U : 0U;
  ControlParas.Flag_OverTemperature =                                      // 过温标志
    ((now - ControlParas.OT_uwtick) < PROTECT_FLAG_TIMEOUT_MS) ? 1U : 0U;

  if ((!DebugParas.SC_EN) && ((now - CAN_Msg.CAN_Commu_uwtick) > CAN_TIMEOUT_MS))
  {
    ControlParas.SC_Enable = 0;                                            // 通讯超时失能
  }

  if (ControlParas.Flag_OverCurrent || ControlParas.Flag_OverTemperature
   || ControlParas.Flag_OverVoltage || ControlParas.Flag_UnderVoltageLock)
  {
    Board_Led1(true);                                                      // 故障灯常亮
    App_State = DPS_STATE_FAULT;
  }
  else
  {
    Board_Led1(false);
    App_State = ControlParas.SC_Enable ? DPS_STATE_ENABLED : DPS_STATE_READY;
  }

  s_led_count++;
  if (s_led_count >= 499U)
  {
    s_led_count = 0U;
  }

  if (s_led_count == 0U)                                                   // 心跳灯
  {
    Board_Led2(true);
  }
  else if ((s_led_count == 166U) && ((now - CAN_Msg.CAN_Commu_uwtick) > 100U))
  {
    Board_Led2(false);
  }
  else if (s_led_count == 450U)
  {
    Board_Led2(false);
  }
}
