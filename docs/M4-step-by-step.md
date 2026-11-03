# M4 操作单：状态机 + 超时重传

> **目标**：拔掉 USB-TTL，USART6 打印 `TIMEOUT, retry 1/2/3` 和 `SLAVE 1 ERROR`；插回去自动恢复，**全程不按复位**。
> **前提**：M3 通过（`RX: 01 03 02 00 0B F9 83`）。
>
> ⚠️ **这一张卡是改主循环结构，不是加函数**。想不清楚会写出"永远跳不出某个状态"的代码。

---

## 为什么必须做这一步

**你 M3 实测过**：关掉 `slave.py` 后，`hello` 从 0.5 秒变成约 0.66 秒。原因：

```c
mb_recv(rx_buf, 7, 200U);     // 阻塞 200ms，主循环停在这里
```

**这 200ms 里 LED 不闪、hello 不打、没有任何事发生。**

**M4 要把它变成**：

```c
if (状态==MB_WAIT && 已等 200ms) { 处理超时; }
// 不等，立刻返回，下一圈再来查
```

**"不等"是 M4 的全部目标。**

---

## Step 1 · 定义状态枚举和上下文结构体

### `USER CODE BEGIN PTD`（Private Typedef）

```c
typedef enum {
    MB_IDLE = 0,
    MB_TX,
    MB_WAIT,
    MB_DONE,
    MB_ERROR
} mb_state_t;
```

**为什么枚举从 0 开始、显式写值**：`MB_IDLE = 0` 是复位后的默认值，**`static` 变量初始化就是 0，天然进入 `MB_IDLE`**。

### `USER CODE BEGIN PV`（Private Variables）

**这里你自己定义 `mb_ctx_t` 结构体。** 提示：

```c
typedef struct {
    mb_state_t state;        // 当前状态
    uint8_t    slave_addr;   // 目标从机
    uint8_t    retry;        // 已重试次数
    uint32_t   wait_start;   // 进入 MB_WAIT 的时刻
} mb_ctx_t;
```

**你需要自己补充：** `reg`、`cnt` 要不要也放进去？

**思考**：M4 阶段 `reg`/`cnt` 是硬编码的（读寄存器 0、读 1 个），M6 才需要动态。**放不放都行，但你要说得出理由。**

然后定义实例：

```c
static mb_ctx_t mb;
```

### ⚠️ `last_send` 和 `last_print` 的关系

**`last_send` 保留为独立全局变量**，不进结构体。理由：

- 它管的是"**多久发起一轮**"，是**调度**职责
- `wait_start` 管的是"**这一轮等多久了**"，是**会话**职责

**两者职责不同，就像"闹钟"和"秒表的区别"。**

---

## Step 2 · 状态机函数（核心）

### `USER CODE BEGIN 0` 里加：

```c
void mb_poll(void)
{
    switch (mb.state)
    {
    case MB_IDLE:
        // 你的任务：
        //   1. 判断 (HAL_GetTick() - last_send) >= 1000U
        //   2. 成立则：重置重试计数、build_read_req、mb.state = MB_TX
        break;

    case MB_TX:
        // 你的任务：
        //   1. 调 mb_send(tx_buf, sizeof(tx_buf))
        //   2. 成功 → wait_start = HAL_GetTick(); mb.state = MB_WAIT;
        //   3. 失败 → 重试逻辑（见下面的统一处理）
        break;

    case MB_WAIT:
        // 你的任务：
        //   1. 非阻塞检查：mb_recv 能不能立刻收到？
        //      （M4 阶段允许用 0 超时或很短的超时，见 Step 3 的说明）
        //   2. 收到 → mb.state = MB_DONE
        //   3. 超时（HAL_GetTick() - wait_start >= 200） → 重试或错误
        break;

    case MB_DONE:
        // 你的任务：
        //   1. printf 打印 rx_buf[0..6]
        //   2. last_send = HAL_GetTick();
        //   3. mb.state = MB_IDLE;
        break;

    case MB_ERROR:
        // 你的任务：
        //   1. printf("SLAVE %u ERROR\r\n", mb.slave_addr)
        //   2. last_send = HAL_GetTick();
        //   3. mb.state = MB_IDLE;
        break;

    default:
        mb.state = MB_IDLE;      // 防御：未知状态回 IDLE
        break;
    }
}
```

