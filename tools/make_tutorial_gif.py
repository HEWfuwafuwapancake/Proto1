# -*- coding: utf-8 -*-
"""腕のチュートリアル映像を、ゲームでの流し方どおりに1本の GIF にまとめる（確認用。ゲームでは使わない）。

腕は DEBUG の数字キーの順（1 触手 … 8 ミサイル、9 最強アーム）に並べる。
流し方は今のゲームの設定（src/game/visorhud.cpp の「調整用の値」）をまねる：
  - 出始めはマスクが開ききるまで（0.15 秒）1コマ目で止める（マスクは描かない）
  - 区間が 2 秒に満たなければくり返す（.txt に tap_repeat・hold_repeat があればその回数）。
    くり返しのあいだは、最後のコマと1コマ目で1コマずつ止める（TUTORIAL_SWITCH_FILL = false の見せ方）
  - 単押し → 長押しは 0.28 秒のクロスフェードのあと、長押しの1コマ目で1コマ止める
  - 最後は 0.3 秒そのまま（ゲームでは薄くして消す）
ゲームの設定を変えたら、下の「流し方の値」も合わせる。細かい見た目（マスク・上書き・ゲージ）はまねない。

使い方（Pillow が要る）:
    py -X utf8 -I tools\\make_tutorial_gif.py            # ゲームが今読んでいる組（visorhud.cpp の TUTORIAL_SET）
    py -X utf8 -I tools\\make_tutorial_gif.py v2         # 組を決めて作る
出力: docs/plan/13_腕のチュートリアル映像_再生.gif
"""
import os
import re
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "plan", "13_腕のチュートリアル映像_再生.gif")

# 腕の並び（DEBUG の数字キーの順）：ファイル名・表示名
ARMS = [
    ("arm_tentacle", "1 触手"),
    ("arm_hammer", "2 ハンマー"),
    ("arm_knuckle", "3 ナックル"),
    ("arm_laser", "4 レーザー"),
    ("arm_katana", "5 刀"),
    ("arm_flail", "6 モーニングスター"),
    ("arm_spear", "7 槍"),
    ("arm_missile", "8 ミサイル"),
    ("arm_strongest", "9 最強アーム"),
]

# ---- 流し方の値（visorhud.cpp・armtutorialcalc.h に合わせる） ----
MIN_SECONDS = 2.0       # TUTORIAL_MIN_SECONDS
STILL_FRAMES = 1        # TUTORIAL_HOLD_STILL_FRAMES（くり返しのあいだ・切り替えのあとに止めるコマの数）
SWITCH_FRAMES = 2       # TUTORIAL_SWITCH_FRAMES（クロスフェードの長さ＝この数のコマ＋SWITCH_WIPE_SECONDS）
SWITCH_WIPE_SECONDS = 0.08
REVEAL_SECONDS = 0.15   # 出始めに1コマ目で止める秒数
FADE_SECONDS = 0.3      # 最後にそのまま見せる秒数
REPEAT_MAX = 8          # ARM_TUTORIAL_REPEAT_MAX
CROSSFADE_STEPS = 4     # クロスフェードを何枚で描くか（GIF 用）

# ---- 見た目 ----
HEADER_H = 24
BUTTONS_W = 76
DARK = (15, 23, 38)         # ボタンの列の地（TUTORIAL_SOLID_COLOR）
DIM = (60, 68, 84)          # 今の区間でない方のボタン
WHITE = (255, 255, 255)
PRESSED = (255, 140, 0)     # 押しているときのボタン


def find_font(size):
    for name in ("meiryo.ttc", "YuGothM.ttc", "msgothic.ttc"):
        path = os.path.join(os.environ.get("WINDIR", "C:\\Windows"), "Fonts", name)
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def current_set():
    src = open(os.path.join(ROOT, "src", "game", "visorhud.cpp"), encoding="utf-8-sig").read()
    m = re.search(r'TUTORIAL_SET\s*=\s*"([a-z0-9]+)"', src)
    if not m:
        sys.exit("visorhud.cpp に TUTORIAL_SET が見つかりません")
    return m.group(1)


def read_clip(path):
    clip = {}
    for line in open(path, encoding="utf-8-sig"):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        key, *vals = line.split()
        clip[key] = [int(v) for v in vals]
    return clip


def repeat_count(frames, fps, gap_frames):
    """ArmTutorialCalcRepeatCount と同じ：くり返しのあいだも数えて MIN_SECONDS に届く最小の回数。"""
    n = 1
    while n < REPEAT_MAX and n * frames + (n - 1) * gap_frames < MIN_SECONDS * fps:
        n += 1
    return n


