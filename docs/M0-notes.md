# M0 现象记录

> 用途一句话：**这张纸上写下的每一个现象，都是你在 M1/M2 出错时唯一能对照的"正常长什么样"。**
> 写完就 commit，别人（和面试官）能看到你 M0 是"验过"的，不是"跑过"的。

## 0. 已定死的硬件事实（2026 年初核对，不要再推翻）

| 事实 | 依据 |
|---|---|
| 芯片封装 **STM32F411CEUx / UFQFPN48** | CubeMX 引脚图 + 板子丝印 |
| **UFQFPN48 没有 PA9 / PA10**（CubeMX 里灰色是"封装没有"，不是"被占用"） | 数据手册引脚复用表 |
| 板上排针丝印有 A9/A10，但芯片上没这两个引脚 → **这两根排针大概率悬空，不用** | 原理图 Header2 vs UFQFPN48 引脚表 |
| **USART6 在 P4 封装上只有 PA11/PA12 一组**（PC6/PC7 在 P4 上不存在） | 数据手册 AF8 表 |
| **PA11/PA12 = USB D-/D+**，板上 USB-C 的 D-/D+ 经 10Ω 直连到这两个脚 | 黑药丸原理图（WeAct Black Pill V2.0） |
| 黑药丸 +5V 排针直连 USB 5V，无保护 → **USB 和外接电源不能同时接** | 同上 |
| 板载：PC13 用户 LED（灌电流点亮）、PA0 用户按键、PA4/5/6/7 + PB4 接 SPI EEPROM | 同上 |
| 5V 排针直连、40 针排针两颗（Header1 / Header2） | 同上 |

**由此得出的本项目约束：**

1. **USB-C 全程不插线**（插了会和 USART6 抢 PA11/PA12，并且 5V 短路风险）
2. 调试口 = **USART6 @ PA11/PA12**（M0 阶段临时方案；M10 上 DMA 时可能换掉）
3. **Modbus 口 = USART2 @ PA2/PA3**（P4 上存在，不受影响）

## 1. 硬件

| 项 | 值 |
|---|---|
| 开发板型号 | STM32F411CEU6 黑药丸（WeAct 类） |
| 板载 HSE 查证方式 | 芯片旁晶振丝印 + 参考 WeAct 官方规格 25MHz |
| DAP-Link 与板子的关系 | **外挂式、可拔**（板上无 ST-Link 载板）→ 只占 SWD 四线，和所有 USART 零冲突 |
| 晶振 HSE 频率 | **25** MHz（F411 旁金属壳晶振；DAP-Link 上那颗 8.000 是 DAP-Link 自己 MCU 用的，**与 CubeMX 无关**） |
| PLL 参数 | PLLM=25 / PLLN=200 / PLLP=2 / PLLQ=8 → SYSCLK **100MHz**；PLLQ 出不了 48MHz，本项目不用 USB，忽略红字 |
| LED 引脚 / 点亮电平 | PC13 / **灌电流点亮（低电平亮）** |
| 调试串口 | USART6 → TX=PA11, RX=PA12 |
| 下载器 | DAP-Link（**外挂式，可拔**），走 SWD：3.3V / SWDIO=PA13 / SWCLK=PA14 / GND |
| USB-TTL 模块 | 外接（接 PA11/PA12），型号：______ |
| USB-C 状态 | **全程不插线**（插了会和 PA11/PA12 抢 USB 信号，且 5V 无保护） |
| 用的 COM 口号（串口助手） | COM___ |
| DAP-Link 的 COM 口号（若有） | COM___ |

> ⚠️ 接线纪律：**DAP-Link 用 SWD 四线，USB-TTL 用 TX/RX/GND 三线，两套各自独立。**
> USB-TTL 的 VCC 不接（避免和 DAP-Link 的 3.3V 打架）。

## 2. CubeMX 配置快照

| 项 | 值 |
|---|---|
| CubeMX 版本 | |
| 芯片型号 | STM32F411CEUx |
| **HSE 时钟源** | **25 MHz**（在 Clock Configuration 里核对输入框是不是 25） |
| HCLK | 100 MHz |
| APB1 预分频 | /2（→ APB1 = 50MHz，USART2 波特率计算要用） |
| SysTick 时钟源 | HCLK / 1 |
| Debug 接口（SYS） | Serial Wire |
| USART6 波特率 / 格式 | 115200 8N1 |
| 代码生成 "Copy all used libraries into the project folder" | 是 |

## 3. 验收现象（手册要求的三条）

- [ ] 串口助手（115200，8N1，无流控）每 0.5 s 收到一行：`hello 0`、`hello 1`、`hello 2` ...
- [ ] PC13 LED 以 1Hz 闪烁（亮 0.5 s / 灭 0.5 s）
- [ ] `git log` 里第一条提交信息是 `M0: 空工程跑通`，且已 push 到 GitHub

## 4. 贴证据（务必做）

```
# 串口助手收到的前 5 行，原样粘贴
hello 0
hello 1
...
```

```
# git 输出，原样粘贴
$ git log --oneline
```

## 5. 卡住记录（卡了就写，不卡写"无"）

| 现象 | 怀疑的原因 | 实际原因 | 怎么修好的 |
|---|---|---|---|
| CubeMX 里 PA9/PA10 是灰色，配不了 USART1 | 以为是被外设占用 | **UFQFPN48 封装没有这两个引脚** | 改用 USART6(PA11/PA12) |
| 板上丝印有 A9/A10 却用不了 | 丝印误导 | 排针丝印沿用了 F103 版布局 | 改用 CubeMX 能分配的口 |
| | | | |

> 这张表以后会变成 `docs/design.md` 的素材。项目 1 最大的亏就是当时没记，现在什么都想不起来。
