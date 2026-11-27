#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
M14 预检：验证云服务器 MQTT broker 的连接与认证。

用法:
    python check_mqtt.py <host> <port> <username> <password>

做三件事:
    1. 不带认证连接  -> 应该被拒绝（证明认证生效）
    2. 带认证连接    -> 应该成功
    3. 订阅 device/1/data 并发布一条消息 -> 应该能收到自己发的
"""

import sys
import time

import paho.mqtt.client as mqtt

RESULTS = []


def rec(msg):
    RESULTS.append(msg)
    print(msg)


def try_connect(host, port, username=None, password=None, timeout=8):
    """尝试建立连接并等待 CONNACK。返回 (ok, reason)。"""
    rc_flag = {"rc": None}

    def on_connect(client, userdata, flags, reason_code, properties=None):
        rc_flag["rc"] = reason_code

    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    if username:
        client.username_pw_set(username, password)
    client.on_connect = on_connect

    try:
        client.connect(host, port, keepalive=15)
    except Exception as e:
        return False, f"TCP 连接失败: {e}"

    deadline = time.time() + timeout
    while time.time() < deadline and rc_flag["rc"] is None:
        client.loop(timeout=0.2)
        time.sleep(0.05)

    client.disconnect()
    client.loop_stop()

    if rc_flag["rc"] is None:
        return False, "超时，没收到 CONNACK"
    if rc_flag["rc"].is_failure:
        return False, f"被拒绝: {rc_flag['rc']}"
    return True, f"成功 ({rc_flag['rc']})"


def roundtrip(host, port, username, password, topic, payload, timeout=8):
    """订阅 -> 发布 -> 收自己发的。返回 (ok, 描述)。"""
    got = []

    def on_connect(client, userdata, flags, reason_code, properties=None):
        client.subscribe(topic, qos=0)

    def on_message(client, userdata, msg):
        got.append((msg.topic, msg.payload))

    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    client.username_pw_set(username, password)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(host, port, keepalive=15)
    client.loop_start()

    time.sleep(1.5)                      # 等订阅生效
    info = client.publish(topic, payload, qos=0)
    info.wait_for_publish(timeout=5)

    deadline = time.time() + timeout
    while time.time() < deadline and not got:
        time.sleep(0.1)

    client.loop_stop()
    client.disconnect()

    if not got:
        return False, f"{timeout}s 内没收到 {topic} 的消息"
    t, p = got[0]
    text = p.decode("utf-8", errors="replace") if isinstance(p, bytes) else str(p)
    return True, f"收到 [{t}] = {text}"


def main():
    if len(sys.argv) < 5:
        print("usage: python check_mqtt.py <host> <port> <username> <password>")
        sys.exit(1)

    host, port, user, pwd = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]

    print("=" * 56)
    print(f"目标 broker: {host}:{port}   用户: {user}")
    print("=" * 56)

    print("\n[1] 不带认证连接（期望：被拒绝）")
    ok1, why1 = try_connect(host, port)
    rec(f"    -> {'连上了（说明认证没生效！）' if ok1 else '被拒绝 ✔'}  {why1}")

    print("\n[2] 带认证连接（期望：成功）")
    ok2, why2 = try_connect(host, port, user, pwd)
    rec(f"    -> {'成功 ✔' if ok2 else '失败 ✘'}  {why2}")

    if not ok2:
        print("\n" + "=" * 56)
        print("结论: 认证连接失败，后面不用测了。")
        print("    常见原因: 密码错 / pwfile 权限 / allow_anonymous 配置")
        print("=" * 56)
        sys.exit(2)

    print("\n[3] 订阅 + 发布往返（期望：收到自己发的消息）")
    ok3, why3 = roundtrip(host, port, user, pwd, "device/1/data", "hello from PC check")
    rec(f"    -> {'成功 ✔' if ok3 else '失败 ✘'}  {why3}")

    print("\n" + "=" * 56)
    if ok1 and ok2 and ok3:
        print("结论: broker 可用，但认证没生效（匿名也能连）。")
        print("      M14 能跑通，但建议把 allow_anonymous 改回 false。")
    elif (not ok1) and ok2 and ok3:
        print("结论: 全部通过 ✔  认证生效，收发正常。可以进 M14 第 1 步。")
    else:
        print("结论: 有环节失败，看上面每一步的输出。")
    print("=" * 56)


if __name__ == "__main__":
    main()
