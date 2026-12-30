#!/usr/bin/env python3
"""局域网中转（跑在 Windows 上）：把热点网卡上发往虚拟摄像头的报文转给 WSL 里的桥。

背景：WSL 切到镜像（mirrored）网络后，只有 Windows「网络列表」里登记过的网卡才会被
镜像进 WSL。本机的电脑热点网卡不在其中（详见 ../README.md 第六节），控制中枢发来的报文
进不了 WSL。本脚本与 WSL 里的 vc_bridge.py 配对，充当两者之间的 UDP 中转，报文内容
原样转发、不解析、不改动：

    控制中枢 --组播发现 238.100.0.0:5683 / 配对单播 192.168.137.1:5683--> lan_relay.py
    控制中枢 --会话与指令 192.168.137.1:5686--> lan_relay.py
    控制中枢 <--设备的应答与设备主动的上报-- lan_relay.py <-- vc_bridge.py <-- 虚拟摄像头

控制中枢看到的是：设备就在电脑的热点地址上（本机 192.168.137.1），与局域网上真实设备的
表现一样。

每个「控制中枢端口 → 设备端口」的往来各走一条流：本脚本记下控制中枢那一侧的源地址，桥在
WSL 里为每条流单开一个 socket 与虚拟摄像头通信，设备的应答原路回到控制中枢。设备主动
发出的上报（发往控制端的 5683 端口）没有对应的请求，送给最近经会话端口（5686）来
访的那个地址；控制中枢对上报的确认源端口也是 5683，据此认出它并原样送回设备。

取图通道是另一类流量：控制中枢用 TCP 连接设备的 8080 端口取抓拍图（约定见
docs/contracts/snapshot-image.md）。本脚本在热点地址的 8080 端口上接受连接，转给 WSL 里的桥
（--snapshot-upstream），由桥交给虚拟摄像头的取图接口；转接的实现在 tcp_forward.py。

用法（Windows，先于虚拟摄像头启动）：
    python lan_relay.py <网卡地址> [--camera 127.0.0.1:15683] [--snapshot-upstream 127.0.0.1:15680]
                        [--group 238.100.0.0] [--verbose]

注意：镜像模式下 Windows 与 WSL 默认不能占用同一个端口，而本脚本和虚拟摄像头都要
用 UDP 5683 与 5686，所以 `.wslconfig` 的 `[experimental]` 段需要
`ignoredPorts=5683,5686`（改后 `wsl --shutdown`）。列进 ignoredPorts 的端口不再经
回环在 Windows 与 WSL 之间转发，所以与桥之间的这一跳要用名单以外的端口（默认
15683）。
"""

import argparse
import select
import socket
import struct
import sys
import threading
import time

import tcp_forward

# 端口与帧头是与 vc_bridge.py 共用的约定，定义在 relay_frames.py
from relay_frames import CONTROL_PORT, DISCOVERY_PORT, HEADER, REPORT_HEADER, REPORT_PORT, SNAPSHOT_LINK_PORT
from relay_frames import SNAPSHOT_PORT


