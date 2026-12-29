"""lan_relay.py 与 vc_bridge.py 共用的 TCP 转接：取图通道经过这两个脚本的方式。

取图通道是控制中枢用 TCP 连接设备的 8080 端口取抓拍图（约定见 docs/contracts/snapshot-image.md），
与 UDP 报文不同，它不带帧头。两个脚本各在自己的位置上把 TCP 连接逐条转接到下一跳：

    控制中枢 ──► lan_relay.py（热点地址:8080）──► vc_bridge.py（SNAPSHOT_LINK_PORT）──► 虚拟摄像头:8080

每一跳只做字节搬运：两个方向对拷，任何一方关闭后连接结束。
"""

import socket
import threading
import time

CONNECT_TIMEOUT = 5.0  # 连接下一跳的时限（秒）


def _copy(source, target):
    """把 source 收到的数据原样发给 target，直到 source 读到文件结束或出错。"""
    try:
        while True:
            data = source.recv(65536)
            if not data:
                break
            target.sendall(data)
    except OSError:
        pass
    finally:
        # 这个方向不会再有数据：告诉对端，让它那一侧的读取也能结束
        try:
            target.shutdown(socket.SHUT_WR)
        except OSError:
            pass


def _forward(client, address, upstream, log, trace):
    try:
        target = socket.create_connection(upstream, timeout=CONNECT_TIMEOUT)
    except OSError as err:
        log(f"{time.strftime('%H:%M:%S')} 取图通道连不上下一跳 {upstream[0]}:{upstream[1]}：{err}")
        client.close()
        return
    if trace is not None:
        trace(f"{time.strftime('%H:%M:%S')} 取图连接 {address[0]}:{address[1]} -> {upstream[0]}:{upstream[1]}")
    # 「请求方 -> 下一跳」放在另一个线程；本线程负责「下一跳 -> 请求方」，它结束时连接就结束了
    threading.Thread(target=_copy, args=(client, target), daemon=True).start()
    _copy(target, client)
    for sock in (client, target):
        try:
            sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        sock.close()


def serve(listen_addr, upstream, log, trace=None):
    """在 listen_addr 上接受 TCP 连接，逐条转接到 upstream。一直运行，不返回。

    log 用来输出启动和出错的信息；trace 用来输出每条连接的信息（不需要时传 None）。
    监听失败时说明原因后返回，不影响调用方的其他功能。
    """
    listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        listener.bind(listen_addr)
        listener.listen(8)
    except OSError as err:
        listener.close()
        log(f"取图通道无法监听 {listen_addr[0]}:{listen_addr[1]}：{err}")
        return
    log(f"取图通道：{listen_addr[0]}:{listen_addr[1]} 上的 TCP 连接转给 {upstream[0]}:{upstream[1]}")
    while True:
        client, address = listener.accept()
        threading.Thread(target=_forward, args=(client, address, upstream, log, trace), daemon=True).start()
