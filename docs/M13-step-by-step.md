# M13 分步操作单 · ESP8266 连上 WiFi

> 目标：STM32 通过 **USART1(PB6/PB7)** 用 AT 指令让 ESP8266 连上路由器，
> 串口打印出分配到的 IP，且断电重启能自动重连。
>
> **每做完一步都要看到"该看到的现象"再往下走。** 没看到就别跳。

---

## 0. 先认清硬件（这步最容易被忽略）

### 你手上的设备（已核实）

| 设备 | COM | 说明 |
|---|---|---|
| **DAP-Link 虚拟串口** | **COM4** | 接在 **A9/A10** 上。注意是 CMSIS-DAP 探针自带的串口 |
| CH340 #1 | COM5 | |
| CH340 #2 | COM6 | |

> ⚠️ **COM5/COM6 拔插后会互换。** 每次按"拔一个、看哪个消失"确认。

### 当前串口分配（M12 结束时）

| 串口 | 引脚 | 用途 | 波特率 |
|---|---|---|---|
| USART2 | PA2/PA3 | Modbus 总线 | 9600 |
| USART6 | PA11/PA12 | 调试打印 | 115200 |
| **USART1** | **PB6/PB7** | **← M13 要给它 ESP8266** | 115200 |

### 为什么是 PB6/PB7，不是 PA9/PA10

**芯片上 PA9/PA10 是有的**（pin30/pin31，带 `USART1_TX`/`USART1_RX`，见
`db\mcu\STM32F411C(C-E)Ux.xml`）。

**但你这块板子的 A9/A10 排针接着 DAP-Link 的 UART**（COM4）。
用 PA9/PA10 就要拔 DAP-Link → 没调试工具 → 下载不了。

所以 USART1 走 **PB6/PB7**（pin42/pin43，排针 B6/B7 你已确认存在）。

> 📌 顺带纠正：M0 记录里写的"UFQFPN48 没有 PA9/PA10、丝印悬空"是**误诊**，
> 真实原因是**被 DAP-Link 占着**。已在 `docs/M0-notes.md` 改掉。

---

## 1. 准备 ESP8266（不碰 STM32，先让它单独活）

### 动作

1. 找出项目 1 用的那个 ESP8266 模块（**确认跑的是 AT 固件**）。
2. **单独给它供电（3.3V，至少 500mA）**，先不接 STM32。
3. 用一块 CH340 接 ESP8266：
   ```
   ESP8266 TX  → CH340 RX
   ESP8266 RX  → CH340 TX
   ESP8266 GND → CH340 GND
   ESP8266 VCC → 3.3V（独立、够电流）
   ```
4. 打开串口助手，选 **115200 8N1**，**发送时勾"加回车换行"**（AT 指令必须带 `\r\n`）。

### 做完你会看到

发 `AT` → 回 **`OK`**

> 🔴 **这一步不通过，后面全是白干。** 看不到 `OK` 就别碰 STM32。

### 卡住时

| 现象 | 原因 | 对策 |
|---|---|---|
| 发 AT 没任何反应 | 波特率不对 | 依次试 **74880 / 9600 / 115200**（AT 固件常见这三档） |
| 收到一堆乱码 | 还是波特率 | 同上 |
| 收到 `busy p...` | 模块还在启动 | 等 2 秒再发 |
| 回 `ERROR` | 固件不是 AT 版 | 换模块，或重新烧 AT 固件 |
| 模块发烫/重启 | **供电不够** | ESP8266 峰值电流 ~300mA，USB-TTL 的 3.3V 引脚常不够，换独立电源 |

---

## 2. 单独验证 WiFi 能不能连（还是不用 STM32）

### 动作

在串口助手里依次发（**每条等回车再发下一条**）：

```
AT+CWMODE=1
AT+CWJAP="你的SSID","你的密码"
AT+CIFSR
```

> ⚠️ 2.4GHz 频段。**ESP8266 不支持 5GHz 路由器**——这是最常见的坑。

### 做完你会看到

