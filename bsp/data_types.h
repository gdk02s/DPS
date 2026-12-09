/**
 * @file    data_types.h
 * @brief   跨层共享数据类型 —— ADC 采样、环路参数、保护状态、CAN 报文、标定数据
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    本文件只依赖 <stdint.h>/<stdbool.h>, 不引入任何板级头文件 (分层约束)
 *
 *          【结构体成员顺序约束】ADCValues 的前 8 个成员被 DMA 直接写入, 顺序不可调整:
 *            ADC2 规则组 -> &ADCValues.ADC_Ibat  起连续 3 字 (Ibat, Imotor_avg, Icap_avg)
 *            ADC1 规则组 -> &ADCValues.ADC_Vcap  起连续 2 字 (Vcap, Vbus)
 *          该约束由 bsp_adc.c 中的编译期断言强制检查
 *
 *          【电流符号约定】(2026-12 按新板采样电路核对, 依据见下)
 *            电容电流 Icap  : bias - raw   (正 = 电容放电, 向母线输出)
 *            电池电流 Ibat  : bias - raw   (正 = 电池充电, 母线 -> 电池)
 *            电机电流 Imotor: raw  - bias  (正 = 电机取流, 母线 -> 电机)
 *          物理关系: Icap(放电) = Imotor(取流) + Ibat(充电)
 *          这正是控制器差分参考 "Iref_bat + Imotor" 的由来, 三者不得单独改符号。
 *          依据: 三片 INA240A1 的 IN+/IN- 接法与 R13/R14/R15 的串入位置
 *                U3 ICAP  : IN+ = VCAP(变换器侧)   IN- = VCAP_ICAP(电容侧)
 *                U4 IMOTOR: IN+ = VBUS             IN- = VBUS_IMOTOR
 *                U5 IBAT  : IN+ = VBUS_IBAT(电池侧) IN- = VBUS
 *                (输出 > 1.65V 表示 IN+ > IN-, 即电流自 IN+ 侧流出)
 */
#ifndef __DATA_TYPES_H
#define __DATA_TYPES_H

#include <stdint.h>
#include <stdbool.h>

// ADC 采样结果与标定系数 (前 8 个成员被 DMA 写入, 顺序不可变)
struct DPS_ADCValues_Regular
{
  uint32_t ADC_Ibat;          // 电池电流原始值 (ADC2_IN12 规则组, 3 路并联)
  uint32_t ADC_Imotor_avg;    // 电机电流均值原始值 (ADC2_IN13 规则组)
  uint32_t ADC_Icap_avg;      // 电容电流均值原始值 (ADC2_IN14 规则组)

  uint32_t ADC_Vcap;          // 电容电压原始值 (ADC1_IN11 规则组)
  uint32_t ADC_Vbus;          // 母线电压原始值 (ADC1_IN12 规则组)

  uint32_t ADC_Temp;          // 温度原始值 (无采样通道, 预留)

  uint32_t ADC_IJ_IM;         // 电机电流原始值 (ADC1_IN13 注入组)
  uint32_t ADC_IJ_ICAP;       // 电容电流原始值 (ADC2_IN15 注入组)

  int32_t ADC_Ibat_bias;      // 电池电流零漂
  int32_t ADC_Icap_bias;      // 电容电流零漂
  int32_t ADC_Imotor_bias;    // 电机电流零漂

  float Ibat_Calli;           // 电池电流比例校正系数
  float Vbus_Calli;           // 母线电压比例校正系数
  float Vcap_Calli;           // 电容电压比例校正系数
};

// 快速电流环参数
struct DPS_FastLoopParameters
{
  int32_t Iref_FastLoop;           // 内环电流参考
  int32_t IcapMAX_FastLoop;        // 参考上限
  int32_t IcapMIN_FastLoop;        // 参考下限

  int32_t PI_InputPast_FastLoop;   // PI 上次输入
  int32_t PI_OutputPast_FastLoop;  // PI 上次输出
  int32_t K_factor;                // PI 增益因子
  int32_t M_factor;                // 采样匹配因子
};

