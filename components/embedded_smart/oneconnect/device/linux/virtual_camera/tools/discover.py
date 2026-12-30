#!/usr/bin/env python3
"""发送 OneConnect 官方发现请求，并打印应答里的设备标识与设备信息。

模拟的是控制端（communication_iot_management）扫描 Wi-Fi 瘦设备时发出的组播
CoAP 请求。报文参数取自官方控制端源码：

- core/home_base/coap/iotc_coap_constant.h
  - OH_CLOUDSETUP_MCAST_ADDR = "238.100.0.0"（设备侧 LAN_SEARCH 加入的组播组）
  - DEFAULT_COAP_PORT = 5683
  - API_OH_CLOUD_SETUP_INFO_URI = "/.well-known/core?st=ohCloudSetup"
  - PUUID 选项编号 2056（CoapOptionEnum::PUUID）
- core/home_base/coap/build/coap_oh_device_info_builder.cpp
  - 组播地址上用 NON（非确认）请求，方法 GET
- core/home_base/coap/utils/local_coap_client.cpp
  - 组播请求默认重复 1 次，应答等待 5 秒

只用 Python 3 标准库。用法示例：

    python3 device/linux/virtual_camera/tools/discover.py
    python3 device/linux/virtual_camera/tools/discover.py --timeout 3 \\
        --expect-sn 12345678 --expect-prod-id 00414

说明：应答 devInfo 里的 sn 是按官方脱敏规则处理过的（中段折叠为一个 "*"），
本工具用同一规则把期望的 sn 折叠后再比对；prodId 不脱敏，原样比对。
"""

import argparse
import json
import random
import socket
import struct
import sys
import time

# 官方控制端使用的组播地址与端口（iotc_coap_constant.h）
MULTICAST_ADDR = "238.100.0.0"
COAP_PORT = 5683
# 官方发现请求的 URI（iotc_coap_constant.h: API_OH_CLOUD_SETUP_INFO_URI）
URI_PATH = [".well-known", "core"]
URI_QUERY = ["st=ohCloudSetup"]
# 控制端标识选项（CoapOptionEnum::PUUID = 2056），设备侧忽略该选项
PUUID_OPTION = 2056
PUUID_VALUE = b"11111111-2222-3333-4444-555555555555"

# CoAP 常量（RFC 7252）
COAP_VERSION = 1
COAP_TYPE_CON = 0
COAP_TYPE_NON = 1
COAP_CODE_GET = 1  # 0.01
COAP_CODE_CONTENT = 69  # 2.05
OPTION_URI_PATH = 11
OPTION_URI_QUERY = 15

DEFAULT_TIMEOUT_SEC = 5.0


def encode_extended(value):
    """把 0..65535+269 的数值编成 CoAP 扩展形式：返回 (nibble, ext_bytes)。"""
    if value <= 12:
        return value, b""
    if value <= 13 + 0xFF:
        return 13, struct.pack("!B", value - 13)
    return 14, struct.pack("!H", value - 269)


def encode_options(options):
    """把 [(编号, bytes), ...] 编成 CoAP 选项字节串（编号必须升序）。"""
    out = b""
    last = 0
    for num, value in options:
        delta, delta_ext = encode_extended(num - last)
        length, length_ext = encode_extended(len(value))
        out += struct.pack("!B", (delta << 4) | length) + delta_ext + length_ext + value
        last = num
    return out


def build_discovery_request():
    """构造官方发现请求：GET，NON，无负载。"""
    token = struct.pack("!I", random.getrandbits(32))
    mid = random.getrandbits(16)
    header = struct.pack(
        "!BBH",
        (COAP_VERSION << 6) | (COAP_TYPE_NON << 4) | len(token),
        COAP_CODE_GET,
        mid,
    )
    options = [(OPTION_URI_PATH, URI_PATH[0].encode())]
    for seg in URI_PATH[1:]:
        options.append((OPTION_URI_PATH, seg.encode()))
    for q in URI_QUERY:
        options.append((OPTION_URI_QUERY, q.encode()))
    options.append((PUUID_OPTION, PUUID_VALUE))
    return header + token + encode_options(options) + b"\xff", token, mid


def parse_coap_response(data, token):
    """解析 CoAP 应答。返回 (code, mid, payload_bytes)；token 不匹配返回 None。"""
    if len(data) < 4:
        return None
    ver_type_tkl, code, mid = struct.unpack("!BBH", data[0:4])
    version = (ver_type_tkl >> 6) & 0x3
    tkl = ver_type_tkl & 0x0F
    if version != COAP_VERSION:
        return None
    if tkl > len(data) - 4:
        return None
    if data[4 : 4 + tkl] != token:
        return None
    pos = 4 + tkl
    # 跳过选项区
    option_num = 0
    while pos < len(data):
        first = data[pos]
        if first == 0xFF:
            pos += 1
            break
        delta = (first >> 4) & 0x0F
        length = first & 0x0F
        pos += 1
        if delta == 13:
            delta = 13 + data[pos]
            pos += 1
        elif delta == 14:
            delta = 269 + struct.unpack("!H", data[pos : pos + 2])[0]
            pos += 2
        if length == 13:
            length = 13 + data[pos]
            pos += 1
        elif length == 14:
            length = 269 + struct.unpack("!H", data[pos : pos + 2])[0]
            pos += 2
        option_num += delta
        pos += length
    payload = data[pos:] if pos <= len(data) else b""
    return code, mid, payload


