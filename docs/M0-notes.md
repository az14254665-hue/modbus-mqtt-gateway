# M0 现象记录

> 用途一句话：**这张纸上写下的每一个现象，都是你在 M1/M2 出错时唯一能对照的"正常长什么样"。**
> 写完就 commit，别人（和面试官）能看到你 M0 是"验过"的，不是"跑过"的。

## 0. 已定死的硬件事实（核对过，不要再推翻）

| 事实                                                       | 依据                            |
| -------------------------------------------------------- | ----------------------------- |
| 芯片封装 **STM32F411CEUx / UFQFPN48**                        | CubeMX 引脚图 + 板子丝印             |
| **UFQFPN48 没有 PA9 / PA10**（CubeMX 里灰色是"封装没有"，不是"被占用"）    | 数据手册引脚复用表                     |
| 板上排针丝印有 A9/A10，但芯片上没这两个引脚 → **这两根排针大概率悬空，不用**            | 原理图 Header2 vs UFQFPN48 引脚表   |
| **USART6 在 P4 封装上只有 PA11/PA12 一组**（PC6/PC7 在 P4 上不存在）    | 数据手册 AF8 表                    |
| **PA11/PA12 = USB D-/D+**，板上 USB-C 的 D-/D+ 经 10Ω 直连到这两个脚 | 黑药丸原理图（WeAct Black Pill V2.0） |
| 黑药丸 +5V 排针直连 USB 5V，无保护 → **USB 和外接电源不能同时接**             | 同上                            |
| DAP-Link **外挂式、可拔**，只占 SWD 四线，和所有 USART 零冲突              | 实物确认                          |

**由此得出的本项目约束：**

1. **USB-C 全程不插线**（插了会和 USART6 抢 PA11/PA12，并且 5V 短路风险）
2. 调试口 = **USART6 @ PA11/PA12**（M0 阶段临时方案；M10 上 DMA 时可能换掉）
3. **Modbus 口 = USART2 @ PA2/PA3**（P4 上存在，不受影响）

## 1. 硬件

| 项               | 值                                                                               |
| --------------- | ------------------------------------------------------------------------------- |
| 开发板型号           | STM32F411CEU6 黑药丸（WeAct 类）                                                      |
| 晶振 HSE 频率       | **25** MHz（F411 旁金属壳晶振；DAP-Link 上那颗 8.000 是 DAP-Link 自己 MCU 用的，**与 CubeMX 无关**） |
| PLL 参数          | PLLM=25 / PLLN=200 / PLLP=2 / PLLQ=4 → SYSCLK **100MHz**                        |
| LED 引脚 / 点亮电平   | PC13 / **灌电流点亮（低电平亮）**                                                          |
| 调试串口            | USART6 → TX=PA11, RX=PA12                                                       |
| 下载器             | DAP-Link（**外挂式，可拔**），走 SWD：3.3V / SWDIO=PA13 / SWCLK=PA14 / GND                 |
| USB-TTL 模块      | 外接（接 PA11/PA12），型号：______                                                       |
| 用的 COM 口号（串口助手） | COM___                                                                          |
| USB-C 状态        | **全程不插线**                                                                       |

> ⚠️ 接线纪律：**DAP-Link 用 SWD 四线，USB-TTL 用 TX/RX/GND 三线，两套各自独立。**
> USB-TTL 的 VCC 不接（避免和 DAP-Link 的 3.3V 打架）。

## 2. CubeMX / Keil 配置快照