def pressed(clip, name, frame):
    return any(p <= frame < r for p, r in zip(clip[name + "_press"], clip[name + "_release"]))


def section_timeline(clip, name, start):
    """区間（tap / hold）のコマを（シートのコマ, 押しているか, 秒数）の並びにする。"""
    fps = clip["fps"][0]
    frames = clip[name + "_frames"][0]
    gap = STILL_FRAMES * 2
    repeat = clip.get(name + "_repeat", [0])[0] or repeat_count(frames, fps, gap)
    out = []
    for loop in range(repeat):
        if loop > 0:
            # くり返しのあいだ：最後のコマ → 1コマ目で止める
            out.append((start + frames - 1, False, STILL_FRAMES / fps))
            out.append((start, False, STILL_FRAMES / fps))
        for f in range(frames):
            out.append((start + f, pressed(clip, name, f), 1.0 / fps))
    return out


def main():
    set_name = sys.argv[1] if len(sys.argv) > 1 else current_set()
    folder = os.path.join(ROOT, "assets", "textures", "tutorial", set_name)
    font = find_font(14)
    small = find_font(12)
    frames, durations = [], []

    for stem, label in ARMS:
        clip = read_clip(os.path.join(folder, stem + ".txt"))
        sheet = Image.open(os.path.join(folder, stem + ".png")).convert("RGB")
        fw, fh, cols, fps = clip["frame_width"][0], clip["frame_height"][0], clip["columns"][0], clip["fps"][0]
        tap_frames = clip["tap_frames"][0]

        def cell(i):
            x, y = (i % cols) * fw, (i // cols) * fh
            return sheet.crop((x, y, x + fw, y + fh))

        def compose(video, hold, push):
            img = Image.new("RGB", (fw + BUTTONS_W, fh + HEADER_H), DARK)
            img.paste(video, (0, HEADER_H))
            d = ImageDraw.Draw(img)
            d.text((6, 3), f"{label}（組 {set_name}）", font=font, fill=WHITE)
            # ボタンの列：上が単押し、下が長押し。今の区間を明るく、押している間はオレンジ
            for row, (text, active) in enumerate((("単押し", not hold), ("長押し", hold))):
                y0 = HEADER_H + 8 + row * (fh // 2)
                box = (fw + 10, y0, fw + BUTTONS_W - 10, y0 + fh // 2 - 16)
                color = (PRESSED if push else WHITE) if active else DIM
                d.rectangle(box, fill=color)
                d.text((box[0] + 6, box[1] + 14), text, font=small, fill=DARK if active else (120, 128, 144))
            return img

        def add(img, seconds):
            frames.append(img)
            durations.append(max(20, round(seconds * 1000)))

        # 出始め：マスクが開ききるまで1コマ目
        add(compose(cell(0), False, False), REVEAL_SECONDS)
        for i, push, sec in section_timeline(clip, "tap", 0):
            add(compose(cell(i), False, push), sec)
        # 単押し → 長押し：クロスフェード → 長押しの1コマ目で止める
        fade = SWITCH_FRAMES / fps + SWITCH_WIPE_SECONDS
        a, b = cell(tap_frames - 1), cell(tap_frames)
        for k in range(CROSSFADE_STEPS):
            add(compose(Image.blend(a, b, (k + 0.5) / CROSSFADE_STEPS), True, False), fade / CROSSFADE_STEPS)
        add(compose(b, True, False), STILL_FRAMES / fps)
        hold = section_timeline(clip, "hold", tap_frames)
        for i, push, sec in hold:
            add(compose(cell(i), True, push), sec)
        # 最後はそのまま（ゲームでは薄くして消す）
        add(compose(cell(hold[-1][0]), True, False), FADE_SECONDS)

    # 同じ絵が続くところは1枚にまとめる
    merged, merged_d = [], []
    for img, dur in zip(frames, durations):
        if merged and img.tobytes() == merged[-1].tobytes():
            merged_d[-1] += dur
        else:
            merged.append(img)
            merged_d.append(dur)
    merged[0].save(OUT, save_all=True, append_images=merged[1:], duration=merged_d, loop=0, optimize=True)
    print(f"✔ {os.path.relpath(OUT, ROOT)}（組 {set_name}・{len(merged)} 枚・{sum(merged_d) / 1000:.1f} 秒）")


if __name__ == "__main__":
    main()
