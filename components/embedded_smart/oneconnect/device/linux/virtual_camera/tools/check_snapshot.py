#!/usr/bin/env python3
"""校验设备的取图接口是否符合约定（docs/contracts/snapshot-image.md）。

对一个正在运行、提供了取图接口的设备（通常是虚拟摄像头）发请求，检查应答。

请求方的校验（约定第 4 节）。下面两条不带 --token 时也会检查，设备配没配对都可以：
  - 不带令牌的 GET /snapshot.jpg    → 状态码 401
  - 令牌错误的 GET /snapshot.jpg    → 状态码 401

带上 --token 时（设备已配对，令牌是用它的配对凭据算出的那个），另外检查带正确令牌的请求：
  - GET /snapshot.jpg      → 状态码 200、Content-Type 是 image/jpeg、Content-Length 与
                             正文的字节数一致、正文是一幅完整的 JPEG（FF D8 FF 开头、FF D9 结尾）
  - GET /snapshot.jpg      → 状态码 200。请求头的写法同上，但字段名是小写、冒号后面没有空格
                             （authorization:Bearer …）。控制中枢的系统 HTTP 库发出的就是这个写法
                             （2026-12-21 上板时抓到），HTTP 允许冒号后的空白省略，设备必须接受
  - GET /other.jpg         → 状态码 404
  - POST /snapshot.jpg     → 状态码 405

设备还没有配对时，带任何令牌的请求都应答 401。这时不要带 --token。

「设备暂时取不到画面」的 503 在虚拟摄像头上制造不出来，这里不检查。

请求由本脚本自己组包并发送，不经 HTTP 库，所以请求头可以写成上面两种写法里的任意一种。

退出码 0 表示符合约定，1 表示不符合，2 表示连不上或应答不是 HTTP。

用法：
    python3 check_snapshot.py [--host 127.0.0.3] [--port 8080] [--timeout 5] [--token <令牌>]
"""

import argparse
import socket
import sys

SNAPSHOT_PATH = "/snapshot.jpg"
JPEG_START = b"\xff\xd8\xff"
JPEG_END = b"\xff\xd9"
# 一个格式正确、但不可能等于设备算出的值的令牌（除非恰好是这串全零的 HMAC 结果）
WRONG_TOKEN = "0" * 64
RECV_CHUNK = 65536


def request(host, port, method, path, timeout, token=None, header_line=None):
    """发一个请求，返回 (状态码, 响应头, 正文)。

    token 不为空时带上 Authorization 头，写成「Authorization: Bearer <令牌>」。
    header_line 不为空时改用它作为请求头里的一行（整行，不含换行），用来检查请求头的其他写法。
    连不上或应答不是 HTTP 时以退出码 2 结束。
    """
    lines = ["Host: %s:%d" % (host, port), "Connection: close"]
    if token is not None:
        lines.append("Authorization: Bearer %s" % token)
    if header_line is not None:
        lines.append(header_line)
    head = "%s %s HTTP/1.1\r\n%s\r\n\r\n" % (method, path, "\r\n".join(lines))
    try:
        received = b""
        with socket.create_connection((host, port), timeout=timeout) as connection:
            connection.sendall(head.encode("ascii"))
            while True:
                chunk = connection.recv(RECV_CHUNK)
                if not chunk:
                    break
                received += chunk
                # 正文按 Content-Length 收齐就不再等：约定的应答都带 Content-Length，
                # 这里不依赖设备或者中间的转发及时关闭连接
                length = body_length(received)
                if length is not None and len(received) - body_start(received) >= length:
                    break
    except OSError as err:
        print(f"[check] 连不上 {host}:{port} 或应答不是 HTTP：{err}")
        sys.exit(2)

    head_end = received.find(b"\r\n\r\n")
    if head_end < 0 or not received.startswith(b"HTTP/1."):
        print(f"[check] {host}:{port} 的应答不是 HTTP")
        sys.exit(2)
    status_line = received[:received.find(b"\r\n")].decode("ascii", "replace")
    try:
        status = int(status_line.split(" ")[1])
    except (IndexError, ValueError):
        print(f"[check] 看不懂状态行：{status_line}")
        sys.exit(2)
    headers = {}
    for line in received[len(status_line) + 2:head_end].decode("ascii", "replace").split("\r\n"):
        name, _, value = line.partition(":")
        headers[name.strip().lower()] = value.strip()
    return status, headers, received[head_end + 4:]


