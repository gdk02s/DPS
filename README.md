# DPS — 超级电容功率缓冲器固件

STM32F334 + HRTIM1 四开关 Buck-Boost（FSBB）双向变换器固件。在电池与超级电容组之间
搬运能量，通过 CAN 与主控板交换底盘功率 / 缓冲能量指令。

---

## 硬件平台

| 项目 | 内容 |
|---|---|
| MCU | STM32F334CxT6，Cortex-M4F @ 72 MHz，HSE 8 MHz × PLL9 |
| 功率级 | 四开关 Buck-Boost，双半桥，**100 kHz**，HRTIM1 高分辨率（217 ps） |
| 采样 | 电池电流（3 路并联）、电容电流、电机电流、母线电压、电容电压 |
| 通讯 | CAN **1 Mbps**（采样点 77.8%） |
| 存储 | 片内 Flash 最后一页存标定系数 |

> ⚠️ **器件容量待确认**：原理图标注 `STM32F334C6T6TR`（32 KB Flash），但 Keil 工程与
> CubeMX `.ioc` 仍配置为 `STM32F334C8Tx`（64 KB，继承自旧板工程）。当前代码按 **C6（32 KB）**
> 保守设计（详见下文"存储地图"），两种器件下都能跑，仅标定页位置不同。

---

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
host_pc/       │
third_party/   ┘
tools/        构建验证脚本（AC5 / AC6）
```

分层约定：`control/` 不包含任何板级头文件；`boards/F334/` 之外的代码可移植。

---

## 编译

### Keil MDK（工程实际配置）

打开 `boards/F334/MDK-ARM/DPS.uvprojx`。

| 选项 | 值 | 说明 |
|---|---|---|
| 编译器 | **AC5**（armcc 5.06u5，`uAC6=0`） | AC6 亦可编译，见下方脚本 |
| 优化 | `-O3 -Otime` | |
| **OneElfS** | **必须开启** | 每函数独立 section。关掉后链接器无法按函数回收，镜像会从 21 KB 膨胀到 **65 KB**，装不进 32 KB 器件 |
| MicroLIB | 开启 | |
| 链接脚本 | `stm32f334xx_flash.sct` | **手写维护，不是编译产物**，见"存储地图" |

### 命令行快速验证（无需打开 Keil）

```powershell
powershell -ExecutionPolicy Bypass -File tools\compile_check_ac5.ps1
```

预期输出：

```
compiled OK : 46/46
link        : OK
   Load Region LR_IROM1 (Base: 0x08000000, Size: 0x00005448, Max: 0x00007800)
   Execution Region RW_IRAM1 (Base: 0x20000000, Size: 0x00000a98, Max: 0x00003000)
ALL SOURCES COMPILE + LINK CLEAN (AC5)
```

`tools/compile_check_ac6.ps1` 用 armclang 做同样的事，用于将来迁移到 AC6。
两个脚本都依赖本机 `C:\Keil_v5` 下的工具链。

---

## 存储地图

```
0x08000000 ┌────────────────────────┐
           │ 代码 / 常量             │  链接区上限 0x7800（30 KB）
0x08007800 ├────────────────────────┤
           │ 标定参数（2 KB 页）      │  App_Calib_*，6 个小端 32 位字
