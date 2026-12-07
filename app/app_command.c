/**
 * @file    app_command.c
 * @brief   通讯层实现 —— CAN 状态帧发送与指令帧解析
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    中断/任务分工: CAN 接收中断只做"取帧 + 状态位解析 + 快照",
 *          涉及浮点除法与滤波的电流参考计算全部移到 1kHz 主循环, 避免阻塞中断。
 */
#include "app_command.h"
#include "app_mode.h"
#include "system_param.h"
#include "bsp_comm.h"
#include "bsp_time.h"
#include "can.h"
#include <stdbool.h>

// CAN 报文与通讯状态
struct DPS_CAN_Msg CAN_Msg = {0};

// 指令快照 (CAN 中断写入, 1kHz 主循环消费)
static volatile uint8_t s_cmd_pending = 0U;
static volatile uint8_t s_cmd_power = 0U;
static volatile uint8_t s_cmd_energy = 0U;

/**
 * @brief   有符号量 -> 偏置编码 (0..65535)
 * @param   value 物理量
 * @param   limit 量程上限 (量程为 -limit..+limit)
 * @return  编码值, -limit -> 0, 0 -> 32767, +limit -> 65535
 * @note    必须在换算前限幅, 否则 +limit 会算出 65536 并回绕为 0
 */
static uint16_t App_Command_EncodeSigned(float value, float limit)
{
  if (value != value)                                                      // NaN
  {
    value = 0.0f;
  }
  if (value > limit)
  {
    value = limit;
  }
  if (value < -limit)
  {
    value = -limit;
  }

  return (uint16_t)(int32_t)((value + limit) * (65535.0f / (2.0f * limit)));
}

/**
 * @brief   能量 -> 无符号编码 (0..65535)
 * @param   energy 能量 (J)
 * @return  编码值, 0 -> 0, 4000J -> 65535
 */
static uint16_t App_Command_EncodeEnergy(float energy)
{
  if (energy != energy)                                                    // NaN
  {
    energy = 0.0f;
  }
  if (energy < 0.0f)
  {
    energy = 0.0f;
  }
  if (energy > 4000.0f)
  {
    energy = 4000.0f;
  }

  return (uint16_t)(int32_t)(energy * (65535.0f / 4000.0f));
}

/**
 * @brief   缓冲能量闭环与电池电流参考计算
 * @note    由 1kHz 主循环调用; 原实现位于 CAN 接收中断内
 */
static void App_Command_UpdateCurrentRef(void)
{
  const float vbus = FloatParas.Vbus;
  const float ibat_calli = ADCValues.Ibat_Calli;

  if ((vbus < 1.0f) || (ibat_calli < CALI_SCALE_MIN))                      // 母线未建立/系数无效
  {
    return;
  }

  const float ibat_lim_f = IBAT_CURRENT_LIMIT_A * CURRENT_CHANNEL_DIV * ADC_CURRENT_TO_COUNTS;
  const int32_t ibat_lim = (int32_t)ibat_lim_f;
  const int32_t iref_min = (int32_t)(1.0f * CURRENT_CHANNEL_DIV * ADC_CURRENT_TO_COUNTS);

  float current_set = ((float)s_cmd_power / vbus) / ibat_calli;

  CAN_Msg.Current0 = current_set;                                          // 补偿前电流设定

  if (current_set > 10.0f)
  {
    current_set = 10.0f;
  }
  if (current_set < 1.0f)
  {
    current_set = 1.0f;
  }

  float compensate_current;
  float comp_scale_f;
  uint8_t comp_scale;

  if (s_cmd_energy > BUFFER_ENERGY_REF)                                    // 缓冲能量充足: 补偿充电
  {
    compensate_current = (1.0f - CAN_IREF_LPF_ALPHA) * CAN_Msg.RX_Compensate_Current_f
      + (CAN_IREF_LPF_ALPHA * 0.1f) * current_set;

    current_set = current_set * 1.1f;

    comp_scale_f = (1.0f - CAN_IREF_LPF_ALPHA) * CAN_Msg.RX_Iref_Comp_Scale_f
      + CAN_IREF_LPF_ALPHA * 50.0f;

    comp_scale = 160U;
  }
  else if (s_cmd_energy == BUFFER_ENERGY_REF)                              // 缓冲能量平衡
  {
    compensate_current = CAN_Msg.RX_Compensate_Current_f;
    current_set += compensate_current;

    comp_scale_f = CAN_Msg.RX_Iref_Comp_Scale_f;

    int32_t scale = (int32_t)(100.0f + comp_scale_f);
    scale = (scale < 0) ? 0 : scale;
    scale = (scale > 255) ? 255 : scale;
    comp_scale = (uint8_t)scale;
  }
  else                                                                     // 缓冲能量不足: 放电补偿
  {
    compensate_current = (1.0f - CAN_IREF_LPF_ALPHA) * CAN_Msg.RX_Compensate_Current_f
      - (CAN_IREF_LPF_ALPHA * 0.1f) * current_set;

    current_set = current_set * 0.9f;

    comp_scale_f = (1.0f - CAN_IREF_LPF_ALPHA) * CAN_Msg.RX_Iref_Comp_Scale_f
      - CAN_IREF_LPF_ALPHA * 50.0f;

    comp_scale = 40U;
  }

  CAN_Msg.Current1 = current_set;                                          // 补偿后电流设定

  int32_t current_cnt = (int32_t)(current_set * CURRENT_CHANNEL_DIV * ADC_CURRENT_TO_COUNTS);

  if (current_cnt > ibat_lim)
  {
    current_cnt = ibat_lim;
  }
  if (current_cnt < iref_min)
  {
    current_cnt = iref_min;
  }

  SlowLoopPara.Iref_set_SlowLoop = current_cnt;
  CAN_Msg.RX_Compensate_Current_f = compensate_current;
  CAN_Msg.RX_Iref_Comp_Scale_f = comp_scale_f;
  CAN_Msg.RX_Iref_Scale = comp_scale;
}