### 重试逻辑要统一（**别在三个地方各写一遍**）

**`MB_TX` 失败和 `MB_WAIT` 超时，都走同一条路：**

```c
// 伪代码，自己实现成函数或内联
mb.retry++;
if (mb.retry >= 3) {
    mb.state = MB_ERROR;
} else {
    mb.state = MB_TX;        // 回去重发
}
```

**⚠️ 注意 `>= 3` 而不是 `> 3`**：重试 3 次都失败就报错，不要试第 4 次。

---

## Step 3 · `mb_recv` 必须改成非阻塞

**这是 M4 的关键一步。**

### 现在的 `mb_recv`

```c
HAL_StatusTypeDef mb_recv(uint8_t *buf, uint16_t len, uint32_t timeout)
{
    return HAL_UART_Receive(&huart2, buf, len, timeout);   // 阻塞 timeout 毫秒
}
```

### M4 的第一次改造：**超时传 0**

```c
mb_recv(rx_buf, 7, 0);     // 不等，立刻返回
```

**但 `HAL_UART_Receive` 超时传 0 的行为要注意**：看 HAL 源码第 3221 行：

```c
if (((HAL_GetTick() - Tickstart) > Timeout) || (Timeout == 0U))
    return HAL_TIMEOUT;
```

**`Timeout == 0` 会直接返回 `HAL_TIMEOUT`，连一个字节都不收。** **所以传 0 不可行。**

### 正确的 M4 方案：**收 0 个字节，只查"有没有数据"**

**用 `HAL_UART_GetState()` 或者 `__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE)` 判断接收寄存器有没有数据。**

**但更简单的做法**（M4 阶段够用）：

```c
// 你的任务：写一个"检查是否收到数据"的非阻塞函数
// 提示：读 UART_FLAG_RXNE 标志
```

**⚠️ 这里我不给答案，因为 M10 用 DMA+IDLE 会完全替换掉它。** 你现在实现一个能用的就行，重点是**把"等待 200ms"从主循环里拿掉**。

### 简化方案（如果你不想碰寄存器）

**`HAL_UART_Receive_IT` + 回调** —— 但这是 M10 的内容。

**M4 建议**：用 `__HAL_UART_GET_FLAG` 判断 `RXNE`，收到就 `HAL_UART_Receive(&huart2, &byte, 1, 10)` 读一个字节（10ms 超时，实际立刻返回）。**逐字节拼进 `rx_buf`。**

**这样状态机就是：**

```
MB_WAIT 里：检查 RXNE → 有数据就收 1 字节 → 计数 → 凑满 7 字节就 MB_DONE
           检查超时 → 200ms 到了就重试
每次只收 1 字节，几乎不耗时，主循环继续转
```

---

## Step 4 · 主循环改成调用状态机

**把 M3 那一大坨 `mb_send`/`mb_recv` 全删掉**，换成一行：

```c
/* USER CODE BEGIN 3 */
if ((HAL_GetTick() - last_print) >= 500U) {
    printf("hello %lu\r\n", (unsigned long)i++);
    last_print = HAL_GetTick();
}

mb_poll();                        // ← 状态机在这里被反复调用

if ((HAL_GetTick() - last_led) >= 500U) {
    HAL_GPIO_TogglePin(GPIOC, LED_Pin);
    last_led = HAL_GetTick();
}
/* USER CODE END 3 */
```

**关键**：`mb_poll()` **必须可以在任意时刻被调用任意多次**。它每次只推进状态机一小步，**不允许阻塞**。

---

## 验收（四条，缺一条不算过）

### ① 正常时：请求/响应成对出现

```
hello 5
RX: 01 03 02 00 0B F9 83
hello 6
RX: 01 03 02 00 0B F9 83
```

### ② 拔线时：每 200ms 打印一次，3 次后报错

**拔 USB-TTL #2**（COM6 那块），看：

```
TIMEOUT, retry 1
TIMEOUT, retry 2
TIMEOUT, retry 3
SLAVE 1 ERROR
```

