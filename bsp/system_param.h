/**
 * @file    system_param.h
 * @brief   系统参数集中管理 —— 时钟/采样/环路系数/保护阈值/通讯配置
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.1
 * @note    平台: STM32F334C6/C8 @72MHz, HRTIM1 四开关 BuckBoost 100kHz
 *          所有可调参数统一在本文件维护, 不提供 system_param.c
 *
 *          半桥归属 (原理图引脚标注为准, 实物器件为 STM32F334C8T6):
 *            Timer A (CHA1/CHA2, PA8/PA9)   = VBUS_LI / VBUS_HI = 母线侧半桥
 *            Timer B (CHB1/CHB2, PA10/PA11)  = VCAP_LI / VCAP_HI = 电容侧半桥
 *          快速电流环写 Timer B, 母线占空比环写 Timer A, 见 PWM_*_TIMER_INDEX
 */
#ifndef __SYSTEM_PARAM_H
#define __SYSTEM_PARAM_H

#include <stdint.h>

// 系统时钟与时间基准 (DWT 周期计数器用于微秒级延时)
#define CPU_FREQ_HZ                 (72000000.0f)      // CPU 主频
#define DWT_CYCLES_PER_MS           ((uint32_t)(CPU_FREQ_HZ / 1000.0f))    // 每毫秒周期数
#define DWT_CYCLES_PER_US           ((uint32_t)(CPU_FREQ_HZ / 1000000.0f)) // 每微秒周期数

// 控制频率
#define FAST_LOOP_FREQ_HZ           (100000.0f)        // 快速电流环频率 (ADC 注入中断)
#define SLOW_LOOP_FREQ_HZ           (25000.0f)         // 慢速环频率 (TIM15 中断)
#define MAIN_LOOP_FREQ_HZ           (1000.0f)          // 主循环调度频率

// HRTIM 参数 (HRTIM1 内核 = PLLx2 = 144MHz, x32 高分辨率 => 217ps, 4.608GHz 等效计数)
// fsw = 144MHz * 32 / 46080 = 100.000kHz
#define PWM_PERIOD                  (46080U)           // HRTIM 周期值 (100kHz)
// ---- 比较值语义 (2026-12 按新板原理图修正) ----
//   新板 CHx1 驱动【低边】(PA8=VBUS_LI, PA10=VCAP_LI), CHx2 是高边的死区互补输出。
//   OUT1 在 CNT=CMP1 时置位、周期末复位 => OUT1(低边)导通 = PWM_PERIOD - CMP1
//   令 CMP1 = duty => 高边导通 = duty, 即 "duty = 高边占空比", 与 V1.1 的语义一致
//   (V1.1 板 CHx1 是高边, 故其 duty = PER - CMP1; 本板正好相反, 比较值不再取补)
//   因此 "输出关断" 必须把比较值写 0 (高边 0%, 低边常通续流), 不能写 PER+100
#define PWM_COMPARE_INACTIVE        (0U)               // 比较值置 0 => 高边恒关断
#define PWM_CAP_TIMER_INDEX         (1U)               // Timer B: 电容侧半桥 (CHB1/CHB2)
#define PWM_BUS_TIMER_INDEX         (0U)               // Timer A: 母线侧半桥 (CHA1/CHA2)
#define BUS_DUTY_CMP_OFFSET         (100U)             // 母线桥比较值补偿 (死区/最小脉宽补偿, 待硬件标定)

// 快速电流环限幅 (占空比)
#define FAST_DUTY_MIN_RATIO         (0.30f)            // 快速桥占空比下限
#define FAST_DUTY_MAX_RATIO         (0.97f)            // 快速桥占空比上限

// 慢速环占空比限幅 (占空比)
#define BUS_DUTY_MIN_RATIO          (0.04f)            // 母线桥占空比下限 (运行)
#define BUS_DUTY_MIN_RATIO_START    (0.005f)           // 母线桥占空比下限 (启动)
#define BUS_DUTY_MAX_RATIO          (0.98f)            // 母线桥占空比上限
#define BUS_DUTY_NOMINAL_RATIO      (0.80f)            // 母线桥标称占空比

// 快速电流环 PI 参数
#define FAST_PI_SCALE               (4)                // PI 输出定标倍数
#define FAST_PI_OUTPUT_INIT_RATIO   (0.80f)            // PI 输出初值 (占空比)

// 慢速环抗饱和偏置
#define ANTI_SAT_BIAS               (1000)

// ADC 采样换算
#define ADC_VREF_V                  (3.3f)             // ADC 参考电压 (VDDA/VREF+ = 3.3V)
#define ADC_FULL_SCALE              (4096.0f)          // 12bit ADC 满量程