| 项                                                      | 值                                                                             |
| ------------------------------------------------------ | ----------------------------------------------------------------------------- |
| CubeMX 版本                                              |                                                                               |
| 芯片型号                                                   | STM32F411CEUx                                                                 |
| HSE 时钟源                                                | 25 MHz                                                                        |
| HCLK                                                   | 100 MHz                                                                       |
| APB1 预分频                                               | **/2**（→ APB1 = 50MHz，**M1 算 USART2 波特率要用这个数**）                               |
| SysTick 时钟源                                            | HCLK / 1                                                                      |
| Debug 接口（SYS）                                          | Serial Wire                                                                   |
| USART6 波特率 / 格式                                        | 115200 8N1                                                                    |
| 代码生成 "Copy all used libraries into the project folder" | 是                                                                             |
| Keil Use MicroLIB                                      | **是**（`useUlib=1`）                                                            |
| Keil Optimization                                      | **Level 0（`-O0`，`Optim=2`）** ← 为了 M7/M10 能单步调试；**M12 做性能测量时要抬回 `-O3 -Otime`** |
| 输出目录                                                   | `MDK-ARM\objects\`                                                            |
| `core.autocrlf`                                        | `true`（Windows 标准；1300+ 条 `LF will be replaced by CRLF` 是通知不是错误）              |

## 3. 验收现象 —— ✅ 全部通过

- [x] 串口助手（115200，8N1，无流控）每 0.5 s 收到一行 `hello N`
- [x] **复位/断电后从 `hello 0` 开始数**
- [x] **额外验证：`uint8_t` 到 255 会回绕**（换 `uint32_t` 后越过 255 不归零）
- [x] PC13 LED 以 1Hz 闪烁（低电平点亮）
- [x] `git log` 第一条提交 = `M0: 空工程跑通`，已 push 到 GitHub

## 4. 贴证据

```
# 串口助手（115200 8N1）
hello 36
hello 37
hello 38
hello 39
hello 40      ← 复位点
hello 0       ← 复位后从 0 开始
hello 1
...
hello 254
hello 255
hello 0       ← 这是 uint8_t 回绕，不是复位
```

```
$ git log --oneline
b7cadae M0: 空工程跑通
```

```
# 编译输出
Program Size: Code=3452 RO-data=464 RW-data=16 ZI-data=1096
".\objects\gateway.axf" - 0 Error(s), 0 Warning(s).
```

## 5. 卡住记录（卡了就写，不卡写"无"）

| 现象                                                      | 怀疑的原因               | 实际原因                                                              | 怎么修好的                                           |
| ------------------------------------------------------- | ------------------- | ----------------------------------------------------------------- | ----------------------------------------------- |
| CubeMX 里 PA9/PA10 是灰色，配不了 USART1                        | 以为是被外设占用            | **UFQFPN48 封装没有这两个引脚**                                            | 改用 USART6(PA11/PA12)                            |
| 板上丝印有 A9/A10 却用不了                                       | 丝印误导                | 排针丝印沿用了 F103 版布局                                                  | 改用 CubeMX 能分配的口                                 |
| CubeMX 生成出 `gateway\gateway\Core` 套娃                    | 以为 Location 就是最终目录  | **`Project Location` 是父目录，它会自动再加一层 Project Name**                 | 关 Keil+CubeMX，把内层内容剪到仓库根（相对路径 `../Core/...` 不断） |
| `uart_flag` 替换了启动文件路径                                   | 以为工程文件坏了要重做         | `.uvprojx` 里 `startup_stm32f411xe.s` 被改成了 `uart_flag`             | 改回 `startup_stm32f411xe.s`                      |
| `Flash Download failed - Target DLL has been cancelled` | 先怀疑 DAP-Link / 芯片锁死 | **① 输出目录指向已删的套娃目录 ② 板子接触不良**（两个独立原因叠加）                            | 输出目录改回、重插 DAP-Link                              |
| 串口收不到 `hello`，`i` 报 `unreferenced`                      | 以为串口引脚错             | **`printf` 那一行被注释掉了**                                             | 打开注释                                            |
| `hello 255` 之后回到 `hello 0`                              | 以为程序死机/复位           | **`uint8_t i` 溢出回绕**                                              | 改 `uint32_t` + `%lu`                            |
| `git push` 报 `400`                                      | 以为 token 或权限问题      | **URL 里的占位符 `<你的GitHub用户名>` 原样没替换**                               | `git remote set-url` 换成真实用户名                    |
| `git push` 报 `Failed to connect ... after 21079 ms`     | 以为 git 配置坏          | **校园网（10.183.x.x）对 GitHub 的连通性问题**；`Test-NetConnection` 通但 git 不通 | 换网络 / 走代理后推送成功                                  |
| `git add` 刷屏 1300+ 条 `LF will be replaced by CRLF`      | 以为 git 报错           | **只是 Windows 换行符通知，不是错误**                                         | 忽略                                              |

> **最有价值的一条**：`Flash Download failed` 那次是**两个独立原因叠加**——输出目录错误 + 板子接触不良。单独任一个都足以失败，所以修了一个还是失败，容易怀疑自己改错了。**面试讲"最难调的 bug"时这是标准素材。**

## 6. 遗留待办

- [x] 删掉 `MDK-ARM\gateway\`（旧输出目录残留）和 `MDK-ARM\startup_stm32f411xe.lst`
- [x] 第二块 USB-TTL 已到位（M1 起 USART2 + USART6 双口同时在线）

---

# M1 记录 · USART2 发送测试字节

## 硬件

| 项                  | 值                               |
| ------------------ | ------------------------------- |
| USB-TTL #1（调试）     | 接 PA11/PA12，115200              |
| USB-TTL #2（Modbus） | 接 PA2/PA3，9600                  |
| 两块型号               | 都是 CH340，**描述一模一样，只能靠 COM 号区分** |

## 验收

- [x] 调试口每 0.5 s 一行 `hello N`
- [x] Modbus 口每 2 s 一组 `01 02 03 04 05 06 07 08`（HEX）
- [x] **三路定时解耦验证**：把 Modbus 周期临时改成 50ms，`hello` 和 LED 纹丝不动

## 核心模板（背下来）

```c
if (HAL_GetTick() - last_x >= period) {
    干活;
    last_x = HAL_GetTick();      // ← 只更新自己那个变量
}
```

**三条铁律**：`if` 不是 `while`、不用 `HAL_Delay`、**每块只改自己的时间戳**。

## 卡住记录

| 版本  | 错误                           | 症状            | 教训                    |
| --- | ---------------------------- | ------------- | --------------------- |
| v1  | `while(条件)` 里不更新 `last_send` | 无限发，LED 不跳    | **`while` 条件不变就是死循环** |
| v2  | `HAL_Delay(500)` 塞回主循环       | 表面能跑，定时精度被污染  | **阻塞式延时 = 裸机定时炸弹**    |
| v3  | `printf` 块里更新了 `last_send`   | Modbus 彻底不发   | **复制粘贴时时间戳更新错对象**     |
| v3  | LED 块里又打了一遍 `printf`         | hello 变 250ms | 每块只干一件事               |
| v3  | LED 块漏 `last_led = ...`      | LED 疯狂翻转      | 每块必须更新自己的时间戳          |

## 其它学到的

| 项                        | 结论                                                                                                           |
| ------------------------ | ------------------------------------------------------------------------------------------------------------ |
| `HAL_TIMEOUT`            | **值是 `0x03`，单位 ms**。当"无限等待"用 → 8 字节要 8.3ms，3ms 必然超时。**正确是直接传毫秒数 `200`**。真正"无限"是 `HAL_MAX_DELAY = 0xFFFFFFFF` |
| `Reset and Run`          | Keil 魔术棒 → Debug → Settings → Flash Download **必须勾**。不勾 → 下载后芯片停在 halt，必须手动复位                                |
| **DAP-Link 接触不良**（第 2 次） | 两个串口全哑 + LED 不跳 → **M0 已经踩过一次同样的坑**，重插解决                                                                     |

> ⚠️ **判据总结**：**"全部功能一起失效"= 物理/下载层。"单个功能失效"= 那个功能自己的问题。**
> 这个判据让你从"两个串口都哑"直接跳到"查 DAP-Link"，而不是从代码第一行开始猜。

---

# M2 记录 · 手搓 Modbus 帧

## 验收

- [x] `01 03 00 00 00 01 84 0A` 每秒一帧
- [x] `build_read_req(2, 0x0100, 4, tx_buf)` → `02 03 01 00 00 04 84 0A`

## 帧结构（`01 03 00 00 00 01 84 0A`）

| 位置       | 内容       | 来源                     | 人填/算     |
| -------- | -------- | ---------------------- | -------- |
| `[0]`    | 从机地址     | 参数 `addr`              | 人填       |
| `[1]`    | `0x03`   | **写死，唯一固定值**           | 人填       |
| `[2][3]` | 起始地址 高/低 | 参数 `reg` 拆开            | 人填       |
| `[4][5]` | 数量 高/低   | 参数 `cnt` 拆开            | 人填       |
| `[6][7]` | CRC 低/高  | `crc16_modbus(out, 6)` | **算出来的** |

**顺序铁律**：先填 `[0]`~`[5]` → 再算 CRC → 再填 `[6][7]`。

## 拆高低字节

```c
out[2] = (uint8_t)(reg >> 8);    // 高字节
out[3] = (uint8_t)reg;           // 低字节（赋值给 uint8_t 自动截断低 8 位）
```

## 卡住记录

| 现象                       | 之前以为                   | 实际原因                                | 教训                     |
| ------------------------ | ---------------------- | ----------------------------------- | ---------------------- |
| 帧变成 `... 0A 84`          | CRC 算法错                | **CRC 字段是低字节在前**（和数据区相反）            | 手册 M2"卡住时"一节提前写了，还是犯   |
| `reg = 0x0100` 读出来是寄存器 0 | 以为 `build_read_req` 写错 | **参数声明成 `uint8_t reg`**，16 位地址被静默截断 | **编译器只警告不报错，帧看起来完全合法** |

## 字节序的双重规则（**M6 会再遇到**）

| 数据                 | 顺序            |
| ------------------ | ------------- |
| 寄存器地址 / 数量 / 读回的数据 | **高字节在前**（大端） |
| **CRC 字段**         | **低字节在前**（小端） |

**两处规则相反，是 Modbus 规范本身的不统一，不是 bug。**

## 其它

- **CRC 空壳先写死 `0x0A84`** = 免费的回归测试。M5 实现真算法后，结果必须**仍然**是 `0x0A84`。
- 函数返回 `void` 而不是状态码：`build_read_req` 只负责"构造"，参数校验是 M4 状态机的事。**一个函数只干一件事。**

---

# M3 记录 · 接通 pymodbus 模拟从机

## 环境

| 项        | 值                                |
| -------- | -------------------------------- |
| Python   | 3.13.9（Anaconda：`d:\anaconda3\`） |
| pymodbus | **3.16.1**（手册写的是 3.0 时代，API 大改）  |
| pyserial | 3.5                              |
| 脚本       | `tools/slave.py`（本项目的工具，可提交）     |

## 验收

- [x] `RX: 01 03 02 00 0B F9 83`，每秒一对
- [x] `00 0B` = 11 = `slave.py` 里 `hr[0]`
- [x] 关掉 `slave.py` → `mb_recv FAILED, ret = 3`（`HAL_TIMEOUT`）
- [x] **实测阻塞影响**：关掉从机后 `hello` 从 0.5 秒变 **0.66 秒**（10 行 / 6.6 秒）

## pymodbus 3.16 API 对照（**手册里的代码抄了会失败**）

| 手册（3.0 时代）                            | 你的 3.16.1                                        |
| ------------------------------------- | ------------------------------------------------ |
| `ModbusSlaveContext`                  | **`ModbusDeviceContext`**                        |
| `ModbusServerContext(slaves=...)`     | `ModbusServerContext(devices=...)`               |
| `framer=ModbusRtuFramer`              | `framer=FramerType.RTU`                          |
| `ModbusSequentialDataBlock(0, [...])` | **`ModbusSequentialDataBlock(1, [...])`** ← 1 起始 |

## 卡住记录

| 现象                                | 实际原因                                                                                                | 怎么修                                |
| --------------------------------- | --------------------------------------------------------------------------------------------------- | ---------------------------------- |
| `TypeError: 0 <= address < 65535` | 3.16 的 `ModbusSequentialDataBlock` **address 是 1 起始**（内部 `address-1`）                               | 传 `1` 表示"从寄存器 0 开始"                |
| `mb_recv` 一直 `FAILED`，但数据其实收到了    | **`mb_recv(rx_buf, sizeof(rx_buf), 200)`**：`sizeof(rx_buf)=32`，但响应帧只有 7 字节 → 等满 32 个永远等不到，200ms 后超时 | frame 长度传 **`7`**                  |
| `02` 的含义理解错                       | 以为 `RX: 01 03 02 00 0B` 里的 `02` 是"2 个寄存器"                                                           | **`02` 是"2 个字节数据"**（1 个寄存器 × 2 字节） |

## 响应帧的字节数陷阱（**M6 核心**）

```
01 03 02 00 0B F9 83
      ^^
      字节数 = 2