**判据**：三条 `retry` 之间应该各隔 **200ms**，不是 1 秒。

### ③ 插回线：自动恢复

**插回 USB-TTL #2**，**不按复位**，看：

```
hello N
RX: 01 03 02 00 0B F9 83       ← 自动恢复
```

### ④ ⭐ **全程不死机，心跳 LED 一直闪**

**这是 M4 最重要的一条。**

**拔线期间**：`hello` 还是 0.5 秒一行，**LED 还是 1Hz**。
**对比 M3**：你实测关掉从机后 `hello` 变成 0.66 秒。

**M4 后应该是 0.5 秒不变。**

**如果拔线后 `hello` 变慢了，说明状态机里还有阻塞。**

---

## 卡住对照表

| 现象 | 可能原因 | 怎么查 |
|---|---|---|
| 一直 `TIMEOUT` 但线是好的 | 把"发送完成"当成了"收到响应" | `MB_TX` 成功后**必须**转 `MB_WAIT`，不是 `MB_DONE` |
| 重试不生效，第一次就 `ERROR` | `retry` 没在 `MB_IDLE` 里清零 | 上次攒的 3 次还没清 |
| 一直 `TIMEOUT` 刷屏 | `retry` 没递增 | 检查 `mb.retry++` 在不在 |
| 插回线不恢复 | `MAX` 状态后没回 `MB_IDLE` | `MB_ERROR` 里必须有 `mb.state = MB_IDLE` |
| `hello` 还是变慢 | 状态机里还有阻塞 | `mb_poll` 里不许有 `HAL_Delay` 或长超时的 `HAL_UART_Receive` |
| LED 不闪 | 主循环卡住了 | 同上 |
| 一直 `RX` 刷屏不发请求 | `last_send` 没更新 | `MB_DONE`/`MB_ERROR` 里要更新 |
| 第一次上电就 `ERROR` | `mb.retry` 初值不是 0 | `static` 变量默认 0，检查有没有被别处改 |

---

## 面试素材（做完后写进 interview-qa.md）

> **Q：M3 能工作，为什么还要 M4？**
>
> M3 用阻塞接收，关掉从机后实测 `hello` 从 0.5 秒变成约 0.66 秒——**每轮多等 200ms 超时，整个系统被拖慢**。更严重的是，如果从机永远不回，主循环就永远在等超时，**其他任务全部饿死**。
>
> M4 把"等待"从主循环里拿掉：状态机每次只推进一小步，**"超时"变成一个可以被反复检查的条件，而不是"卡在那里等的动作"**。改完之后拔线期间 `hello` 依然是 0.5 秒。
>
> 这是**轮询式状态机**的核心思想：**不要"等"，只要"查"。**

> **Q：状态机的重试计数器为什么要在进入新一轮时清零？**
>
> 因为重试次数是"**本轮**失败的次数"，不是"历史累计失败次数"。如果不清零，上次失败攒了 3 次，这次一进来就满额，**一次都不重试直接报错**——整条重试路径变成死代码。
>
> 这是 M4 手册"卡住时"的第一条：**重试不生效 → 重试计数器没在进入 MB_TX 时清零**。

> **Q：`wait_start` 为什么不能复用 `last_send`？**
>
> 两者职责不同：`last_send` 管"**多久发起一轮**"，`wait_start` 管"**这一轮等多久了**"。
> 如果合并，进入 `MB_WAIT` 时会把 `last_send` 覆盖成"现在"，而重试时会覆盖多次，最后"距离上次发起"变成了"距离最后一次重试"，**发送周期被重试拖长**。
>
> **一个变量只承担一个语义**，这是状态机代码可维护性的第一原则。

> **Q：为什么用结构体而不是散装全局变量？**
>
> 结构体让"一个从机的完整通信状态"成为一个单元。M8 要轮询 4 个从机，结构体数组天然支持；散装全局变量就要 `state[4]`、`retry[4]`、`wait_start[4]`……靠下标相同来隐式关联，很容易写错。
> 内存上结构体因为对齐填充会略大（几个字节），**但相对 128KB RAM 可忽略**。