def body_start(received):
    """应答正文从第几个字节开始；请求头还没有收完时返回 None。"""
    head_end = received.find(b"\r\n\r\n")
    return None if head_end < 0 else head_end + 4


def body_length(received):
    """应答头里 Content-Length 的数值；头没有收完或者没有这个字段时返回 None。"""
    start = body_start(received)
    if start is None:
        return None
    for line in received[:start - 4].split(b"\r\n")[1:]:
        name, _, value = line.partition(b":")
        if name.strip().lower() == b"content-length" and value.strip().isdigit():
            return int(value.strip())
    return None


def check_without_token(host, port, timeout):
    """返回不符合约定的原因列表：不带令牌和令牌错误的请求都必须被拒绝。"""
    problems = []
    status, _, _ = request(host, port, "GET", SNAPSHOT_PATH, timeout)
    if status != 401:
        problems.append(f"不带令牌的 GET {SNAPSHOT_PATH} 的状态码是 {status}，应为 401")
    status, _, _ = request(host, port, "GET", SNAPSHOT_PATH, timeout, token=WRONG_TOKEN)
    if status != 401:
        problems.append(f"令牌错误时 GET {SNAPSHOT_PATH} 的状态码是 {status}，应为 401")
    return problems


def check_with_token(host, port, timeout, token):
    """返回带正确令牌时不符合约定的原因列表。"""
    problems = []
    status, headers, body = request(host, port, "GET", SNAPSHOT_PATH, timeout, token=token)
    if status != 200:
        problems.append(f"带正确令牌时 GET {SNAPSHOT_PATH} 的状态码是 {status}，应为 200")
    content_type = headers.get("content-type", "")
    if content_type.split(";")[0].strip().lower() != "image/jpeg":
        problems.append(f"Content-Type 是「{content_type}」，应为 image/jpeg")
    content_length = headers.get("content-length")
    if content_length is None:
        problems.append("没有 Content-Length")
    elif not content_length.strip().isdigit() or int(content_length) != len(body):
        problems.append(f"Content-Length 是「{content_length}」，正文实际 {len(body)} 字节")
    if not body.startswith(JPEG_START) or not body.endswith(JPEG_END):
        problems.append("正文不是一幅完整的 JPEG")
    else:
        print(f"[check] 取到一幅 JPEG，{len(body)} 字节")

    status, _, _ = request(host, port, "GET", SNAPSHOT_PATH, timeout,
                           header_line=f"authorization:Bearer {token}")
    if status != 200:
        problems.append(f"请求头写成「authorization:Bearer <令牌>」（字段名小写、冒号后没有空格）时"
                        f"GET {SNAPSHOT_PATH} 的状态码是 {status}，应为 200")

    status, _, _ = request(host, port, "GET", "/other.jpg", timeout, token=token)
    if status != 404:
        problems.append(f"GET /other.jpg 的状态码是 {status}，应为 404")
    status, _, _ = request(host, port, "POST", SNAPSHOT_PATH, timeout, token=token)
    if status != 405:
        problems.append(f"POST {SNAPSHOT_PATH} 的状态码是 {status}，应为 405")
    return problems


def main():
    ap = argparse.ArgumentParser(description="校验设备的取图接口")
    ap.add_argument("--host", default="127.0.0.3",
                    help="设备的地址（默认 127.0.0.3，即虚拟摄像头取图接口默认监听的回环地址）")
    ap.add_argument("--port", type=int, default=8080, help="取图接口的端口（默认 8080）")
    ap.add_argument("--timeout", type=float, default=5.0, help="每个请求的超时秒数（默认 5）")
    ap.add_argument("--token", help="用设备自己的配对凭据算出的令牌；给了才检查带正确令牌的请求")
    args = ap.parse_args()

    problems = check_without_token(args.host, args.port, args.timeout)
    if args.token is not None:
        problems += check_with_token(args.host, args.port, args.timeout, args.token)

    for problem in problems:
        print(f"[check] 不符合约定：{problem}")
    if problems:
        return 1
    if args.token is None:
        print(f"[check] 不带令牌和令牌错误的请求都被拒绝：GET http://{args.host}:{args.port}{SNAPSHOT_PATH}"
              "（没有给 --token，没有检查带正确令牌的请求）")
    else:
        print(f"[check] 取图接口符合约定：GET http://{args.host}:{args.port}{SNAPSHOT_PATH}，"
              "没有令牌或者令牌不对时被拒绝，带正确令牌时取到画面，拒绝其他路径与方法")
    return 0


if __name__ == "__main__":
    sys.exit(main())
