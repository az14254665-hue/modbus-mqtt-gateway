# M0 CubeMX 逐步点击流程（黑药丸 F411CEU6 专用）

> 这份是 [M0-notes.md](M0-notes.md) 的配套操作单。顺序不能乱，每一步都有"看到什么才算对"。
> 出错优先看每一步下面的 **❗常见错**，再看正文。

---

## 开工前 30 秒：Win32 ST-Link 驱动必须先卸掉

**为什么**：DAP-Link 在电脑上枚举成 **CMSIS-DAP**。如果你以前装过 ST 的 ST-Link 驱动（ST-LINK USB driver），Keil 里的 CMSIS-DAP 有时会突然找不到调试器。

**怎么查**：设备管理器 → 通用串行总线设备 → 看有没有 `ST-Link` 或 `STMicroelectronics STLink dongle`。

- **有** → 右键卸载，勾"删除驱动程序软件"，拔插 DAP-Link
- **没有** → 跳过，直接进 Step 1

**看到什么才算对**：设备管理器里 DAP-Link 显示为 `CMSIS-DAP` 或 `USB 输入设备`（不同固件名字不一样），**没有黄色感叹号**。

---

## Step 1 · 打开 CubeMX，进 MCU 选择器

1. 打开 STM32CubeMX
2. 点 `ACCESS TO MCU SELECTOR`
3. 搜索框输入 `STM32F411CE`

**看到什么才算对**：列表里出现 `STM32F411CEUx`，Package 那一列写着 **`UFQFPN48`**。

❗**常见错**：列表里同时有 `STM32F411CEU6`（具体订货号）和 `STM32F411CEUx`（通用型号）——**选 `STM32F411CEUx`**，两者配置完全一样，通用型号生成代码更稳。

4. 双击那一行 / 点 `Start Project`

**看到什么才算对**：进入主界面，中间芯片图左上角有白色 ST logo，下面写着 `STM32F411CEUx` 和 `UFQFPN48`。

---

## Step 2 · 先配两个"必做项"（别急着配串口）

### 2.1 时钟源

1. 左侧 `System Core` → `RCC`
2. `High Speed Clock (HSE)` 下拉选 **`Crystal/Ceramic Resonator`**

❗**常见错**：选了 `BYPASS Clock Source`（旁路模式）。**HSE=旁路表示外部直接输入方波，不走内部晶振放大器**，你的板子是焊的晶振，选旁路就永远不起振。

**看到什么才算对**：芯片图上 `PH0 - OSC_IN` 和 `PH1 - OSC_OUT` 两个引脚变**绿色**。

### 2.2 调试口（不配这个会锁芯片）

1. 左侧 `System Core` → `SYS`
2. **`Debug` 下拉选 `Serial Wire`**

❗**常见错**：选了 `No Debug`。程序跑一次之后就烧不进去了，必须按住复位键才能救回来。**这是黑药丸用户最常见的"芯片锁死"原因。**

**看到什么才算对**：芯片图上 `PA13` 和 `PA14` 变**绿色**。

---

## Step 3 · 时钟树（这步最容易出怪事）

1. 点标签页 **`Clock Configuration`**
2. 找到最左边的 **`HSE`** 那个输入框，看它是多少

**⚠️ 你现在有两颗晶振印着不同的字**：DAP-Link 上是 8.000，F411 边上你判断是 25.000。**这里必须填 25。**

- 输入框是 `25` → 继续
- 输入框是 `8` 或别的 → **手改成 `25` 再回车**

3. 找到 **`HCLK (MHz)`** 那个框，输入 `100`，回车
4. 弹出对话框（`Do you want to run the automatic clock solver?`）→ **点 `OK`**

**看到什么才算对**（必须逐条核对，一条不对就说明时钟配错了）：

| 看哪里 | 应该是 |
|---|---|
| `HCLK (MHz)` 框 | `100` |
| 图右下 `APB1 Prescaler` | `/2` |
| 图右下 `APB2 Prescaler` | `/1` |
| 图上 `PLL Source Mux` | 走 HSE（不是 HSI） |
| 图上 `SYSCLK` 那一行 | `100 MHz` |

5. 如果 HCLK 是红色或数字不是 100，手动填 PLL 参数（F411 数据手册：VCO 输入 1~2MHz、VCO 输出 100~432MHz）：

| 参数 | 值 | 验算 |
|---|---|---|
| PLL Source Mux | **HSE** | — |
| `PLLM` | **25** | 25MHz / 25 = **1 MHz**（落在 1~2MHz ✅） |
| `PLLN` | **200** | 1 × 200 = **200 MHz** VCO（落在 100~432MHz ✅） |
| `PLLP` | **/2** | 200 / 2 = **100 MHz** = SYSCLK ✅ |
| `PLLQ` | **8**（不是 4！） | 200 / 8 = **25 MHz**，**给不了 48MHz** |