```

**读 1 个寄存器 → 2 个字节**；**读 4 个寄存器 → `08`（8 个字节）**，不是 `04`。

**M6 解析时：`reg_count = rx_buf[2] / 2;`**

## 定位手法

**报错 `TypeError: 0 <= address < 65535` 时，没有搜博客，直接看报错指向的源码：**

```python
SimData(address - 1, values=values, datatype=DataType.REGISTERS)
```

**一眼看出是 `-1` 导致的 → 传 0 会变 `-1` → 改成传 1。**

> **第三方库报错时，读报错那一行的源码，比搜博客快。** 这也是为什么手册说"可以问 AI"——但问之前先看源码。

---

# M4 记录 · 状态机 + 超时重传

## 结构

```c
typedef struct {
    mb_state_t state;
    uint8_t    slave_addr;
    uint16_t   reg;
    uint16_t   cnt;
    uint8_t    retry;
    uint32_t   wait_start;   // 进入 MB_WAIT 的时刻
    uint8_t    rx_len;       // 已收字节数
} mb_ctx_t;
```

**为什么用结构体而不是散装全局变量**：M8 要轮询 4 个从机，`mb_ctx_t mb[4]` 天然支持。散装就要靠 `state[2]`、`retry[2]` 下标相同来隐式关联，容易写错。

**内存对比**：结构体因对齐填充比散装**多几字节**（实测 11 vs 12 字节/实例）。**128KB RAM 里省 4 字节毫无意义，可维护性才是关键。**

## 状态转移表

| 当前状态       | 条件                         | 下一状态                 | 动作                                   |
| ---------- | -------------------------- | -------------------- | ------------------------------------ |
| `MB_IDLE`  | `tick - last_send >= 1000` | `MB_TX`              | **`retry = 0`、`rx_len = 0`**，造帧      |
| `MB_TX`    | `mb_send` OK               | `MB_WAIT`            | **`rx_len = 0`**，`wait_start = tick` |
| `MB_TX`    | `mb_send` 失败               | `MB_TX` / `MB_ERROR` | `retry++`，`>= 3` 才报错                 |
| `MB_WAIT`  | 收到第 7 个字节                  | `MB_DONE`            | —                                    |
| `MB_WAIT`  | `tick - wait_start >= 200` | `MB_TX` / `MB_ERROR` | `retry++`，`>= 3` 才报错                 |
| `MB_DONE`  | —                          | `MB_IDLE`            | 打印，`last_send = tick`                |
| `MB_ERROR` | —                          | `MB_IDLE`            | 打印，`last_send = tick`                |

## 非阻塞接收的核心改写

**M3（阻塞）**：`HAL_UART_Receive(buf, 7, 200)`，一次等 7 个，最多阻塞 200ms。

**M4（非阻塞）**：每次只查 `RXNE` 标志，有数据就收 **1 个**。

```c
uint8_t mb_byte_available(void)
{
    return (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE) != RESET) ? 1U : 0U;
}

