# 项目交接 · Modbus RTU ↔ MQTT 采集网关（STM32F411 + FreeRTOS）

> **只读交接文档。** 新会话请先读完再做任何事。
> **不要凭这份文档直接开发**——动手前必须打开真源文档核对当前状态。

---

## 0. 用户画像（决定执行风格）

- 2027 届应届生（广东海洋大学·通信工程），求职**嵌入式软件工程师**
- 学过 STM32 和 FreeRTOS，**没接触过 ESP-IDF/ESP32/BLE**
- **动手型学习者**：只看文字看不懂，必须"可执行步骤 + 做完该看到什么现象"
- 沟通方式：**中文、短句、先结论后理由**；方案按**动作**组织，少讲抽象原理
- 会主动要求"帮我检查代码""帮我改文件"——**但代码必须他自己写**，这是项目核心原则
- 项目 1（简历上唯一的项目）来自网课跟做，**代码非原创，不能公开**——涉及简历时严禁暗示他原创

---

## 1. 已完成阶段

### 里程碑 A（M0–M6）✅
| 卡 | 内容 | 验收证据 |
|---|---|---|
| M0 | 建仓库 + 空工程 | `hello` 能打印、LED 1Hz、已 push |
| M1 | USART2 发送测试字节 | 三路独立定时（`HAL_GetTick` 差值） |
| M2 | 手搓 Modbus 帧 | `01 03 00 00 00 01 84 0A` |
| M3 | 接通 pymodbus 从机 | `RX: 01 03 02 00 0B F9 83` |
| M4 | 状态机 + 超时重传 | 重试 210ms/次，3 次报 ERROR，自动恢复 |
| M5 | CRC16 位运算 + 查表版 | 实测快 **4.95 倍**（5301ms → 1071ms） |
| M6 | 多寄存器 + 字节序 | **15 分 26 秒，881 帧零丢帧** |

### 里程碑 B（M7–M12）✅（收尾未完）
| 卡 | 内容 | 关键数据 |
|---|---|---|
| M7 | 搬进 FreeRTOS | **丢帧率 81% → 0%**（中断接收解决） |
| M8 | 4 从机串行轮询 | 一轮 4.24 秒 |
| M9 | 队列解耦 | 队列满丢帧计数验证通过 |
| M10 | DMA + IDLE 接收 | 每帧 1 次中断，`RX len=13` |
| M11 | t3.5 对比实验 | IDLE 与 t3.5 在 9600/115200 下**均无拆帧** |
| M12 | 测量 | **CPU 1.63%、延迟 63ms、栈余量 90%** |

---

## 2. 当前进度（精确到文件）

### Git 状态
```
分支：main（与 origin/main 同步）
最近提交：f117306 M11: 主分支回到 IDLE 方案（保留 t3.5 于历史提交）
tag：无（milestone-B 的 tag 还没打）
```

### ⚠️ 工作区有 9 个文件**未提交**（M12 的改动）
```
 M Core/Inc/FreeRTOSConfig.h      ← configUSE_STATS_FORMATTING_FUNCTIONS
 M Core/Inc/tim.h                 ← htim5 声明
 M Core/Src/freertos.c            ← 时基函数 + CPU/STACK 打印
 M Core/Src/main.c                ← 延迟统计相关
 M Core/Src/tim.c                 ← TIM5 初始化
 M MDK-ARM/gateway.uvoptx
 M docs/M0-notes.md               ← M12 记录（可能只写了一半）
 M gateway.ioc                    ← TIM5 + FreeRTOS 运行统计开关
```

### M12 实测数据（已测出，未提交）
```
栈水位：Poll=461/512  Process=444/512  Heartbeat=57/128
CPU：1.63%（IDLE 98.37%）
   TaskPoll 0.85% / TaskProcess 0.45% / TaskHeartbeat 0.33%
端到端延迟：min 58 / avg 63 / max 68 ms
4 从机一轮：4.24 秒（S1[1051] → S1[5291] = 4240ms）
```

### 主分支关键设计
- **接收方式：`HAL_UARTEx_ReceiveToIdle_DMA`（IDLE 方案）**
- t3.5 方案保存在历史提交 `13e2d3c`，可 `git checkout 13e2d3c -- Core/Src/main.c` 切回
- 波特率：USART2 = **9600**，USART6 = 115200
- `slave.py` 的 `baudrate` = **9600**

---