| 指令 | 期望回应 |
|---|---|
| `AT+CWMODE=1` | `OK` |
| `AT+CWJAP="...","..."` | 等 3~10 秒 → `WIFI CONNECTED` / `WIFI GOT IP` / `OK` |
| `AT+CIFSR` | `+CIFSR:STAIP,"192.168.x.x"` + `OK` |

**记住那个 `192.168.x.x`**，这就是验收目标。

### 卡住时

| 现象 | 原因 | 对策 |
|---|---|---|
| `AT+CWJAP` 返回 `FAIL` / `ERROR` | 密码错 / SSID 错 / 5GHz | 检查密码；**路由器确认是 2.4G** |
| 卡住不回 | 正在连，要等 | 最多等 15 秒 |
| `WIFI DISCONNECT` | 信号弱 | 靠近路由器 |
| `AT+CIFSR` 只回 `APIP` | 没连上路由器 | 回到 `AT+CWJAP` 重来 |

> ✅ **走到这里，模块本身没问题了。** 接下来才是 STM32 的活。

---

## 3. 装 Python 依赖（M13 后面要复现测试）

### 动作

```powershell
python -m pip install pyserial pymodbus
```

### 做完你会看到

```powershell
python -c "import serial, pymodbus; print(serial.__version__, pymodbus.__version__)"
```
打印出两个版本号，例如 `3.5 3.16.1`。

> 📌 **核实过的现状**：你机器上现在**没装 pyserial、也没装 pymodbus**。
> `tools/slave.py` 现在跑不起来。不装的话 M13 的联合测试做不了。

---

## 4. CubeMX 加 USART1（**改之前先 commit！**）

### 4.0 先备份

```bash
cd D:\dsproject\modbus-mqtt-gateway
git status --short          # 必须是空的
git log --oneline -1
```

**有未提交的东西就先 commit。** CubeMX 吞代码已经发生过 3 次。

### 4.1 CubeMX 里的动作

1. 打开 `gateway.ioc`。
2. **Connectivity → USART1**
   - Mode: **Asynchronous**
   - Hardware Flow Control: **Disable**
3. **引脚分配**：CubeMX 默认会给 PA9/PA10 —— **改掉**：
   - 在芯片图上点 **PB6** → 选 `USART1_TX`
   - 点 **PB7** → 选 `USART1_RX`
   - （先点 PB6/PB7 会自动把 PA9/PA10 释放）
4. **Parameter Settings**
   - Baud Rate: **115200 Bits/s**
   - Word Length: 8 Bits
   - Parity: None
   - Stop Bits: 1
   - Over Sampling: 16
5. **NVIC Settings**：先**不开中断**。M13 用轮询发送 + 轮询接收，够用。
   > 想练 DMA 可以留到 M14，别在这一卡同时上两个新东西。
6. **Project Manager → Code Generator**：确认 `Keep User Code` 勾着。
7. **GENERATE CODE**。

### 4.2 生成后立刻检查

```bash
git diff --stat
```

**应该只有这些文件变了：**
```
Core/Inc/usart.h        (新增或修改)
Core/Src/usart.c        (新增或修改)
Core/Src/main.c         (只有 MX_USART1_UART_Init 的调用)
gateway.ioc
```

🔴 **如果 `Core/Src/freertos.c` 或 `Core/Src/main.c` 里你自己的函数消失了 → CubeMX 吞了你的代码。**
立刻 `git checkout -- <文件>` 恢复，并告诉我，别自己硬撸。

### 做完你会看到

- `Core/Src/usart.c` 里有 `MX_USART1_UART_Init()`，波特率写着 `115200`
- `git diff` 没有吞掉任何 `USER CODE` 块里的内容

---

## 5. 写发送函数（**这次你自己写**）

### 骨架（只给函数签名和职责，函数体你自己填）

在 `Core/Src/main.c` 或自己新建的 `Core/Src/esp8266.c` 里，加：

```c
/* 你需要自己实现的三个函数，一个都别抄 */

/* 发一条 AT 指令，并等期望的回应字符串出现 */
/* 返回：1 = 等到期望回应；0 = 超时 */
uint8_t at_send_cmd(const char *cmd, const char *expect, uint32_t timeout_ms);

/* 收一个字节，超时返回 -1。用 HAL_UART_Receive 轮询即可 */
int at_getchar(uint32_t timeout_ms);

/* 发完指令后把收到的内容都打印出来，方便你肉眼调试 */
void at_dump_rx(uint32_t timeout_ms);
```

