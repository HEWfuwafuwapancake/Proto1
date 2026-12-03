# -*- coding: utf-8 -*-
"""HUD の腕パネルに出す腕のアイコン（白いシルエットの PNG）を作る。

ゲームでは白い部分に腕ごとの色を掛けて描く（src/game/hud.cpp の ARM_THEME_COLORS）。
形を変えたいときは下の draw_〇〇 を直して、もう一度実行する。

使い方（Pillow が要る）:
    py -X utf8 -I tools\\make_arm_icons.py
出力: assets/textures/ui/arm_〇〇.png（128×128。白＋アルファ）
"""
import math
import os
import sys

from PIL import Image, ImageDraw

WORK = 512          # 描くときの大きさ（あとで縮めてふちをなめらかにする）
OUT = 128           # 書き出す大きさ
TILT = 35           # 右上を向かせる角度（度。反時計回り）
ON = 255
OFF = 0
C = WORK // 2


def rounded(d, box, r, fill=ON):
    d.rounded_rectangle(box, radius=r, fill=fill)


def circle(d, x, y, r, fill=ON):
    d.ellipse((x - r, y - r, x + r, y + r), fill=fill)


def draw_tentacle(d):
    # 付け根から先へ細くなりながら、先だけくるりと巻く線に円を並べる。
    steps = 160
    x, y, heading = 40.0, C + 90.0, -0.35
    path = []
    for i in range(steps + 1):
        t = i / steps
        path.append((x, y, 50 * (1.0 - t) + 8, heading))
        heading -= (0.002 + 0.075 * t ** 3)
        x += math.cos(heading) * 3.2
        y += math.sin(heading) * 3.2
    for x, y, r, _ in path:
        circle(d, x, y, r)
    # 吸盤（内側に抜きの丸）
    for i in range(12, 120, 18):
        x, y, r, h = path[i]
        nx, ny = math.sin(h), -math.cos(h)
        circle(d, x - nx * r * 0.45, y - ny * r * 0.45, r * 0.27, OFF)


def draw_hammer(d):
    rounded(d, (50, C - 18, 330, C + 18), 10)
    rounded(d, (300, C - 110, 450, C + 110), 22)
    d.rectangle((285, C - 70, 300, C + 70), fill=ON)
    d.rectangle((330, C - 110, 342, C + 110), fill=OFF)
    d.rectangle((408, C - 110, 420, C + 110), fill=OFF)


def fist(d, x0, y0, s, fill=ON):
    """握りこぶし（右を向く）。x0, y0 は左上、s は大きさの倍率。"""
    def p(x, y):
        return (x0 + x * s, y0 + y * s)
    rounded(d, (*p(90, 40), *p(330, 260)), int(55 * s), fill)
    for i, y in enumerate((70, 125, 180, 232)):
        circle(d, *p(330, y), 34 * s, fill)
    rounded(d, (*p(0, 85), *p(110, 215)), int(20 * s), fill)


def fist_cuts(d, x0, y0, s):
    def p(x, y):
        return (x0 + x * s, y0 + y * s)
    for y in (98, 153, 207):
        d.line((*p(250, y), *p(372, y)), fill=OFF, width=int(10 * s))
    # 親指：上のふちだけ抜いて、指の前に重なって見せる。
    d.line((*p(165, 190), *p(330, 190)), fill=OFF, width=int(10 * s))
    d.line((*p(165, 190), *p(150, 245)), fill=OFF, width=int(10 * s))


def draw_knuckle(d):
    fist(d, 60, C - 150, 1.0)
    fist_cuts(d, 60, C - 150, 1.0)


def draw_laser(d):
    rounded(d, (70, C - 55, 330, C + 45), 24)
    rounded(d, (320, C - 30, 445, C + 20), 10)
    rounded(d, (435, C - 52, 475, C + 42), 10)
    d.polygon([(120, C + 40), (190, C + 40), (175, C + 140), (110, C + 140)], fill=ON)
    for x in (170, 210, 250, 290):
        d.rectangle((x - 6, C - 40, x + 6, C + 30), fill=OFF)


def draw_katana(d):
    # わずかに反った刃
    top, bottom = [], []
    for i in range(41):
        t = i / 40
        x = 170 + t * 320
        y = C - 40 * t * t
        w = 26 * (1.0 - t ** 4)
        top.append((x, y - w))
        bottom.append((x, y + w))
    d.polygon(top + bottom[::-1], fill=ON)
    d.ellipse((140, C - 62, 172, C + 62), fill=ON)
    rounded(d, (30, C - 22, 148, C + 22), 12)
    for x in (55, 90, 125):
        d.polygon([(x, C - 10), (x + 12, C), (x, C + 10), (x - 12, C)], fill=OFF)


