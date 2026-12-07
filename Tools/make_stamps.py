"""記録帳の切手の絵と、旅先を選ぶ小さな地図を作る。

    bin\\Release\\LostHeritage.exe --shapes=Logs/shapes.txt
    python -I Tools/make_stamps.py Logs/shapes.txt

盤に立てる建物の形を、ペンと水彩で描き直す。並びは形の id の順（src/App/Landmarks.cpp の Shapes と同じ）。要 Pillow。
出力:
    Assets/UI/StampInk.png      線だけの絵（10 列）
    Assets/UI/StampColor.png    色の付いた絵（同じ並び）
    Assets/UI/Stamp.png         切手の紙
    Assets/UI/StampBlank.png    まだの所の枠
    Assets/UI/Kintsugi.png      すべて修復した所の、金継ぎの線
    Assets/UI/Map_<地図>.png    小さな地図
"""
import json
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from PIL import Image, ImageChops, ImageDraw, ImageFilter
from make_ui import OUT, lay, mask_of, noise, paper, save, scaled

CELL, COLUMNS, ROWS, BIG = 160, 10, 10, 480


def read(path):
    shapes = []
    for line in open(path, encoding="utf-8"):
        word = line.split()
        if word[0] == "shape":
            shapes.append((word[1], [float(v) for v in word[2:5]], []))
        else:
            shapes[-1][2].append(tuple(float(v) for v in word))
    return shapes


def draw(name, color, points, seed):
    """前の左上から見た絵。返すのは (線, 色)"""
    yaw, pitch = 0.5, 0.42
    cy, sy, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)

    def turn(p):
        x, z = p[0] * cy + p[2] * sy, -p[0] * sy + p[2] * cy
        return x, p[1] * cp + z * sp, z * cp - p[1] * sp           # 右、上、奥

    seen = [turn(p) for p in points]
    left, right = min(p[0] for p in seen), max(p[0] for p in seen)
    low, high = min(p[1] for p in seen), max(p[1] for p in seen)
    scale = min(400 / (right - left), 380 / (high - low))
    ox, oy = BIG / 2 - (left + right) / 2 * scale, 434 + low * scale
    faces = []
    for i in range(0, len(points), 3):
        a, b, c = points[i:i + 3]
        u, v = [q - p for p, q in zip(a, b)], [q - p for p, q in zip(a, c)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        size = math.sqrt(sum(k * k for k in n))
        if size < 1e-9:
            continue
        n = [k / size for k in n]
        if turn(n)[2] > 0:
            n = [-k for k in n]                                    # 裏を向いた面は、こちらへ向け直す
        light = max(0.0, n[0] * -0.5 + n[1] * 0.75 + n[2] * -0.43)
        p = seen[i:i + 3]
        faces.append((-sum(q[2] for q in p) / 3, [(ox + q[0] * scale, oy - q[1] * scale) for q in p], light, n))
    faces.sort(key=lambda f: f[0])
    shade, plane, mask = Image.new("L", (BIG, BIG), 255), Image.new("RGB", (BIG, BIG), (255, 255, 255)), Image.new("L", (BIG, BIG), 0)
    ds, dp, dm = ImageDraw.Draw(shade), ImageDraw.Draw(plane), ImageDraw.Draw(mask)
    for _, polygon, light, n in faces:
        ds.polygon(polygon, fill=int(120 + 135 * light))
        dp.polygon(polygon, fill=tuple(int(128 + 100 * k) for k in n))
        dm.polygon(polygon, fill=255)

    # 面の向きが変わる所に、かすれたペンの線を引く
    edge = Image.new("L", (BIG, BIG), 0)
    for band in plane.filter(ImageFilter.FIND_EDGES).split() + (mask.filter(ImageFilter.FIND_EDGES),):
        edge = ImageChops.lighter(edge, band.point(lambda v: 255 if v > 34 else 0))
    ImageDraw.Draw(edge).rectangle((0, 0, BIG - 1, BIG - 1), outline=0, width=3)
    edge = ImageChops.multiply(edge.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(1.2)), scaled(noise((BIG, BIG), 30, seed), 90, 255))
    ground = Image.new("L", (BIG, BIG), 0)
    rng = random.Random(seed)
    ImageDraw.Draw(ground).line([(30 + k * 21, 440 + rng.uniform(-4, 4)) for k in range(21)], fill=150, width=4, joint="curve")
    edge = ImageChops.lighter(edge, ground.filter(ImageFilter.GaussianBlur(1)))
    ink = Image.new("RGBA", (BIG, BIG), (72, 54, 42, 0))
    ink.putalpha(edge)

    # 水彩。線からわずかにはみ出し、むらができる
    srgb = [int(255 * (12.92 * c if c < .0031 else 1.055 * c ** (1 / 2.4) - .055)) for c in color]
    wash = ImageChops.multiply(Image.merge("RGB", [shade] * 3), Image.new("RGB", (BIG, BIG), tuple(srgb)))
    stain = ImageChops.multiply(mask.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(3)), scaled(noise((BIG, BIG), 40, seed + 3), 170, 255))
    out = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    sky = Image.new("L", (BIG, BIG), 0)
    d = ImageDraw.Draw(sky)
    for k in range(5):
        x, y, r = rng.uniform(60, 420), rng.uniform(70, 190), rng.uniform(60, 120)
        d.ellipse((x - r, y - r * .4, x + r, y + r * .4), fill=150)
    back = Image.new("RGBA", (BIG, BIG), (122, 168, 190, 0))
    back.putalpha(ImageChops.multiply(sky.filter(ImageFilter.GaussianBlur(20)), scaled(noise((BIG, BIG), 60, seed + 5), 90, 255)))
    grass = Image.new("RGBA", (BIG, BIG), (126, 148, 88, 0))
    field = Image.new("L", (BIG, BIG), 0)
    ImageDraw.Draw(field).ellipse((16, 372, 464, 470), fill=170)
    grass.putalpha(ImageChops.multiply(field.filter(ImageFilter.GaussianBlur(14)), scaled(noise((BIG, BIG), 50, seed + 7), 110, 255)))
    body = wash.convert("RGBA")
    body.putalpha(stain)
    for layer in (back, grass, body, ink):
        out = Image.alpha_composite(out, layer)
    # 端で色が切れないように、縁へ向けて消していく
    edge = Image.new("L", out.size, 0)
    m = out.size[0] // 14
    ImageDraw.Draw(edge).rectangle((m, m, out.size[0] - m, out.size[1]), fill=255)
    out.putalpha(ImageChops.multiply(out.getchannel("A"), edge.filter(ImageFilter.GaussianBlur(m / 2))))
    return [image.resize((CELL, CELL), Image.LANCZOS) for image in (ink, out)]