/**
 * @brief   通讯层初始化
 * @note    过滤器与 CAN 启动由 bsp_comm_init 完成, 此处仅复位协议状态
 */
void App_Command_Init(void)
{
  s_cmd_pending = 0U;
}

/**
 * @brief   周期发送状态帧 (1kHz) 并处理挂起的指令
 * @note    帧格式: [0]状态位 [1:2]电容能量 [3:4]电机功率 [5:6]时间戳 [7]电流缩放
 */
void App_Command_Poll(void)
{
  uint32_t now = bsp_time_get_ms();

  if (s_cmd_pending != 0U)                                                 // 消费指令快照
  {
    s_cmd_pending = 0U;

    if (CAN_Msg.RX_EN_Count != 0U)
    {
      App_Command_UpdateCurrentRef();
    }
  }

  CAN_Msg.TX_EN_Status = ControlParas.SC_Enable;                           // 使能状态

  CAN_Msg.TX_ErrorFlag =                                                   // 故障汇总
    (uint8_t)(ControlParas.Flag_OverCurrent
    || ControlParas.Flag_OverTemperature
    || ControlParas.Flag_OverVoltage
    || ControlParas.Flag_UnderVoltageLock);

  CAN_Msg.TX_MotorPower_2KW_Max_PN =                                       // -2kW~+2kW 映射 0~65535
    App_Command_EncodeSigned(CAN_Msg.MotorPower_LPF_P_f, 2000.0f);

  CAN_Msg.TX_CapEnerge_4KJ_Max_P =                                         // 0~4kJ 映射 0~65535
    App_Command_EncodeEnergy(0.5f * SUPERCAP_FARAD
      * FloatParas.Vcap * FloatParas.Vcap);

  // 无线充电: 使能 && 传输中 && 无故障 && 通讯未超时
  CAN_Msg.TX_WPT_EN =
    (uint8_t)((CAN_Msg.WPT_EN != 0U)
           && (CAN_Msg.WPT_Trans_Status != 0U)
           && (CAN_Msg.WPT_Error_Flag == 0U)
           && ((now - CAN_Msg.WPT_Commu_uwtick) < 1000U));

  const int32_t vcap_set = SlowLoopPara.Vcap_VoltageSet;                   // 充满标志
  CAN_Msg.TX_CapFullFlag =
    ((vcap_set > 0) && ((int32_t)ADCValues.ADC_Vcap > (vcap_set - 10))) ? 1U : 0U;

  CAN_Msg.CAN_TX_Data[0] = 0x00;
  CAN_Msg.CAN_TX_Data[0] |= CAN_Msg.TX_EN_Status;
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(CAN_Msg.TX_ErrorFlag << 1);
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(CAN_Msg.TX_WPT_EN << 2);
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(CAN_Msg.TX_CapFullFlag << 3);
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(ControlParas.Flag_OverCurrent << 4);
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(ControlParas.Flag_OverVoltage << 5);
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(ControlParas.Flag_UnderVoltageLock << 6);
  CAN_Msg.CAN_TX_Data[0] |= (uint8_t)(ControlParas.Flag_OverTemperature << 7);

  CAN_Msg.CAN_TX_Data[1] = (uint8_t)CAN_Msg.TX_CapEnerge_4KJ_Max_P;
  CAN_Msg.CAN_TX_Data[2] = (uint8_t)(CAN_Msg.TX_CapEnerge_4KJ_Max_P >> 8);

  CAN_Msg.CAN_TX_Data[3] = (uint8_t)CAN_Msg.TX_MotorPower_2KW_Max_PN;
  CAN_Msg.CAN_TX_Data[4] = (uint8_t)(CAN_Msg.TX_MotorPower_2KW_Max_PN >> 8);

  CAN_Msg.CAN_TX_Data[5] = (uint8_t)(now >> 10);
  CAN_Msg.CAN_TX_Data[6] = (uint8_t)(now >> 18);

  CAN_Msg.CAN_TX_Data[7] = CAN_Msg.RX_Iref_Scale;

  (void)bsp_comm_send(CAN_ID_SC, CAN_Msg.CAN_TX_Data, 8U);                 // 邮箱满时丢弃本帧
}

