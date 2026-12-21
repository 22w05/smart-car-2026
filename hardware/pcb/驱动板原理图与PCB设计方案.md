# 缩微车模驱动板原理图与 PCB 设计方案

2026-12-20 · 硬件方向选型及原理图连接初稿

## 1. 整板方案

根据[缩微车模结构与电气需求分析](../缩微车模结构与电气需求分析.pdf)，初步设计两路独立的有刷直流电机驱动，采用 2S 电池供电、STM32 控制、UART 通信及 SWD 下载。设计输入为 6.0-8.4 V，目标每路电机工作电流不超过 0.5 A、堵转电流不超过 1.5 A。实际电机还应满足车模的安装、输出轴负载转速及工作电压要求。

| 位号 | 推荐型号 | 封装 | 可搜索的商城编号 | 作用 |
| --- | --- | --- | --- | --- |
| U1 | STM32F103C8T6（ST） | LQFP-48 | [C8734](https://item.szlcsc.com/9243.html) | 主控及电机控制信号 |
| U2 | DRV8833PWPR（TI） | HTSSOP-16，带散热焊盘 | [C50506](https://item.szlcsc.com/51516.html) | 双路 H 桥，电机调速、换向及电流调节 |
| U3 | AP63203WU-7（Diodes） | TSOT26 | [C780769](https://jlcpcb.com/partdetail/AP63203WU-7/C780769) | 供给主控的 3.3 V 降压稳压器 |
| Q1 | AO4407A（AOS） | SOIC-8 | [C16072](https://item.szlcsc.com/16754.html) | 电池输入反接保护 |

DRV8833 的 PWP 封装在厂家指定的测试条件（VM = 5 V，环境温度 25℃）下，每路驱动能力为 1.5 A RMS、2 A 峰值，推荐电机电源范围为 2.7-10.8 V。普通 PW 封装在相同条件下的 RMS 电流为 0.5 A/路，因此本板采用带散热焊盘的 PWP 封装。实际持续电流须结合 PCB 散热与双路负载确定。AP63203 支持 3.8-32 V 输入，固定输出 3.3 V，额定输出能力 2 A。本板预估按 3.3 V / 150 mA 逻辑负载规划。资料见 [DRV8833 数据手册](https://www.ti.com/lit/ds/symlink/drv8833.pdf) 和 [AP63203 数据手册](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf)。

```mermaid
flowchart LR
    B[2S电池] --> P[J1 输入及反接保护]
    P -->|VM| U2[DRV8833 双路H桥]
    P -->|VM| U3[AP63203 降压]
    U3 -->|3V3| U1[STM32F103C8T6]
    U1 -->|4路控制信号和EN| U2
    U2 -->|FAULT_N| U1
    U2 --> J2[左电机]
    U2 --> J3[右电机]
    J4[UART] <--> U1
    J5[SWD] <--> U1
```

## 2. 可直接参考的公开原理图与开源工程

| 模块 | 厂家典型电路 | 开源资源与如何使用 |
| --- | --- | --- |
| 主控最小系统 | [ST AN2586](https://www.st.com/resource/en/application_note/an2586-getting-started-with-stm32f10xxx-hardware-development-stmicroelectronics.pdf)，第 2-5 章和参考电路 | [立创·地阔星 STM32F103C8T6 工程](https://oshwhub.com/li-chuang-kai-fa-ban/lichuang-gekuo-star-stm32f103c8t6-development-board)，专业版，GPL 3.0。[WeAct BluePill-Plus 原理图 PDF](https://github.com/WeActStudio/BluePill-Plus/blob/master/HDK/BluePillPlus_V11_SchDoc.pdf)。参考 MCU 供电、晶振、复位、BOOT 和 SWD 电路，将 GPIO 改为本板的分配。 |
| 双路电机驱动 | [TI DRV8833 典型应用电路，PDF 第 12 页](https://www.ti.com/lit/ds/symlink/drv8833.pdf#page=12)及第 15 页参考布局 | [Adafruit DRV8833 开源工程](https://github.com/adafruit/Adafruit-DRV8833-Motor-Driver-Breakout-PCB)（含 Eagle `.sch`、`.brd`，CC BY-SA 3.0）和[可查看的原理图](https://learn.adafruit.com/adafruit-drv8833-dc-stepper-motor-driver-breakout-board/downloads)。本板使用相同的 PWP 封装，根据电流目标配置采样电阻，并增加 STM32 控制和故障信号连接。 |
| 反接保护 | [TI SLVA139 Fig. 3](https://www.ti.com/lit/an/slva139/slva139.pdf#page=2)、[AO4407A 手册](https://www.aosmd.com/res/datasheets/AO4407A.pdf) | 上述 Adafruit 电机驱动模块亦采用输入端 P 沟道 MOSFET 反接保护。参考其连接方向，按整板输入电流选用 Q1 与 F1。 |
| 3.3 V 电源 | [Diodes Fig. 21](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf#page=9)、[Table 2](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf#page=13) | [SparkFun AP63203 Buck/BabyBuck 开源工程](https://github.com/sparkfun/Buck_Regulator_AP63203)，提供 Eagle 原理图与 PCB。[SparkFun 原理图 PDF](https://cdn.sparkfun.com/assets/0/7/c/f/7/18356_SparkFun_Buck_Regulator_Schematic.pdf)。电感及外围数值以 Diodes 当前手册为准。 |
| SWD 与 UART 接口 | [STM32F103C8T6 数据手册](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf)、AN2586 调试接口章节 | 参考地阔星和 WeAct 原理图的接口连接，本板采用后文的 5 针 SWD 与 3 针 UART 引脚定义。 |

还有一份主控和驱动芯片组合相近的嘉立创 EDA 专业版工程 [drv8833 驱动（C8T6 + DRV8833，OpenAtom OHL 1.0）](https://oshwhub.com/lagua/project_halcmoef)，可以在编辑器中参考两部分的集成方式。公开页面介绍的是双空心杯电机控制，具体封装、电气参数和外围电路仍需按本方案及芯片手册核对。

模块的典型应用电路可以复用，第二轮整板原理图设计占 4 分。按本车模的电压、电流、引脚和安装要求进行模块集成，并在工程资料中注明来源及改动。完整第三方设计的直接提交方式以组织方考核规定为准。直接复用 CAD 源文件时核对各项目的许可证及再分发条件，SparkFun 仓库中的 `license.md` 应随下载的工程一起查看。

复用时先确认三处连接。参考主控板的 3.3 V 电源接入本板 U3，PA0-PA3 全部用于驱动（参考板上的 PA0 用户按键需相应调整）。Adafruit 模块的电流调节初值为 1 A，本案的 R201/R202 初值见第 5 节。AP63203 电源采用第 3 节的 3.9 µH 电感和固定 3.3 V 反馈连接。

## 3. 电源管理

### 3.1 电池输入及反接保护

电池组选用带保护功能的 2S 电池组，配套充电器单独完成充电。板上电源分为受保护的 `VM` 电机电源和 `3V3` 主控电源。

```text
J1.1 BAT_RAW ── F1 ── BAT_FUSED ── Q1.D [PMOS] Q1.S ── VM
J1.2 GND     ──────────────────────────────────────── GND
Q1.G         ── R301 (10 kΩ) ── GND
VM           ── C301 (100 µF) ── GND
VM           ── U2.VM / U3.VIN / U3.EN
```

| 器件 / 网络 | 初选规格与连接 |
| --- | --- |
| J1 | 2 针有防呆结构的电池端子，按机械空间选额定电流 ≥4 A 的型号。J1.1 为正极，J1.2 为 GND。 |
| F1 | 4 A 工程初值的直流保险丝，按启动浪涌、环境温度、时间电流曲线和导线保护需求确定实际型号。 |
| Q1 | AO4407A。D 漏极（5-8 脚）连接 `BAT_FUSED`，S 源极（1-3 脚）连接 `VM`，G 栅极（4 脚）经 10 kΩ（R301）接地。核对体二极管方向为 D 至 S。 |
| C301 | 100 µF / 16 V 或 25 V 低 ESR 电容，VM 至 GND，靠近电机驱动的供电区域，留出更大电容的适配空间。 |
| TP_VM、TP_GND | 电机电源与地测试点。 |

两个电机可能同时启动，共用电源路径暂按 4 A 峰值能力规划。电池及其保护板、导线、端子、保险丝、Q1 和铜皮共同满足这一指标。电机启停及制动可能抬高 VM，电池与保护板的回灌能力、实际电机工况及局部储能电容须配合验证，以保持驱动芯片的 VM 在推荐范围内。参考 [TI 电池反接保护](https://www.ti.com/lit/an/slva139/slva139.pdf) 与 DRV8833 手册第 9 节。

### 3.2 AP63203 降压至 3.3 V

采用 AP63203 固定 3.3 V 方案，L1 使用厂家 Table 2 推荐的 3.9 µH。部分旧参考板的电感值需要据此更新。

| U3 引脚号 | 引脚 | 原理图连接 |
| --- | --- | --- |
| 1 | FB | 直接连接电感之后、输出电容正端的 `3V3`，作为反馈取样点。 |
| 2 | EN | 接 `VM`，随电池输入自动启动。 |
| 3 | VIN | 接 `VM`。输入处布置 C302、C303（各 10 µF / 25 V X7R）和 C304（100 nF / 25 V）。 |
| 4 | GND | 接地。 |
| 5 | SW | 接 L1 一端和 C305 一端，作为开关节点。 |
| 6 | BST | 接 C305 另一端。C305 为 100 nF / 16 V 或以上的陶瓷电容，跨接 BST 与 SW。 |

L1 另一端接 `3V3`，C306、C307 各为 22 µF / 10 V 或 16 V 的 X5R/X7R 陶瓷电容，输出端并联至地。电容封装按工作电压下的有效容值选择。L1 采用屏蔽功率电感，初选直流额定电流 ≥2.7 A、饱和电流 ≥3.2 A、DCR 尽量低于 100 mΩ 的型号。`3V3` 可接 1 kΩ（R302）串联电源指示 LED（D301）至地，并设置 `TP_3V3`。

AP63203 的值及引脚顺序见 [官方应用电路和元件选型表](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf#page=13)。

## 4. STM32 最小系统

### 4.1 电源、复位、时钟及启动

| U1 引脚 | 外围电路 |
| --- | --- |
| VDD 24、36、48 | 接 `3V3`，每个 VDD 引脚附近各放 100 nF 去耦电容（C101-C103），另放 10 µF（C104）作为局部储能。 |
| VSS 23、35、47 | 接 GND，对应 VDD 旁的去耦电容地端就近返回地平面。 |
| VBAT 1 | 接 `3V3` 并放 100 nF（C105），为备用域供电。 |
| VDDA 9 / VSSA 8 | VDDA 通过 0 Ω（R101）接 `3V3`，附近放 100 nF（C106）和 1 µF（C107）。VSSA 接 GND。 |
| BOOT0 44 | 10 kΩ（R102）下拉至地，可留跳线或测试焊盘临时接 3V3 进入系统启动模式。 |
| PB2/BOOT1 20 | 10 kΩ（R103）下拉至地。 |
| NRST 7 | 100 nF（C110）接地，10 kΩ（R104）接 3V3，复位按键接地，同时引至 SWD。 |
| PD0/OSC_IN 5、PD1/OSC_OUT 6 | 接 8 MHz HSE 无源晶振 X1，晶振两端各用 C108、C109 接地。OSC_OUT 侧可串联 0 Ω（R105）预留驱动功率调整位置。 |

可初选 8 MHz、CL = 18 pF、ESR ≤80 Ω 的 2 脚无源晶振，例如 [HCI 0153G2-8.000F18DTNLL（C53695811）](https://jlcpcb.com/partdetail/C53695811)。参照 STM32 手册估计组合寄生电容约 10 pF 时，两端负载电容可先按 16 pF（C0G/NP0）设计。实际电容值根据负载电容公式 CL ≈ C108×C109/(C108+C109)+Cs 以及 PCB、晶振起振与驱动功率验证结果确定。官方依据为 [STM32 手册第 52-53 页](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf#page=52) 和 [AN2867 晶振设计](https://www.st.com/resource/en/application_note/an2867-oscillator-design-guide-for-stm8afals-stm32-mcus-and-mpus-stmicroelectronics.pdf)。

### 4.2 主控与驱动、通信的引脚连接

| U1 GPIO | LQFP-48 引脚号 | 复用或功能 | 网络名 | 连接目标 |
| --- | --- | --- | --- | --- |
| PA0 | 10 | TIM2_CH1 | `L_IN1` | U2.AIN1（16） |
| PA1 | 11 | TIM2_CH2 | `L_IN2` | U2.AIN2（15） |
| PA2 | 12 | TIM2_CH3 | `R_IN1` | U2.BIN1（9） |
| PA3 | 13 | TIM2_CH4 | `R_IN2` | U2.BIN2（10） |
| PB12 | 25 | GPIO 输出 | `DRV_EN` | U2.nSLEEP（1） |
| PB13 | 26 | GPIO 输入 | `DRV_FAULT_N` | U2.nFAULT（8） |
| PA9 | 30 | USART1_TX | `UART_TX` | J4.2 |
| PA10 | 31 | USART1_RX | `UART_RX` | J4.3 |
| PA13 | 34 | SWDIO | `SWDIO` | J5.2 |
| PA14 | 37 | SWCLK | `SWCLK` | J5.3 |
| NRST | 7 | 复位 | `NRST` | J5.5 |

默认使用 TIM2 的四个 PWM 通道分别控制两路电机的方向输入，每路的两个输入可独立设置高低电平或占空比。UART 使用 USART1，后续在 CubeMX 中配置对应的 PWM、GPIO、USART1 和 SWD，PWM 频率可从 20 kHz 开始验证。引脚定义依据 [STM32F103x8/xB 数据手册 LQFP48 引脚及复用表](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf#page=26)。

## 5. DRV8833 双路电机驱动

### 5.1 逐引脚原理图连接

U2 使用 `DRV8833PWPR`（带裸露散热焊盘的 PWP/HTSSOP-16），实际元件封装及散热焊盘编号应与数据手册一致。

| U2 引脚号 | 引脚 | 连接到 |
| --- | --- | --- |
| 1 | nSLEEP | `DRV_EN`，另外通过 10 kΩ（R204）下拉至 GND，形成上电默认休眠。 |
| 2 | AOUT1 | J2.1（`M_L1`）。 |
| 3 | AISEN | 0.15 Ω / 1% / 1 W 低阻采样电阻 R201 至 GND。 |
| 4 | AOUT2 | J2.2（`M_L2`）。 |
| 5 | BOUT2 | J3.2（`M_R2`）。 |
| 6 | BISEN | 0.15 Ω / 1% / 1 W 低阻采样电阻 R202 至 GND。 |
| 7 | BOUT1 | J3.1（`M_R1`）。 |
| 8 | nFAULT | 开漏、低有效。接 `DRV_FAULT_N`，经 10 kΩ（R203）上拉至 `3V3`。 |
| 9 | BIN1 | `R_IN1`。 |
| 10 | BIN2 | `R_IN2`。 |
| 11 | VCP | C203（10 nF / ≥16 V X7R）跨接 VCP 和 VM。 |
| 12 | VM | 接 `VM`，附近放 C201（初选 22 µF / 25 V，确保有效容量 ≥10 µF）和 C202（100 nF）至 GND。 |
| 13 | GND | 接 GND。 |
| 14 | VINT | C204（2.2 µF / 10 V）至 GND，内部电源旁路。 |
| 15 | AIN2 | `L_IN2`。 |
| 16 | AIN1 | `L_IN1`。 |
| 裸露散热焊盘 PPAD | GND | 与 GND 连接并布置散热铜及过孔。 |

引脚连接及外围电容值依据 [TI DRV8833 手册第 3、12、15 页](https://www.ti.com/lit/ds/symlink/drv8833.pdf)。

### 5.2 电流调节与控制方式

DRV8833 的采样比较阈值典型为 0.2 V，规格范围为 0.16-0.24 V。R201、R202 初选 0.15 Ω，典型电流调节阈值为

$$I_{trip}=\frac{0.2}{0.15}\approx1.33\,\mathrm{A}$$

考虑 1% 电阻误差，比较器动作阈值约为 1.06-1.62 A。PWM 检测有消隐时间，实际电流瞬态还需核对。该初值旨在限制启动或堵转电流，需根据所选电机的启动转矩与电流实测确定最终阻值。两路上限和逻辑负载计入约 4 A 的电源路径设计预算。参考 TI 手册第 6.5 及 7.3.3 节。

| 每路 IN1 | 每路 IN2 | 动作 |
| --- | --- | --- |
| PWM | 0 | 正向调速 |
| 0 | PWM | 反向调速 |
| 0 | 0 | 滑行停止 |
| 1 | 1 | 制动 |

`DRV_EN` 置高后留出器件唤醒时间（手册给出 1 ms，程序可暂按 2 ms）再开始驱动，`DRV_FAULT_N` 用于故障反馈。左右电机的实际正反方向按机械安装判断，再通过控制逻辑映射到车模运动方向。依据 [DRV8833 手册第 6.5、7.3.2 节](https://www.ti.com/lit/ds/symlink/drv8833.pdf#page=9)。

## 6. 接口与板级网络

| 接口 | 引脚顺序 | 用途与选型 |
| --- | --- | --- |
| J1 电池 | 1 `BAT_RAW`、2 GND | 防呆 2 针端子，电流能力按第 3 节选型。 |
| J2 左电机 | 1 `M_L1`、2 `M_L2` | 2 针电机端子，选额定电流 ≥2 A 且与电机线匹配的型号。 |
| J3 右电机 | 1 `M_R1`、2 `M_R2` | 与 J2 相同，两端均为 H 桥开关输出。 |
| J4 UART | 1 GND、2 `UART_TX`、3 `UART_RX` | 3 针排针，3.3 V TTL。外部串口模块 TX/RX 交叉连接。 |
| J5 SWD | 1 `3V3`（VTref）、2 `SWDIO`、3 `SWCLK`、4 GND、5 `NRST` | 5 针排针，自定义针序以丝印和连接表为准。板子独立供电，调试器的参考电压/供电引脚按其型号核对。 |

整板统一使用 `GND`。`BAT_RAW`、`BAT_FUSED`、`VM` 和 `3V3` 分别对应电池入口、保险丝之后、反接保护之后和稳压输出。原理图的 `VBAT` 芯片引脚归到 3V3 备用域供电。左右电机输出分别连接各自接头。

## 7. PCB 布局与布线

### 7.1 板框及装配

作为建模与布局初稿，可先采用 40 × 32 mm、1.6 mm 厚、双层 FR-4、1 oz 外层铜厚。3.3 V 电源仅按约 150 mA 的初步逻辑负载设计，AP63203 在 2 A 满载应用中的厂商建议铜厚为 2 oz，后续扩展负载时应重新校核。最终板框以 SolidWorks 中的电机、齿轮、PCB 铜柱、连接器及电池安装空间校核为准。

如果使用参考车模图上的 Φ35 中央分布圆四个安装孔，四孔中心可按相对于圆心的 `(±12.37, ±12.37) mm` 四组坐标布置。采用 M2 固定时，PCB 初选 Φ2.2 mm NPTH，结合实物和紧固件尺寸确定安装孔及螺钉头的避让范围。

```text
+----------------------------------------+
|   o       SWD / UART / RESET      o    |
|           U1 (STM32) + X1              |
|                                        |
| J2          U2 (DRV8833)          J3   |
|          R201 / R202 / C201 / C301     |
|   o    U3 + L1       Q1 F1  J1   o     |
+----------------------------------------+
```

上方为逻辑区域，两侧接头就近引出电机线，电源区域靠近电池端子。具体坐标和走线根据元器件 3D 封装和装配避让调整。

### 7.2 建议布线规则（1 oz 双层板的起始值）

| 网络 / 参数 | 初始设置 |
| --- | --- |
| PWM、UART、SWD 等普通信号 | 0.20-0.25 mm |
| 3V3 及其主要供电支路 | 0.35-0.50 mm |
| 左右电机输出与各路大电流路径 | 0.80-1.00 mm，必要时用铜皮扩宽 |
| 共用 BAT_RAW、BAT_FUSED、VM 主干 | 约 2.0 mm 起步或大面积铜皮，按峰值 4 A 校核 |
| 地 | 优先连续的底层 GND 铜皮，配合顶层地铜和多过孔回流 |
| 一般间距与过孔 | 间距优先 0.20 mm，普通过孔外径/孔径 0.60/0.30 mm |

以上为本设计起始值。电源及电机铜箔宽度最终依据铜厚、有效连续/峰值电流、温升与实际最窄处计算，器件焊盘附近短距离扇出按封装调整后立即扩宽。嘉立创的制造限制和线宽计算参考 [PCB 制造能力](https://jlcpcb.com/capabilities/Capab) 与[线宽计算指南](https://jlcpcb.com/blog/pcb-trace-width-guide)。

### 7.3 布局优先级

1. 固定板框、安装孔、各接头、电池线与电机线方向，并留出插拔和螺钉装配空间。
2. J1、F1、Q1、VM 储能电容、U2 和电机输出形成短且宽的供电路径。采样电阻紧靠 U2 的 AISEN/BISEN，相关地端使用低阻抗连接。
3. U2 的 VCP、VINT 和 VM 电容紧贴对应引脚。PPAD 焊接至地铜，设置散热过孔连接底层地。散热焊盘和钢网按 TI 封装示例配置。
4. U3 的输入电容、L1、BST 电容和输出电容尽量贴近芯片，SW 铜区保持紧凑，FB 从输出电容端引回并与开关节点保持距离。
5. U1 的去耦电容紧贴对应电源脚，晶振与负载电容紧靠 OSC_IN/OUT。电机输出和降压开关节点远离晶振及敏感信号，底层保留连续地平面和信号回流路径。
6. 完成铜皮、过孔、丝印、电机与电池极性标识、测试点及器件放置后，检查驱动器散热面积和所有高电流网络的瓶颈。

布局细节对照 [DRV8833 推荐布局（第 15 页）](https://www.ti.com/lit/ds/symlink/drv8833.pdf#page=15) 和 [AP63203 推荐布局（第 15 页）](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf#page=15)。

## 8. 嘉立创 EDA 实际绘制流程

1. 新建硬件工程和一块 PCB，在同一板子下建立「主控」「电机驱动」「电源与接口」三个原理图模块或图页。
2. 打开参考项目，按厂家典型应用电路重画各个部分。如需导入开源 Eagle 文件，专业版支持 Eagle 6.0 及以上工程，使用原理图和 PCB 打包导入，再核对转换后的器件引脚及封装。[Eagle 导入教程](https://prodocs.lceda.cn/cn/import-export/import-eagle/)
3. 按第 3-6 节分配位号和网络名。在多图页方案中，使用跨页连接标识，核对同名全局网络能够从主控、电机驱动和电源连接到同一 PCB。[跨页连接标识](https://prodocs.lceda.cn/cn/schematic/place-off-page-connector/)
4. 确认精确器件型号、封装、额定参数及接头针序，处理原理图检查项，再从原理图转换到 PCB。[原理图转 PCB](https://prodocs.lceda.cn/cn/schematic/design-update-convert-schematic-to-pcb/index.html)
5. 按第 7 节设置网络规则、画板框和安装孔、布局、布线、铺铜、检查 DRC。保存立创 EDA 工程及原理图、PCB、BOM 和 DRC 结果。[专业版快速入门](https://prodocs.lceda.cn/cn/quick-start.html)
6. 导出 PCB 的 STEP 三维模型，与 SolidWorks 整车装配体校核。将板框、安装孔、器件高度和接头位置的变动同步回 PCB。[导出 3D 文件](https://prodocs.lceda.cn/cn/pcb/export-3d-file/index.html)

## 9. 绘制完成后的校核

- 原理图 3V3 供电、VM 供电、所有地、电机引脚和两个采样电阻连接正确，SWD、UART、PWM 控制引脚与表格一致。
- 确认 U2 是 PWP 带散热焊盘封装，U3 是 AP63203 固定 3.3 V 型号。查看实际电容偏压特性、晶振、电机和电感规格，补齐最终 BOM 及料号。
- 核对所有网络无遗漏，DRC 无未解决的短路、间距、未布通问题。3D 模型装入车模后检查安装孔、电机、齿轮、铜柱和电池位置。
- 若进行实际制板，先用受控电源核对 VM、3V3、SWD 与默认休眠，再依次验证单电机、双电机启停及正反转。记录工作电流、短时启动电流、VM 瞬态和器件温升，确定采样电阻、储能电容及控制策略。

当前完成的是器件选型与原理图连接规划，实际电机、电池型号和装配尺寸尚待确定，最终电路以对应器件资料及验证结果为准。

硬件方向承担独立的缩微车模任务，本方案的 UART 接口为第 4.2 节所列 USART1。机器狗视觉与控制的 USART2 联调协议、各方向进度及后续工作见 [项目要点与进展](../../project_agent.md)。