case MB_WAIT:
    if (mb_byte_available()) {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 1) == HAL_OK) {
            if (mb.rx_len < sizeof(rx_buf)) rx_buf[mb.rx_len++] = ch;   // 越界保护
        }
    }
    if (mb.rx_len >= 7) { mb.state = MB_DONE; }
    else if (HAL_GetTick() - mb.wait_start >= 200U) { /* 重试 */ }
    break;
```

**认知转变**：**"收一帧"不是原子动作，是"积累 7 次字节可用事件"。** 拆开之后，等待变成可反复检查的条件，不再是阻塞动作。

**`timeout = 1ms` 是安全的**：因为已经确认 `RXNE` 置位，`HAL_UART_Receive` 会立刻读到，不会真等 1ms。

## 实测数据（`hello` 与重试并行，串口助手时间戳）

```
52.204  hello 288
52.240  TIMEOUT_WAIT, retry 1
52.450  TIMEOUT_WAIT, retry 2      ← 210ms
52.659  TIMEOUT_WAIT, retry 3      ← 209ms
52.660  SLAVE 1 ERROR              ← 紧跟 retry 3
52.706  hello 289                  ← 502ms，间隔未受影响

53.708  hello 291
53.871  TIMEOUT_WAIT, retry 1
54.081  TIMEOUT_WAIT, retry 2      ← 210ms
54.209  hello 292                  ← 中途插入，间隔仍 501ms
54.291  TIMEOUT_WAIT, retry 3      ← 210ms
54.292  SLAVE 1 ERROR