> ⚠️ **PLLQ=8 时 `USB/SDIO 48MHz` 那个框会变红或变 0。这是正常的，不是错误。**
> 原因：25MHz 源 + VCO=200MHz 时，200/4=50、200/8=25，**凑不出 48**。要 48 得让 VCO 等于 48 的倍数（如 384 → PLLN=384 配 PLLP=**4** 得 96MHz，或 PLLP=**3** 得 128 超频）。
> **本项目不用 USB、不用 SDIO**，而且 PA11/PA12 已经用来做 USART6 了——**直接忽略这个框的红字**，CubeMX 会把 USB 时钟关掉，不影响任何东西。

**看到什么才算对**：`HCLK` 框 = 100，且 `APB1 Timer Clocks` 不是 0。

---

## Step 4 · 调试串口 USART6

1. 左侧 `Connectivity` → `USART6`
2. `Mode` 下拉选 **`Asynchronous`**
3. `Parameter Settings` 页核对这些值：

| 参数 | 值 |
|---|---|
| Baud Rate | `115200` |
| Word Length | `8 Bits (including Parity)` |
| Parity | `None` |
| Stop Bits | `1` |
| Data Direction | `Receive and Transmit` |
| Over Sampling | `16 Samples` |

4. 回到 `Pinout` 标签页，看芯片右上角

**看到什么才算对**：`PA11` 和 `PA12` 变**绿色**，鼠标悬停在上面时显示 `USART6_TX` / `USART6_RX`。

❗**这一组别改**。CubeMX 给你的是它能给的唯一一组——UFQFPN48 上没有 PC6/PC7，PA9/PA10 也不存在。**绿色的就是对的。**

---

## Step 5 · LED 引脚 PC13

1. 在 Pinout 图里**点击 `PC13`**
2. 弹出菜单选 **`GPIO_Output`**
3. 左侧 `System Core` → `GPIO`
4. 列表里找 `PC13`，点开，按下面设：

| 参数 | 值 | 为什么 |
|---|---|---|
| GPIO output level | `Low` | **黑药丸 PC13 灌电流点亮 → Low = 亮**。先填 Low，正好当作"电源通了、程序跑起来了"的第一眼证据 |
| GPIO mode | `Output Push Pull` | 推挽输出，LED 驱动需要 |
| Maximum output speed | `Low` | 只驱动 1Hz 的 LED，低速省电、少干扰 |
| User Label | **`LED`** | 生成后变成 `LED_Pin` / `LED_GPIO_Port`，比你手抄 `GPIO_PIN_13` 好认 |

**看到什么才算对**：
- 芯片图上 `PC13` 变**绿色**，旁边显示 `LED`（或 `GPIO_Output`）
- 左侧 GPIO 表中 PC13 那一行的 `GPIO output level` 现在是 **Low**
- **注意**：这时 PA0 是**绿色**的——那是用户按键，板子上本来就有的，不需要你配任何东西，忽略它

> ⚠️ **"上电灯亮"是关键自检信号**。如果你烧完程序灯不亮也不闪，第一步不是查代码，是确认这个 `Low` 有没有设对。
> ⚠️ **别在 `USER CODE` 里手动去初始化 PC13**——CubeMX 已经在 `gpio.c` 的 `MX_GPIO_Init()` 里做好了，你重复写会覆盖掉。

---

## Step 6 · Project Manager

### 6.1 `Project` 页

1. 左侧标签 `Project Manager` → `Project` 页

| 字段 | 值 | 说明 |
|---|---|---|
| Project Name | `gateway` | 不要带空格、中文 |
| Project Location | **`D:\dsproject`** | **注意：Location 是父目录，CubeMX 会自动再加一层 `\ProjectName`** |
| Toolchain / IDE | **`MDK-ARM`** | 下拉里有版本号（V5 / V5.32），按你 Keil 选 |
| Generate Under Root | **不勾** | 勾了会再多一层嵌套 |
| Application Structure | **`Advanced`** | 后面 `App/` 目录要用 |