// 慢速环路参数
// 注意: 3P3Z/2P2Z 在 100kHz 快速中断中执行, 本结构体仅由母线环 (25kHz) 与快速环写入
struct DPS_SlowLoopParameters
{
  int32_t SoftStartCount_SlowLoop;   // 软启动/故障计数 (唯一写入者: DPS_SlowLoop_Run)

  int32_t Iref_set_SlowLoop;         // 电池电流设定
  int32_t Ierr_SlowLoop_P;           // 电流误差历史
  int32_t Ierr_SlowLoop_PP;
  int32_t Ierr_SlowLoop_PPP;
  int32_t IcapREF_Ibat_SlowLoop_P;   // 电流环输出历史
  int32_t IcapREF_Ibat_SlowLoop_PP;
  int32_t IcapREF_Ibat_SlowLoop_PPP;

  int32_t Vcap_VoltageSet;           // 电容目标电压 (码值)
  int32_t Verr_SlowLoop_P;           // 电压误差历史
  int32_t Verr_SlowLoop_PP;
  int32_t IcapREF_Vcap_SlowLoop_P;   // 电压环输出历史
  int32_t IcapREF_Vcap_SlowLoop_PP;

  int32_t IcapMAX_SlowLoop;          // 内环参考上限
  int32_t IcapMIN_SlowLoop;          // 内环参考下限

  int32_t Vbus_VoltageLimit;         // 母线过压阈值
  int32_t Vcap_VoltageLimit;         // 电容过压阈值

  int32_t Vbus_UnderVoltageLimit;    // 母线欠压阈值
  int32_t Vcap_VoltageSurge;         // 电容浪涌电压阈值
  int32_t CapVoltageSurge_Count;     // 浪涌超限计数

  int32_t VbusDuty_SlowLoop;         // 母线桥占空比
  int32_t Vbus_UVPast_SlowLoop;      // 欠压历史值 (预留)
  int32_t Vbus_UV_IrefPast_SlowLoop; // 欠压电流历史值 (预留)
};

// 标志与运行控制参数
struct Flags_And_Control_Parameters
{
  uint8_t SC_Enable;              // 超级电容使能
  uint8_t Flag_OverCurrent;       // 过流标志
  uint8_t Flag_OverVoltage;       // 过压标志
  uint8_t Flag_OverTemperature;   // 过温标志
  uint8_t Flag_UnderVoltageLock;  // 欠压锁定标志

  uint32_t OC_uwtick;             // 过流时间戳
  uint32_t OV_uwtick;             // 过压时间戳
  uint32_t OT_uwtick;             // 过温时间戳
  uint32_t UVL_uwtick;            // 欠压时间戳

  uint32_t ProgramLoad_Count;     // 主循环空闲计数
  float ProgramLoad_Duty;         // 主循环负载率
};

// 浮点观测参数 (J-Link 调试用, 符号约定见文件头)
struct DPS_FloatParameters
{
  float Vbus;          // 母线电压 (V)
  float Vcap;          // 电容电压 (V)
  float Ibat;          // 电池电流 (A), 正 = 电池充电
  float Icap;          // 电容电流 (A), 正 = 电容充电
  float Imotor;        // 电机电流 (A), 正 = 电机取流
  float ChasisPower;   // 底盘功率 (W) = Vbus * Ibat
  float MotorPower;    // 电机功率 (W) = Vbus * Imotor
};

// CAN 报文与通讯状态
struct DPS_CAN_Msg
{
  uint8_t CAN_TX_Data[8];              // 发送缓冲
  uint8_t CAN_RX_Data[8];              // 接收缓冲

  uint8_t TX_EN_Status;                // 使能状态
  uint8_t TX_ErrorFlag;                // 故障汇总
  uint8_t TX_WPT_EN;                   // 无线充电使能
  uint8_t TX_CapFullFlag;              // 电容充满标志
  uint16_t TX_MotorPower_2KW_Max_PN;   // 电机功率 (偏置编码, -2kW..+2kW -> 0..65535)
  uint16_t TX_CapEnerge_4KJ_Max_P;     // 电容能量 (编码, 0..4kJ -> 0..65535)
  float MotorPower_raw_P_f;            // 功率滤波历史
  float MotorPower_raw_PP_f;
  float MotorPower_LPF_P_f;
  float MotorPower_LPF_PP_f;