def frames():
    w, h = 208, 240
    body, mask = paper((w, h), (244, 238, 222), 901, .1), Image.new("L", (w * 2, h * 2), 0)
    d = ImageDraw.Draw(mask)
    x0, y0, x1, y1 = 28, 28, w * 2 - 28, h * 2 - 28
    d.rectangle((x0, y0, x1, y1), fill=255)
    for k in range(15):                                            # 目打ち
        x = x0 + (x1 - x0) * k / 14
        for y in (y0, y1):
            d.ellipse((x - 7, y - 7, x + 7, y + 7), fill=0)
    for k in range(18):
        y = y0 + (y1 - y0) * k / 17
        for x in (x0, x1):
            d.ellipse((x - 7, y - 7, x + 7, y + 7), fill=0)
    save("Stamp", lay(body, mask.resize((w, h), Image.LANCZOS), shadow=(2, 4, 4, 110), core=False))

    blank, rng = Image.new("L", (w * 2, h * 2), 0), random.Random(5)
    d = ImageDraw.Draw(blank)
    for (ax, ay), (bx, by) in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        for k in range(16):
            t, s = k / 16, (k + .55) / 16
            d.line([(ax + (bx - ax) * t + rng.uniform(-2, 2), ay + (by - ay) * t + rng.uniform(-2, 2)), (ax + (bx - ax) * s, ay + (by - ay) * s)], fill=150, width=4)
    img = Image.new("RGBA", (w, h), (120, 98, 76, 0))
    img.putalpha(blank.resize((w, h), Image.LANCZOS))
    save("StampBlank", img)

    gold = Image.new("L", (w * 2, h * 2), 0)
    d = ImageDraw.Draw(gold)

    def crack(x, y, angle, length, width):
        while length > 0:
            step = rng.uniform(14, 34)
            nx, ny = x + math.cos(angle) * step, y + math.sin(angle) * step
            d.line([(x, y), (nx, ny)], fill=255, width=width)
            if rng.random() < .25 and width > 3:
                crack(nx, ny, angle + rng.choice((-1, 1)) * rng.uniform(.5, .9), length * .4, width - 2)
            x, y, angle, length = nx, ny, angle + rng.uniform(-.35, .35), length - step
    crack(x1 - 4, y0 + 60, 2.5, 190, 13)
    crack(x0 + 4, y1 - 70, -.5, 150, 11)
    inside = Image.new("L", gold.size, 0)
    ImageDraw.Draw(inside).rectangle((x0, y0, x1, y1), fill=255)
    gold = ImageChops.multiply(gold, inside)
    img = Image.new("RGBA", (w, h), (222, 176, 84, 0))
    img.putalpha(gold.filter(ImageFilter.GaussianBlur(1.2)).resize((w, h), Image.LANCZOS))
    save("Kintsugi", img)


if __name__ == "__main__":
    shapes = read(sys.argv[1])
    assert len(shapes) <= COLUMNS * ROWS, len(shapes)
    sheets = [Image.new("RGBA", (CELL * COLUMNS, CELL * ROWS), (0, 0, 0, 0)) for _ in range(2)]
    for i, (name, color, points) in enumerate(shapes):
        for sheet, image in zip(sheets, draw(name, color, points, i + 1)):
            sheet.paste(image, (i % COLUMNS * CELL, i // COLUMNS * CELL))
    save("StampInk", sheets[0])
    save("StampColor", sheets[1])
    frames()
    for path in sorted((OUT.parent / "Maps").glob("*/Map.png")):
        image = Image.open(path).convert("RGB")
        w, h = image.size
        k = min(w, h * 3 / 2)                                      # 横3：縦2 に切り取る
        image = image.crop((int((w - k) / 2), int((h - k * 2 / 3) / 2), int((w + k) / 2), int((h + k * 2 / 3) / 2))).resize((264, 176), Image.LANCZOS)
        save("Map_" + path.parent.name, image)
    book = Image.new("RGB", (264, 176), (206, 196, 176))            # 全世界は、地図帳のように並べる
    for i, page in enumerate(json.loads((OUT.parent / "Maps/atlas/Map.json").read_text(encoding="utf-8"))["pages"]):
        page = Image.open(OUT / f"Map_{page['id']}.png").convert("RGB").resize((46, 46), Image.LANCZOS)
        book.paste(page, (9 + i % 5 * 50, 15 + i // 5 * 50))
    save("Map_atlas", book)
    print(len(shapes), "shapes")