### 你必须自己搞定的三件事

1. **发送时每条指令后面要补 `\r\n`**。ESP8266 的 AT 指令要求以 `\r\n` 结尾。
   - 写法提示：`HAL_UART_Transmit(&huart1, (uint8_t*)cmd, strlen(cmd), 100);`
     然后再单独发 `"\r\n"`。
2. **接收是"等字符串"不是"等长度"**。回应长度不固定，要逐字节收、拼进缓冲区、
   每收一个就检查有没有出现期望串。
   - 别用 `strcmp` 死等。
   - 可以用一个循环帧缓冲区（ring buffer），也可以简单点：一边收一边追加到 `char buf[128]`。
3. **超时要处理**。`AT+CWJAP` 要等 10 秒以上，别的指令 1 秒就够。

> 📌 这三条是 M13 的全部难点。**卡住了再来问我，别让我直接给代码。**

---

## 6. 接线（断电操作！）

### 接线表

| STM32 | 方向 | ESP8266 |
|---|---|---|
| **PB6** (USART1_TX) | → | **RX** |
| **PB7** (USART1_RX) | ← | **TX** |
| GND | — | **GND** |
| **3.3V** | — | **VCC** |

### 五条红线

1. 🔴 **先断电再接线。** 接完检查一遍再上电。
2. 🔴 **TX/RX 必须交叉。** PB6→模块 RX，PB7←模块 TX。接反了就是一片安静。
3. 🔴 **ESP8266 是 3.3V。** 接 5V 会烧。它的 TX 输出 3.3V，F411 的 PB7 能直接收，
   **不需要电平转换**。
4. 🔴 **USB-C 全程不能插线。** PA11/PA12 同时是 USB D-/D+，和 USART6 调试口冲突。
5. 🔴 **别碰 A9/A10。** 那两根接着 DAP-Link。

### 做完你会看到

通电后，调试串口（USART6，115200）能打印 `hello N` —— **和 M12 一样**。

> 🔴 **如果 `hello` 都没了 → 只查物理层**（DAP-Link 接好没、接线、供电），别看代码。
> 这是 M0/M1 各踩一次的教训。

---

## 7. 打通 USART1（**先只发 `AT`，不连 WiFi**）

### 动作

在 `TaskHeartbeat` 或新建一个临时任务里，加：

```c
/* 每次上电后先发一条 AT，验证链路 */
at_send_cmd("AT", "OK", 1000);
```

**就这么多。先别写 WiFi 那部分。**

### 做完你会看到

调试串口（USART6）打印出 `AT` 的回应，里面有 `OK`。

> ⚠️ **这一步最容易踩的坑**：STM32 的 TX 发出去，ESP8266 回了，但你收不到。
> 那说明 PB7 没接好，或者接收函数的超时太短。

### 卡住时

| 现象 | 原因 | 对策 |
|---|---|---|
| 完全没回应 | TX/RX 接反 | 交换 PB6/PB7 的线 |
| 没回应 | 共地没接 | GND 一定要连 |
| 没回应 | ESP8266 供电不足 | 换独立电源 |
| 收到 `busy p...` | 模块还在启动 | 上电后 `osDelay(2000)` 再发 |
| 收到乱码 | 波特率不匹配 | CubeMX 里改成 ESP8266 的真实波特率 |
| 调试口 `hello` 也消失 | 物理层 | 查 DAP-Link 和供电 |

---

## 8. 连 WiFi

### 动作

按顺序自己写：

```c
at_send_cmd("AT+CWMODE=1",                        "OK",          2000);
at_send_cmd("AT+CWJAP=\"SSID\",\"PASSWORD\"",     "OK",         15000);  /* 超时要长 */
at_send_cmd("AT+CIFSR",                           "STAIP",       3000);
```

