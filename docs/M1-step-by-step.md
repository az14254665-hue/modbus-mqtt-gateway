# M1 逐步操作单：让 STM32 自己发出一个字节

> **目标**：串口助手切 HEX 模式，每 2 秒收到 `01 02 03 04 05 06 07 08`。
> **前提**：M0 已验收（`hello N` 能打印、LED 在闪、已 push）。
> 每一步都有"看到什么才算对"，没看到就别往下走。
>
> ⚠️ **这张卡不许抄完整代码**。下面只给函数签名和骨架，函数体自己写。

---

## Step 0 · 接线（先接好，再动 CubeMX）

M1 要**两个串口同时工作**，所以两块 USB-TTL 各接一路：

| USB-TTL | 接 STM32 | 用途 |
|---|---|---|
| **#1（调试）** | **PA11(TX→RXD) / PA12(RX→TXD) / GND** | USART6，看 `printf` 日志 |
| **#2（Modbus）** | **PA2(TX→RXD) / PA3(RX→TXD) / GND** | USART2，发原始字节 |

> **两根"火线"的接法**：STM32 的 **TX 接 USB-TTL 的 RXD**，STM32 的 **RX 接 USB-TTL 的 TXD**。交叉接。
> **GND 必须共地**，两块都要接。
> **USB-TTL 的 VCC 不要接**——板子由 DAP-Link 供电。
> **USB-C 全程不插线。**

**看到什么才算对**：设备管理器 → 端口(COM 和 LPT) 里出现**两个** COM 口（如果两个 USB-TTL 芯片型号不同，编号可能不连续）。

**记下来**：调试口 = COM___（这是 USART6 那个），Modbus 口 = COM___（USART2 那个）。

❗**常见错**：两块 USB-TTL 拔插后 COM 号会变。**每次开机先确认一次**，别假设它还是上次的号。

---

## Step 1 · CubeMX 打开 USART2

**⚠️ 先关掉 Keil**（不然 CubeMX 改完重新生成时文件被占用会报错）。

1. 双击仓库根目录的 `gateway.ioc`
2. 左侧 `Connectivity` → `USART2`
3. `Mode` 下拉选 **`Asynchronous`**
4. `Parameter Settings` 页核对：

| 参数 | 值 |
|---|---|
| Baud Rate | `9600` |
| Word Length | `8 Bits (including Parity)` |
| Parity | `None` |
| Stop Bits | `1` |
| Data Direction | `Receive and Transmit` |
| Over Sampling | `16 Samples` |

5. **⚠️ 这一张卡不要开 DMA**（Mode 页左边 `DMA Settings` 保持空）。M10 才用 DMA，现在开了会干扰你理解"同步发送"是什么。

**看到什么才算对**：回到 `Pinout` 标签页，芯片图上 **PA2 / PA3 变绿**，悬停显示 `USART2_TX` / `USART2_RX`。

❗**常见错**：
- PA2/PA3 变绿后**PA11/PA12 还是绿的**（USART6 没被动到）→ 正确
- 如果 PA11/PA12 变灰了 → 说明你误改了 USART6，撤销（Ctrl+Z）重来
- 波特率填成 115200 → 一定是漏了这一步，Modbus RTU 默认 9600，**填错后面 M3 pymodbus 会一直超时**

---

## Step 2 · 重新生成代码

点右上角 **`GENERATE CODE`**。

**看到什么才算对**：

```
Core\Src\ 里多出…… 不对，还是这几个文件
Core\Src\usart.c  里出现 MX_USART2_UART_Init()
Core\Inc\usart.h  里出现 extern UART_HandleTypeDef huart2;
MDK-ARM\gateway.uvprojx 被更新（修改时间变了）
```

**验证方法**（别凭感觉）：在 Windows 资源管理器里右键 `Core\Src\usart.c` → 属性 → 看修改时间是不是刚刚。

❗**常见错**：
- 生成后弹窗问 `Keep User Code` → **选 `NO`**（你的代码都在 USER CODE 块里，CubeMX 会保留，不用保护）
- 生成后 Keil 工程打不开 / 报缺失文件 → 关掉 Keil 重新双击 `.uvprojx`

---

## Step 3 · 打开 Keil，确认工程没坏

双击 `MDK-ARM\gateway.uvprojx`，按 **F7（Rebuild）**。

**看到什么才算对**：

```
Program Size: Code=xxxx RO-data=xxx RW-data=xx ZI-data=xxx
".\objects\gateway.axf" - 0 Error(s), 0 Warning(s).
```

**注意 `Code` 会变大**（因为多了 USART2 的初始化代码），这是正常的。**只要 0 Error 就对了。**

❗**常见错**：
- `undefined symbol huart2` → CubeMX 没生成 `usart.c` 里的 USART2 部分，回 Step 1 检查 USART2 是否真的选了 Async
- 一堆 `../Core/Src/xxx.c not found` → 你换了目录但没让它重新生成，回到 CubeMX 重新 Generate

---

## Step 4 · 写 `mb_send()`（这一行你自己写）

打开 `Core\Src\main.c`，找到 `USER CODE BEGIN 0`（第 57 行左右，`fputc` 就在那儿）。

**在这块里**加一个函数：

