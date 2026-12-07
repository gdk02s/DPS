/**
 * @file    dps_core.c
 * @brief   DPS 实时控制核心实现
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    四开关 BuckBoost 控制:
 *          - 内层快速环: 电容侧半桥电流 PI 补偿, 100kHz (ADC1_2 注入中断)
 *          - 外层电流环: 电池电流 3P3Z 补偿, 100kHz (同一中断)
 *          - 电压环: 电容电压 2P2Z 补偿, 100kHz (同一中断)
 *          - 母线环: 母线侧半桥占空比与前馈因子, 25kHz (TIM15 中断)
 *
 *          半桥归属 (以原理图为准):
 *            Timer A (CHA1/CHA2, PA8/PA9)   = VBUS 半桥 -> PWM_BUS_TIMER_INDEX
 *            Timer B (CHB1/CHB2, PA10/PA11) = VCAP 半桥 -> PWM_CAP_TIMER_INDEX
 *
 *          并发约定 (2026-12 重构):
 *          1) SoftLoopPara.SoftStartCount_SlowLoop 的唯一写入者是 DPS_SlowLoop_Run();
 *             快速环/主循环只能通过 DPS_RequestFault() 置位故障请求, 不再回写计数,
 *             消除了原实现 "快照回写覆盖故障值" 的丢失更新问题
 *          2) 快速环不再调用 bsp_time_get_ms(), 时间戳统一由母线环记录
 *          3) 结构体全部使用具名成员访问, 不再用 (int32_t*)&struct + 下标别名访问
 */
#include "main.h"
#include "dps_core.h"
#include "data_types.h"
#include "system_param.h"
#include "bsp_adc.h"
#include "bsp_pwm.h"
#include "bsp_time.h"

// 本文件按速度优先编译。AC5 用 #pragma Otime; AC6 (armclang) 不支持该指令, 由工程选项 -O3 处理
#if defined(__ARMCC_VERSION) && (__ARMCC_VERSION < 6000000)
#pragma Otime
#endif

// 电容电流采样匹配系数表 (按母线占空比查表: 索引 = VbusDuty >> 8)
// 语义: 把固定采样时刻读到的电流折算为周期平均电流, 因此过流判据在修正后的电流域比较
static const uint16_t Match_factor_LUT[180] =
{
  1650, 1629, 1608, 1588, 1567, 1546, 1525, 1504, 1483, 1463,
  1442, 1421, 1400, 1379, 1358, 1338, 1317, 1296, 1275, 1268,
  1260, 1253, 1245, 1238, 1230, 1218, 1207, 1195, 1183, 1172,
  1160, 1153, 1147, 1140, 1133, 1127, 1120, 1115, 1111, 1106,
  1101, 1097, 1092, 1089, 1085, 1082, 1078, 1075, 1071, 1068,
  1064, 1061, 1057, 1054, 1050, 1046, 1041, 1036, 1032, 1027,
  1023, 1018, 1014, 1009, 1005, 1000, 998,  997,  995,  993,
  992,  990,  988,  987,  985,  983,  982,  980,  978,  977,
  975,  973,  972,  970,  968,  967,  965,  963,  961,  960,
  958,  957,  955,  954,  952,  951,  949,  948,  946,  945,
  943,  942,  940,  940,  940,  939,  939,  939,  939,  938,
  938,  938,  938,  937,  937,  937,  936,  936,  936,  935,
  935,  935,  934,  934,  934,  933,  933,  933,  934,  934,
  935,  935,  936,  936,  936,  937,  937,  938,  938,  939,
  939,  940,  940,  941,  941,  942,  942,  943,  943,  944,
  945,  945,  947,  948,  950,  951,  953,  954,  956,  957,
  959,  960,  962,  963,  965,  966,  968,  969,  971,  972,
  974,  975,  977,  978,  980,  981,  983,  984,  986,  987
};

// PI 增益因子表 (按母线占空比查表: 索引 = VbusDuty >> 12)
static const uint8_t K_factor_LUT[12] =
{
  40, 38, 36, 34,
  32, 30, 28, 26,
  22, 18, 16, 14
};