55.334  RX: 01 03 02 00 0B F9 83   ← 插回后自动恢复
56.377  RX: ...                    ← 1043ms
57.422  RX: ...                    ← 1045ms
58.464  RX: ...                    ← 1042ms
```

## 关键对比

| 指标               | M3（阻塞）     | M4（非阻塞）          |
| ---------------- | ---------- | ---------------- |
| 从机离线时 `hello` 间隔 | **0.66 秒** | **0.501 秒**      |
| 差值               | +160ms/行   | 0                |
| 重试周期             | 无重试        | **210ms（±10ms）** |
| 自动恢复             | —          | ✅ 不按复位           |

**这 159ms 的差值，就是"把等待从主循环里拿掉"换来的。**

## 卡住记录

| 现象                                 | 实际原因                                                                                                            | 怎么修                                        |
| ---------------------------------- | --------------------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| `mb.retry++` 后不回到 `MB_TX`          | 重试计数涨了但状态没变，`MB_WAIT` 每圈都判断超时，**3 次瞬间用完**                                                                       | 重试必须 `mb.state = MB_TX` 并把 `wait_start` 重置 |
| `RXNE + 1ms 超时` 会不会收不到             | 不会。**已确认 `RXNE` 置位**才调 `HAL_UART_Receive`，会立刻返回                                                                 | —                                          |
| `mb.retry` 只在 1、2 时打印，没有 `retry 3` | `printf` 放在 `else` 分支里                                                                                          | 把 `printf` 提到 `if` 判断之前                    |
| **`SLAVE 1 ERROR` 被切成两行**          | `printf` 逐字节发（每个字符一次 `HAL_UART_Transmit`）。115200 下一个字符 87µs，22 字符的 `retry 3` 刚打完，`SLAVE 1 ERROR` 立刻接上，串口助手换行没跟上 | **不是 bug**。M10 换 DMA 环形缓冲后自动消失             |

> **`SLAVE 1 ERROR` 被切行这条，是 M10 换 DMA 的直接理由之一。**

## 遗留改进点

- [ ] `timeout = 1` 在 `HAL_UART_Receive` 里其实不会真的等 1ms（因为 RXNE 已置位），但**建议 M10 后统一换成"回调 + 环形缓冲"**，彻底摆脱逐字节轮询
- [ ] M10 时如果发现自己还在用轮询方式收数据，说明没用上 `HAL_UARTEx_ReceiveToIdle_DMA`

# M5 记录 · CRC16 实现

## 两个算法版本

### 位运算版（每字节 8 次循环）



```clike
uint16_t crc16_modbus(const uint8_t *buf, uint16_t len)
{
uint16_t crc = 0xFFFF;
for(uint16_t i = 0; i < len ; i++)
{
crc ^= (uint16_t)buf[i];
for(uint8_t b = 0; b < 8; b++)
{
if(crc & 0x0001)
crc = (crc >> 1) ^ 0xA001;
else 
crc >>= 1;
}
}
return crc;
}

