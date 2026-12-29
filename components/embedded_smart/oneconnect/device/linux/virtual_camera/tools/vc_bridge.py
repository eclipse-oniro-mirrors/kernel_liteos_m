#!/usr/bin/env python3
"""发现与控制桥（跑在 WSL 里）：与 Windows 上的 lan_relay.py 配对使用。

Windows 那边转来的控制中枢报文（发现请求、配对、会话、指令）以单播形式经回环到达本进程；
本进程为每条「控制中枢端口 → 设备端口」的流单开一个 socket，把报文原样交给本机的虚拟
摄像头，设备的应答原路转回 Windows 那边。虚拟摄像头主动发出的上报也由本进程接住，
转回给控制中枢。报文内容不解析、不改动。

地址约定（镜像模式下实测，见 ../README.md 第六节）：
- 桥的 socket 都绑定在 127.0.0.2 上。虚拟摄像头会把会话报文的源地址记作「控制端
  地址」，之后把上报发到「控制端地址」的 5683 端口，所以发往 127.0.0.2:5683 的上报
  由桥接住，再转回控制中枢。
- 发给虚拟摄像头用 127.0.0.3。WSL 里发往 127.0.0.1 的报文会被路由到 Windows，
  而虚拟摄像头的 socket 绑定的是通配地址，用 127.0.0.3 这样的其他回环地址才能
  送到它手上。
- 控制中枢对上报的确认（源端口 5683）从桥的 127.0.0.2:5683 socket 发出：虚拟摄像头
  看到的对端与它发上报时用的一致，确认才能对上。

取图通道（控制中枢用 TCP 连接设备的 8080 端口取抓拍图）也经过本进程：Windows 那边的中转
连到本进程的 15680 端口，本进程把连接转给虚拟摄像头的取图接口（它在 127.0.0.3:8080 上
监听）。这一跳要绕一下的原因见 ../README.md 第七节；转接的实现在 tcp_forward.py。

用法（WSL，在虚拟摄像头启动之后再运行）：
    python3 vc_bridge.py [端口] [--camera-ip 127.0.0.3] [--snapshot-port 15680] [--verbose]

端口须与 lan_relay.py 的 --camera 一致（默认 15683）；取图通道的端口须与它的
--snapshot-upstream 一致（默认 15680）。
"""

import argparse
import select
import socket
import sys
import threading
import time

import tcp_forward

# 端口与帧头是与 lan_relay.py 共用的约定，定义在 relay_frames.py
from relay_frames import HEADER, REPORT_HEADER, REPORT_PORT, SNAPSHOT_LINK_PORT, SNAPSHOT_PORT

BRIDGE_IP = "127.0.0.2"          # 桥在 WSL 内的地址：虚拟摄像头把它记作控制端地址
FLOW_IDLE_SEC = 300.0            # 一条流这么久没有往来就关闭


def main():
    ap = argparse.ArgumentParser(description="把 Windows 中转转来的控制中枢报文交给本机虚拟摄像头，并把应答与上报转回去")
    ap.add_argument("listen_port", type=int, nargs="?", default=15683, help="监听端口（默认 15683）")
    ap.add_argument("--camera-ip", default="127.0.0.3", help="发往虚拟摄像头时使用的地址（默认 127.0.0.3）")
    ap.add_argument("--verbose", action="store_true", help="打印每一份转发的报文")
    ap.add_argument("--snapshot-port", type=int, default=SNAPSHOT_LINK_PORT,
                    help=f"取图通道的监听端口（默认 {SNAPSHOT_LINK_PORT}）")
    args = ap.parse_args()

    def say(message):
        print(f"[bridge] {message}", flush=True)

    def trace(message):
        if args.verbose:
            print(f"[bridge] {message}", flush=True)

    # 取图通道的 TCP 转接与下面的 UDP 报文转接互不相干，各跑各的线程
    threading.Thread(
        target=tcp_forward.serve,
        args=(("0.0.0.0", args.snapshot_port), (args.camera_ip, SNAPSHOT_PORT), say, trace),
        daemon=True).start()

    def udp():
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        return sock

    link = udp()
    link.bind(("0.0.0.0", args.listen_port))
    # 收虚拟摄像头主动发出的上报（发往 127.0.0.2:5683），控制中枢对上报的确认也从这里发出
    report = udp()
    report.bind((BRIDGE_IP, REPORT_PORT))

    flows = {}  # (设备端口, 控制中枢侧源地址) -> [socket, 最近往来时刻]
    relay = None  # Windows 中转的地址：从它转来的第一份报文记下
    print(f"[bridge] 监听 0.0.0.0:{args.listen_port}，报文经 {BRIDGE_IP} 发给虚拟摄像头 {args.camera_ip}", flush=True)

    def flow_socket(device_port, src):
        key = (device_port, src)
        entry = flows.get(key)
        if entry is None:
            entry = [udp(), time.monotonic()]
            entry[0].bind((BRIDGE_IP, 0))
            flows[key] = entry
        return entry

    while True:
        sockets = {link: None, report: None}
        for key, (sock, _) in flows.items():
            sockets[sock] = key
        readable, _, _ = select.select(list(sockets), [], [], 1.0)
        now = time.monotonic()
        for sock in readable:
            data, src = sock.recvfrom(65535)
            if sock is link:
                if len(data) < HEADER.size:
                    continue
                relay = src
                kind, device_port, src_port, src_addr = HEADER.unpack(data[:HEADER.size])
                payload = data[HEADER.size:]
                requester = (socket.inet_ntoa(src_addr), src_port)
                if args.verbose:
                    print(f"[bridge] {time.strftime('%H:%M:%S')} 控制中枢 -> 设备:{device_port} "
                          f"{requester[0]}:{src_port} {len(payload)}B", flush=True)
                if src_port == REPORT_PORT:
                    # 控制中枢对上报的确认：必须从 127.0.0.2:5683 发出，虚拟摄像头才认得这个对端
                    report.sendto(payload, (args.camera_ip, device_port))
                    continue
                entry = flow_socket(device_port, requester)
                entry[0].sendto(payload, (args.camera_ip, device_port))
                entry[1] = now
            elif sock is report:
                if relay is None:
                    continue
                if args.verbose:
                    print(f"[bridge] {time.strftime('%H:%M:%S')} 设备上报 {len(data)}B -> 中转", flush=True)
                link.sendto(REPORT_HEADER.pack(b"E", src[1]) + data, relay)
            else:
                if relay is None:
                    continue
                key = sockets[sock]
                if args.verbose:
                    print(f"[bridge] {time.strftime('%H:%M:%S')} 设备应答 {len(data)}B -> "
                          f"{key[1][0]}:{key[1][1]}", flush=True)
                link.sendto(HEADER.pack(b"D", key[0], key[1][1], socket.inet_aton(key[1][0])) + data, relay)
                flows[key][1] = now
        for key in [key for key, (_, last) in flows.items() if now - last > FLOW_IDLE_SEC]:
            flows.pop(key)[0].close()


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\n[bridge] 已停止", flush=True)
        sys.exit(0)
