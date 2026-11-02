#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
slave.py —— PC 上模拟 Modbus RTU 从机（本项目专用）

用法:
    python slave.py COM6

适配: pymodbus 3.16.1 / Python 3.13

寄存器初值:
    hr[0] = 11, hr[1] = 22, hr[2] = 33, hr[3] = 44, ...

M3 验收预期:
    STM32 读 hr[0] → 02 00 0B，即十进制 11
"""

import sys
import asyncio

from pymodbus.server import StartAsyncSerialServer
from pymodbus.datastore import (
    ModbusSequentialDataBlock,
    ModbusDeviceContext,
    ModbusServerContext,
)
from pymodbus.framer import FramerType


def build_context(slave_id: int = 1) -> ModbusServerContext:
    """
    构造一个从机上下文。

    ModbusSequentialDataBlock(address, values):
        pymodbus 3.16 的 address 是 1 起始（内部 address-1）。
        所以传 1 表示「从寄存器 0 开始」，正好对上 Modbus 请求里的 00 00。
        Modbus 功能码 03 读的是「保持寄存器 hr」。
    """
    block = ModbusSequentialDataBlock(1, [11, 22, 33, 44, 55, 66, 77, 88])

    # 同一个 block 挂到四种寄存器上，M6 读多寄存器时值都能看到
    device = ModbusDeviceContext(hr=block, ir=block, co=block, di=block)

    # single=True: 任意从机地址都应答（M8 会改成 4 个独立的从机）
    return ModbusServerContext(devices=device, single=True)


async def main(port: str) -> None:
    context = build_context(slave_id=1)

    print(f"[slave] listening on {port} @ 9600 8N1, slave id 1")
    print("[slave] hr[0]=11  hr[1]=22  hr[2]=33  hr[3]=44")
    print("[slave] Ctrl+C to stop")

    await StartAsyncSerialServer(
        context,
        port=port,
        framer=FramerType.RTU,
        baudrate=9600,
        bytesize=8,
        parity="N",
        stopbits=1,
        timeout=1,
    )


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("usage: python slave.py COM6")
        print("hint: 用下面的命令找你的 USB-TTL 端口")
        print('  python -c "import serial.tools.list_ports as p; '
              '[print(x.device, x.description) for x in p.comports()]"')
        sys.exit(1)

    try:
        asyncio.run(main(sys.argv[1].upper()))
    except KeyboardInterrupt:
        print("\n[slave] stopped")
    except PermissionError:
        print(f"\n[ERROR] {sys.argv[1]} 被占用")
        print("    → 关掉串口助手 / Keil 的串口窗口 / 其他 pymodbus 实例")
        sys.exit(2)