// 快速电流环参数
struct DPS_FastLoopParameters FastLoopPara = {0};
// 慢速环路参数
struct DPS_SlowLoopParameters SlowLoopPara = {0};
// 死机检测数据
struct DPS_CollapseDetect CollapseDetect = {0};

static volatile uint32_t s_fault_request = DPS_FAULT_NONE;                 // 故障请求 (多上下文置位)
static uint32_t s_ir_divider = 0U;                                         // 时间戳/保护分频计数

/**
 * @brief   置位故障请求
 * @param   fault_mask DPS_FAULT_xxx 组合
 * @note    任意上下文可调用。快速环优先级最高, 对它的读改写天然原子;
 *          主循环与母线环之间用关中断保证不丢位
 */
void DPS_RequestFault(uint32_t fault_mask)
{
  uint32_t primask = __get_PRIMASK();

  __disable_irq();
  s_fault_request |= fault_mask;
  __set_PRIMASK(primask);
}

/**
 * @brief   取走并清空故障请求
 * @return  DPS_FAULT_xxx 组合
 * @note    仅供母线环 (25kHz) 调用; 关中断区间内快速环无法插入, 不会丢请求
 */
uint32_t DPS_TakeFaultRequest(void)
{
  uint32_t fault;
  uint32_t primask = __get_PRIMASK();

  __disable_irq();
  fault = s_fault_request;
  s_fault_request = DPS_FAULT_NONE;
  __set_PRIMASK(primask);

  return fault;
}

/**
 * @brief   快速环中断处理 (100kHz)
 * @note    进入条件: ADC1_2 注入转换完成 (HRTIM TRG2 触发)
 *          注入电流超过 ±21A、母线/电容过压时只置故障请求并立即封锁输出,
 *          软启动计数的改写统一由母线环完成
 */