// 电流采样链路 —— 三路都是 INA240A1PWR, REF1/REF2 同接 +1.65V => 输出中点 1.65V
// 注意: 三路采样电阻不同, 换算系数必须分开, 不能共用一个宏
#define CURRENT_AMP_GAIN            (20.0f)            // INA240A1 = 20V/V (A2=50 A3=100 A4=200)
#define ICAP_SHUNT_OHM              (0.0015f)          // R13 = 1.5 mΩ (VCAP_ICAP <-> VCAP)
#define IBAT_SHUNT_OHM              (0.0030f)          // R15 = 3  mΩ (VBUS <-> VBUS_IBAT)
#define IMOTOR_SHUNT_OHM            (0.0015f)          // R14 = 1.5 mΩ (VBUS <-> VBUS_IMOTOR)

// 电压采样: R38/R40 = 10K 上臂, R39/R37 = 1K 下臂 => 分压 1/11, 满量程 36.3V
#define VOLTAGE_SENSE_DIV           (11.0f)

// 换算系数 (安培或伏特 -> ADC 码值)
//   ICAP / IMOTOR : 37.24 counts/A  (量程 ±55 A)
//   IBAT          : 74.47 counts/A  (量程 ±27.5 A)
//   电压          : 112.84 counts/V (量程 36.3 V)
#define ADC_CURRENT_TO_COUNTS_ICAP   (ICAP_SHUNT_OHM   * CURRENT_AMP_GAIN / ADC_VREF_V * ADC_FULL_SCALE)
#define ADC_CURRENT_TO_COUNTS_IBAT   (IBAT_SHUNT_OHM   * CURRENT_AMP_GAIN / ADC_VREF_V * ADC_FULL_SCALE)
#define ADC_CURRENT_TO_COUNTS_IMOTOR (IMOTOR_SHUNT_OHM * CURRENT_AMP_GAIN / ADC_VREF_V * ADC_FULL_SCALE)
#define ADC_VOLTAGE_TO_COUNTS        (ADC_FULL_SCALE / VOLTAGE_SENSE_DIV / ADC_VREF_V)

// 电流/电压采样标定默认值与有效范围
#define CALI_DEFAULT_BIAS           (2047)             // 电流零漂默认值 (ADC 码值)
#define CALI_BIAS_MIN               (1925)             // 电流零漂有效下限
#define CALI_BIAS_MAX               (2170)             // 电流零漂有效上限
#define CALI_DEFAULT_SCALE          (1.0f)             // 采样比例默认校正系数
#define CALI_SCALE_MIN              (0.9f)             // 采样比例有效下限
#define CALI_SCALE_MAX              (1.1f)             // 采样比例有效上限

// 电压设定与保护阈值
#define VCAP_VOLTAGE_SET_V          (26.0f)            // 电容目标电压
#define VCAP_VOLTAGE_SURGE_V        (26.9f)            // 电容浪涌保护电压
#define VCAP_VOLTAGE_LIMIT_V        (27.5f)            // 电容过压保护电压
#define VBUS_VOLTAGE_LIMIT_V        (28.0f)            // 母线过压保护电压
#define VBUS_UNDER_VOLTAGE_LIMIT_V  (15.0f)            // 母线欠压锁定电压

// 电流限幅 (±安培)
#define ICAP_CURRENT_LIMIT_A        (18.0f)            // 电容电流限幅
#define ICAP_OVERCURRENT_A          (21.0f)            // 电容过流保护阈值 (按匹配系数修正后的电流域判定)
#define IBAT_CURRENT_LIMIT_A        (10.0f)            // 电池电流限幅
#define ICAP_MAX_COUNTS             ((int32_t)(ICAP_CURRENT_LIMIT_A * ADC_CURRENT_TO_COUNTS_ICAP))
#define ICAP_MIN_COUNTS             ((int32_t)(-ICAP_CURRENT_LIMIT_A * ADC_CURRENT_TO_COUNTS_ICAP))

// 慢速环误差限幅 (电池电流 1A / 电压 1V)
#define SLOW_CURRENT_ERR_LIMIT      ((int32_t)ADC_CURRENT_TO_COUNTS_IBAT)
#define SLOW_VOLTAGE_ERR_LIMIT      ((int32_t)ADC_VOLTAGE_TO_COUNTS)

// 软启动与保护
#define SOFT_START_COUNT_FAULT      (5000)             // 故障后的重启计数 (慢速环 25kHz 递减, 约 195ms)
#define SOFT_START_COUNT_DISABLE    (200)              // 输出关闭时的保持计数
#define CAP_VOLTAGE_SURGE_COUNT     (200)              // 电容浪涌电压超限计数阈值 (25kHz 下 200 拍 = 8ms 去抖)
#define TEMPERATURE_LIMIT_ADC       (3500U)            // 过温 ADC 阈值 (仅在 ADC_TEMP_CHANNEL_ENABLED=1 时生效)
#define PROTECT_FLAG_TIMEOUT_MS     (500U)             // 保护标志保持时间
#define CAN_TIMEOUT_MS              (5000U)            // CAN 通讯超时时间
#define CAN_ENABLE_HOLD_TICKS       (255U)             // 使能信号保持计数 (按收到的指令帧数递减)