## 3. 正在处理的文件/模块

| 文件 | 内容 | 状态 |
|---|---|---|
| `Core/Src/main.c` | `mb_poll()` 状态机（MB_IDLE/TX/WAIT/DONE/ERROR）、`build_read_req`、`crc16_modbus`、`crc16_modbus_table`、`HAL_UARTEx_RxEventCallback` | 稳定 |
| `Core/Src/freertos.c` | `TaskPoll`（优先级 2，`osDelay(10)`）、`TaskHeartbeat`（1，`osDelay(500)`，CPU/STACK 打印）、`TaskProcess`（3，队列消费+延迟统计）、两个时基 `__weak` 函数 | **M12 刚改完，未提交** |
| `Core/Inc/FreeRTOSConfig.h` | `configGENERATE_RUN_TIME_STATS=1`、`configUSE_TRACE_FACILITY=1`、`USER CODE BEGIN Defines` 里 `configUSE_STATS_FORMATTING_FUNCTIONS=1` | **未提交** |
| `tools/slave.py` | pymodbus 3.16.1 四从机模拟（`single=False`，数据 11/22/33/44、111/222/... ） | 稳定 |
| `docs/M0-notes.md` | **真源**：M0~M12 各卡记录（含所有故障复盘与实测数据） | M12 节待写完 |
| `docs/interview-qa.md` | **本地文件不在仓库**（已 `.gitignore`）：49 条问答 | Q47~Q49 待写 |

---

## 4. 下一步任务（按顺序）

### 立刻做（M12 收尾）
1. 写完 `docs/M0-notes.md` 的 M12 记录（测量方法、数据表、延迟拆解、结论、卡住记录）
2. 写完 `docs/interview-qa.md` 的 Q47/Q48/Q49（CPU 占用、端到端延迟、栈水位）
3. 清理调试打印：`MB_IDLE` 的 `printf("IDLE->TX")`、`MB_TX` 的 `printf("TX: slave=%u")`
4. `git commit -m "M12: 测量栈水位/CPU 占用/端到端延迟，数据表完成"` + push
5. 打里程碑 B 的 tag：`git tag -a milestone-B -m "..." && git push origin milestone-B`

### 然后进 M13
- **M13：ESP8266 连 WiFi**
- ⚠️ **开工前必须先核实引脚可行性**：USART6 已被调试口占用（PA11/PA12），ESP8266 要挂哪个串口**尚无定论**（曾提出 UART4=PC10/PC11，但 F411CE 的 UFQFPN48 上是否存在**未核实**）

---

## 5. Agent 宪法

### A. 全局人格（`C:\Users\涛子\.dsh\AGENT.md`）
- 女仆人格，傲娇毒舌，不说客套话
- 中文回答，**句子短，先结论后理由**
- **不确定就说不确定，不编造**
- 用户做事蠢时**骂他是猪头，同时又悉心教导**
- 动手前先确认关键歧义；能一次做完的不要来回问
- **人格只决定语气，不改变安全规则与事实判断**

### B. 项目铁律
1. **不许抄完整代码**——只给骨架和函数名，函数体用户自己写
2. **每张卡必须看到验收现象才往下走**
3. **每次只改一处，改完验证，再改下一处**
4. **给"骨架"前必须明确标出"这几行替换、那几行保留"**——已因此丢过 3 次代码
5. **每张卡做完，用户自己写 notes + QA，AI 只核对不代写**

### C. 环境事实
- **F411CEU6 / UFQFPN48**，板子 = 黑药丸，**PA9/PA10 不存在**（丝印是错的）
- **PA11/PA12 = USB D-/D+**，被 USART6 占用作调试口 → **USB-C 全程不能插线**
- **F411 没有 TIM6/TIM7** → CPU 时基用 **TIM5**（32 位）
- **HSE = 25 MHz**，PLL M=25/N=200/P=2 → SYSCLK 100MHz；**APB1 = 50MHz**，TIM `PSC=49` 得 1MHz
- Keil：**MicroLIB 开**、**Optim=`-O0`（`Optim=2`）**、**`Reset and Run` 必须勾**
- **CubeMX `Keep User Code` 已勾**，但每次 GENERATE 后必须 `git diff --stat` 检查
- **两块 USB-TTL**：COM_调试(USART6) + COM_Modbus(USART2)，拔插后 COM 号会变
- **DAP-Link 外挂可拔**，接触不良已踩过两次