def draw_flail(d):
    rounded(d, (30, C - 22, 160, C + 22), 12)
    # 鎖（輪を交互に）
    for i in range(5):
        x = 180 + i * 34
        y = C - 10 * math.sin(i * 0.8)
        if i % 2 == 0:
            d.ellipse((x - 22, y - 14, x + 22, y + 14), outline=ON, width=9)
        else:
            d.ellipse((x - 14, y - 22, x + 14, y + 22), outline=ON, width=9)
    bx, by, br = 390, C - 30, 70
    circle(d, bx, by, br)
    for k in range(10):
        a = k * math.tau / 10
        tip = (bx + math.cos(a) * (br + 42), by + math.sin(a) * (br + 42))
        l = (bx + math.cos(a - 0.22) * (br - 6), by + math.sin(a - 0.22) * (br - 6))
        r = (bx + math.cos(a + 0.22) * (br - 6), by + math.sin(a + 0.22) * (br - 6))
        d.polygon([l, tip, r], fill=ON)


def draw_spear(d):
    d.rectangle((20, C - 11, 380, C + 11), fill=ON)
    rounded(d, (340, C - 24, 380, C + 24), 8)
    d.polygon([(370, C - 46), (500, C), (370, C + 46), (395, C)], fill=ON)
    rounded(d, (40, C - 20, 90, C + 20), 8)


def draw_missile(d):
    rounded(d, (120, C - 48, 390, C + 48), 46)
    d.pieslice((330, C - 48, 470, C + 48), -90, 90, fill=ON)
    d.polygon([(120, C - 40), (185, C - 40), (130, C - 120), (95, C - 120)], fill=ON)
    d.polygon([(120, C + 40), (185, C + 40), (130, C + 120), (95, C + 120)], fill=ON)
    d.polygon([(118, C - 30), (30, C), (118, C + 30)], fill=ON)
    d.polygon([(118, C - 14), (65, C), (118, C + 14)], fill=OFF)
    circle(d, 330, C, 18, OFF)
    d.rectangle((215, C - 48, 228, C + 48), fill=OFF)


def draw_strongest(d):
    # 後ろの光のはじけ（星形）を描き、すき間をあけてこぶしを重ねる。
    points = []
    for k in range(24):
        a = k * math.tau / 24 - math.pi / 2
        r = 240 if k % 2 == 0 else 150
        points.append((C + math.cos(a) * r, C + math.sin(a) * r))
    d.polygon(points, fill=ON)
    circle(d, C, C, 120, OFF)
    for dx in range(-14, 15, 7):
        for dy in range(-14, 15, 7):
            fist(d, 95 + dx, C - 125 + dy, 0.92, OFF)
    fist(d, 95, C - 125, 0.92)
    fist_cuts(d, 95, C - 125, 0.92)


ICONS = {
    "tentacle": draw_tentacle,
    "hammer": draw_hammer,
    "knuckle": draw_knuckle,
    "laser": draw_laser,
    "katana": draw_katana,
    "flail": draw_flail,
    "spear": draw_spear,
    "missile": draw_missile,
    "strongest": draw_strongest,
}


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = os.path.join(root, "assets", "textures", "ui")
    os.makedirs(out_dir, exist_ok=True)
    for name, draw in ICONS.items():
        mask = Image.new("L", (WORK, WORK), OFF)
        draw(ImageDraw.Draw(mask))
        tilt = 0 if name == "strongest" else TILT
        mask = mask.rotate(tilt, resample=Image.BICUBIC, center=(C, C))
        bbox = mask.getbbox()
        if bbox is None:
            sys.exit(f"{name}: 何も描かれていない")
        # 形の外枠に合わせて真ん中に置き直し、少し余白を残して縮める。
        crop = mask.crop(bbox)
        side = int(max(crop.size) * 1.08)
        square = Image.new("L", (side, side), OFF)
        square.paste(crop, ((side - crop.size[0]) // 2, (side - crop.size[1]) // 2))
        alpha = square.resize((OUT, OUT), Image.LANCZOS)
        icon = Image.new("RGBA", (OUT, OUT), (255, 255, 255, 0))
        icon.putalpha(alpha)
        path = os.path.join(out_dir, f"arm_{name}.png")
        icon.save(path)
        print(path)


if __name__ == "__main__":
    main()
