# M0 现象记录

> 用途一句话：**这张纸上写下的每一个现象，都是你在 M1/M2 出错时唯一能对照的"正常长什么样"。**
> 写完就 commit，别人（和面试官）能看到你 M0 是"验过"的，不是"跑过"的。

## 0. 已定死的硬件事实（核对过，不要再推翻）

| 事实 | 依据 |
|---|---|
| 芯片封装 **STM32F411CEUx / UFQFPN48** | CubeMX 引脚图 + 板子丝印 |
| **UFQFPN48 没有 PA9 / PA10**（CubeMX 里灰色是"封装没有"，不是"被占用"） | 数据手册引脚复用表 |
| 板上排针丝印有 A9/A10，但芯片上没这两个引脚 → **这两根排针大概率悬空，不用** | 原理图 Header2 vs UFQFPN48 引脚表 |
| **USART6 在 P4 封装上只有 PA11/PA12 一组**（PC6/PC7 在 P4 上不存在） | 数据手册 AF8 表 |
| **PA11/PA12 = USB D-/D+**，板上 USB-C 的 D-/D+ 经 10Ω 直连到这两个脚 | 黑药丸原理图（WeAct Black Pill V2.0） |
| 黑药丸 +5V 排针直连 USB 5V，无保护 → **USB 和外接电源不能同时接** | 同上 |
| DAP-Link **外挂式、可拔**，只占 SWD 四线，和所有 USART 零冲突 | 实物确认 |

**由此得出的本项目约束：**

1. **USB-C 全程不插线**（插了会和 USART6 抢 PA11/PA12，并且 5V 短路风险）
2. 调试口 = **USART6 @ PA11/PA12**（M0 阶段临时方案；M10 上 DMA 时可能换掉）
3. **Modbus 口 = USART2 @ PA2/PA3**（P4 上存在，不受影响）

## 1. 硬件

| 项 | 值 |
|---|---|
| 开发板型号 | STM32F411CEU6 黑药丸（WeAct 类） |
| 晶振 HSE 频率 | **25** MHz（F411 旁金属壳晶振；DAP-Link 上那颗 8.000 是 DAP-Link 自己 MCU 用的，**与 CubeMX 无关**） |
| PLL 参数 | PLLM=25 / PLLN=200 / PLLP=2 / PLLQ=4 → SYSCLK **100MHz** |
| LED 引脚 / 点亮电平 | PC13 / **灌电流点亮（低电平亮）** |
| 调试串口 | USART6 → TX=PA11, RX=PA12 |
| 下载器 | DAP-Link（**外挂式，可拔**），走 SWD：3.3V / SWDIO=PA13 / SWCLK=PA14 / GND |
| USB-TTL 模块 | 外接（接 PA11/PA12），型号：______ |
| 用的 COM 口号（串口助手） | COM___ |
| USB-C 状态 | **全程不插线** |

> ⚠️ 接线纪律：**DAP-Link 用 SWD 四线，USB-TTL 用 TX/RX/GND 三线，两套各自独立。**
> USB-TTL 的 VCC 不接（避免和 DAP-Link 的 3.3V 打架）。

## 2. CubeMX / Keil 配置快照

| 项 | 值 |
|---|---|
| CubeMX 版本 | |
| 芯片型号 | STM32F411CEUx |
| HSE 时钟源 | 25 MHz |
| HCLK | 100 MHz |
| APB1 预分频 | **/2**（→ APB1 = 50MHz，**M1 算 USART2 波特率要用这个数**） |
| SysTick 时钟源 | HCLK / 1 |
| Debug 接口（SYS） | Serial Wire |
| USART6 波特率 / 格式 | 115200 8N1 |
| 代码生成 "Copy all used libraries into the project folder" | 是 |
| Keil Use MicroLIB | **是**（`useUlib=1`） |
| Keil Optimization | **Level 0（`-O0`，`Optim=2`）** ← 为了 M7/M10 能单步调试；**M12 做性能测量时要抬回 `-O3 -Otime`** |
| 输出目录 | `MDK-ARM\objects\` |
| `core.autocrlf` | `true`（Windows 标准；1300+ 条 `LF will be replaced by CRLF` 是通知不是错误） |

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

| 现象 | 怀疑的原因 | 实际原因 | 怎么修好的 |
|---|---|---|---|
| CubeMX 里 PA9/PA10 是灰色，配不了 USART1 | 以为是被外设占用 | **UFQFPN48 封装没有这两个引脚** | 改用 USART6(PA11/PA12) |
| 板上丝印有 A9/A10 却用不了 | 丝印误导 | 排针丝印沿用了 F103 版布局 | 改用 CubeMX 能分配的口 |
| CubeMX 生成出 `gateway\gateway\Core` 套娃 | 以为 Location 就是最终目录 | **`Project Location` 是父目录，它会自动再加一层 Project Name** | 关 Keil+CubeMX，把内层内容剪到仓库根（相对路径 `../Core/...` 不断） |
| `uart_flag` 替换了启动文件路径 | 以为工程文件坏了要重做 | `.uvprojx` 里 `startup_stm32f411xe.s` 被改成了 `uart_flag` | 改回 `startup_stm32f411xe.s` |
| `Flash Download failed - Target DLL has been cancelled` | 先怀疑 DAP-Link / 芯片锁死 | **① 输出目录指向已删的套娃目录 ② 板子接触不良**（两个独立原因叠加） | 输出目录改回、重插 DAP-Link |
| 串口收不到 `hello`，`i` 报 `unreferenced` | 以为串口引脚错 | **`printf` 那一行被注释掉了** | 打开注释 |
| `hello 255` 之后回到 `hello 0` | 以为程序死机/复位 | **`uint8_t i` 溢出回绕** | 改 `uint32_t` + `%lu` |
| `git push` 报 `400` | 以为 token 或权限问题 | **URL 里的占位符 `<你的GitHub用户名>` 原样没替换** | `git remote set-url` 换成真实用户名 |
| `git push` 报 `Failed to connect ... after 21079 ms` | 以为 git 配置坏 | **校园网（10.183.x.x）对 GitHub 的连通性问题**；`Test-NetConnection` 通但 git 不通 | 换网络 / 走代理后推送成功 |
| `git add` 刷屏 1300+ 条 `LF will be replaced by CRLF` | 以为 git 报错 | **只是 Windows 换行符通知，不是错误** | 忽略 |

> **最有价值的一条**：`Flash Download failed` 那次是**两个独立原因叠加**——输出目录错误 + 板子接触不良。单独任一个都足以失败，所以修了一个还是失败，容易怀疑自己改错了。**面试讲"最难调的 bug"时这是标准素材。**

## 6. 遗留待办

- [ ] 删掉 `MDK-ARM\gateway\`（旧输出目录残留）和 `MDK-ARM\startup_stm32f411xe.lst`
- [ ] 确认第二块 USB-TTL（M1 需要 USART2 + USART6 同时在线）
