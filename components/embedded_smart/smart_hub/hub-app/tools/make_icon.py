"""生成应用图标（纯 Python 写 PNG，不依赖第三方库）。

图案：圆角方块底，中间一个圆环加圆点，表示"中枢"。
用法：make_icon.py <输出文件> [尺寸]
"""
import math
import struct
import sys
import zlib

OUT = sys.argv[1]
SIZE = int(sys.argv[2]) if len(sys.argv) > 2 else 216
BACKGROUND = (30, 79, 163)     # 底色：深蓝
FOREGROUND = (255, 255, 255)   # 图案：白
CORNER_RADIUS = SIZE * 0.22
CENTER = (SIZE - 1) / 2
RING_OUTER = SIZE * 0.29
RING_INNER = SIZE * 0.225
DOT_RADIUS = SIZE * 0.085


def inside_rounded_square(x, y):
    radius = CORNER_RADIUS
    corner_x = radius if x < CENTER else SIZE - 1 - radius
    corner_y = radius if y < CENTER else SIZE - 1 - radius
    if (x < radius or x > SIZE - 1 - radius) and (y < radius or y > SIZE - 1 - radius):
        return (x - corner_x) ** 2 + (y - corner_y) ** 2 <= radius ** 2
    return True


def color_at(x, y):
    if not inside_rounded_square(x, y):
        return (0, 0, 0, 0)
    distance = math.hypot(x - CENTER, y - CENTER)
    if distance <= DOT_RADIUS or RING_INNER <= distance <= RING_OUTER:
        return FOREGROUND + (255,)
    return BACKGROUND + (255,)


rows = bytearray()
for y in range(SIZE):
    rows.append(0)  # 行过滤方式：不过滤
    for x in range(SIZE):
        rows += bytes(color_at(x, y))


def chunk(kind, payload):
    body = kind + payload
    return struct.pack('>I', len(payload)) + body + struct.pack('>I', zlib.crc32(body) & 0xFFFFFFFF)


png = b'\x89PNG\r\n\x1a\n'
png += chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0))
png += chunk(b'IDAT', zlib.compress(bytes(rows), 9))
png += chunk(b'IEND', b'')
with open(OUT, 'wb') as f:
    f.write(png)
print('icon:', OUT, SIZE, 'x', SIZE)