```

### 查表版（每字节 1 次查表）

```clike
uint16_t crc16_modbus_table(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
uint8_t index = (crc ^ buf[i]) & 0xFF;
crc = (crc >> 8) ^ crc16_table[index];
    }
    return crc;
}
```

## 测试用例（两个都过）

**以下为位运算版的测试案例**

```
21:28:46.874 « hello 206 
21:28:48.122 « CRC1 = 0A84 (expect 0A84) CRC2 
21:28:48.126 « = 83F9 (expect 83F9) 
21:28:48.621 « hello 0 
21:28:49.121 « hello 1
```

**以下为查表版的测试案例**

```
22:11:46.678 « hello 6 
22:11:47.134 « bit1   = 0A84 table1 = 0A84 bi
22:11:47.138 « t2   = 83F9 table2 = 83F9 
22:11:53.511 « bit = 5301 ms, table = 1071 ms 
22:11:53.513 « hello 0 
22:11:53.723 « TIMEOUT_WAIT, retry 1 
22:11:53.932 « TIMEOUT_WAIT, retry 2 
22:11:54.013 « hello 1 
```

## 卡住记录

| 现象                                      | 实际原因                                                                   | 这么修                  |
|:---------------------------------------:| ---------------------------------------------------------------------- | -------------------- |
| 找不到 `bit1 / table1 / bit2 / table2` 的打印 | `USER CODE 2` 在 `main()` 里执行一次，只在复位后打印一次。**它不在 `while(1)` 循环里，不会重复打印** | **不是 bug**，复位后观察串口即可 |

---

# M6 记录 · 多寄存器 + 字节序

## 验收

### cnt = 1（M4/M5 就有的）

```
01 03 02 00 0B F9 83            ← 7 字节
```

### cnt = 4（M6 目标）

```
20:45:18.903  S1: r0 = 11 r1 = 22 r2 = 33 r3 = 44
```

### cnt = 2（帧长自适应验证）

```
20:47:58.042  S1: r0 = 11 r1 = 22
```

**三个数量都能自动适应帧长，说明帧长是算出来的，不是写死的。**

## 帧长的确定方法（**M6 的核心**）

响应帧结构：

| 位置       | 内容              | 长度             |
| -------- | --------------- | -------------- |
| `[0]`    | 从机地址            | 1 字节           |
| `[1]`    | 功能码（最高位=1 表示异常） | 1 字节           |
| `[2]`    | **数据字节数**       | 1 字节           |
| `[3..N]` | 数据              | `rx_buf[2]` 字节 |
| 最后 2 字节  | CRC（低字节在前）      | 2 字节           |

**正常帧总长 = 5 + `rx_buf[2]`**

| 读几个寄存器 | `rx_buf[2]` | 总长  |
| ------ | ----------- | --- |
| 1      | 0x02        | 7   |
| 2      | 0x04        | 9   |
| 4      | 0x08        | 13  |

## 修复后的 `MB_WAIT`（**当前在跑的版本**）

```c
case MB_WAIT:
    if (mb_byte_available())
    {
        uint8_t ch;
        if(HAL_UART_Receive(&huart2, &ch, 1, 1) == HAL_OK)
        {
            if(mb.rx_len < sizeof(rx_buf))
                rx_buf[mb.rx_len++] = ch;
        }
    }

    if(mb.rx_len >= 3)
    {
        uint16_t expected;
        if(rx_buf[1] & 0x80)
            expected = 5;                        // 异常帧固定 5 字节
        else
            expected = (uint16_t)(5 + rx_buf[2]); // 正常帧

        if(mb.rx_len >= expected)
        {
            mb.state = MB_DONE;
            break;                                // ← 收完即走，不再看超时
        }
    }

    if((HAL_GetTick() - mb.wait_start) >= 200U)   // ← 独立 if，不是 else if
    {
        mb.retry++;
        printf("TIMEOUT_WAIT, retry %u\r\n", mb.retry);
        if(mb.retry >= 3)
            mb.state = MB_ERROR;
        else
        {
            mb.rx_len = 0;
            mb.state  = MB_TX;
        }
    }
    break;
```

## 🔴 最重要的坑：`else if` 悬挂导致状态机永久卡死

### 现象

**挂机 42 分钟后（20:52:26），`S1:` 再也没出现，而 `hello` 一直打印到 21:08（15 分钟）。**

**整个 15 分钟里，一条 `TIMEOUT` 都没有。**

### 错误版本

```c
if(mb.rx_len >= 3)          // ← 外层
{
    ...
    if(mb.rx_len >= expected)
        mb.state = MB_DONE;
}
else if((HAL_GetTick() - mb.wait_start) >= 200U)   // ← 挂在 外层的 if 上
{
    /* 超时处理 */
}
```

### 卡死路径

1. 收到 3 个字节，`rx_len = 3`
2. `rx_len >= 3` → **真**，进入内层
3. 内层算出 `expected = 13`，判断 `3 >= 13` → **假**，不转 `MB_DONE`
4. 因为外层 `if` 成立，`else if` **永远不执行** → **超时判断完全失效**
5. 状态机永远停在 `MB_WAIT`，直到断电

### 为什么 42 分钟才暴露

**因为前 42 分钟每一帧都完整收到了 13 个字节，走的是 `MB_DONE` 分支。**

**20:52:26 那一次只收到了不足 13 个字节**（USB 偶发丢字节，或从机卡顿），**于是永久卡死。**

### 判据（**这条最值钱**）

> **状态机卡住时，“没有日志”本身就是线索。**
> 如果从机断了，应该看到 `TIMEOUT` 刷屏。
> **如果什么都不打印，说明超时检测本身失效了。**

### 修复

**把超时判断提升为独立的 `if`（不能挂 `else`），并在收满后 `break`。**

## 坑 2：`rx_buf[2]` 要收到第 3 个字节才能用

**错**：

```c
if (mb.rx_len >= 5 + rx_buf[2])   // 还没收到第 3 个字节就用它
```

`rx_buf` 没清零，`rx_buf[2]` 可能是上一次的残留值。

**对**：`if (mb.rx_len >= 3) { expected = 5 + rx_buf[2]; ... }`

**靠 `rx_len >= 3` 这个门槛挡住读残留值。**

## 坑 3：异常帧长度固定 5 字节

```
01 83 02 xx xx
    ^^ ^^ 异常码（不是字节数！）
