"""旅の手帳の絵を作って Assets/UI に書き出す。

    python -I Tools/make_ui.py

素材は使わず、すべて計算で描く。要 Pillow。画面で使う大きさの2倍で作る。
金色は金継ぎの線と、灯のルーレットだけに使う。
"""
import math
import pathlib
import random

from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT = pathlib.Path(__file__).resolve().parent.parent / "Assets" / "UI"


# ---- 下ごしらえ -----------------------------------------------------------

def noise(size, cell, seed):
    """なめらかなむら（0〜255）"""
    rng = random.Random(seed)
    w, h = max(2, size[0] // cell + 2), max(2, size[1] // cell + 2)
    return Image.frombytes("L", (w, h), bytes(rng.randrange(256) for _ in range(w * h))).resize(size, Image.BICUBIC)


def scaled(mask, low, high):
    return mask.point(lambda v: int(low + (high - low) * v / 255))


def paper(size, color, seed, stain=0.5):
    """むら・繊維・しみのある紙の地"""
    rng = random.Random(seed)
    img = Image.new("RGB", size, color)
    for cell, power in ((90, 22), (24, 12), (3, 12)):
        n = noise(size, cell, seed + cell)
        shade = Image.merge("RGB", [scaled(n, 255 - power, 255)] * 3)
        img = ImageChops.multiply(img, shade)
    fiber = Image.new("L", size, 0)
    d = ImageDraw.Draw(fiber)
    for _ in range(size[0] * size[1] // 900):
        x, y, a, r = rng.uniform(0, size[0]), rng.uniform(0, size[1]), rng.uniform(0, 6.3), rng.uniform(4, 13)
        d.line([(x, y), (x + r * math.cos(a), y + r * math.sin(a)), (x + r * 1.7 * math.cos(a + .5), y + r * 1.7 * math.sin(a + .5))], fill=rng.randrange(10, 46))
    img.paste((96, 70, 44), (0, 0), fiber)
    # 水じみ。縁だけが濃く残る
    spot = Image.new("L", size, 0)
    d = ImageDraw.Draw(spot)
    for _ in range(int(bool(stain) + size[0] * size[1] / 160000 * stain)):
        x, y, r = rng.uniform(0, size[0]), rng.uniform(0, size[1]), rng.uniform(40, 110)
        ring = [(x + (r + rng.uniform(-4, 4)) * math.cos(t / 24 * 6.283), y + (r * .8 + rng.uniform(-4, 4)) * math.sin(t / 24 * 6.283)) for t in range(24)]
        d.polygon(ring, fill=26)
        d.line(ring + ring[:1], fill=70, width=3)
    img.paste((120, 84, 48), (0, 0), spot.filter(ImageFilter.GaussianBlur(2.2)))
    return img


def ragged(a, b, rng, rough, step=7):
    """a から b への、破れた線"""
    n = max(2, int(math.dist(a, b) / step))
    nx, ny = -(b[1] - a[1]) / math.dist(a, b), (b[0] - a[0]) / math.dist(a, b)
    out, drift = [], 0.0
    for i in range(n):
        drift = drift * .86 + rng.uniform(-rough, rough) * .6
        k = drift + rng.uniform(-rough, rough) * .35
        t = i / n
        out.append((a[0] + (b[0] - a[0]) * t + nx * k, a[1] + (b[1] - a[1]) * t + ny * k))
    return out


def outline(corners, rough, seed):
    """rough は辺ごとの荒さ（0 ならまっすぐ切った辺）"""
    rng = random.Random(seed)
    pts = []
    for i, c in enumerate(corners):
        pts += ragged(c, corners[(i + 1) % len(corners)], rng, rough[i]) if rough[i] else [c]
    return pts


def mask_of(size, pts):
    big = Image.new("L", (size[0] * 2, size[1] * 2), 0)
    ImageDraw.Draw(big).polygon([(x * 2, y * 2) for x, y in pts], fill=255)
    return big.resize(size, Image.LANCZOS)


def lay(body, mask, shadow=(5, 9, 9, 120), core=True):
    """紙を切り抜き、破れ目の白い芯と、落ちる影を付ける"""
    size = body.size
    body = body.copy()
    if core:
        inner = mask.filter(ImageFilter.MinFilter(7)).filter(ImageFilter.GaussianBlur(1))
        rim = ImageChops.subtract(mask, inner)
        body.paste((247, 242, 230), (0, 0), scaled(rim, 0, 215))
    edge = ImageChops.subtract(mask, mask.filter(ImageFilter.GaussianBlur(16)))
    body.paste((110, 78, 46), (0, 0), scaled(edge, 0, 120))
    dx, dy, blur, alpha = shadow
    shade = ImageChops.offset(mask, dx, dy).filter(ImageFilter.GaussianBlur(blur))
    out = Image.new("RGBA", size, (22, 14, 8, 0))
    out.putalpha(scaled(shade, 0, alpha))
    top = body.convert("RGBA")
    top.putalpha(mask)
    return Image.alpha_composite(out, top)


def worn(mask, seed, keep=0.82):
    """かすれ。インクの乗りにむらを付ける"""
    grain = ImageChops.lighter(noise(mask.size, 3, seed), noise(mask.size, 17, seed + 1))
    gate = grain.point(lambda v: 255 if v > 255 * (1 - keep) else int(v * 1.2))
    return ImageChops.multiply(mask, gate.filter(ImageFilter.GaussianBlur(.7)))


def ink(mask):
    out = Image.new("RGBA", mask.size, (255, 255, 255, 0))
    out.putalpha(mask)
    return out


def save(name, img):
    img.save(OUT / (name + ".png"))
    print(name, img.size)


# ---- 部品 ------------------------------------------------------------------

def scraps():
    """プレイヤーの紙片。4枚とも、紙の種類も破れ方も違う"""
    w, h = 620, 156
    looks = [((231, 218, 188), "rule"), ((214, 200, 170), "plain"), ((226, 222, 206), "grid"), ((205, 182, 142), "stub")]
    for i, (color, kind) in enumerate(looks):
        body = paper((w, h), color, 40 + i)
        d = ImageDraw.Draw(body)
        if kind == "rule":
            for y in range(38, h, 34):
                d.line([(0, y), (w, y + 2)], fill=(176, 184, 186), width=2)
            d.line([(74, 0), (71, h)], fill=(196, 136, 124), width=2)
        elif kind == "grid":
            for x in range(0, w, 26):
                d.line([(x, 0), (x + 1, h)], fill=(196, 203, 200), width=1)
            for y in range(6, h, 26):
                d.line([(0, y), (w, y)], fill=(196, 203, 200), width=1)
        elif kind == "stub":
            for y in range(20, h - 10, 12):
                d.line([(w - 52, y), (w - 52, y + 6)], fill=(120, 92, 60), width=3)
        tilt = (6, -5, 3, -8)[i]
        corners = [(10, 14 + max(0, -tilt)), (w - 24, 12 + max(0, tilt)), (w - 18 - abs(tilt), h - 24), (10, h - 20 - max(0, tilt))]
        rough = [(0, 5, 2.2, 0), (2.6, 4, 0, 0), (0, 2.5, 5, 0), (0, 0, 0, 0)][i]
        pts = outline(corners, rough, 60 + i)
        if kind == "stub":      # 切符の切り込み
            m = mask_of((w, h), pts)
            ImageDraw.Draw(m).ellipse((w - 66, 0, w - 38, 26), fill=0)
            ImageDraw.Draw(m).ellipse((w - 66, h - 38, w - 38, h - 10), fill=0)
        else:
            m = mask_of((w, h), pts)
        save(f"Scrap{i}", lay(body, m, core=kind != "stub"))


def page():
    """伝言を書く、破り取った1枚。下は画面の外へはみ出す"""
    w, h = 1660, 300
    body = paper((w, h), (236, 226, 202), 5, stain=.8)
    d = ImageDraw.Draw(body)
    for y in range(112, h, 62):
        d.line([(0, y + 4), (w, y)], fill=(186, 190, 184), width=2)
    # 折り目
    for x in (560, 1130):
        d.line([(x, 0), (x + 8, h)], fill=(214, 202, 176), width=3)
        d.line([(x + 4, 0), (x + 12, h)], fill=(246, 239, 222), width=2)
    pts = outline([(22, 46), (w - 60, 22), (w - 26, h), (6, h)], (6, 4, 0, 2.5), 8)
    m = mask_of((w, h), pts)
    # 綴じ穴を破った跡
    md = ImageDraw.Draw(m)
    for k, x in enumerate(range(90, w - 120, 92)):
        y = 52 - x * 24 / w
        md.ellipse((x, y, x + 20, y + 20), fill=0)
        if k % 3:
            md.polygon([(x + 5, y + 8), (x + 15, y + 8), (x + 13 + k % 5, y - 30), (x + 7 - k % 4, y - 30)], fill=0)
    save("Page", lay(body, m, shadow=(4, -3, 12, 130)))


def calendar():
    """日めくり"""
    w, h = 300, 350
    base = Image.new("RGBA", (w, h))
    for k in range(4):          # 下に重なった紙の束
        body = paper((w, h), (222 - k * 4, 212 - k * 5, 188 - k * 6), 70 + k, stain=0)
        o = (3 - k) * 4
        m = mask_of((w, h), outline([(20 + o, 40), (270 + o // 2, 40), (268 + o // 2, 312 + o), (22 + o, 310 + o)], (0, 0, 1.2, 0), 74 + k))
        base = Image.alpha_composite(base, lay(body, m, shadow=(2, 4, 5, 110), core=False))
    d = ImageDraw.Draw(base)
    # 綴じ金具のついた台紙
    d.polygon([(14, 26), (276, 22), (278, 62), (15, 64)], fill=(112, 58, 48, 255))
    strap = paper((w, h), (150, 78, 62), 79, stain=0)
    sm = mask_of((w, h), [(14, 26), (276, 22), (278, 62), (15, 64)])
    base.paste(strap, (0, 0), sm)
    for x in (62, 226):
        d.ellipse((x - 8, 34, x + 8, 50), fill=(66, 54, 44, 255))
        d.arc((x - 9, 8, x + 9, 46), 170, 370, fill=(94, 88, 80, 255), width=5)
    save("Calendar", base)
    # ちぎれて落ちる1枚
    body = paper((w, h), (226, 216, 192), 70, stain=0)
    save("CalendarSheet", lay(body, mask_of((w, h), outline([(20, 66), (270, 62), (268, 312), (22, 310)], (5, 0, 1.2, 0), 88)), shadow=(6, 10, 8, 90)))


def tag():
    """紐で下がる荷札。穴が回転の中心になる"""
    w, h = 560, 190
    body = paper((w, h), (200, 164, 112), 90, stain=.4)
    d = ImageDraw.Draw(body)
    d.line([(128, 44), (w - 40, 40)], fill=(128, 60, 48), width=3)
    d.line([(128, h - 48), (w - 40, h - 44)], fill=(128, 60, 48), width=3)
    m = mask_of((w, h), outline([(22, 70), (78, 22), (w - 22, 20), (w - 20, h - 30), (78, h - 28), (22, h - 76)], (0, 0, 1.4, 0, 0, 0), 91))
    ImageDraw.Draw(m).ellipse((58, 84, 82, 108), fill=0)
    img = lay(body, m)
    d = ImageDraw.Draw(img)
    d.ellipse((46, 72, 94, 120), outline=(122, 50, 40, 255), width=10)
    save("Tag", img)
    # 紐。2本をよる
    sw, sh = 60, 420
    s = Image.new("RGBA", (sw, sh))
    d = ImageDraw.Draw(s)
    for y in range(sh):
        sway = 7 * math.sin(y / 70)
        for k in (0, 1):
            x = sw / 2 + sway + 3 * math.sin(y / 5 + k * math.pi)
            c = 150 + int(40 * math.cos(y / 5 + k * math.pi))
            d.ellipse((x - 3, y - 2, x + 3, y + 2), fill=(c, int(c * .86), int(c * .64), 255))
    save("String", s)


def tape():
    """マスキングテープ"""
    for i, (w, base, stripe) in enumerate(((900, (186, 198, 184), (196, 207, 193)), (560, (214, 184, 166), (221, 194, 177)))):
        h = 76
        body = paper((w, h), base, 100 + i, stain=0)
        d = ImageDraw.Draw(body)
        for x in range(-h, w, 34):
            d.line([(x, h), (x + h, 0)], fill=stripe, width=9)
        rng = random.Random(102 + i)
        left = [(12 + rng.uniform(0, 8) * (k % 2), h - 8 - k * 7.5) for k in range(9)]
        right = [(w - 20 + rng.uniform(0, 9) * (k % 2), 8 + k * 7.5) for k in range(9)]
        img = lay(body, mask_of((w, h), left + right), shadow=(1, 2, 2, 70), core=False)
        img.putalpha(scaled(img.getchannel("A"), 0, 232))
        save(f"Tape{i}", img)


def stamp():
    """消印。白で作り、使うときに色を付ける"""
    s = 300
    m = Image.new("L", (s * 2, s * 2), 0)
    d = ImageDraw.Draw(m)
    c = s
    d.ellipse((c - 250, c - 250, c + 250, c + 250), outline=255, width=17)
    d.ellipse((c - 176, c - 176, c + 176, c + 176), outline=255, width=7)
    for k in range(40):
        a = k / 40 * 6.283
        if abs(math.sin(a)) < .2:
            continue
        r0, r1 = 196, 218 if k % 5 else 230
        d.line([(c + r0 * math.cos(a), c + r0 * math.sin(a)), (c + r1 * math.cos(a), c + r1 * math.sin(a))], fill=255, width=7)
    for side in (-1, 1):       # 星のかわりの、小さな灯
        x = c + side * 212
        d.polygon([(x, c - 20), (x + 11, c + 4), (x, c + 18), (x - 11, c + 4)], fill=255)
    save("Postmark", ink(worn(m.resize((s, s), Image.LANCZOS), 110, .86)))


def marks():
    """インクの下線と指の跡。3枚ずつ描き、切り替えて揺らす"""
    w, h = 460, 34
    sheet = Image.new("RGBA", (w, h * 3), (255, 255, 255, 0))
    for f in range(3):
        rng = random.Random(120 + f)
        m = Image.new("L", (w * 2, h * 2), 0)
        d = ImageDraw.Draw(m)
        for pas in range(2):
            y, last = h + pas * 9 - 4, None
            for x in range(12, w * 2 - 14 - pas * 190, 5):
                t = x / (w * 2)
                y += rng.uniform(-.8, .8) - (y - h - pas * 9 + 4) * .06
                r = (5.2 - pas * 1.8) * (1 - .62 * t) * rng.uniform(.8, 1.1)
                yy = y + math.sin(t * 5 + pas) * 4
                if last:
                    d.line([last, (x, yy)], fill=255, width=max(2, int(r * 2)))
                last = (x, yy)
        sheet.paste(ink(worn(m.resize((w, h), Image.LANCZOS), 124, .94)), (0, f * h))
    save("Underline", sheet)
    s = 84
    sheet = Image.new("RGBA", (s * 4, s), (255, 255, 255, 0))
    for f in range(4):         # 指紋。渦の向きと形を変える
        m = Image.new("L", (s * 3, s * 3), 0)
        d = ImageDraw.Draw(m)
        rng = random.Random(130 + f)
        c = s * 1.5
        for r in range(8, 112, 13):
            pts = []
            for k in range(61):
                a = k / 60 * 6.283
                q = r * (1 + .10 * math.sin(a * 2 + f) + .05 * math.sin(a * 5 + r * .05)) + k / 60 * 13
                pts.append((c + q * .78 * math.cos(a), c + (f - 1.5) * 4 + q * math.sin(a)))
            cut = rng.randrange(6, 30)
            d.line(pts[:cut], fill=255, width=7)
            d.line(pts[cut + 2:], fill=255, width=7)
        sheet.paste(ink(worn(m.resize((s, s), Image.LANCZOS), 134 + f, .8)), (f * s, 0))
    save("Thumb", sheet)


def bowl():
    """割れた器。欠片が1つずつ戻り、金で継がれていく（10段階）"""
    s, count = 300, 9
    shape = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(shape)
    cx, top = s / 2, 104
    side = [(cx + 108 * math.cos(t), top + 128 * max(0, math.sin(t)) ** .82) for t in [k / 60 * math.pi for k in range(61)]]
    d.polygon(side, fill=255)
    d.ellipse((cx - 108, top - 32, cx + 108, top + 32), fill=255)
    d.polygon([(cx - 42, top + 118), (cx + 42, top + 118), (cx + 36, top + 142), (cx - 36, top + 142)], fill=255)
    # 釉薬
    glaze = paper((s, s), (148, 172, 162), 150, stain=0)
    for dx, power in ((-60, 90), (80, 130)):
        light = Image.new("L", (s, s), 0)
        ImageDraw.Draw(light).ellipse((cx + dx - 46, top - 10, cx + dx + 46, top + 130), fill=power)
        glaze.paste((222, 232, 222) if dx < 0 else (66, 84, 84), (0, 0), light.filter(ImageFilter.GaussianBlur(26)))
    gd = ImageDraw.Draw(glaze)
    gd.ellipse((cx - 101, top - 27, cx + 101, top + 27), fill=(92, 112, 108))
    gd.chord((cx - 92, top - 14, cx + 92, top + 27), 0, 180, fill=(122, 142, 134))
    gd.polygon([(cx - 42, top + 121), (cx + 42, top + 121), (cx + 36, top + 142), (cx - 36, top + 142)], fill=(134, 98, 72))
    for k in range(7):         # 貫入のかわりの、細い筆の線
        gd.arc((cx - 104, top - 8 + k * 2, cx + 104, top + 74 + k * 2), 20, 160, fill=(120, 148, 142))
    # ぎざぎざの割れ目。点をずらしてから、いちばん近い種を選ぶ
    rng = random.Random(157)
    seeds = [(cx - 78, top + 8), (cx - 16, top - 18), (cx + 70, top - 2), (cx - 62, top + 62), (cx + 2, top + 30), (cx + 66, top + 52), (cx - 34, top + 112), (cx + 16, top + 88), (cx + 46, top + 108)]
    nx, ny = noise((s, s), 20, 151).load(), noise((s, s), 20, 152).load()
    owner, sp = [[-1] * s for _ in range(s)], shape.load()
    for y in range(s):
        for x in range(s):
            if sp[x, y] > 8:
                px, py = x + (nx[x, y] - 128) * .11, y + (ny[x, y] - 128) * .11
                owner[y][x] = min(range(count), key=lambda i: (px - seeds[i][0]) ** 2 + (py - seeds[i][1]) ** 2)
    pieces = []
    for i in range(count):
        m = Image.new("L", (s, s), 0)
        mp = m.load()
        for y in range(s):
            for x in range(s):
                if owner[y][x] == i:
                    mp[x, y] = sp[x, y]
        pieces.append(m)
    order = [6, 7, 8, 4, 3, 5, 0, 2, 1]
    dull = ImageChops.multiply(glaze, Image.new("RGB", (s, s), (205, 192, 176)))
    dull = Image.blend(dull, dull.convert("L").convert("RGB"), .75)
    atlas = Image.new("RGBA", (s * 5, s * 2))
    for stage in range(10):
        img = Image.new("RGBA", (s, s))
        ground = Image.new("L", (s, s), 0)
        ImageDraw.Draw(ground).ellipse((cx - 96, top + 126, cx + 96, top + 156), fill=130)
        shade = Image.new("RGBA", (s, s), (16, 10, 6, 0))
        shade.putalpha(ground.filter(ImageFilter.GaussianBlur(9)))
        img = Image.alpha_composite(img, shade)
        joined = set(order[:stage])
        for i in [k for k in range(count) if k not in joined] + list(joined):
            piece = (glaze if i in joined else dull).convert("RGBA")
            piece.putalpha(pieces[i])
            if i not in joined:
                r2 = random.Random(160 + i)
                ox, oy = seeds[i][0] - cx, seeds[i][1] - (top + 60)
                piece = piece.rotate(r2.uniform(-16, 16), Image.BICUBIC, center=seeds[i])
                piece = ImageChops.offset(piece, int(ox * .22), int(oy * .2 + 6))
            img = Image.alpha_composite(img, piece)
        # 継いだ欠片どうしの境目に金を引く
        seam = Image.new("L", (s, s), 0)
        q = seam.load()
        for y in range(1, s):
            for x in range(1, s):
                a = owner[y][x]
                for b in (owner[y][x - 1], owner[y - 1][x]):
                    if a >= 0 and b >= 0 and a != b and a in joined and b in joined:
                        q[x, y] = 255
        seam = seam.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(.9))
        img.paste((118, 78, 22, 255), (1, 2), seam)
        img.paste((222, 172, 74, 255), (0, 0), seam)
        shine = ImageChops.multiply(seam, noise((s, s), 14, 170).point(lambda v: 255 if v > 168 else 0).filter(ImageFilter.GaussianBlur(2)))
        img.paste((255, 234, 168, 255), (0, 0), shine)
        atlas.paste(img, (stage % 5 * s, stage // 5 * s))
    save("Bowl", atlas)


def wheel():
    """お金のルーレット。12枚の紙を継いだ輪と、革の針"""
    s, n = 860, 12
    c = s / 2
    looks = {
        "Income": [(226, 216, 186), (178, 194, 168), (232, 222, 196), (204, 190, 154)],
        "Loss": [(196, 192, 182), (158, 152, 148), (206, 198, 186), (176, 128, 110)],
        "Torch": [(236, 224, 190), (220, 178, 96), (230, 214, 176), (204, 160, 92)],
        "Card": [(222, 218, 204), (170, 186, 198), (230, 224, 210), (186, 172, 196)],
        "Leap": [(214, 226, 232), (236, 234, 228), (178, 204, 220), (236, 234, 228)],
    }
    for name, colors in looks.items():
        img = Image.new("RGBA", (s, s))
        shade = Image.new("L", (s, s), 0)
        ImageDraw.Draw(shade).ellipse((30, 40, s - 26, s - 14), fill=150)
        drop = Image.new("RGBA", (s, s), (18, 10, 6, 0))
        drop.putalpha(shade.filter(ImageFilter.GaussianBlur(14)))
        img = Image.alpha_composite(img, drop)
        rng = random.Random(len(name))
        for i in range(n):      # 1枚ずつ手で切ったように、縁の長さと継ぎ目をずらす
            a0, a1 = (i - .5) / n * 360 - 90, (i + .5) / n * 360 - 90
            r = c - 34 + rng.uniform(-5, 5)
            pts = [(c, c)] + [(c + r * math.cos(math.radians(a)), c + r * math.sin(math.radians(a))) for a in [a0 + (a1 - a0) * k / 14 + rng.uniform(-.25, .25) for k in range(15)]]
            body = paper((s, s), colors[i % len(colors)], 300 + i, stain=.1)
            img = Image.alpha_composite(img, lay(body, mask_of((s, s), pts), shadow=(2, 3, 4, 90), core=False))
        d = ImageDraw.Draw(img)
        for i in range(n):      # 縁の鋲。針がここを弾く
            a = math.radians((i + .5) / n * 360 - 90)
            x, y = c + (c - 46) * math.cos(a), c + (c - 46) * math.sin(a)
            d.ellipse((x - 10, y - 8, x + 10, y + 12), fill=(40, 30, 24, 150))
            d.ellipse((x - 9, y - 10, x + 9, y + 8), fill=(94, 84, 76, 255))
            d.ellipse((x - 5, y - 8, x + 1, y - 2), fill=(170, 160, 148, 255))
        hub = mask_of((s, s), [(c + (92 + rng.uniform(-2, 2)) * math.cos(k / 40 * 6.283), c + (92 + rng.uniform(-2, 2)) * math.sin(k / 40 * 6.283)) for k in range(40)])
        img = Image.alpha_composite(img, lay(paper((s, s), (128, 78, 58), 320, stain=0), hub, shadow=(2, 4, 6, 130), core=False))
        d = ImageDraw.Draw(img)
        for k in range(26):     # 革の縫い目
            a = k / 26 * 6.283
            d.line([(c + 76 * math.cos(a), c + 76 * math.sin(a)), (c + 76 * math.cos(a + .13), c + 76 * math.sin(a + .13))], fill=(216, 190, 150, 255), width=4)
        # 羅針盤の星
        for k in range(8):
            a, big = k / 8 * 6.283, 56 if k % 2 == 0 else 30
            tip = (c + big * math.cos(a), c + big * math.sin(a))
            for side, tone in ((.3, (232, 214, 178, 255)), (-.3, (176, 146, 108, 255))):
                d.polygon([(c, c), tip, (c + 16 * math.cos(a + side * 1.3), c + 16 * math.sin(a + side * 1.3))], fill=tone)
        save("Wheel" + name, img)
    w, h = 92, 184
    body = paper((w, h), (112, 46, 36), 330, stain=0)
    m = mask_of((w, h), [(18, 20), (46, 8), (74, 20), (78, 60), (46, 170), (14, 60)])
    img = lay(body, m, shadow=(3, 6, 5, 140), core=False)
    d = ImageDraw.Draw(img)
    d.ellipse((34, 26, 58, 50), fill=(74, 66, 60, 255))
    d.ellipse((38, 29, 48, 38), fill=(172, 164, 152, 255))
    save("Needle", img)


def sheet():
    """手帳から破った1枚。投資や売却の切符を挟む"""
    w, h = 1020, 1120
    body = paper((w, h), (232, 221, 196), 400, stain=.5)
    d = ImageDraw.Draw(body)
    for y in range(230, h, 62):
        d.line([(0, y), (w, y + 3)], fill=(190, 192, 184), width=2)
    m = mask_of((w, h), outline([(26, 34), (w - 34, 22), (w - 46, h - 40), (34, h - 28)], (0, 2, 6, 5), 401))
    md = ImageDraw.Draw(m)
    for y in range(90, h - 80, 88):
        md.ellipse((46, y, 68, y + 22), fill=0)
    save("Sheet", lay(body, m, shadow=(8, 14, 14, 150)))


def tickets():
    """切符と、もぎ取られる半券。3色と、色を掛けて使う白（3番）"""
    h = 124
    for i, color in enumerate(((216, 190, 170), (190, 202, 190), (214, 204, 170), (240, 236, 226))):
        for name, w in (("Ticket", 772), ("TicketStub", 136)):
            body = paper((w, h), color, 410 + i, stain=.2)
            d = ImageDraw.Draw(body)
            line = tuple(int(c * .62) for c in color)
            left = name == "Ticket"
            d.rectangle((24 if left else 10, 18, w - 12 if left else w - 26, h - 24), outline=line, width=3)
            if left:            # 紙幣のような細かい波
                for k in range(9):
                    pts = [(x, h / 2 + 30 * math.sin(x / 46 + k * .35) * math.sin(x / 210)) for x in range(34, w - 20, 6)]
                    d.line(pts, fill=tuple(int(c * .91) for c in color), width=2)
            m = mask_of((w, h), [(12, 8), (w - (0 if left else 14), 8), (w - (0 if left else 14), h - 14), (12 if left else 0, h - 14)] if left else [(0, 8), (w - 14, 8), (w - 14, h - 14), (0, h - 14)])
            md = ImageDraw.Draw(m)
            x = w if left else 0
            for y in range(10, h, 14):      # ミシン目
                md.ellipse((x - 5, y - 4, x + 5, y + 4), fill=0)
            for y in range(24, h - 20, 20):
                x = 12 if left else w - 14
                md.ellipse((x - 6, y - 6, x + 6, y + 6), fill=0)
            save(f"{name}{i}", lay(body, m, shadow=(3, 5, 5, 120), core=False))


def postcards():
    """絵葉書。上に刷りのずれた風景、下に書く所"""
    w, h = 320, 436
    skies = [((206, 190, 160), (150, 120, 92)), ((168, 188, 190), (84, 116, 128)), ((218, 178, 150), (142, 84, 70)), ((190, 198, 170), (96, 116, 92))]
    for i, (sky, land) in enumerate(skies):
        rng = random.Random(430 + i)
        art = paper((w, h), sky, 430 + i, stain=0)
        d = ImageDraw.Draw(art)
        top, low = 34, 232
        d.ellipse((190 - i * 30, 58, 244 - i * 30, 112), fill=tuple(min(255, c + 34) for c in sky))
        for layer in range(3):
            tone = tuple(int(s + (l - s) * (layer + 1) / 3) for s, l in zip(sky, land))
            base = 138 + layer * 28
            if i == 1:          # 海と帆
                pts = [(x, base + 4 * math.sin(x / 13 + layer * 2)) for x in range(0, w + 1, 8)]
            elif i == 2:        # 町並み
                pts, x = [], 0
                while x < w:
                    step, y = rng.randrange(22, 46), base - rng.randrange(6, 50) + 16
                    pts += [(x, y), (x + step / 2, y - rng.choice((0, 16, 26))), (x + step, y)]
                    x += step
            else:               # 山なみ／丘
                pts = [(x, base - (46 if i == 0 else 18) * abs(math.sin(x / (44 + layer * 12) + layer * 1.7 + i)) + rng.uniform(-3, 3)) for x in range(0, w + 1, 10)]
            d.polygon(pts + [(w, h), (0, h)], fill=tone)
        dark = tuple(int(c * .55) for c in land)
        if i == 1:
            d.polygon([(120, 178), (206, 178), (190, 200), (134, 200)], fill=dark)
            d.polygon([(164, 88), (164, 170), (214, 170)], fill=(236, 226, 204))
            d.polygon([(158, 100), (158, 170), (124, 170)], fill=(222, 208, 180))
        elif i == 3:
            for x in range(70, 260, 34):        # 列柱
                d.rectangle((x, 126, x + 13, 206), fill=(226, 216, 190))
            d.polygon([(58, 126), (162, 84), (266, 126)], fill=(214, 202, 172))
        body = paper((w, h), (236, 227, 206), 440 + i, stain=.3)
        window = mask_of((w, h), [(30, top), (w - 36, top), (w - 36, low), (30, low)])
        body.paste(Image.blend(art, paper((w, h), sky, 1, stain=0), .12), (0, 0), window)
        d = ImageDraw.Draw(body)
        d.line([(34, 296), (w - 40, 296)], fill=(170, 150, 120), width=2)
        m = mask_of((w, h), outline([(14, 14), (w - 20, 14), (w - 20, h - 22), (14, h - 22)], (0, 0, 0, 0), 445))
        save(f"Postcard{i}", lay(body, m, shadow=(5, 9, 8, 140), core=False))


def memories():
    """記憶のカードの表と裏、記憶の地の白いページ"""
    w, h = 720, 530
    mask = mask_of((w, h), [(16, 14), (696, 14), (696, 504), (16, 504)])
    front = paper((w, h), (240, 234, 218), 700, stain=.1)
    ImageDraw.Draw(front).rectangle((43, 41, 668, 458), fill=(226, 218, 198))      # 写真（624 x 416）を貼る所
    card = lay(front, mask, shadow=(5, 9, 8, 140), core=False)
    save("CardFront", card)
    # 写真の上に重ねる枠。写真の縁は、傾けてもぎざつかないように、枠の側をぼかして隠す
    hole = Image.new("L", card.size, 255)
    ImageDraw.Draw(hole).rectangle((47, 45, 664, 454), fill=0)
    hole = hole.filter(ImageFilter.GaussianBlur(1.4))
    frame = card.copy()
    frame.putalpha(ImageChops.multiply(hole, card.getchannel("A").point(lambda a: 255 if a == 255 else 0)))
    save("CardFrame", frame)
    back = paper((w, h), (232, 222, 198), 701, stain=.6)
    d = ImageDraw.Draw(back)
    d.line([(366, 60), (366, 460)], fill=(150, 130, 100), width=3)
    for y in (250, 310, 370, 430):
        d.line([(410, y), (660, y)], fill=(160, 140, 110), width=2)
    d.rectangle((570, 48, 664, 160), outline=(150, 130, 100), width=3)
    save("CardBack", lay(back, mask, shadow=(5, 9, 8, 140), core=False))
    w, h = 1960, 1120
    body = paper((w, h), (246, 244, 238), 702, stain=0)
    body = Image.blend(body, Image.new("RGB", (w, h), (246, 244, 238)), .6)
    save("Quiet", lay(body, mask_of((w, h), [(26, 26), (w - 36, 26), (w - 36, h - 34), (26, h - 34)]), shadow=(8, 16, 16, 150), core=False))


def longtag():
    """メニューの荷札"""
    w, h = 840, 140
    body = paper((w, h), (204, 172, 124), 450, stain=.4)
    d = ImageDraw.Draw(body)
    d.line([(116, h - 34), (w - 40, h - 32)], fill=(128, 60, 48), width=3)
    m = mask_of((w, h), outline([(16, 46), (58, 10), (w - 20, 12), (w - 18, h - 22), (58, h - 20), (16, h - 54)], (0, 0, 1.4, 0, 0, 0), 451))
    ImageDraw.Draw(m).ellipse((46, 54, 68, 76), fill=0)
    img = lay(body, m)
    ImageDraw.Draw(img).ellipse((37, 45, 77, 85), outline=(122, 50, 40, 255), width=8)
    save("TagLong", img)


def spread():
    """手帳の見開き"""
    w, h = 1960, 1120
    img = Image.new("RGBA", (w, h))
    cover = paper((w, h), (96, 58, 44), 460, stain=0)
    img = Image.alpha_composite(img, lay(cover, mask_of((w, h), [(26, 26), (w - 36, 22), (w - 32, h - 34), (30, h - 30)]), shadow=(8, 16, 16, 170), core=False))
    for side in (0, 1):
        for k in range(3):      # 重なった紙の小口
            o = 20 - k * 7
            x0, x1 = (48 - o // 3, w // 2) if side == 0 else (w // 2, w - 54 + o // 3)
            body = paper((w, h), (236 - k, 226 - k, 204), 462 + side * 3 + k, stain=.35)
            if k == 2:
                d = ImageDraw.Draw(body)
                for y in range(150, h, 62):
                    d.line([(0, y), (w, y + 2)], fill=(196, 198, 188), width=2)
                # 綴じ目へ沈む影
                grad = Image.new("L", (w, h), 0)
                gd = ImageDraw.Draw(grad)
                for x in range(150):
                    gd.line([(w // 2 + (x if side else -x), 0), (w // 2 + (x if side else -x), h)], fill=int(120 * (1 - x / 150) ** 2))
                body.paste((84, 60, 40), (0, 0), grad)
            m = mask_of((w, h), [(x0, 46 + o // 2), (x1, 40 + o // 2), (x1, h - 60 + o // 2), (x0, h - 54 + o // 2)])
            img = Image.alpha_composite(img, lay(body, m, shadow=(0, 2, 3, 90), core=False))
    d = ImageDraw.Draw(img)
    for y in range(110, h - 110, 120):      # 綴じ糸
        d.line([(w // 2, y), (w // 2, y + 60)], fill=(206, 190, 158, 255), width=4)
    save("Spread", img)
    # 色鉛筆で塗った棒。白で作り、使うときに色を付ける
    w, h = 800, 44
    m = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(m)
    rng = random.Random(470)
    last = (4, h - 10)
    for x in range(6, w - 6, 5):
        p = (x + rng.uniform(0, 9), (8 if (x // 5) % 2 else h - 10) + rng.uniform(-4, 4))
        d.line([last, p], fill=235, width=5)
        last = p
    save("Stroke", ink(worn(m.filter(ImageFilter.GaussianBlur(.8)), 471, .86)))


def cover():
    """めくられる紙。画面いっぱいに出る"""
    w, h = 1280, 720
    body = paper((w, h), (226, 215, 190), 480, stain=.8)
    shade = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(shade)
    for x in range(260):
        d.line([(x, 0), (x, h)], fill=int(130 * (1 - x / 260) ** 2))
        d.line([(w - 1 - x // 3, 0), (w - 1 - x // 3, h)], fill=int(70 * (1 - x / 260)))
    body.paste((96, 66, 40), (0, 0), shade)
    save("Cover", body.convert("RGBA"))


def title():
    """題の紙。2つに破れたのを、金で継いである"""
    w, h = 1320, 520
    img = Image.new("RGBA", (w, h))
    seam = ragged((772, 20), (610, h - 24), random.Random(491), 13, 12) + [(610, h - 24)]
    body = paper((w, h), (234, 223, 198), 490, stain=.8)
    d = ImageDraw.Draw(body)
    for k in range(9):          # 経緯線
        d.arc((-300, -900 + k * 130, w + 300, 260 + k * 130), 20, 160, fill=(210, 196, 166), width=2)
        d.line([(60 + k * 160, 0), (20 + k * 166, h)], fill=(210, 196, 166), width=2)
    sheet_pts = outline([(30, 40), (w - 60, 22), (w - 34, h - 50), (46, h - 30)], (3, 4, 6, 4), 492)
    img = lay(body, mask_of((w, h), sheet_pts), shadow=(8, 14, 12, 150))
    line = Image.new("L", (w, h), 0)
    ImageDraw.Draw(line).line(seam, fill=255, width=7, joint="curve")
    ImageDraw.Draw(line).line(seam[12:20] + [(seam[20][0] + 70, seam[20][1] + 34), (seam[20][0] + 150, seam[20][1] + 20)], fill=255, width=5)
    line = ImageChops.multiply(line.filter(ImageFilter.GaussianBlur(1)), img.getchannel("A").point(lambda v: 255 if v > 250 else 0))
    img.paste((118, 78, 22, 255), (2, 3), line)
    img.paste((222, 172, 74, 255), (0, 0), line)
    img.paste((255, 234, 168, 255), (0, 0), ImageChops.multiply(line, noise((w, h), 18, 493).point(lambda v: 255 if v > 160 else 0)))
    save("TitlePaper", img)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    scraps()
    page()
    calendar()
    tag()
    tape()
    stamp()
    marks()
    bowl()
    wheel()
    sheet()
    tickets()
    postcards()
    memories()
    longtag()
    spread()
    cover()
    title()