// 独立看门狗 (LSI 40kHz)
#define IWDG_PRESCALER_CODE         (4U)               // 0:/4 1:/8 2:/16 3:/32 4:/64 5:/128 6:/256
#define IWDG_RELOAD_VALUE           (4095U)            // 重装值, 超时 = 4095 * 64 / 40000 ≈ 6.55s
#define IWDG_KEY_START              (0x0000CCCCU)      // 启动看门狗
#define IWDG_KEY_WRITE_ENABLE       (0x00005555U)      // 允许写 PR/RLR
#define IWDG_KEY_REFRESH            (0x0000AAAAU)      // 重装计数器

// 能量/功率参数
#define SUPERCAP_FARAD              (5.47f)            // 超级电容容值 (F)
#define BUFFER_ENERGY_REF           (55U)              // 缓冲能量参考值 (J)
#define CAN_IREF_LPF_ALPHA          (0.005f)           // CAN 补偿电流一阶滤波系数

// 主循环负载率统计
#define PROGRAM_LOAD_SCALE          (3786.0f)          // 负载率统计分母

// 电压环 2P2Z 系数 (d1 = 1024, 分母在 z=1 有极点 => 纯积分)
#define VOL_LOOP_D2                 (-1558)
#define VOL_LOOP_D3                 (534)
#define VOL_LOOP_N1                 (1920)
#define VOL_LOOP_N2                 (117)
#define VOL_LOOP_N3                 (-1803)

// 电流环 3P3Z 系数 (d1 = 1024, 分母在 z=1 有极点 => 纯积分)
#define CUR_LOOP_D2                 (-1800)
#define CUR_LOOP_D3                 (798)
#define CUR_LOOP_D4                 (-22)
#define CUR_LOOP_N1                 (92)
#define CUR_LOOP_N2                 (-75)
#define CUR_LOOP_N3                 (-91)
#define CUR_LOOP_N4                 (76)

// 功率二阶低通滤波系数 (d1 = 1.0f, 按 25kHz 采样率设计)
#define PWR_LPF_D2                  (-1.12944522f)
#define PWR_LPF_D3                  (0.50366956f)
#define PWR_LPF_N1                  (0.09355608f)
#define PWR_LPF_N2                  (0.18712218f)
#define PWR_LPF_N3                  (0.09355608f)

// CAN 标识符
#define CAN_ID_SC                   (0x120U)           // 超级电容板状态帧
#define CAN_ID_RM_BOARD_A           (0x130U)           // 机器人主控板 A 指令帧
#define CAN_ID_WPT                  (0x140U)           // 无线充电板状态帧

// Flash 标定参数区
// 器件确认: STM32F334C8T6 => 64KB Flash / 2KB 页 => 共 32 页, 标定区用最后一页 (page 31)
//   0x0800F800..0x0800FFFF
// 链接脚本 stm32f334xx_flash.sct 的代码区同步收缩到 0xF800 (62KB), 避免程序覆盖标定页。
// 注意: 该地址与旧版 V1.1 固件一致, 已标定过的板子升级后能直接沿用标定数据。
// 注意: CubeMX 每次 Generate 都会把 .sct 恢复成 0x10000, 生成后必须手工改回 0xF800
#define CALI_FLASH_BASE_ADDR        (0x0800F800UL)
#define CALI_FLASH_PAGE_SIZE        (0x00000800UL)
#define CALI_STORAGE_SIZE           (CALI_FLASH_PAGE_SIZE)
#define CALIB_ENABLE                (0U)               // 1=上电无有效标定值时进入在线标定, 0=跳过并用默认值

// 上电稳定等待时间
#define STARTUP_SETTLE_MS           (1500U)

// 调试/裁剪开关
// 说明: 原 BARE_BOARD_TEST 开关在 5 处用 #if 屏蔽保护动作, 已删除 (功率级固件不应存在
//       "一键关保护" 的编译开关)。台架裸板调试请使用 DebugParas.PWM_EN=1
//       (强制占空比并保持输出使能) 与 DebugParas.SC_EN=1 (屏蔽 CAN 超时失能)。
#define DEBUG_DISABLE_AUTORESET     (0U)               // 1=关闭中断停摆自动复位, 0=启用 (生产必须为 0)
#define ADC_TEMP_CHANNEL_ENABLED    (0U)               // 1=已接入 NTC 温度通道, 0=未接入 (过温保护不生效)
#define BOARD_ENABLE_I2C1           (0U)               // I2C1 仅引到排针, 当前未使用
#define BOARD_ENABLE_USART2         (0U)               // USART2 仅引到排针, 当前未使用
#define PROTECT_CHECK_DIV           (2U)               // 过压/过流检查分频: 开关频率/PROTECT_CHECK_DIV, 100kHz 时 = 50kHz

#endif