def fold_sn(sn):
    """按官方脱敏规则折叠 sn（core/infrastructure/DFx/dfx_anonymize.c 的 SN 规则）。

    长度 1..5：整串变 "*"；长度 6..12：保留前 2 后 2，中间折成 "*"；
    长度 13 以上：保留前 3 后 3，中间折成 "*"。
    """
    if len(sn) <= 5:
        return "*"
    if len(sn) <= 12:
        start, end = 2, len(sn) - 3
    else:
        start, end = 3, len(sn) - 4
    return sn[:start] + "*" + sn[end + 1 :]


def describe_answer(payload):
    """从应答 JSON 里取出设备标识与设备信息，返回 (devId, devInfo dict)。"""
    answer = json.loads(payload.decode("utf-8"))
    dev_info = answer.get("devInfo", {})
    return answer.get("devId", ""), dev_info, answer


def main():
    parser = argparse.ArgumentParser(
        description="发送官方发现请求（组播 CoAP GET）并打印设备应答"
    )
    parser.add_argument("--timeout", type=float, default=DEFAULT_TIMEOUT_SEC,
                        help="等待应答的秒数（默认 5，与官方控制端一致）")
    parser.add_argument("--expect-sn", default=None,
                        help="期望应答 devInfo.sn 对应的完整序列号（按脱敏规则折叠后比对）")
    parser.add_argument("--expect-prod-id", default=None,
                        help="期望应答 devInfo.prodId（原样比对）")
    parser.add_argument("--quiet", action="store_true",
                        help="只输出结论行，不打印应答明细")
    args = parser.parse_args()

    request, token, mid = build_discovery_request()
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 1)
    # 同主机内验证依赖组播回环（发送端默认开启，这里显式声明意图）
    sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_LOOP, 1)
    sock.bind(("0.0.0.0", 0))
    sock.settimeout(args.timeout)

    print(f"[discover] 发送官方发现请求 GET coap://{MULTICAST_ADDR}:{COAP_PORT}/"
          f"{'/'.join(URI_PATH)}?{URI_QUERY[0]}，等待 {args.timeout} 秒……")
    try:
        sock.sendto(request, (MULTICAST_ADDR, COAP_PORT))
    except OSError as err:
        print(f"[discover] 发送失败: {err}")
        return 2

    answers = []
    seen = set()
    deadline = time.monotonic() + args.timeout
    while time.monotonic() < deadline:
        sock.settimeout(max(0.1, deadline - time.monotonic()))
        try:
            data, addr = sock.recvfrom(4096)
        except socket.timeout:
            break
        parsed = parse_coap_response(data, token)
        if parsed is None:
            print(f"[discover] 丢弃无法解析或 token 不符的报文（来自 {addr[0]}:{addr[1]}）")
            continue
        code, mid, payload = parsed
        if code != COAP_CODE_CONTENT:
            print(f"[discover] 忽略非 2.05 Content 应答（code={code}，来自 {addr[0]}:{addr[1]}）")
            continue
        if not payload:
            continue
        # 设备对 NON 组播请求会盲发重传同一应答：同一应答方+报文ID+相同负载只收一次；
        # 同一主机并排的多个实例用同一地址端口应答，靠负载区分（sn/prodId 不同）。
        dedup_key = (addr[0], mid, len(payload), payload[:64])
        if dedup_key in seen:
            continue
        seen.add(dedup_key)
        try:
            dev_id, dev_info, answer = describe_answer(payload)
        except (UnicodeDecodeError, json.JSONDecodeError) as err:
            print(f"[discover] 应答 JSON 解析失败: {err}")
            continue
        answers.append((addr[0], dev_id, dev_info, answer))
        if not args.quiet:
            print(f"[discover] 收到应答，来自 {addr[0]}:{addr[1]}：")
            print(json.dumps(answer, ensure_ascii=False, indent=2))
    sock.close()

    if not answers:
        print("[discover] 未收到任何设备应答")
        return 1

    for sender, dev_id, dev_info, answer in answers:
        sn = dev_info.get("sn", "")
        prod_id = dev_info.get("prodId", "")
        print(f"[discover] 设备标识 devId={dev_id!r}，设备信息 sn={sn!r} prodId={prod_id!r} "
              f"devType={dev_info.get('devType', '')!r} manu={dev_info.get('manu', '')!r} "
              f"protType={dev_info.get('protType', '')} discType={dev_info.get('discType', '')} "
              f"services={json.dumps(answer.get('services', []))} 应答方={sender}")

    if args.expect_prod_id is not None:
        expected = {dev_info.get("prodId", "") for _, _, dev_info, _ in answers}
        if args.expect_prod_id not in expected:
            print(f"[discover] 校验失败：应答中没有 prodId={args.expect_prod_id!r}，实际 {sorted(expected)}")
            return 1
    if args.expect_sn is not None:
        folded = fold_sn(args.expect_sn)
        expected = {dev_info.get("sn", "") for _, _, dev_info, _ in answers}
        if folded not in expected:
            print(f"[discover] 校验失败：应答中没有折叠后的 sn={folded!r}，实际 {sorted(expected)}")
            return 1
    print("[discover] 校验通过：应答包含期望的设备标识与设备信息")
    return 0


if __name__ == "__main__":
    sys.exit(main())
