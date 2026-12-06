# Modbus RTU ↔ MQTT 网关

**STM32F411 + FreeRTOS 实现的 Modbus RTU 到 MQTT 协议转换网关。**
**轮询 4 个 Modbus 从机，把数据封装成 JSON 发到 MQTT broker，支持断网缓存、掉电续传和离线补传。**

---

## 架构

```
4 个从机 --RS485/9600--> STM32F411 --WiFi/AT--> ESP8266 --TCP--> Mosquitto

STM32F411 --USART6/115200--> 串口调试日志
```

![架构图](docs/arch.png)

---

## 功能

| 功能 | 说明 |
| --- | --- |
| **Modbus RTU 主站** | 轮询 4 个从机，功能码 0x03，DMA + IDLE 中断收帧，t3.5 定界 |
| **MQTT 3.1.1 客户端** | 手写报文（CONNECT/PUBLISH/PINGREQ/DISCONNECT），走 ESP8266 AT 的 TCP 透传 |
| **断网缓存** | 200 条环形队列，断网时只采集不入 MQTT，重连后按顺序补传 |
| **掉电续传** | Flash Sector 3 存最后成功发送的 seq，重启后从 `last+1` 继续 |
| **遗嘱消息** | CONNECT 带 Will 字段，断电 90 秒后 broker 代发 `{"online":false}` |
| **丢包/延迟测量** | 每条数据带 `seq` 和 `ts`，PC 脚本统计端到端延迟、P95、丢包率 |

---

## 硬件

| 元件 | 型号 | 用途 |
| --- | --- | --- |
| MCU | STM32F411CEU6（Black Pill） | 主控 |
| WiFi 模块 | ESP8266 NodeMCU（ESP-12F） | AT 固件，TCP 透传 |
| USB-TTL | CH340 | PC 模拟 Modbus 从机 |
| 调试器 | DAP-Link | 烧录 + 调试 |

### 接线

| STM32 引脚 | 接到 | 用途 |
| --- | --- | --- |
| **PA2 / PA3** | **USB-TTL（RS485 或直连）** | **USART2，Modbus RTU，9600 8N1** |
| **PB6 / PB7** | **NodeMCU TX / RX** | **USART1，AT 指令，115200** |
| **PA11 / PA12** | **USB** | **USART6，调试打印，115200** |
| **PB0** | **NodeMCU RST** | **GPIO 硬复位（可选）** |
| **PA13 / PA14** | **DAP-Link** | **SWD** |

> **⚠️ 电源：NodeMCU 用 5V/1A 墙插充电器，不要用充电宝（小电流会自动断电）。**

---

## 软件架构

```
TaskPoll (26)  --frameQueue-->  TaskProcess (35)  --gw_cache-->  TaskWifi (16)
  采样 Modbus                      异常过滤/入队                    发送 + 重连
```

**关键设计：**

- **`frameQueue`（CMSIS-RTOS 消息队列）**：TaskPoll 和 TaskProcess 解耦，单生产者单消费者，无锁。
- **`gw_cache`（200 条环形队列）**：TaskProcess 和 TaskWifi 解耦，SPSC 无锁，`tail` 只在发送成功时前进。
- **`flash_seq`（Flash Sector 3）**：追加写 4096 个槽位，满了才擦除。

---

## 三个设计决策

### 1. 为什么用 t3.5 而不是 IDLE？

**对比：**

| 维度 | IDLE | t3.5 |
| --- | --- | --- |
| 判定门槛 | 1 字符（严格） | 3.5 字符（宽松） |
| 符合 Modbus 规范 | ❌ | ✅ |
| 抗抖动 | 差 | 好 |
| 资源 | 0 | 一个定时器 |
| 精度依赖 | 硬件（与波特率绑定） | 定时器精度 |

> **9600 下 t3.5 = 4ms；115200 下 t3.5 = 0.334ms，1ms 定时器取 1。**

### 2. 为什么用队列不用互斥锁？

**单生产者单消费者（SPSC）模型下，`head` 只有生产者写，`tail` 只有消费者写，各自只有一个写者，不需要锁。**

**唯一例外是环满时生产者推 `tail`（丢最老），这里用 `taskENTER_CRITICAL()` 保护。**

### 3. 为什么 Flash 每条写一次而不是每 10 条？

**每 10 条写一次，断电最多重发 9 条，不满足“不重发”的验收。**

**代价是 Flash 寿命从 12 年降到 1.3 年（4096 槽位 / 1 条每秒 = 68 分钟擦一次）。**

**实际产品应该用 FRAM 或外置 EEPROM。**

---

## 测量数据

**测试环境：手机热点 + 云服务器 Mosquitto 2.0.22，QoS 0。**

| 指标 | 数值 |
| --- | --- |
| **端到端延迟（平均）** | **96.6 ms** |
| **端到端延迟（中位数）** | **59.4 ms** |
| **端到端延迟（P95）** | **173.1 ms** |
| **30 分钟丢包率** | **0.00%** |
| **断网 60s 补传成功率** | **100%** |
| **从机掉线处理** | **返回异常码 0x04，其他从机不受影响** |

**测量方法：** STM32 每条数据带 `ts`（采集时刻的 `HAL_GetTick()`），PC 脚本用 min-offset 滤波计算延迟。详见 [`docs/measurements.md`](docs/measurements.md)。

---

## 如何编译

1. **安装 Keil MDK 5** 和 **STM32F4xx_DFP**
2. **打开 `MDK-ARM/gateway.uvprojx`**
3. **编译（F7）**，烧录（F8，用 DAP-Link）
4. **串口助手打开 USART6 对应的 COM 口，115200 8N1**

> **⚠️ `Core/Inc/wifi_config.h` 需要自己创建（从 `wifi_config.h.example` 复制），填入 WiFi SSID 和密码。**

---

## 如何跑 PC 端模拟从机

```bash
pip install pymodbus

# 4 个从机
python tools/slave.py COM6

# 模拟从机 3 掉线
python tools/slave.py COM6 --down 3
```

> **⚠️ `COM6` 换成你的 USB-TTL 端口。**

---

## 如何测延迟

```bash
pip install paho-mqtt

# 30 分钟测量
python tools/mqtt_latency.py --duration 1800 --out result.csv
```

**输出：平均/中位数/P95/最大延迟、丢包率、三时钟对照。**

---

## 目录结构

```
Core/                      CubeMX 生成 + 业务代码
  Src/
    modbus.c               帧构造、CRC、状态机
    freertos.c             任务和队列调度
    mqtt.c                 MQTT 报文手拼
    esp8266.c              AT 指令封装 + 环形缓冲
    gw_cache.c             200 条环形缓存
    flash_seq.c            Flash 序号持久化
tools/
  slave.py                 PC 端 Modbus 从机模拟器
  mqtt_latency.py          端到端延迟测量
docs/
  M0-notes.md              分阶段开发记录（含踩坑复盘）
  measurements.md          测量数据
  design.md                设计决策
```

---

## 已知限制

| 限制 | 说明 |
| --- | --- |
| **QoS 0** | 无重传，靠 `seq` 去重 |
| **Flash 寿命 1.3 年** | 每条写一次，产品级应换 FRAM |
| **无 PINGREQ** | 数据停发 90 秒会被 broker 踢 |
| **ESP8266 AT 固件不稳定** | 偶发 socket 卡死，靠 GPIO 硬复位恢复 |
| **MQTT broker 硬编码** | `freertos.c` 里写死 IP，换服务器要改代码 |

---

## 开发记录

**完整的开发过程、踩过的坑、测量数据都在 [`docs/M0-notes.md`](docs/M0-notes.md)，按里程碑分节。**
