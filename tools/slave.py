#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
slave.py —— PC 上模拟 Modbus RTU 从机（本项目专用）

用法:
    python slave.py COM6

适配: pymodbus 3.16.1 / Python 3.13
"""

import sys
import asyncio
import logging

from pymodbus.server import StartAsyncSerialServer
from pymodbus.datastore import (
    ModbusSequentialDataBlock,
    ModbusDeviceContext,
    ModbusServerContext,
)
from pymodbus.framer import FramerType


def build_context():
    """构造 4 个从机上下文。

    返回 (context, values_map)：
      - context    交给 pymodbus，负责真正应答
      - values_map 我们自己留一份，用于启动时打印，便于肉眼核对

    values_map 里每个从机的数据刻意做得一眼能分辨：
      从机1 -> 11 22 33 44
      从机2 -> 111 222 333 444
      从机3 -> 1111 2222 3333 4444
      从机4 -> 11111 22222 33333 44444
    """
    values_map = {
        1: [11,    22,    33,    44],
        2: [111,   222,   333,   444],
        3: [1111,  2222,  3333,  4444],
        4: [11111, 22222, 33333, 44444],
    }

    devices = {}
    for addr, values in values_map.items():
        # pymodbus 3.16 的 ModbusSequentialDataBlock 是 1 起始：
        # 传 1 表示「从寄存器 0 开始」，正好对上 Modbus 请求里的 00 00
        block = ModbusSequentialDataBlock(1, values)
        devices[addr] = ModbusDeviceContext(hr=block, ir=block, co=block, di=block)

    # single=False：按请求里的从机地址去 devices 字典里找对应的从机
    return ModbusServerContext(devices=devices, single=False), values_map


async def main(port: str) -> None:
    context, values_map = build_context()

    print(f"[slave] listening on {port} @ 9600 8N1 (slave id 1..4)")
    for addr, v in values_map.items():
        print(f"[slave] slave {addr}: "
              f"hr[0]={v[0]} hr[1]={v[1]} hr[2]={v[2]} hr[3]={v[3]}")
    print("[slave] Ctrl+C to stop")

    try:
        # 启动串口服务器，此处会阻塞主协程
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
    except Exception as e:
        print(f"\n[ERROR] 串口启动或运行失败: {e}")
        raise


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("usage: python slave.py COM6")
        print("hint: 用下面的命令找你的 USB-TTL 端口")
        print('  python -c "import serial.tools.list_ports as p; '
              '[print(x.device, x.description) for x in p.comports()]"')
        sys.exit(1)

    # ---- 调试开关：排查"收不到帧"时改成 DEBUG，平时保持 WARNING ----
    # 用法：python slave.py COM6 --debug
    log_level = logging.DEBUG if "--debug" in sys.argv else logging.WARNING
    logging.basicConfig(
        format="%(asctime)s %(name)s %(levelname)s: %(message)s",
        datefmt="%H:%M:%S",
        level=log_level,
    )
    logging.getLogger("pymodbus").setLevel(log_level)

    try:
        asyncio.run(main(sys.argv[1].upper()))
    except KeyboardInterrupt:
        print("\n[slave] stopped")
    except PermissionError:
        print(f"\n[ERROR] {sys.argv[1]} 被占用")
        print("    → 关掉串口助手 / Keil 的串口窗口 / 其他 pymodbus 实例")
        sys.exit(2)