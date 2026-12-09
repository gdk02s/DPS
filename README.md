# DPS — 超级电容功率缓冲器固件

STM32F334 + HRTIM1 四开关 Buck-Boost（FSBB）双向变换器固件。在电池与超级电容组之间搬运能量，通过 CAN 与主控板交换底盘功率 / 缓冲能量指令。

## 硬件平台

| 项目 | 内容 |
|---|---|
| MCU | STM32F334C8T6，Cortex-M4F @ 72 MHz，HSE 16 MHz ÷ 2 × PLL9 |
| 功率级 | 四开关 Buck-Boost，双半桥，100 kHz，HRTIM1 高分辨率（217 ps）|
| 采样 | 电池电流（3 mΩ）、电容 / 电机电流（1.5 mΩ），母线 / 电容电压（10K:1K = 1/11）|
| 通讯 | CAN 1 Mbps（采样点 77.8%）|
| 存储 | 片内 Flash 最后一页存标定系数 |

> **器件已确认：STM32F334C8T6，64 KB Flash / 12 KB RAM，页大小 2 KB。**
> 标定页占用最后一页 `0x0800F800`（page 31），链接脚本 `stm32f334xx_flash.sct` 的代码区相应收缩到 `0xF800`（62 KB 代码 + 2 KB 标定页）。该布局与旧板 V1.1 一致，已标定的板子升级后可直接沿用标定数据。
>
> ⚠️ CubeMX 每次 Generate 都会把 `.sct` 重写回 `0x00010000`，生成后必须手工把两处改回 `0x0000F800`。

## 目录结构

```
app/          应用层   标定、CAN 协议、模式与保护裁决、1 kHz 调度
control/      控制层   100 kHz 快环 + 25 kHz 母线环（dps_core.c）
bsp/          平台接口 只放头文件，不依赖具体 MCU
boards/F334/  板级      CubeMX 外设 + BSP 实现 + Keil 工程
  ├─ Core/            CubeMX 生成（adc/can/hrtim/tim/main/it）
  ├─ bsp_impl/        BSP 实现（ADC/PWM/时间/存储/CAN/看门狗）
  ├─ board_cfg/       板级初始化（状态灯）
  └─ MDK-ARM/         Keil 工程、启动文件、链接脚本
common/        ┐
drivers/       │ 架构占位目录（暂无实现，保留以维持 include 路径）
host_pc/        │
third_party/   ┘
tools/        构建验证脚本（AC5 / AC6）
```

分层约定：`control/` 不包含任何板级头文件；`boards/F334/` 之外的代码可移植。

## 引脚分配

以原理图为准（新板，与旧板 V1.1 完全不同）。

| 引脚 | 功能 | 备注 |
|---|---|---|
| PA8 / PA9 | HRTIM1_CHA1 / CHA2 = VBUS_LI / VBUS_HI | Timer A，母线侧半桥 |
| PA10 / PA11 | HRTIM1_CHB1 / CHB2 = VCAP_LI / VCAP_HI | Timer B，电容侧半桥（快速环）|
| PB0 | ADC1_IN11 = 电容电压 | |
| PB1 | ADC1_IN12 = 母线电压 | |
| PB2 | ADC2_IN12 = 电池电流 | 单路 3 mΩ |
| PB13 | ADC1_IN13 = 电机电流（注入组）| 快速环 |
| PB15 | ADC2_IN15 = 电容电流（注入组）| 快速环 |
| PB12 / PB14 | ADC2_IN13 / IN14 = 电机 / 电容电流均值 | 固件暂未使用 |
| PB8 / PB9 | CAN_RX / CAN_TX | |
| PA6 / PA7 | LED2（心跳）/ LED1（故障）| 注意 PA6 是 LED2 |
| PA13 / PA14 | SWDIO / SWCLK | 调试口 |
| PA2 / PA3 | USART2_TX / RX | 外设已初始化，固件未使用 |
| PB6 / PB7 | I2C1_SCL / SDA | 外设已初始化，固件未使用 |

## CAN 协议

### 发送 `0x120`（1 kHz）

| 字节 | 内容 |
|---|---|
| `[0]` | bit0 使能，bit1 故障汇总，bit2 无线充电，bit3 电容充满，bit4 过流，bit5 过压，bit6 欠压，bit7 过温 |
| `[1:2]` | 电容能量，0\~4 kJ → 0\~65535（小端）|
| `[3:4]` | 电机功率，−2 kW\~+2 kW → 0\~65535（小端）|
| `[5:6]` | 时间戳（ms，取 bit10\~bit25）|
| `[7]` | 电流参考缩放回传 |

### 接收 `0x130`（主控指令）

| 字节 | 内容 |
|---|---|
| `[0].0` | 使能位（需持续发送，255 帧保持）|
| `[2]` | 缓冲能量，0\~255 J |
| `[3]` | 底盘功率设定，0\~255 W |

## 控制结构

| 频率 | 触发源 | 内容 |
|---|---|---|
| **100 kHz** | ADC1_2 注入中断（HRTIM TRG2）| PI 电流内环 → 电容桥占空比；3P3Z 电池电流环；2P2Z 电容电压环；双环仲裁 + 抗饱和；软启动。过流 / 过压判定按 `PROTECT_CHECK_DIV=2` 分频到 50 kHz |
| **25 kHz** | TIM15 更新中断 | 母线桥占空比 `0.8·Vcap/Vbus`（15/16 一阶滤波）；欠压 / 浪涌判定；输出使能；电机功率二阶 LPF |
| **1 kHz** | 主循环 | CAN 收发、保护标志裁决（500 ms 保持）、观测滤波、看门狗喂狗 |

中断优先级：`ADC1_2 = 0` > `CAN_RX0 = 1` > `TIM15 = 14` > `SysTick = 15`。

**并发约定**：`SlowLoopPara.SoftStartCount_SlowLoop` 的唯一写入者是 `DPS_SlowLoop_Run()`。其他上下文只能调用 `DPS_RequestFault()` 置位故障请求，避免两个中断对同一读改写量互相覆盖。

**调试模式**（J-Link 在线修改，无需 CAN 主机）：

```c
DebugParas.PWM_EN  = 1;      // 强制占空比并保持输出使能
DebugParas.PWM_CAP = 23040;  // 电容桥 50%
DebugParas.PWM_BUS = 23040;  // 母线桥 50%
```
