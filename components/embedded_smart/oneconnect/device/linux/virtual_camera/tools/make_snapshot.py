#!/usr/bin/env python3
"""生成取图接口返回的抓拍图 src/snapshot.jpg（需要 Pillow）。

    python device/linux/virtual_camera/tools/make_snapshot.py

虚拟摄像头没有图像来源，取图接口（docs/contracts/snapshot-image.md）返回的是这幅固定的
图片。图片只在改动这个脚本后重新生成，结果入库；构建时由 CMake 转成 C 数组。
画面上写明了它是什么，控制中枢上看到它就知道显示的是虚拟摄像头的抓拍图。
"""

import os

from PIL import Image, ImageDraw, ImageFont

WIDTH, HEIGHT = 640, 360
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "snapshot.jpg")


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:  # 旧版 Pillow 的默认字体不能缩放
        return ImageFont.load_default()


def main():
    image = Image.new("RGB", (WIDTH, HEIGHT), (17, 20, 27))
    draw = ImageDraw.Draw(image)

    # 四角的标记：控制中枢把图片放大显示时，看得出画面是否完整、方向是否正确
    mark = 36
    for x, y in ((0, 0), (WIDTH - mark, 0), (0, HEIGHT - mark), (WIDTH - mark, HEIGHT - mark)):
        draw.rectangle((x, y, x + mark, y + mark), fill=(42, 106, 233))
    draw.rectangle((mark, mark, WIDTH - mark - 1, HEIGHT - mark - 1), outline=(154, 160, 166), width=2)

    title = "VIRTUAL CAMERA"
    sub = "snapshot 640x360 (static image)"
    title_font, sub_font = font(44), font(22)
    for text, text_font, color, top in ((title, title_font, (255, 255, 255), 128),
                                        (sub, sub_font, (154, 160, 166), 196)):
        left, top_, right, bottom = draw.textbbox((0, 0), text, font=text_font)
        draw.text(((WIDTH - (right - left)) // 2, top), text, font=text_font, fill=color)

    image.save(OUT, "JPEG", quality=85)
    print(f"已生成 {os.path.normpath(OUT)}（{os.path.getsize(OUT)} 字节）")


if __name__ == "__main__":
    main()