/**
 * @brief   CAN 接收回调 (中断上下文)
 * @param   hcan CAN 句柄
 * @note    只做取帧、位解析与快照, 不做浮点运算
 *          帧格式 0x130: | Byte[7..4] unused | Byte[3] 设定功率 | Byte[2] 缓冲能量 |
 *                         Byte[1] unused | Byte[0].0 使能位 |
 *          帧格式 0x140: | Byte[7..2] unused | Byte[1] 功率 | Byte[0].0 使能
 *                         Byte[0].1 故障 | Byte[0].2 传输状态 |
 */
void App_Command_OnRx(CAN_HandleTypeDef *hcan)
{
  if (HAL_CAN_GetRxMessage(hcan, CAN_FilterFIFO0, &CAN_RX_Msg, CAN_Msg.CAN_RX_Data) != HAL_OK)
  {
    return;                                                                // 取帧失败: 不解析残留数据
  }

  App_Mode_RequestImmediate();                                             // 立即刷新状态灯

  switch (CAN_RX_Msg.StdId)
  {
    case CAN_ID_RM_BOARD_A:
    {
      s_cmd_power = CAN_Msg.CAN_RX_Data[3];
      s_cmd_energy = CAN_Msg.CAN_RX_Data[2];

      CAN_Msg.RX_Chasis_Power_Set_255W_Max_P = s_cmd_power;
      CAN_Msg.RX_Buffer_Energe_255J_Max_P = s_cmd_energy;
      CAN_Msg.RX_EN = (uint8_t)(CAN_Msg.CAN_RX_Data[0] & 0x01U);

      if (CAN_Msg.RX_EN != 0U)
      {
        CAN_Msg.RX_EN_Count = CAN_ENABLE_HOLD_TICKS;
      }
      else if (CAN_Msg.RX_EN_Count != 0U)
      {
        CAN_Msg.RX_EN_Count--;
      }
      else
      {
        ControlParas.SC_Enable = 0U;
      }

      if (CAN_Msg.RX_EN_Count != 0U)
      {
        ControlParas.SC_Enable = 1U;                                       // 使能超级电容
        s_cmd_pending = 1U;                                                // 参考计算交主循环
      }

      CAN_Msg.CAN_Commu_uwtick = bsp_time_get_ms();
    }
      break;

    case CAN_ID_WPT:
    {
      // 位必须归一化为 0/1, 否则后续 "&" 组合恒为 0
      CAN_Msg.WPT_EN           = (uint8_t)((CAN_Msg.CAN_RX_Data[0] >> 0) & 0x01U);
      CAN_Msg.WPT_Error_Flag   = (uint8_t)((CAN_Msg.CAN_RX_Data[0] >> 1) & 0x01U);
      CAN_Msg.WPT_Trans_Status = (uint8_t)((CAN_Msg.CAN_RX_Data[0] >> 2) & 0x01U);
      CAN_Msg.WPT_Trans_Power  = CAN_Msg.CAN_RX_Data[1];

      CAN_Msg.WPT_Commu_uwtick = bsp_time_get_ms();
    }
      break;

    default:
      break;
  }
}