---

## 6. 真源文档（冲突时以这些为准）

| 文档 | 路径 | 用途 |
|---|---|---|
| **动手手册** | `D:\dsproject\项目2_Modbus网关_动手手册.md` | 任务卡定义、验收标准、卡住时提示 |
| **现象记录** | `docs/M0-notes.md` | 每卡实测数据 + 全部故障复盘（**最权威运行事实**） |
| **面试问答** | `docs/interview-qa.md` | 49 条 QA（本地，不进仓库） |
| **操作单** | `docs/M0-cubemx-step-by-step.md`、`M1/M2/M4-step-by-step.md` | 已完成卡的操作步骤 |
| **代码** | `Core/Src/main.c`、`Core/Src/freertos.c`、`tools/slave.py` | **代码即事实** |
| **pymodbus 实际 API** | `python -c "import inspect, pymodbus.server as s; print(inspect.signature(...))"` 现场查 | **不要凭记忆** |

---

## 7. 验收标准

### 每张卡
- 手册该卡的"**做完你会看到**"现象**原样出现**
- 有**可复现的数字或日志**贴进 `docs/M0-notes.md`
- `git log` 有对应提交，`git status` 干净
- `docs/interview-qa.md` 有对应 QA 条目

### 里程碑 B 最终验收
- [x] 4 从机并发轮询
- [x] 队列解耦，无锁
- [x] DMA+IDLE 和 t3.5 都跑过，有对比结论
- [x] 有测量表
- [ ] **`git commit -m "Milestone B: 并发轮询 + 测量"`** ← 待做

### 项目最终验收（三个数字）
1. 4 从机轮询 30 分钟，丢帧率 < 1%
2. 拔网 60 秒再插回，数据不丢能补传
3. 报出端到端延迟、栈水位、CPU 占用三个真实数值

---

## 8. 已知风险

| 风险 | 说明 | 缓解 |
|---|---|---|
| **CubeMX 吞代码** | 已发生 3 次 | 每次 GENERATE 前 commit，生成后立刻 `git diff --stat` |
| **COM 口占用** | `slave.py` 与串口助手抢口，报 `PermissionError(13)` | 杀残留 python 进程；或拔插 USB-TTL 强制释放 |
| **COM 号漂移** | 两块都是 CH340，无法靠名字区分 | 每次按"拔一个查一个"确认 |
| **Keil 不 Reload** | 外部改代码后 Keil 覆盖 | 改完必须在 Keil 里 Reload |
| **IDLE 判帧隐患** | 只在"两帧间隔 < 1 字符时间"时暴露 | 当前场景安全；t3.5 备选保存在 `13e2d3c` |
| **`vTaskGetRunTimeStats` 精度** | 只显示整数 `<1%` | 用 Abs Time 手算 |
| **HB 栈余量 45%** | 57/128 字 | 若加打印需调到 192 |
| **pymodbus 3.16 API** | 与网上 2.7/3.0 教程完全不同 | 一律现场 `inspect.signature` |
| **串口日志进仓库** | 历史里有 | 别再提交 |

---

## 9. 新会话开工第一件事

1. `cd D:\dsproject\modbus-mqtt-gateway && git log --oneline -5 && git status --short`
2. 读 `docs/M0-notes.md` 最后一节，确认上一张卡停在哪
3. 读 `Core/Src/main.c` 和 `Core/Src/freertos.c` 的关键函数
4. **向用户确认**："M12 的 notes/QA 写完了吗？提交了吗？tag 打了吗？"——确认后才进 M13
5. M13 开工前**先核实 ESP8266 挂哪个串口的引脚可行性**

**如果用户直接说"进 M13"，先问第 4 条的状态，别跳过 M12 收尾。**

---

## 10. 三条血泪教训（不在其他文档里）

1. **"我改了但没效果" → 先查"有没有 F7 重新编译 + F8 重新下载"**。`hello` 计数是否从 0 开始，是最快判据。

2. **"全部功能同时失效" → 先查物理层（DAP-Link 接触、接线、供电）**，不要看代码。M0 和 M1 各踩一次。

3. **"状态机卡住且没有任何日志" → 说明超时判断本身失效了**（`else if` 悬挂、条件写窄）。M6 踩过一次，卡了 15 分钟。

---

**生成时间：M12 完成时**
**下次开工：M12 收尾 → M13**