> ❗**套娃陷阱（已经踩过一次）**：CubeMX 的 `Project Location` 是**父目录**，它会把 `Project Name` 当子文件夹建出来。
>
> - 填 `...\modbus-mqtt-gateway` + Name `gateway` → 生成在 `...\modbus-mqtt-gateway\gateway\` ❌ 套娃
> - 想直接落在仓库根 → Location 填 `D:\dsproject`，Name 填 `modbus-mqtt-gateway`
>
> **判断标准**：生成后看仓库根目录，`Core\` `Drivers\` `MDK-ARM\` `gateway.ioc` **必须直接就在根下**，不能再多一层。

### 6.2 `Code Generator` 页

1. 勾选 **`Copy all used libraries into the project folder`**
   > 不勾的话工程引用的是 CubeMX 安装目录里的库，换电脑或重装 CubeMX 就打不开了。**这一条是别人 clone 你仓库能不能编译的关键。**
2. 勾选 **`Generate peripheral initialization as a pair of .c/.h files per peripheral`**
   > 这样才会有 `usart.c` / `gpio.c`，`huart6` 才能被 `printf` 引用到
3. **不要**勾 `Keep User Code when re-generating`（保持默认）

### 6.3 生成

点右上角 **`GENERATE CODE`**

**看到什么才算对**：

```
D:\dsproject\modbus-mqtt-gateway\        ← 仓库根
├── Core\
│   ├── Inc\   (main.h, usart.h, gpio.h, ...)
│   └── Src\   (main.c, usart.c, gpio.c, stm32f4xx_it.c, system_stm32f4xx.c, ...)
├── Drivers\
├── MDK-ARM\
│   └── gateway.uvprojx        ← 这个就是 Keil 工程
├── gateway.ioc                 ← CubeMX 源文件，要提交
├── .mxproject                  ← 生成元数据，要提交
└── .gitignore / docs\          ← 我之前放的，CubeMX 不会动
```

❗**常见错**：
- 生成在 `...\modbus-mqtt-gateway\gateway\Core\` 这种**多一层** → 是 Location 填成了仓库路径导致的，见上面套娃陷阱
  - **只是多一层不用重来**：`.uvprojx` 里全是 `../Core/Src/...` 相对路径，整层上移不会断。关掉 Keil+CubeMX，把 `gateway\` 里的东西全剪到仓库根、删掉空的 `gateway\` 即可
- `mdk-arm` 文件夹叫 `MDK-ARM` 还是 `MDK-ARM V5` → 无所谓，CubeMX 按版本起名，不影响
- 生成时弹窗问是否打开工程 → **点 `Open Project`**，直接进 Step 7

### 6.4 Keil 里的两个默认值，接手第一件事就改

打开工程后先改这两个，再动手写代码：

| 位置 | 项 | CubeMX 生成的默认 | 改成 | 为什么 |
|---|---|---|---|---|
| `Options for Target → Target` | **Use MicroLIB** | 未勾（`useUlib=0`） | **勾上** | 标准库的 `printf` 会触发半主机，要补一堆 `#pragma import(__use_no_semihosting)`；MicroLIB 小、快、省 Flash（后面 cJSON + FreeRTOS 要空间） |
| `Options for Target → C/C++` | Optimization | `-O3 -Otime`（`Optim=4`） | **`-O1`**（`Optim=2`，`oTime=0`） | `-O3 -Otime` 下单步会乱跳、局部变量被优化掉，M7/M10 定要调试。⚠️ **M12 测量时没抬回去，数据是在 `-O1` 下测的** |

> 这两项不是"错误"，是"现在该不该这么激进"。M0 阶段先要能调试。

---

## Step 7 · 先跑一次空工程（写代码之前！）

**这一步的目的是把"配置错"和"我代码写错"分开。两个一起炸你分不清谁的责任。**

1. 双击 `MDK-ARM\gateway.uvprojx`
2. Keil 里按 **`F7`**（Build）

**看到什么才算对**：底部 `Build Output` 最后一行

```
".\Objects\gateway.axf" - 0 Error(s), 0 Warning(s).
```

3. DAP-Link 接线：`3.3V → 3.3V`、`SWDIO → PA13`、`SWCLK → PA14`、`GND → GND`
4. 按 **`F8`**（Download）

**看到什么才算对**：
- Keil 底部绿色进度条跑完，显示 `Application running ...`
- 板子上 PC13 的 LED **静止**（常亮或常灭都行，因为还没写翻转）
- 没有出现 `Error: Flash Download failed - Target DLL has been cancelled`

❗**常见错**：
- `No ULINK/CMSIS-DAP device found` → `Options for Target (魔术棒)` → `Debug` 页，右边 `Use` 下拉要选 **`CMSIS-DAP Debugger`**，再点 `Settings` 确认能看到你的 DAP-Link 序列号
- `Could not stop Cortex-M device` → 按住板子 NRST 不放，点 F8，看到进度条再松手
- `Flash Download failed - Cortex-M4` → 魔术棒 → `Flash Download` 页，确认 `Programming Algorithm` 里有 **`STM32F4xx 512KB Flash`**（没有就点 Add 加上）