> ⚠️ **注意引号转义**：C 字符串里要写 `\"`。
> 更省事的做法是把 SSID/密码放到 `#define` 里，别在函数调用里拼。

### 做完你会看到

调试串口打印出：

```
+CIFSR:STAIP,"192.168.x.x"
OK
```

**那个 IP 和步骤 2 串口助手看到的一致。**

---

## 9. 断电重启自动重连（这是真正的验收）

### 动作

1. 拔掉 STM32 电源，等 3 秒。
2. 插回。
3. 什么都不按，等 15 秒。

### 做完你会看到

- 上电后自动走完 `AT+CWMODE=1` → `AT+CWJAP` → 打印出**同一个 IP**
- 中途不需要你在串口里敲任何东西
- `hello` 计数从 0 开始（证明是真重启了，不是假下载）

> 📌 "`hello` 从 0 开始" 是判断"到底有没有重新下载"最快的判据，M0 的教训。

---

## 10. 这一卡的验收清单

全部打勾才算 M13 完成：

- [ ] ESP8266 单独接 CH340，发 `AT` 回 `OK`
- [ ] 串口助手里 `AT+CWJAP` + `AT+CIFSR` 拿到 `192.168.x.x`
- [ ] CubeMX 里 USART1 配在 **PB6/PB7**，波特率 115200
- [ ] GENERATE 后 `git diff --stat` 确认没吞代码
- [ ] STM32 发 `AT` 能收到 `OK`（USART1 链路通）
- [ ] STM32 自己走完 `CWMODE`+`CWJAP`+`CIFSR`，打印出 IP
- [ ] **断电重启 15 秒内自动拿到同一个 IP**
- [ ] Modbus 轮询仍在跑（4 从机 4.24 秒一轮没退化）
- [ ] CPU 占用、栈水位没爆（`vTaskGetRunTimeStats` + `uxTaskGetStackHighWaterMark`）
- [ ] `docs/M0-notes.md` 自己写 M13 记录
- [ ] `docs/interview-qa.md` 补对应 QA
- [ ] `git commit` + `git status` 干净

---

## 11. 已知风险（这一卡专属）

| 风险 | 说明 | 缓解 |
|---|---|---|
| **DAP-Link 占着 A9/A10** | 用 PA9/PA10 就得拔探针 | 坚持用 PB6/PB7 |
| **ESP8266 供电不足** | USB-TTL 的 3.3V 不够 300mA 峰值 | 独立 3.3V 电源；共地 |
| **5GHz 路由器** | ESP8266 只支持 2.4G | 路由器开 2.4G，或手机热点开 2.4G |
| **AT 指令要 `\r\n`** | 少了就不回 | 发送函数里补上 |
| **`AT+CWJAP` 超时长** | 连 WiFi 要 10 秒以上 | 这条指令超时给 15 秒 |
| **CubeMX 吞代码** | 已发生 3 次 | GENERATE 前 commit，生成后 `git diff --stat` |
| **同时上太多新东西** | 中断/DMA/AT 混一起调不出来 | M13 只用轮询，DMA 留到 M14 |
| **调试口被抢** | USB-C 插线会和 USART6 冲突 | USB-C 全程不插 |
| **COM 号漂移** | COM5/COM6 拔插互换 | 每次现场确认 |

---

## 12. 这一卡不要做的事

- ❌ **别抄完整代码。** 三个函数的函数体你自己写。
- ❌ **别一次把 WiFi 和 MQTT 都上。** M13 只到"拿到 IP"为止。
- ❌ **别在 USART1 上开中断或 DMA。** 轮询够用，先把 AT 流程跑通。
- ❌ **别改 USART2/USART6 的任何配置。** Modbus 和调试口必须保住。
- ❌ **别让我替你写 notes 和 QA。** 我只核对。

---

## 附：下一步预告

M13 完成后是 **M14（MQTT 接入）**，届时才需要：
- Broker 地址（局域网 `mosquitto` 或公共 broker）
- MQTTX 客户端
- 把 Modbus 采到的数据转 JSON 发上去（要用到 cJSON，注意 Flash 和栈）

**现在别想 M14。把 M13 的 `AT` 打通再说。**
