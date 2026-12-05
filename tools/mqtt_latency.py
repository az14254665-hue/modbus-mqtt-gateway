#!/usr/bin/env python3
"""
M18 端到端延迟 + 丢包率测量
用法：python mqtt_latency.py [--duration 1800] [--out result.csv]
"""
import argparse
import json
import time
import statistics
import paho.mqtt.client as mqtt

BROKER = "134.175.137.69"
PORT = 1883
USER = "stm32gw"
PASS = "12345678"

records = []
offset_min = None


def on_connect(client, userdata, flags, rc):
    print(f"[MQTT] connected rc={rc}")
    client.subscribe("gw/#", qos=0)
    print("[MQTT] subscribed gw/#")


def on_message(client, userdata, msg):
    global offset_min
    if "/slave/" not in msg.topic or not msg.topic.endswith("/data"):
        return
    try:
        payload = json.loads(msg.payload.decode())
        seq = payload["seq"]
        ts = payload["ts"]
    except Exception as e:
        print(f"[WARN] parse fail: {e}, raw={msg.payload[:80]}")
        return

    t_recv = time.time() * 1000.0
    t_mono = time.monotonic() * 1000.0
    offset = t_recv - ts
    if offset_min is None or offset < offset_min:
        offset_min = offset
    latency = offset - offset_min
    records.append((t_recv, seq, ts, latency, t_mono))

    if len(records) == 1:
        print(f"[INFO] first msg: topic={msg.topic} seq={seq} ts={ts}")

    if latency > 500:
        print(f"[LATE] seq={seq} ts={ts} latency={latency:.0f}ms")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--duration", type=int, default=1800)
    ap.add_argument("--out", default="m18_result.csv")
    args = ap.parse_args()

    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION1,
                         client_id="latency_probe")
    client.username_pw_set(USER, PASS)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(BROKER, PORT, 60)
    client.loop_start()

    print(f"[INFO] measuring for {args.duration}s ...")
    time.sleep(args.duration)
    client.loop_stop()
    client.disconnect()

    if not records:
        print("[ERR] no data received")
        return

    # ---- 延迟统计 ----
    lat = [r[3] for r in records]
    lat_sorted = sorted(lat)
    n = len(lat_sorted)
    p95 = lat_sorted[int(n * 0.95)] if n > 1 else lat_sorted[0]

    print("\n========== M18 测量报告 ==========")
    print(f"实收条数      : {n}")
    print(f"延迟平均      : {statistics.mean(lat):.1f} ms")
    print(f"延迟中位数    : {statistics.median(lat):.1f} ms")
    print(f"延迟 P95      : {p95:.1f} ms")
    print(f"延迟最大      : {max(lat):.1f} ms")
    print(f"延迟最小      : {min(lat):.1f} ms")
        # ---- 时钟漂移诊断 ----
    if len(records) >= 2:
        dt_ts = records[-1][2] - records[0][2]
        dt_wall = records[-1][0] - records[0][0]
        dt_mono = records[-1][4] - records[0][4]
        print(f"[DIAG] ts 跨度   : {dt_ts/1000:.3f} s")
        print(f"\n[DIAG] wall 跨度 : {dt_wall/1000:.3f} s")
        print(f"[DIAG] mono 跨度 : {dt_mono/1000:.3f} s")
        print(f"[DIAG] 差值      : {(dt_wall-dt_mono)/1000:.3f} s")

    # ---- 丢包统计 ----
    seqs = sorted(set(r[1] for r in records))
    if len(seqs) >= 2:
        expect = seqs[-1] - seqs[0] + 1
        miss = expect - len(seqs)
        print(f"seq 范围      : {seqs[0]} ~ {seqs[-1]}")
        print(f"应有条数      : {expect}")
        print(f"缺失条数      : {miss}")
        print(f"丢包率        : {miss / expect * 100:.2f} %")

        # 缺号明细
        gaps = []
        for a, b in zip(seqs, seqs[1:]):
            if b != a + 1:
                gaps.append((a, b))
        if gaps:
            print(f"缺号段        : {gaps[:20]}{' ...' if len(gaps) > 20 else ''}")

    # ---- 写 CSV ----
    with open(args.out, "w", encoding="utf-8") as f:
        f.write("t_recv_ms,seq,ts,latency_ms\n")
        for r in records:
            f.write(f"{r[0]:.0f},{r[1]},{r[2]},{r[3]:.1f}\n")
    print(f"\n[INFO] 明细已写入 {args.out}")
    print("===================================")


if __name__ == "__main__":
    main()