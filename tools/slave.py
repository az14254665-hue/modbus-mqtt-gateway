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


def build_context(down=None):
    """构造从机上下文。down 是要模拟掉线的从机号集合。"""
    values_map = {
        1: [11,    22,    33,    44],
        2: [111,   222,   333,   444],
        3: [1111,  2222,  3333,  4444],
        4: [11111, 22222, 33333, 44444],
    }

    devices = {}
    for addr, values in values_map.items():
        if down and addr in down:
            continue                              # ← 跳过掉线的从机
        block = ModbusSequentialDataBlock(1, values)
        devices[addr] = ModbusDeviceContext(hr=block, ir=block, co=block, di=block)

    return ModbusServerContext(devices=devices, single=False), values_map


async def main(port: str, down=None) -> None:
    context, values_map = build_context(down)

    print(f"[slave] listening on {port} @ 9600 8N1 (slave id 1..4)")
    for addr, v in values_map.items():
        mark = "  [DOWN]" if (down and addr in down) else ""
        print(f"[slave] slave {addr}: "
              f"hr[0]={v[0]} hr[1]={v[1]} hr[2]={v[2]} hr[3]={v[3]}{mark}")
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
    down = set()
    if "--down" in sys.argv:
        idx = sys.argv.index("--down")
        if idx + 1 < len(sys.argv):
            down = {int(x) for x in sys.argv[idx + 1].split(",")}

    try:
        asyncio.run(main(sys.argv[1].upper(), down))
    except KeyboardInterrupt:
        print("\n[slave] stopped")
    except PermissionError:
        print(f"\n[ERROR] {sys.argv[1]} 被占用")
        print("    → 关掉串口助手 / Keil 的串口窗口 / 其他 pymodbus 实例")
        sys.exit(2)