---

## Step 8 · 加 printf 重定向（现在可以写代码了）

打开 `Core\Src\main.c`，找到这两处 `USER CODE` 注释块。

### 8.1 在 `USER CODE BEGIN Includes` 里

```c
#include <stdio.h>
```

### 8.2 在 `USER CODE BEGIN 0` 里（**手册原话，一字不改**）

```c
int fputc(int ch, FILE *f) { HAL_UART_Transmit(&huart6, (uint8_t*)&ch, 1, 10); return ch; }
```

> 如果编译报 `L6915E: Library reports error: __use_no_semihosting was requested, but __stdout is needed`，在 `USER CODE BEGIN 0` 里 `#include` 后面补：

```c
#pragma import(__use_no_semihosting)
struct __FILE { int handle; };
FILE __stdout;
void _sys_exit(int x) { (void)x; }
```

### 8.3 主循环（`while(1)` 里的 `USER CODE BEGIN 3` / `END 3` 之间）

**这是骨架，`i` 定义在哪你自己想 —— 唯一的坑：`i` 必须定义在 `while(1)` 外面。**

```c
printf("hello %d\r\n", i++);
HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
HAL_Delay(500);
```

> 如果你在 Step 5 给 PC13 填了 `User Label = LED`，第三行可以写成 `HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);` —— **自己写的驱动里不出现裸端口名，是 M1 之后要养成的习惯**。两种写法都行，但选一种，别混着来。如果编译报 `LED_GPIO_Port undeclared`，说明 `main.h` 里没生成宏，去 `Core\Inc\main.h` 看一眼，或者干脆退回 `GPIOC/GPIO_PIN_13`。

然后 F7 → F8 下载。

---

## Step 9 · 接 USB-TTL，看 hello

**接线（三根）**：

| 黑药丸 | USB-TTL |
|---|---|
| **PA11**（Header2 第8脚，A11） | **RXD** |
| **PA12**（Header2 第9脚，A12） | **TXD** |
| **GND**（Header2 第19脚） | **GND** |

> ⚠️ **USB-TTL 的 VCC 别接**，板子靠 DAP-Link 的 3.3V 供电就行。两套电源打架会烧东西。
> ⚠️ **USB-C 口全程不插线。** 插了会和 PA11/PA12 抢 USB 信号。

串口助手（VOFA+ / XCOM）：**115200，8 数据位，无校验，1 停止位，无流控，勾上"自动发送/接收 HEX 关闭"，文本模式**。

**看到什么才算对（这就是 M0 验收）**：

```
hello 0
hello 1
hello 2
hello 3
...
```

- 数字从 **0** 开始涨
- 每行间隔约 0.5 秒
- PC13 LED 1Hz 闪

---

## Step 10 · 提交

```powershell
cd D:\dsproject\modbus-mqtt-gateway
git add -A
git status        # ← 这一行必须看，别跳过
git commit -m "M0: 空工程跑通"
git branch -M main
git push -u origin main
```

**`git status` 时检查**：

- ✅ 应该出现：`gateway.ioc`、`Core/`、`Drivers/`、`MDK-ARM/gateway.uvprojx`、`docs/`
- ❌ 不该出现：`Objects/`、`Listings/`、`*.o`、`*.axf`、`*.uvguix.*`

---

## 卡住对照表（现象 → 第一步去看哪）

| 现象 | 第一步查 | 第二步查 |
|---|---|---|
| 串口一个字都没有 | USB-TTL 的 **RXD** 接的是 PA11 吗（TX 对 RX） | 共地了没 |
| 全是乱码 | CubeMX 的 HSE 填的是 **25** 吗 | Clock Config 里 HCLK 是 **100** 吗 |
| 全是 `?????` | 串口助手字符集不是 UTF-8 → 切 GBK/ANSI | — |
| 数字不从 0 开始 | `i` 定义在 `while` 里面了 | — |
| LED 完全不亮 | GPIO output level 改成 `High`（黑药丸是低电平点亮） | 魔术棒 Debug 选错成 ULINK 了 |
| F8 下载失败 | 魔术棒 `Debug` 页选 `CMSIS-DAP` | Flash Algorithm 加 `STM32F4xx 512KB` |
| 烧完之后再连不上 | 按住 NRST，点 F8，进度条出来再松 | System Core→SYS→Debug 是不是选了 Serial Wire |
| `huart6 undeclared` | `main.c` 顶部有没有 `#include "usart.h"` | Code Generator 里"peripheral .c/.h"勾了没 |
| Generate 之后代码没了 | 是不是写到 `USER CODE` 块外面了 | `git diff` 找回 |