  uint8_t WPT_EN;                      // 无线充电使能
  uint8_t WPT_Error_Flag;              // 无线充电故障 (0/1)
  uint8_t WPT_Trans_Status;            // 无线充电传输状态 (0/1)
  uint8_t WPT_Trans_Power;             // 无线充电功率
  uint32_t WPT_Commu_uwtick;           // 无线充电通讯时间戳

  uint8_t RX_Chasis_Power_Set_255W_Max_P;   // 底盘功率设定
  uint8_t RX_Buffer_Energe_255J_Max_P;      // 缓冲能量设定
  uint8_t RX_EN;                            // 使能指令
  uint8_t RX_EN_Count;                      // 使能保持计数
  uint8_t RX_Iref_Scale;                    // 电流参考缩放回传
  float RX_Iref_Comp_Scale_f;               // 电流参考缩放滤波值
  float RX_Compensate_Current_f;            // 补偿电流滤波值
  float Current0;                           // 补偿前电流设定
  float Current1;                           // 补偿后电流设定

  uint32_t CAN_Commu_uwtick;           // CAN 通讯时间戳
};

// 调试参数 (J-Link 在线修改)
struct DPS_DebugParameters
{
  uint32_t PWM_CAP;   // 快速桥占空比 (调试强制值)
  uint32_t PWM_BUS;   // 母线桥占空比 (调试强制值)
  uint8_t PWM_EN;     // 调试 PWM 使能
  uint8_t SC_EN;      // 调试运行使能 (屏蔽 CAN 超时)
};

// 标定参数
struct DPS_CallibrateParameters
{
  uint8_t Calli_Flag;             // 需要标定标志
  uint8_t Calli_Done_and_Save;    // 标定完成并保存
  uint8_t Calli_Vbus;             // 母线电压标定触发
  uint8_t Calli_Vcap;             // 电容电压标定触发
  uint8_t Calli_CS_ZeroPoint;     // 电流零漂标定触发
  uint8_t Calli_Ibat;             // 电池电流标定触发

  float Vbus;
  float Vcap;
  float Ibat;
  float Imotor;
  float Icap;
  float Target;
};

// 死机检测
struct DPS_CollapseDetect
{
  uint32_t _100kHz_IR_Running_uwTick;   // 快速环时间戳 (3.125kHz 更新)
  uint32_t _10kHz_IR_Running_uwTick;    // 母线环时间戳 (实际 25kHz 更新, 名称沿用)
  uint32_t ADC1_Store;                  // 预留 (J-Link 观测位)
  uint32_t ADC2_Store;                  // 预留 (J-Link 观测位)
  uint32_t ADC_freeze_count;            // 预留 (J-Link 观测位)
};

// 浮点/无符号 转换共用体 (Flash 存取用)
typedef union {
  float f;
  uint32_t u;
} float_u32_conv;

// 运行状态枚举
typedef enum
{
  DPS_STATE_INIT = 0,   // 初始化
  DPS_STATE_READY,      // 就绪
  DPS_STATE_ENABLED,    // 运行
  DPS_STATE_FAULT       // 故障锁存
} DPS_State_e;

// ADC 采样结果由 DMA 异步写入, 必须声明为 volatile
extern volatile struct DPS_ADCValues_Regular ADCValues;
extern struct DPS_FastLoopParameters FastLoopPara;
extern struct DPS_SlowLoopParameters SlowLoopPara;
extern struct DPS_DebugParameters DebugParas;
extern struct DPS_CAN_Msg CAN_Msg;
extern struct Flags_And_Control_Parameters ControlParas;
extern struct DPS_CallibrateParameters CalliParas;
extern struct DPS_FloatParameters FloatParas;
extern struct DPS_CollapseDetect CollapseDetect;

#endif