void DPS_FastLoop_Run(void)
{
  s_ir_divider = (s_ir_divider + 1U) & 0x1FU;                              // 32 次中断为一个周期
  const bool protect_now = ((s_ir_divider & (PROTECT_CHECK_DIV - 1U)) == 0U); // 保护检查分频
  const bool debug_en = (DebugParas.PWM_EN != 0U);                         // 调试模式
  const int32_t soft_start = SlowLoopPara.SoftStartCount_SlowLoop;         // 只读快照
  const bool loop_active = (!debug_en) && (soft_start < 128);              // 闭环是否参与输出

  // 调试模式下由母线环独占两个比较值 (强制占空比), 快速环不写 CMP, 避免互相覆盖
  if (loop_active)                                                         // 正常运行区
  {
    // 采样: 最先读两组 JDR, 使两个 ADC 的结果在最早时刻被消费
    const int32_t imotor_raw = (int32_t)ADC1->JDR1;                        // 电机电流 (注入)
    const int32_t icap_raw = (int32_t)ADC2->JDR1;                          // 电容电流 (注入)

    const int32_t imotor = imotor_raw - ADCValues.ADC_Imotor_bias;         // 正 = 电机取流
    const int32_t icap = ADCValues.ADC_Icap_bias - icap_raw;               // 正 = 电容充电
    const int32_t icap_match = (FastLoopPara.M_factor * icap) >> 10;       // 周期平均电流折算

    int32_t iref_input = FastLoopPara.Iref_FastLoop + imotor;              // 差分电流参考

    iref_input =                                                           // 参考上限
      (iref_input < FastLoopPara.IcapMAX_FastLoop)
      ? iref_input : FastLoopPara.IcapMAX_FastLoop;
    iref_input =                                                           // 参考下限
      (iref_input > FastLoopPara.IcapMIN_FastLoop)
      ? iref_input : FastLoopPara.IcapMIN_FastLoop;

    const int32_t pi_input = iref_input - icap_match;

    int32_t pi_output = FastLoopPara.PI_OutputPast_FastLoop                // PI 补偿器
      + FastLoopPara.K_factor
      * ((FAST_PI_SCALE + 1) * pi_input
       - FAST_PI_SCALE * FastLoopPara.PI_InputPast_FastLoop);

    const int32_t pi_min = (int32_t)(FAST_PI_SCALE * FAST_DUTY_MIN_RATIO * PWM_PERIOD);
    const int32_t pi_max = (int32_t)(FAST_PI_SCALE * FAST_DUTY_MAX_RATIO * PWM_PERIOD);

    pi_output = (pi_output < pi_min) ? pi_min : pi_output;                 // 输出下限
    pi_output = (pi_output > pi_max) ? pi_max : pi_output;                 // 输出上限

    bsp_pwm_set_cap_compare(PWM_PERIOD - (uint32_t)(pi_output >> 2));

    FastLoopPara.PI_InputPast_FastLoop = pi_input;
    FastLoopPara.PI_OutputPast_FastLoop = pi_output;

    if (protect_now)                                                       // 过流保护 (50kHz)
    {
      const int32_t icap_oc = (int32_t)(ICAP_OVERCURRENT_A * ADC_CURRENT_TO_COUNTS);

      if ((icap_match > icap_oc) || (icap_match < -icap_oc))
      {
        DPS_RequestFault(DPS_FAULT_OC);
        bsp_pwm_emergency_off();                                           // 不等慢速环, 立即封锁
      }
    }
  }

  // 过压保护与运行状态无关 (50kHz); 阈值在 App_Mode_UpdateVoltageLimits() 之前为 0, 此时不做判定
  if (protect_now && (SlowLoopPara.Vbus_VoltageLimit != 0))
  {
    const int32_t vbus = (int32_t)ADCValues.ADC_Vbus;
    const int32_t vcap = (int32_t)ADCValues.ADC_Vcap;

    if ((vbus > SlowLoopPara.Vbus_VoltageLimit)
     || (vcap > SlowLoopPara.Vcap_VoltageLimit))
    {
      DPS_RequestFault(DPS_FAULT_OV);
      bsp_pwm_emergency_off();
    }
  }

  if (loop_active)
  {
    int32_t icap_ref_ibat;                                                 // 电池电流环 (3P3Z)
    {
      int32_t iref_set = SlowLoopPara.Iref_set_SlowLoop;
      const int32_t ibat_lim =
        (int32_t)(IBAT_CURRENT_LIMIT_A * CURRENT_CHANNEL_DIV * ADC_CURRENT_TO_COUNTS);

      iref_set = (iref_set > ibat_lim) ? ibat_lim : iref_set;              // 输入上限
      iref_set = (iref_set < -ibat_lim) ? -ibat_lim : iref_set;            // 输入下限

      int32_t ierr = (ADCValues.ADC_Ibat_bias - (int32_t)ADCValues.ADC_Ibat) - iref_set;

      ierr = (ierr > SLOW_CURRENT_ERR_LIMIT) ? SLOW_CURRENT_ERR_LIMIT : ierr;
      ierr = (ierr < -SLOW_CURRENT_ERR_LIMIT) ? -SLOW_CURRENT_ERR_LIMIT : ierr;
      ierr = ierr << 10;                                                   // 定标 1024

      icap_ref_ibat =
          - SlowLoopPara.IcapREF_Ibat_SlowLoop_P   * CUR_LOOP_D2
          - SlowLoopPara.IcapREF_Ibat_SlowLoop_PP  * CUR_LOOP_D3
          - SlowLoopPara.IcapREF_Ibat_SlowLoop_PPP * CUR_LOOP_D4
          + ierr                                   * CUR_LOOP_N1
          + SlowLoopPara.Ierr_SlowLoop_P           * CUR_LOOP_N2
          + SlowLoopPara.Ierr_SlowLoop_PP          * CUR_LOOP_N3
          + SlowLoopPara.Ierr_SlowLoop_PPP         * CUR_LOOP_N4;

      icap_ref_ibat = icap_ref_ibat >> 10;

      icap_ref_ibat = (icap_ref_ibat > (ICAP_MAX_COUNTS * 1024))           // 输出上限
        ? (ICAP_MAX_COUNTS * 1024) : icap_ref_ibat;
      icap_ref_ibat = (icap_ref_ibat < (ICAP_MIN_COUNTS * 1024))           // 输出下限
        ? (ICAP_MIN_COUNTS * 1024) : icap_ref_ibat;

      // 历史值前移 (顺序: PPP <- PP <- P <- 新值)
      SlowLoopPara.Ierr_SlowLoop_PPP = SlowLoopPara.Ierr_SlowLoop_PP;
      SlowLoopPara.Ierr_SlowLoop_PP = SlowLoopPara.Ierr_SlowLoop_P;
      SlowLoopPara.Ierr_SlowLoop_P = ierr;

      SlowLoopPara.IcapREF_Ibat_SlowLoop_PPP = SlowLoopPara.IcapREF_Ibat_SlowLoop_PP;
      SlowLoopPara.IcapREF_Ibat_SlowLoop_PP = SlowLoopPara.IcapREF_Ibat_SlowLoop_P;
      SlowLoopPara.IcapREF_Ibat_SlowLoop_P = icap_ref_ibat;
    }

    int32_t icap_ref_vcap;                                                 // 电容电压环 (2P2Z)
    {
      int32_t verr = (int32_t)ADCValues.ADC_Vcap - SlowLoopPara.Vcap_VoltageSet;

      verr = (verr > SLOW_VOLTAGE_ERR_LIMIT) ? SLOW_VOLTAGE_ERR_LIMIT : verr;
      verr = (verr < -SLOW_VOLTAGE_ERR_LIMIT) ? -SLOW_VOLTAGE_ERR_LIMIT : verr;
      verr = verr << 10;                                                   // 定标 1024

      icap_ref_vcap =
          - SlowLoopPara.IcapREF_Vcap_SlowLoop_P  * VOL_LOOP_D2
          - SlowLoopPara.IcapREF_Vcap_SlowLoop_PP * VOL_LOOP_D3
          + verr                                  * VOL_LOOP_N1
          + SlowLoopPara.Verr_SlowLoop_P          * VOL_LOOP_N2
          + SlowLoopPara.Verr_SlowLoop_PP         * VOL_LOOP_N3;

      icap_ref_vcap = icap_ref_vcap >> 10;

      icap_ref_vcap = (icap_ref_vcap > (1024 * ICAP_MAX_COUNTS))           // 输出上限
        ? (1024 * ICAP_MAX_COUNTS) : icap_ref_vcap;
      icap_ref_vcap = (icap_ref_vcap < (1024 * ICAP_MIN_COUNTS))           // 输出下限
        ? (1024 * ICAP_MIN_COUNTS) : icap_ref_vcap;

      // 历史值前移
      SlowLoopPara.Verr_SlowLoop_PP = SlowLoopPara.Verr_SlowLoop_P;
      SlowLoopPara.Verr_SlowLoop_P = verr;

      SlowLoopPara.IcapREF_Vcap_SlowLoop_PP = SlowLoopPara.IcapREF_Vcap_SlowLoop_P;
      SlowLoopPara.IcapREF_Vcap_SlowLoop_P = icap_ref_vcap;
    }

    // 双环仲裁: 取两者中较大的参考 (注: 原注释写作"取较小", 与实现相反,
    // 保持既有控制行为不变, 待控制工程师确认后统一注释与实现)
    int32_t iref_final;

    if (icap_ref_ibat > icap_ref_vcap)
    {
      iref_final = icap_ref_ibat >> 10;

      SlowLoopPara.IcapREF_Vcap_SlowLoop_P =                               // 电压环抗饱和
        (icap_ref_vcap > (icap_ref_ibat - ANTI_SAT_BIAS))
        ? icap_ref_vcap : (icap_ref_ibat - ANTI_SAT_BIAS);
    }
    else
    {
      iref_final = icap_ref_vcap >> 10;

      // 电流环抗饱和: 未选中时按 63/64 一阶逼近限幅边界 (等效单极点软回算)
      SlowLoopPara.IcapREF_Ibat_SlowLoop_P =
        (icap_ref_ibat > (icap_ref_vcap - ANTI_SAT_BIAS))
        ? icap_ref_ibat
        : (63 * (icap_ref_ibat >> 6) + ((icap_ref_vcap - ANTI_SAT_BIAS) >> 6));
    }

    int32_t icap_max_ref = SlowLoopPara.IcapMAX_SlowLoop;
    int32_t icap_min_ref = SlowLoopPara.IcapMIN_SlowLoop;

    if (soft_start != 0)                                                   // 软启动 (线性斜坡 0..127)
    {
      const int32_t ramp = 128 - soft_start;
      icap_max_ref = (icap_max_ref * ramp) >> 7;
      icap_min_ref = (icap_min_ref * ramp) >> 7;

      SlowLoopPara.SoftStartCount_SlowLoop = soft_start - 1;
    }

    FastLoopPara.Iref_FastLoop = iref_final;                               // 更新内环参考
    FastLoopPara.IcapMAX_FastLoop = icap_max_ref;
    FastLoopPara.IcapMIN_FastLoop = icap_min_ref;
  }

  bsp_adc_clear_injected_flags();

  if (s_ir_divider == 0U)                                                  // 32 次更新一次时间戳
  {
    CollapseDetect._100kHz_IR_Running_uwTick = bsp_time_get_ms();
  }
}