0x08008000 └────────────────────────┘
```

代码区收缩到 `0x7800` 是为了**给标定页留出保护区** —— 否则程序增长到 62 KB 时会静默覆盖
标定数据。这一约束由 `stm32f334xx_flash.sct` 承担，**该文件被 `DPS.uvprojx` 的
`<ScatterFile>` 引用，删除会导致链接失败**。

---

## 引脚分配

以原理图为准（新板，与旧板 V1.1 完全不同）。

| 引脚 | 功能 | 备注 |
|---|---|---|
| PA8 / PA9 | HRTIM1_CHA1 / CHA2 = **VBUS_LI / VBUS_HI** | Timer A，母线侧半桥 |
| PA10 / PA11 | HRTIM1_CHB1 / CHB2 = **VCAP_LI / VCAP_HI** | Timer B，电容侧半桥（快速环） |
| PB0 | ADC1_IN11 = 电容电压 | |
| PB1 | ADC1_IN12 = 母线电压 | |
| PB2 | ADC2_IN12 = 电池电流 | 3 路并联 |
| PB13 | ADC1_IN13 = 电机电流（注入组） | 快速环 |
| PB15 | ADC2_IN15 = 电容电流（注入组） | 快速环 |
| PB12 / PB14 | ADC2_IN13 / IN14 = 电机 / 电容电流均值 | **固件暂未使用** |
| PB8 / PB9 | CAN_RX / CAN_TX | |
| PA6 / PA7 | LED2（心跳）/ LED1（故障） | 注意 PA6 是 LED2 |
| PA13 / PA14 | SWDIO / SWCLK | 调试口 |
| PA2 / PA3 | USART2_TX / RX | 未启用（`BOARD_ENABLE_USART2=0`） |
| PB6 / PB7 | I2C1_SCL / SDA | 未启用（`BOARD_ENABLE_I2C1=0`） |

---

## CAN 协议

### 发送 `0x120`（1 kHz）

| 字节 | 内容 |
|---|---|
| [0] | bit0 使能，bit1 故障汇总，bit2 无线充电，bit3 电容充满，bit4 过流，bit5 过压，bit6 欠压，bit7 过温 |
| [1:2] | 电容能量，0~4 kJ → 0~65535（小端） |
| [3:4] | 电机功率，−2 kW~+2 kW → 0~65535（小端） |
| [5:6] | 时间戳（ms，取 bit10~bit25） |
| [7] | 电流参考缩放回传 |

### 接收 `0x130`（主控指令）

| 字节 | 内容 |
|---|---|
| [0].0 | 使能位（需持续发送，255 帧保持） |
| [2] | 缓冲能量，0~255 J |
| [3] | 底盘功率设定，0~255 W |

### 接收 `0x140`（无线充电板）

| 字节 | 内容 |
|---|---|
| [0].0 / .1 / .2 | 使能 / 故障 / 传输状态 |
| [1] | 传输功率 |

CAN 超时 5 s 自动失能；调试时置 `DebugParas.SC_EN = 1` 可屏蔽该超时。

---

## 控制结构

| 频率 | 触发源 | 内容 |
|---|---|---|
| **100 kHz** | ADC1_2 注入中断（HRTIM TRG2） | PI 电流内环 → 电容桥占空比；3P3Z 电池电流环；2P2Z 电容电压环；双环仲裁 + 抗饱和；软启动。过流 / 过压判定按 `PROTECT_CHECK_DIV=2` 分频到 50 kHz |
| **25 kHz** | TIM15 更新中断 | 母线桥占空比 `0.8·Vcap/Vbus`（15/16 一阶滤波）；欠压 / 浪涌判定；输出使能；电机功率二阶 LPF |
| **1 kHz** | 主循环 | CAN 收发、保护标志裁决（500 ms 保持）、观测滤波、看门狗喂狗 |

中断优先级：`ADC1_2 = 0` > `CAN_RX0 = 1` > `TIM15 = 14` > `SysTick = 15`。

**并发约定**：`SlowLoopPara.SoftStartCount_SlowLoop` 的唯一写入者是 `DPS_SlowLoop_Run()`。
其他上下文只能调用 `DPS_RequestFault()` 置位故障请求，避免两个中断对同一读改写量互相覆盖。

**调试模式**（J-Link 在线修改，无需 CAN 主机）：

```c
DebugParas.PWM_EN  = 1;      // 强制占空比并保持输出使能
DebugParas.PWM_CAP = 23040;  // 电容桥 50%
DebugParas.PWM_BUS = 23040;  // 母线桥 50%
```

---

## 上电前必须确认

1. **半桥归属（最高风险）** —— 代码假定 Timer A = 母线桥、Timer B = 电容桥（依据新板原理图
   与 `.ioc`）。请用万用表确认 PA8 的栅极驱动接的是"电池侧"还是"超级电容侧"半桥。
   接反会导致控制环作用在错误的被控对象上。
2. **硬件相关常量** —— 以下值继承自旧板，需按新板原理图核对：
   `CURRENT_SENSE_RES_OHM`、`CURRENT_AMP_GAIN`、`CURRENT_CHANNEL_DIV`、`VOLTAGE_SENSE_DIV`、
   限流阈值（`ICAP_OVERCURRENT_A` / `ICAP_CURRENT_LIMIT_A` / `IBAT_CURRENT_LIMIT_A`）、
   死区（`RisingValue` / `FallingValue`）、`VCAP_VOLTAGE_SET_V`。
3. **器件容量** —— 芯片丝印是 C6（32 KB）还是 C8（64 KB）。

---

## 已知限制 / TODO

- **无过温保护** —— 新板未引 NTC（旧板的 `ADC1_IN11` 已改作电容电压）。`ADC_TEMP_CHANNEL_ENABLED`
  默认 0，接入温度通道后需置 1，并给过温单独设置更长的恢复时间（当前与其他故障共用 195 ms）。
- **无硬件保护回路** —— HRTIM 故障输入未使用（`HRTIM_TIMFAULTENABLE_NONE`），片上比较器未启用。
  过流/过压全靠软件，最坏响应 ~20 µs。建议把驱动 FAULT 或比较器输出接到 HRTIM FAULT1-6。
- **`Match_factor_LUT` 待复核** —— 电容电流波形修正表按**母线占空比**索引，为旧板标定。
  新板半桥归属变化后，注入采样点相对开关边沿的位置也随之改变，需用电流探针确认采样点
  落在电流平台中部，必要时重新标定。`K_factor_LUT` 同理。
- **两组均值电流采样未使用** —— `ADC_Imotor_avg` / `ADC_Icap_avg` 只被 DMA 写入，无逻辑读取。
  后续可用其替代 `Match_factor_LUT` 的反推，提高电流精度。
- **CAN 过滤器全通** —— 总线上所有帧都进接收中断。建议收窄到 `0x120/0x130/0x140` 以降低负载。

---

## 踩坑记录

- **`keilkill.bat` 原本会删除 `*.sct`** —— 本工程的 `.sct` 是手写链接脚本（见"存储地图"），
  不是编译产物。该行已注释掉，不要改回去。
- **Keil 打开工程会重写 `uvprojx`/`uvoptx`** —— 表现为 2000 行 diff，实际只是 XML 自闭合标签
  与行尾（CRLF→LF）变化。提交前用 `git diff --ignore-cr-at-eol` 确认真实改动。
- **CAN 位时序** —— 旧版用 `BS1=5TQ, BS2=6TQ`（采样点 50%），1 Mbps 下 TSEG1 仅 417 ns，
  小于收发器环回 + 线缆延迟，导致高速率无法通讯（已现场验证）。现改为
  `Prescaler=2, BS1=13TQ, BS2=4TQ, SJW=2TQ` → 1.000 Mbps，采样点 77.8%，传播段 722 ns。
  同时开启 `AutoBusOff`，否则一次 bus-off 后永久失联。