def main():
    ap = argparse.ArgumentParser(description="把网卡上发往虚拟摄像头的 UDP 报文中转给 WSL 里的桥")
    ap.add_argument("lan_ip", help="网卡上的本机地址，例如电脑热点的 192.168.137.1")
    ap.add_argument("--camera", default="127.0.0.1:15683", help="WSL 里 vc_bridge.py 的地址（默认 127.0.0.1:15683）")
    ap.add_argument("--snapshot-upstream", default=f"127.0.0.1:{SNAPSHOT_LINK_PORT}",
                    help=f"WSL 里 vc_bridge.py 取图通道的地址（默认 127.0.0.1:{SNAPSHOT_LINK_PORT}）")
    ap.add_argument("--group", default="238.100.0.0", help="发现组播组（默认 238.100.0.0）")
    ap.add_argument("--control-group", default="238.101.0.0",
                    help="本地控制的发现组播组（默认 238.101.0.0）")
    ap.add_argument("--verbose", action="store_true", help="打印每一份转发的报文")
    args = ap.parse_args()
    bridge_host, bridge_port = args.camera.rsplit(":", 1)
    bridge = (bridge_host, int(bridge_port))
    snapshot_host, snapshot_port = args.snapshot_upstream.rsplit(":", 1)
    snapshot_upstream = (snapshot_host, int(snapshot_port))

    def say(message):
        print(f"[relay] {message}", flush=True)

    def trace(message):
        if args.verbose:
            print(f"[relay] {message}", flush=True)

    # 取图通道与下面的 UDP 中转互不相干，各跑各的线程
    threading.Thread(
        target=tcp_forward.serve, args=((args.lan_ip, SNAPSHOT_PORT), snapshot_upstream, say, trace),
        daemon=True).start()

    def udp(lan=False):
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        if lan and hasattr(socket, "SIO_UDP_CONNRESET"):
            # Windows：先前发出的报文若换来 ICMP「端口不可达」，会在下一次 recvfrom 上以 10054 抛出。
            # 对端扫完就关端口属正常情况，不该让中转跟着退出。
            sock.ioctl(socket.SIO_UDP_CONNRESET, False)
        return sock

    # Windows 上绑定网卡地址即可同时收到组播与发往该地址的单播。Linux
    # 不把组播交给绑定在单播地址上的 socket，所以 Linux 上一律绑定通配地址——只为在
    # 网络命名空间里预演这条链路（README 第七节）。
    local = args.lan_ip if sys.platform == "win32" else "0.0.0.0"
    lan = {}
    for port in (DISCOVERY_PORT, CONTROL_PORT):
        lan[port] = udp(lan=True)
        lan[port].bind((local, port))
    # 两个发现都是组播，加入组才能收到：控制端每轮扫描先问 5683 的 ohCloudSetup（发现应答带
    # 设备标识），配对后再问 5686 的 ohLocalControl（应答带已存凭据的标识，建会话前核对凭据
    # 要用）。5683 的 socket 同时也会收到发往本地址 5683 的单播（配对）。
    for port, group in ((DISCOVERY_PORT, args.group), (CONTROL_PORT, args.control_group)):
        lan[port].setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP,
                             struct.pack("4s4s", socket.inet_aton(group), socket.inet_aton(args.lan_ip)))
    link = udp()
    # 与桥之间的这一跳：Windows 上走回环（127.0.0.1），Linux 上不限定地址、按路由选源地址
    link.bind(("127.0.0.1" if sys.platform == "win32" else "0.0.0.0", 0))

    print(f"[relay] 监听 {args.group}:{DISCOVERY_PORT}、{args.control_group}:{CONTROL_PORT}，以及发往 {args.lan_ip} 的 "
          f"{DISCOVERY_PORT}、{CONTROL_PORT} 端口，经 {bridge_host}:{bridge_port} 转给虚拟摄像头", flush=True)
    controller_ip = None  # 最近一次经会话端口来访的地址：设备主动上报送回给它
    watched = [lan[DISCOVERY_PORT], lan[CONTROL_PORT], link]

    def recv(sock):
        """读一份报文；读不到（含上面说的 10054）返回 None。"""
        try:
            return sock.recvfrom(65535)
        except OSError:
            return None

    while True:
        readable, _, _ = select.select(watched, [], [], 1.0)
        for sock in readable:
            received = recv(sock)
            if received is None:
                continue
            data, src = received
            if sock is link:
                kind = data[:1]
                if kind == b"E":
                    # 设备主动上报：帧头是类型 + 设备侧的源端口。从同一个设备端口发出，控制中枢
                    # 看到的上报来源（设备地址:源端口）才与真实设备一致，它对上报的确认也
                    # 回到这个端口，再由「源端口是 5683」认出来送回设备
                    if len(data) < REPORT_HEADER.size or controller_ip is None:
                        continue
                    _, device_port = REPORT_HEADER.unpack(data[:REPORT_HEADER.size])
                    payload = data[REPORT_HEADER.size:]
                    dst = (controller_ip, REPORT_PORT)
                elif len(data) >= HEADER.size:
                    kind, device_port, src_port, src_addr = HEADER.unpack(data[:HEADER.size])
                    payload = data[HEADER.size:]
                    dst = (socket.inet_ntoa(src_addr), src_port)
                    if kind != b"D":
                        continue
                else:
                    continue
                if device_port in lan:
                    lan[device_port].sendto(payload, dst)
                    if args.verbose:
                        what = "设备上报" if kind == b"E" else "设备应答"
                        print(f"[relay] {time.strftime('%H:%M:%S')} {what} {len(payload)}B -> {dst[0]}:{dst[1]}",
                              flush=True)
                continue
            device_port = sock.getsockname()[1]
            if device_port == CONTROL_PORT:
                controller_ip = src[0]
            try:
                link.sendto(HEADER.pack(b"U", device_port, src[1], socket.inet_aton(src[0])) + data, bridge)
            except OSError as err:
                print(f"[relay] 发往桥 {bridge_host}:{bridge_port} 失败（vc_bridge.py 启动了吗？）: {err}", flush=True)
                continue
            if args.verbose:
                print(f"[relay] {time.strftime('%H:%M:%S')} 控制中枢 -> 设备:{device_port} {src[0]}:{src[1]} {len(data)}B", flush=True)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\n[relay] 已停止", flush=True)
        sys.exit(0)