```

**若按 `5 + rx_buf[2]` 算成 `5 + 2 = 7`，永远收不到 → 白折腾三次才报错。**

```c
if (rx_buf[1] & 0x80) expected = 5;
```

## 字节序

```c
uint16_t v = ((uint16_t)rx_buf[3 + k*2] << 8) | rx_buf[4 + k*2];
```

**高字节在前。不能 `memcpy` —— F411 是小端机，会得到 `0x0B00` 而不是 `0x000B`。**

**M2 拆帧（发方向）和 M6 拼帧（收方向）是同一件事的两面。**

## 修复后的验证日志（拔 RX 线，故意让帧收不完）

```
21:17:19.885  TIMEOUT_WAIT, retry 1
21:17:20.095  TIMEOUT_WAIT, retry 2      ← 210ms
21:17:20.305  TIMEOUT_WAIT, retry 3      ← 210ms
21:17:20.306  SLAVE 1 ERROR              ← 紧跟 retry 3
21:17:21.516  TIMEOUT_WAIT, retry 1      ← 下一轮 1.2s 后
```

**对比修复前：一条 TIMEOUT 都没有，永久卡死。**
**修复后：每秒重试 3 次并报错，`hello` 间隔不变（501ms）。**

## 里程碑 A 验收数据

- 运行时长：15 分 26 秒（21:56:14 → 22:11:40）
- 轮询次数：881
- 正常帧：881（100%）
- CRC 错：0
- TIMEOUT：1（启动瞬间）

## 修复前 vs 修复后

| 项       | 修复前                 | 修复后                |
| ------- | ------------------- | ------------------ |
| CRC ERR | 262条连续              | 0                  |
| 能否修复    | 永不恢复                | -                  |
| 根因      | `rx_buf` 残留 + 无帧头校验 | 已在 MB_TX 清空 + 校验地址 |

## 卡住记录

| 现象                                | 实际原因                                                  | 怎么修                       |
| --------------------------------- | ----------------------------------------------------- | ------------------------- |
| 打印出来是 `$1:` 不是 `S1:`              | `printf` 字符串里把 `S` 打成了 `$`                            | 改成 `S`；**养成逐字核对输出的习惯**    |
| 挂机 42 分钟后 `S1:` 永久消失，且无任何 TIMEOUT | **`else if` 挂在 `if(rx_len>=3)` 上，超时判断被短路**            | 超时改为独立 `if`，收满后 `break`   |
| 改完超时逻辑后“只有 ERROR”                 | `slave.py` 没在跑 / USB-TTL #2 断了（**代码侧不可能是原因，改的是超时分支**） | 确认 `slave.py` 窗口、COM 口、连线 |

# M7 · 搬进 FreeRTOS

## M7 实测数据

| 版本                    | 正常帧 | CRC ERR | TIMEOUT | 成功率  |
| --------------------- | --- | ------- | ------- | ---- |
| osdelay（10）轮询接收       | 62  | 232     | 68      | 17%  |
| 中断接收+osDelay（10）（5分钟） | 287 | 0       | 0       | 100% |
| （对比）M6裸机（13分钟左右）      | 881 | 0       | 0       | 100% |

## 为什么丢帧

### 根因：硬件 RX 缓冲只有 1 字节

- 9600 波特率 = 每 1.04ms 到一个字节
- osDelay(10) = 每 10ms 才检查一次 RXNE
- 期间到达约 10 个字节，缓冲只能存 1 个 → 丢 9 个
- 裸机主循环几微秒一圈，所以 M6 时不丢

结论：**接收必须事件驱动（中断或 DMA），不能靠轮询。**

## while(1) 实验

| 实验                               | 现象              | 结论                |
| -------------------------------- | --------------- | ----------------- |
| TaskPoll 里 while(1)              | hello 停 + LED 停 | 高优先级占满 CPU，饿死低优先级 |
| TaskPoll 里 while(1){osDelay(1);} | 恢复正常            | osDelay 让出 CPU    |

总结：**RTOS 里“让出 CPU”是主动动作。**

## 卡住记录

| 现象                     | 实际原因                                        | 怎么修                                                                                              |
| ---------------------- | ------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| 改中断接收后仍 100% TIMEOUT   | USART2 的 NVIC 没使能                           | CubeMX 勾 NVIC Settings → USART2 global interrupt                                                 |
| 查 hal_msp.c 三遍找不到 NVIC | 本工程 HAL_UART_MspInit 在 usart.c，不在 hal_msp.c | **通配符查所有 .c：** `Select-String -Path 'Core\Src\*.c' -Pattern 'HAL_NVIC_EnableIRQ\(USART2_IRQn\)'` |
| 生成代码后 main.c 少了 247 行  | Keep User Code 未勾                           | CubeMX → Code Generator → 勾 `Keep User Code when re-generating`；**生成后先 `git diff --stat`**       |

# M8 记录 · 4 从机轮询

## 数据结构改动

- `mb_ctx_t mb` → `mb_ctx_t mb[4]`
- `static uint8_t cur_slave = 0`（下标 0~3，地址 = 下标 + 1）
- 每个从机的 `retry`/`rx_len`/`wait_start` 独立

## 轮询节奏（串行）

t=0 S1 发出 → 完成
t=1s S2 发出 → 完成
t=2s S3 发出 → 完成
t=3s S4 发出 → 完成
t=4s 回到 S1
**一轮耗时实测 4.3 秒**（33.441 → 37.748）

## 为什么是串行轮询，不是并行

Modbus RTU 是**半双工总线**，同一时刻只能有一个从机通信。
所以只能"一个读完再读下一个"，不能 4 个同时发。

## 异常隔离实验

**删掉 slave.py 里 3 号从机：**

S3: EXCEPTION code = 04 ← 只有 3 号 S4: r0 = 11111 ... ← 其他正常 S1: r0 = 11 ...

`04` = SLAVE DEVICE FAILURE
**这验证了：**

1. 异常帧识别生效（M6 写的 `rx_buf[1] & 0x80`）
2. 每个从机的状态独立（M4 的 `mb_ctx_t` 决定）

# M9记录 · 加队列，把"采集"和"处理"拆开

### 为什么这里不需要互斥锁？

**不是“不需要同步”，而是“同步由队列 API 内置”。**
`frameQueue` 是两条任务共享的同一个环形缓冲区。如果裸写 `buf[wr++] = x` 和 `y = buf[rd++]`，两条任务的读写指针会互相干扰。
FreeRTOS 的 `osMessageQueuePut` / `osMessageQueueGet` 内部在修改指针时进入临界区（`taskENTER_CRITICAL`），保证“写”和“读”两个操作不会交错。
所以：

- **队列 API 外部不需要再加互斥锁**
- 但如果是**共享一个普通全局变量**（比如 `float temperature`），就必须加锁，因为 `float` 的写可能被中途打断
  **这就是“用队列传值，根本不需要锁”的真正含义。**

# M10 记录 · DMA + IDLE

## 三种接收方式的对比

| 方式                                    | 每帧中断次数 | CPU负担（9600bps） | 备注            |
| ------------------------------------- | ------ | -------------- | ------------- |
| 主循环轮询 RXNE（M6）                        | 0（轮询）  | 高（但主循环快）       | RTOS下丢帧81%    |
| HAL_UART_Receive_IT 逐字节（M7）           | 13     | 约960次/秒        | 基本不丢          |
| **HAL_UARTEx_ReceiveToIdle_DMA（M10）** | **1**  | **约 1 次/秒**    | **不丢，CPU 最低** |

## 关键配置

- CubeMX: USART2 → DMA Settings → Add USART2_RX, Mode = **Normal**（不是 Circular）
- USART2 global interrupt ✅
- DMA1 stream5 global interrupt ✅

## 数据流

USART2 DR → DMA → dma_buf[] → IDLE 中断 → 回调拷到 rx_buf → 解析

## IDLE 判帧的隐患（M10 → M11 的桥梁）

**IDLE 的判定门槛是"1 个字符时间无数据"。**
9600 波特率下 1 字符 = 1.04ms。如果从机连续发两帧、中间间隔 < 1.04ms：

- IDLE 不触发
- DMA 把两帧拼成一整块（26 字节）
- `Size = 26`，`rx_buf` 里是"帧A + 帧B"
- 按 `expected = 5 + rx_buf[2]` 算 13，CRC 校验前 13 字节能过（帧A），**帧 B 被丢弃**
- 更糟的情况：两帧在 `dma_buf` 中间拼接，CRC 必然错
  **我的场景（一问一答）不会发生**：从机发完，下次请求要 1 秒后才发出。
  **但这是"依赖场景"而非"协议保证"。** M11 用 t3.5（3.5 字符静默）代替 IDLE，才是符合 Modbus 规范的做法



## 卡住现象

| 现象       | 原因                                     | 修改                   |
| -------- | -------------------------------------- | -------------------- |
| drop一直增长 | `osMessageQueuePut`判断错误，使得drop_count上涨 | 将pdTRUE（1）修改为osOK（0） |