```c
/* USER CODE BEGIN 0 */
int fputc(int ch, FILE *f) { ... }   // M0 写的，别动

// 你的任务：写这个函数。函数体自己写。
uint8_t mb_send(const uint8_t *buf, uint16_t len)
{
    // 提示：内部用 HAL_UART_Transmit(&huart2, ...) 
    // 返回 HAL_OK(0) 或错误码
}

/* USER CODE END 0 */
```

**判断你写对了**：编译后 `main.c` 里不再报 `implicit declaration of mb_send`。

> **别把返回值写成 `void`**。M4 做状态机时，`mb_send` 的返回值决定"要不要重试"，现在定好接口，M4 少改一次。

---

## Step 5 · 主循环发数组

M0 的 `while(1)` 现在在打印 `hello`，**M1 要把它保留**（日志要一直有），然后**加发字节**。

`USER CODE BEGIN PV` 里加：

```c
/* USER CODE BEGIN PV */
uint32_t i = 0;                          // M0 就有，留着
static const uint8_t test_buf[8] = {0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
static uint32_t last_send = 0;
/* USER CODE END PV */
```

`USER CODE BEGIN 3` 里：

```c
/* USER CODE BEGIN 3 */
printf("hello %lu\r\n", (unsigned long)i++);

// 你的任务：每 2000ms 发一次 test_buf
// 提示：用 HAL_GetTick() 算差值，不要用 HAL_Delay（会把 printf 也卡住）

/* USER CODE END 3 */
```

**为什么用 `HAL_GetTick()` 差值而不是 `HAL_Delay(2000)`**：
`HAL_Delay` 会**阻塞整个主循环**，`hello` 打印就会从 0.5s 变成 2.5s —— 那样你就没法证明"两个任务在同时跑"。这是 M4 状态机的前置思路。

---

## Step 6 · 验收（三条）

### ① 调试口（USB-TTL #1）看到 hello

串口助手：**115200，8N1**，文本模式。

**看到**：
```
hello 0
hello 1
hello 2
...
```
**判断**：如果 `hello` 变成 2.5 秒一行，说明你用了 `HAL_Delay(2000)`，回去改。

### ② Modbus 口（USB-TTL #2）看到 8 个字节

**换一个串口助手实例**（或同一个软件开第二个窗口），选**另一个 COM 口**：

- 波特率 **9600**
- 8N1
- **切到 HEX 显示模式**

**看到**：
```
01 02 03 04 05 06 07 08
01 02 03 04 05 06 07 08
01 02 03 04 05 06 07 08
...
```
每 2 秒一组，**每组 8 个字节**。

### ③ 你能指着字节说出它是什么

对着上面 8 个字节，回答我：**这 8 个字节里，哪几个将来会被 `build_read_req()` 填成什么？**（M2 就要做这个，现在心里先有个数）

---

## 卡住对照表

| 现象 | 第一步查 | 第二步查 |
|---|---|---|
| 调试口没 `hello` | M0 是好的吗？回退验证 | USB-TTL #1 的 COM 号对不对 |
| Modbus 口没字节 | **两块 USB-TTL 的 COM 号是不是搞反了** | 接线 TX/RX 有没有交叉 |
| Modbus 口有字节但乱码 | 串口助手波特率是 9600 吗 | CubeMX 里 USART2 是 9600 吗 |
| Modbus 口收到 16 个字节而不是 8 | 收到两遍 = 发送函数被调了两次，检查循环条件 | 或者 HEX/文本模式没切 |
| 两个窗口只有一个能收到 | 两个串口助手选了**同一个** COM 口 | 检查窗口标题栏的 COM 号 |
| 编译报 `huart2 undeclared` | `main.c` 顶部有 `#include "usart.h"` 吗 | CubeMX 生成时 USART2 真的配了吗（看 `usart.c`） |
| `hello` 间隔变 2.5s | 你用了 `HAL_Delay(2000)` | 改成 `HAL_GetTick()` 差值 |

---

## 完成后提交

```powershell
cd D:\dsproject\modbus-mqtt-gateway
git add -A
git status                    # 确认只有 Core/ 和 MDK-ARM/gateway.uvprojx 之类的变化
git commit -m "M1: USART2 发送测试字节"
git push
```

**`git status` 里应该看到**：`Core/Src/main.c`、`Core/Src/usart.c`、`Core/Inc/usart.h`、`gateway.ioc`、`MDK-ARM/gateway.uvprojx`、`MDK-ARM/gateway.uvoptx`
**不该看到**：`Objects/`、`*.axf`、`*.o`、`*.map`（`.gitignore` 管住了）

---

## 这张卡的"面试素材"（做完后自己填）

> **为什么 `mb_send` 返回状态码而不是 `void`？**
> 因为 M4 做重传时要知道"发送本身有没有成功"。发送失败和"发出去但没回应"是两回事，前者要立刻重试，后者要等超时。**接口在第一天就该定好，而不是等到需要时才改**——改接口会牵动所有调用点。

> **为什么用 `HAL_GetTick()` 差值而不是 `HAL_Delay`？**
> `HAL_Delay` 是**忙等**，占着 CPU 什么都不干。M0 的 `hello` 每 0.5s 一次和发帧每 2s 一次要**互不干扰**，忙等就会互相拖慢。`HAL_GetTick()` 差值 + 主循环快速轮询 = 非阻塞定时，后面 FreeRTOS 里 `vTaskDelay` 就是同样思想。