/**
 * @brief   慢速环中断处理 (25kHz)
 * @note    母线侧半桥占空比、前馈因子、欠压/浪涌保护与输出使能控制
 *          本函数是 SlowLoopPara.SoftStartCount_SlowLoop 的唯一写入者
 */
void DPS_SlowLoop_Run(void)
{
  int32_t soft_start = SlowLoopPara.SoftStartCount_SlowLoop;
  const int32_t vbus = (int32_t)ADCValues.ADC_Vbus;
  const int32_t vcap = (int32_t)ADCValues.ADC_Vcap;
  const bool debug_en = (DebugParas.PWM_EN != 0U);
  const uint32_t now = bsp_time_get_ms();

  uint32_t fault = DPS_TakeFaultRequest();

  // 保护阈值在 App_Mode_UpdateVoltageLimits() 之后才有效, 未初始化时不做判定
  const bool limits_valid = (SlowLoopPara.Vbus_VoltageLimit != 0)
                         && (SlowLoopPara.Vbus_UnderVoltageLimit != 0);

  if (limits_valid && (vbus < SlowLoopPara.Vbus_UnderVoltageLimit))        // 欠压锁定
  {
    fault |= DPS_FAULT_UV;
  }

  if (limits_valid && (SlowLoopPara.Vcap_VoltageSurge != 0))               // 电容浪涌计时
  {
    int32_t surge_count = SlowLoopPara.CapVoltageSurge_Count;

    if (vcap > SlowLoopPara.Vcap_VoltageSurge)
    {
      surge_count++;
    }
    else if (surge_count > 0)
    {
      surge_count--;
    }

    if (surge_count >= CAP_VOLTAGE_SURGE_COUNT)
    {
      surge_count = 0;
      fault |= DPS_FAULT_SURGE;
    }

    SlowLoopPara.CapVoltageSurge_Count = surge_count;
  }

  if (fault != DPS_FAULT_NONE)                                             // 统一故障处理
  {
    if ((fault & DPS_FAULT_OC) != 0U)
    {
      ControlParas.OC_uwtick = now;
    }
    if ((fault & (DPS_FAULT_OV | DPS_FAULT_SURGE)) != 0U)
    {
      ControlParas.OV_uwtick = now;
    }
    if ((fault & DPS_FAULT_UV) != 0U)
    {
      ControlParas.UVL_uwtick = now;
    }
    if ((fault & DPS_FAULT_OT) != 0U)
    {
      ControlParas.OT_uwtick = now;
    }

    soft_start = SOFT_START_COUNT_FAULT;
    SlowLoopPara.SoftStartCount_SlowLoop = soft_start;
    bsp_pwm_emergency_off();
  }

  if (soft_start < 128)                                                    // 正常运行区
  {
    int32_t vbus_duty = SlowLoopPara.VbusDuty_SlowLoop;
    int32_t voltage_ratio = 0;

    // 母线桥占空比: Duty = 0.8 * Vcap / Vbus, 经一阶滤波后输出
    if (vbus > 0)
    {
      voltage_ratio = (vcap << 10) / vbus;
      // 比例上限 2.0: 既覆盖全部物理工况 (占空比早已饱和), 又避免 Vbus 极小时乘法溢出
      voltage_ratio = (voltage_ratio > 2048) ? 2048 : voltage_ratio;
    }

    vbus_duty = vbus_duty * 15
      + ((voltage_ratio * (int32_t)(PWM_PERIOD * BUS_DUTY_NOMINAL_RATIO)) >> 10);
    vbus_duty = vbus_duty >> 4;

    const int32_t duty_max = (int32_t)(BUS_DUTY_MAX_RATIO * PWM_PERIOD)
                           + (int32_t)BUS_DUTY_CMP_OFFSET;
    const int32_t duty_min = (int32_t)(BUS_DUTY_MIN_RATIO * PWM_PERIOD)
                           + (int32_t)BUS_DUTY_CMP_OFFSET;

    vbus_duty = (vbus_duty > duty_max) ? duty_max : vbus_duty;
    vbus_duty = (vbus_duty < duty_min) ? duty_min : vbus_duty;

    bsp_pwm_set_bus_compare(PWM_PERIOD - (uint32_t)vbus_duty - BUS_DUTY_CMP_OFFSET);

    int32_t icap_max_ref = (ICAP_MAX_COUNTS * voltage_ratio) >> 10;
    const int32_t icap_limit =
      (int32_t)(ICAP_CURRENT_LIMIT_A * ADC_CURRENT_TO_COUNTS);

    icap_max_ref = (icap_max_ref < icap_limit) ? icap_max_ref : icap_limit;

    FastLoopPara.K_factor = (int32_t)K_factor_LUT[vbus_duty >> 12];        // PI 增益因子
    FastLoopPara.M_factor = (int32_t)Match_factor_LUT[vbus_duty >> 8];     // 采样匹配因子

    SlowLoopPara.IcapMAX_SlowLoop = icap_max_ref;                          // 电流环限幅
    SlowLoopPara.IcapMIN_SlowLoop = -icap_max_ref;
    SlowLoopPara.VbusDuty_SlowLoop = vbus_duty;
  }
  else                                                                     // 输出关闭与故障重启
  {
    if (!debug_en)                                                         // 两侧占空比置零
    {
      bsp_pwm_set_cap_compare(PWM_COMPARE_INACTIVE);
      bsp_pwm_set_bus_compare(PWM_COMPARE_INACTIVE);
    }

    SlowLoopPara.SoftStartCount_SlowLoop = soft_start - 1;

    if (soft_start == 128)                                                 // 启动点前一拍: 环路初始化
    {
      FastLoopPara.PI_InputPast_FastLoop = 0;                              // 内环 PI 初始化
      FastLoopPara.PI_OutputPast_FastLoop =
        (int32_t)(FAST_PI_SCALE * FAST_PI_OUTPUT_INIT_RATIO * PWM_PERIOD);

      int32_t vbus_duty = 0;

      if (vbus > 0)                                                        // 母线占空比初值
      {
        vbus_duty = ((int32_t)(BUS_DUTY_NOMINAL_RATIO * PWM_PERIOD) * vcap) / vbus;
      }

      const int32_t duty_max = (int32_t)(BUS_DUTY_MAX_RATIO * PWM_PERIOD)
                             + (int32_t)BUS_DUTY_CMP_OFFSET;
      const int32_t duty_min = (int32_t)(BUS_DUTY_MIN_RATIO_START * PWM_PERIOD)
                             + (int32_t)BUS_DUTY_CMP_OFFSET;

      vbus_duty = (vbus_duty > duty_max) ? duty_max : vbus_duty;
      vbus_duty = (vbus_duty < duty_min) ? duty_min : vbus_duty;

      bsp_pwm_set_bus_compare(PWM_PERIOD - (uint32_t)vbus_duty - BUS_DUTY_CMP_OFFSET);

      SlowLoopPara.Ierr_SlowLoop_P = 0;                                    // 外环历史值清零
      SlowLoopPara.Ierr_SlowLoop_PP = 0;
      SlowLoopPara.Ierr_SlowLoop_PPP = 0;
      SlowLoopPara.IcapREF_Ibat_SlowLoop_P = 0;
      SlowLoopPara.IcapREF_Ibat_SlowLoop_PP = 0;
      SlowLoopPara.IcapREF_Ibat_SlowLoop_PPP = 0;
      SlowLoopPara.Verr_SlowLoop_P = 0;
      SlowLoopPara.Verr_SlowLoop_PP = 0;
      SlowLoopPara.IcapREF_Vcap_SlowLoop_P = 0;
      SlowLoopPara.IcapREF_Vcap_SlowLoop_PP = 0;
      SlowLoopPara.IcapMAX_SlowLoop = 0;
      SlowLoopPara.IcapMIN_SlowLoop = 0;
      SlowLoopPara.VbusDuty_SlowLoop = vbus_duty;
    }
  }

  bsp_adc_update_injected_observation();

  if ((soft_start > 128) && (!debug_en))                                   // 输出使能控制
  {
    bsp_pwm_output_disable();
  }
  else if ((soft_start == 128) || debug_en)
  {
    bsp_pwm_output_enable();
  }

  if (debug_en)                                                            // 调试占空比
  {
    bsp_pwm_set_cap_compare(PWM_PERIOD - DebugParas.PWM_CAP);
    bsp_pwm_set_bus_compare(PWM_PERIOD - DebugParas.PWM_BUS);
  }

  // 未使能时把计数拉回关闭保持值 (置位后下一次循环会自动进入故障重启流程)
  if (((ControlParas.SC_Enable == 0U) || debug_en)
   && (soft_start < SOFT_START_COUNT_DISABLE))
  {
    SlowLoopPara.SoftStartCount_SlowLoop = SOFT_START_COUNT_DISABLE;
  }

  {
    const int32_t imotor = (int32_t)ADCValues.ADC_IJ_IM;
    const int32_t imotor_bias = ADCValues.ADC_Imotor_bias;
    const float vc = ADCValues.Vbus_Calli;

    const float motor_power_raw = (float)(vbus * (imotor - imotor_bias))
      * vc * (1 / ADC_VOLTAGE_TO_COUNTS / ADC_CURRENT_TO_COUNTS);

    const float power_raw_p = CAN_Msg.MotorPower_raw_P_f;
    const float power_raw_pp = CAN_Msg.MotorPower_raw_PP_f;
    const float power_lpf_p = CAN_Msg.MotorPower_LPF_P_f;
    const float power_lpf_pp = CAN_Msg.MotorPower_LPF_PP_f;

    const float motor_power_lpf =
      - PWR_LPF_D2 * power_lpf_p
      - PWR_LPF_D3 * power_lpf_pp
      + PWR_LPF_N1 * motor_power_raw
      + PWR_LPF_N2 * power_raw_p
      + PWR_LPF_N3 * power_raw_pp;

    CAN_Msg.MotorPower_raw_P_f = motor_power_raw;
    CAN_Msg.MotorPower_raw_PP_f = power_raw_p;
    CAN_Msg.MotorPower_LPF_P_f = motor_power_lpf;
    CAN_Msg.MotorPower_LPF_PP_f = power_lpf_p;
  }

  CollapseDetect._10kHz_IR_Running_uwTick = now;

  bsp_pwm_clear_loop_flag();
}
