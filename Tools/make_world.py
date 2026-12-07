"""地図の高さと絵を作り直す道具。

    python -I Tools/make_world.py <陸地の geojson> <地図の id>

入力は Natural Earth の陸地データ（公有。世界は ne_110m_land、地域は ne_50m_land）。国境は使わない。要 Pillow。
出力:
    Assets/Maps/<id>/Map.json     範囲と縮尺
    Assets/Maps/<id>/Height.raw   高さ（1点1バイト、128 が海面）。上が北、左が西
    Assets/Maps/<id>/Map.png      色（同じ範囲）
    Assets/World/Glow.png         光の粒
"""
import json
import math
import pathlib
import sys
from dataclasses import dataclass

from PIL import Image, ImageChops, ImageDraw, ImageFilter


@dataclass
class Area:
    """地図1枚の範囲と縮尺"""
    name: str
    start: str              # 開始地点の遺産の id
    west: float             # 範囲（度）。east は 180 を超えてよい
    east: float
    south: float
    north: float
    lon_scale: float        # 経度1度の長さ
    lat_scale: float        # 緯度1度の長さ
    columns: int            # 高さの升目の数
    rows: int
    texture: int            # 絵の横幅

    @property
    def span(self):
        return self.east - self.west

    @property
    def width(self):
        return self.span * self.lon_scale

    @property
    def depth(self):
        return (self.north - self.south) * self.lat_scale

    @property
    def wraps(self):
        return self.span >= 360


AREAS = {
    "world": Area("世界", "kyoto", -30, 330, -60, 84, 0.5, 0.6, 720, 288, 2048),
    "east_asia": Area("東アジア", "kyoto", 77, 149, 18, 54, 3.6, 4.3, 720, 432, 3072),
}
SS = 2                                  # マスクを描くときの拡大率
PAPER = (206, 190, 156)                 # 地域の地図の縁（紙）。src/App/BoardScene.cpp と揃えること
ASSETS = pathlib.Path(__file__).resolve().parent.parent / "Assets"


def to_px(lon, lat, area, w, h):
    return (lon - area.west) / area.span * w, (area.north - lat) / (area.north - area.south) * h


def draw_wrapped(draw_fn, area, w, h):
    """東西の継ぎ目をまたぐ形のため、360 度ずらして3回描く"""
    for shift in (-360, 0, 360):
        draw_fn(lambda p: to_px(p[0] + shift, p[1], area, w, h))


def land_mask(path, area, w, h):
    image = Image.new("L", (w * SS, h * SS), 0)
    d = ImageDraw.Draw(image)
    for feature in json.load(open(path, encoding="utf-8"))["features"]:
        g = feature["geometry"]
        for poly in g["coordinates"] if g["type"] == "MultiPolygon" else [g["coordinates"]]:
            for i, ring in enumerate(poly):
                draw_wrapped(lambda f: d.polygon([tuple(v * SS for v in f(p)) for p in ring], fill=0 if i else 255), area, w, h)
    # 110m の地図に無い小島（ラパ・ヌイ、珊瑚礁）
    for lon, lat, r in ((-109.3, -27.1, 1.3), (147.7, -18.3, 0.7), (-155.5, 19.6, 1.0), (-176, -13, 0.6)):
        draw_wrapped(lambda f: d.polygon([tuple(v * SS for v in f((lon + r * math.cos(a / 8 * math.pi), lat + r * 0.8 * math.sin(a / 8 * math.pi)))) for a in range(16)], fill=255), area, w, h)
    return image.resize((w, h), Image.LANCZOS)


def noise(w, h, cell, seed):
    """なめらかなノイズ（値は 0〜255）。左右がつながる"""
    gw, gh = max(2, w // cell), max(2, h // cell)
    data = bytearray()
    for y in range(gh):
        for x in range(gw):
            n = (x * 374761393 + y * 668265263 + seed * 2654435761) & 0xFFFFFFFF
            n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
            data.append(((n ^ (n >> 16)) >> 8) & 255)
    return Image.frombytes("L", (gw, gh), bytes(data)).resize((w, h), Image.BICUBIC)


def fbm(w, h, cell, seed):
    out = noise(w, h, cell, seed)
    for k, a in ((2, 0.4), (4, 0.25), (8, 0.15)):
        if cell // k >= 2:
            out = Image.blend(out, noise(w, h, cell // k, seed + k), a)
    return out


# 山脈: (太さ 度, 高さ 0〜255, 点の列)
RANGES = [
    (4, 230, [(-70, 10), (-76, 3), (-79, -4), (-75, -12), (-68, -18), (-69, -30), (-71, -42), (-73, -50)]),
    (7, 170, [(-150, 63), (-135, 60), (-122, 52), (-114, 46), (-108, 40), (-106, 34), (-103, 25), (-98, 18)]),
    (4, 130, [(-122, 48), (-119, 37), (-116, 32)]),
    (3, 80, [(-84, 35), (-78, 40), (-72, 44)]),
    (6, 255, [(70, 37), (76, 34), (82, 30), (88, 28), (95, 29)]),
    (9, 170, [(78, 35), (86, 34), (94, 34), (100, 32)]),
    (5, 170, [(71, 40), (78, 42), (86, 43), (90, 48), (98, 51)]),
    (2.5, 150, [(6, 45), (8, 46.4), (13, 47)]),
    (2, 90, [(-1, 42.8), (2, 42.4)]),
    (3, 130, [(40, 43), (48, 41)]),
    (4, 110, [(44, 38), (50, 33), (56, 29)]),
    (3, 80, [(60, 67), (59, 60), (58, 52)]),
    (2.5, 110, [(-9, 30), (-4, 33), (3, 35)]),
    (4, 130, [(38, 14), (39, 8), (36, 0), (33, -6)]),
    (3, 80, [(29, -30), (31, -25)]),
    (4, 100, [(8, 61), (14, 65), (18, 68)]),
    (3, 70, [(146, -18), (151, -27), (148, -36)]),
    (1.6, 160, [(168, -45), (172, -43), (176, -39)]),
    (1.6, 110, [(136, 35.5), (139, 37), (141, 40)]),
    (2.5, 150, [(138, -4), (145, -6)]),
    (4, 100, [(125, 58), (135, 62), (145, 66), (160, 66)]),
    (2, 90, [(98, 4), (102, -2), (107, -7), (113, -8)]),
    (2.5, 80, [(13, 43), (16, 40), (20, 41), (22, 39)]),
    (9, 150, [(-42, 66), (-38, 72), (-42, 78)]),
]
# 湿り気の補正: (経度, 緯度, 横, 縦, 増減)。緯度だけの帯では違う所を直す
WET = [
    (85, 23, 9, 7, .7), (105, 20, 18, 12, .9), (113, 29, 11, 8, .7), (-50, -22, 12, 9, .7), (-87, 26, 14, 8, .8),
    (-78, 20, 16, 6, .7), (48, -19, 4, 8, .4), (152, -27, 4, 9, .5), (72, 14, 6, 8, .5), (125, 28, 18, 8, .6),
    (62, 41, 16, 6, -.8), (88, 41, 18, 6, -.9), (105, 43, 10, 4, -.8), (-113, 36, 8, 7, -.75), (46, 33, 12, 6, -.5),
    (-70, -24, 4, 9, -.7), (20, -24, 8, 7, -.3), (-69, -45, 4, 8, -.5), (43, 6, 8, 7, -.6), (-5, 38, 6, 3, -.15),
]


def gauss(x, y, cx, cy, rx, ry):
    dx = (x - cx + 540) % 360 - 180
    return math.exp(-((dx / rx) ** 2 + ((y - cy) / ry) ** 2))


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(p + (q - p) * t for p, q in zip(a, b))


# 地域の地図だけに描く、細かな山脈
DETAIL = {"east_asia": [
    (1.6, 130, [(103.5, 34), (107, 33.9), (110.5, 34)]), (1.3, 100, [(111.5, 35.2), (113.4, 37), (113.8, 39.5), (116, 40.8)]),
    (1.6, 90, [(105, 25), (109, 25.4), (113, 25), (116.5, 26)]), (1.2, 70, [(117, 26.5), (118.4, 28.5), (118, 30.2)]),
    (1.8, 170, [(98.5, 27), (99.5, 29.5), (102, 31)]), (2, 130, [(94, 39.2), (98, 38.7), (102, 37.3)]), (1.6, 90, [(101.5, 23), (100.5, 25.5)]),
    (2.2, 150, [(77, 42.2), (82, 42.4), (87, 43.6), (93, 43.2)]), (2.4, 130, [(86, 49.6), (90, 48.4), (95, 46.2), (99, 45)]),
    (2.2, 90, [(96, 48.8), (99, 47.8), (102, 47.2)]), (1.8, 70, [(107, 48.6), (111, 49.2)]), (2, 80, [(120, 46.5), (121.5, 49), (123, 51.5)]),
    (1.2, 90, [(126.5, 41.6), (128.2, 42.1)]), (0.9, 90, [(128.2, 39), (128.8, 37.4), (128.3, 36)]), (0.7, 80, [(127.4, 35.3), (128, 35.7)]),
    (0.8, 140, [(136.4, 35.7), (137.8, 36.4), (138.6, 37)]), (0.6, 160, [(138.73, 35.36), (138.75, 35.4)]), (0.8, 90, [(139.8, 37.6), (140.9, 40.2)]),
    (0.8, 90, [(142.8, 42.8), (143, 43.8)]), (0.7, 70, [(131, 32.7), (131.1, 33.1)]), (0.7, 70, [(133.2, 33.8), (134.2, 33.9)]),
    (0.7, 70, [(135.6, 34.1), (136, 34)]), (0.6, 110, [(120.9, 23.2), (121.3, 24.4)]), (0.6, 70, [(126.5, 33.36), (126.6, 33.37)])]}

# 川（目印になる大きな物だけ）
RIVERS = {"east_asia": [
    [(96, 34.8), (100.3, 33.8), (102, 34), (100.9, 35.4), (103.8, 36.1), (106.3, 38.4), (107, 40.4), (109.8, 40.5), (111.1, 39.6), (110.5, 36.4), (110.3, 34.6), (113.7, 34.9), (116.8, 36.6), (118.9, 37.7)],
    [(94, 33.6), (98.8, 30), (100.2, 26.9), (102, 26.1), (104.6, 28.8), (106.6, 29.6), (110.3, 31), (112.3, 30.2), (114.3, 30.6), (116.1, 29.8), (118.4, 31.4), (119.5, 32.2), (121.6, 31.7)],
    [(103.5, 25.5), (106.5, 24.9), (108.6, 23.1), (111.3, 23.5), (113.4, 22.7)], [(107.6, 48.9), (113, 49.6), (118, 49.8), (122, 53.3)]]}


def mountains(area_id, w, h):
    area = AREAS[area_id]
    out = Image.new("L", (w, h), 0)
    for width, height, points in RANGES + DETAIL.get(area_id, []):
        layer = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(layer)
        draw_wrapped(lambda f: d.line([f(p) for p in points], fill=height, width=max(1, int(width * w / area.span)), joint="curve"), area, w, h)
        out = ImageChops.lighter(out, layer.filter(ImageFilter.GaussianBlur(width * w / area.span * 0.45)))
    return out


def main():
    source, area_id = sys.argv[1], sys.argv[2]
    area = AREAS[area_id]
    out = ASSETS / "Maps" / area_id
    out.mkdir(parents=True, exist_ok=True)
    NORTH, SOUTH, WEST = area.north, area.south, area.west
    HW, HH = area.columns + 1, area.rows + 1
    TW, TH = area.texture, round(area.texture * area.depth / area.width / 4) * 4

    (out / "Map.json").write_text(json.dumps({"map": {
        "name": area.name, "startHeritage": area.start, "west": area.west, "east": area.east, "south": area.south, "north": area.north,
        "lonScale": area.lon_scale, "latScale": area.lat_scale, "columns": area.columns, "rows": area.rows}}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    grain = fbm(TW, TH, 96, 21).tobytes()

    def edge(x, y, w, h):
        """地図の縁からの距離で 0（紙）〜 1（地図）"""
        if area.wraps:
            return 1.0
        u, v = x / (w - 1), y / (h - 1)
        n = grain[min(TH - 1, int(v * TH)) * TW + min(TW - 1, int(u * TW))] / 255
        return max(0.0, min(1.0, (min(u, 1 - u, (v if v < .5 else 1 - v) * area.depth / area.width) - 0.012 - 0.03 * n) / 0.022))

    # 高さ
    mask = land_mask(source, area, HW, HH).filter(ImageFilter.GaussianBlur(1.2))
    mount, rough, hill = mountains(area_id, HW, HH), fbm(HW, HH, 10, 5), fbm(HW, HH, 24, 9)
    raw = bytearray()
    for i, (m, t, r, k) in enumerate(zip(mask.tobytes(), mount.tobytes(), rough.tobytes(), hill.tobytes())):
        coast = (m - 127) / 128                                     # 海 -1 〜 陸 +1
        y = coast * 14
        if coast > 0:
            y += coast * (k / 255 * 7 + t / 255 * (0.35 + 0.9 * r / 255) * 95)
        raw.append(max(0, min(255, int(128 + y * edge(i % HW, i // HW, HW, HH)))))
    (out / "Height.raw").write_bytes(raw)

    # 色
    mask = land_mask(source, area, TW, TH)
    beach = mask.filter(ImageFilter.GaussianBlur(2.5)).tobytes()
    shelf = mask.filter(ImageFilter.GaussianBlur(14)).tobytes()
    mask = mask.filter(ImageFilter.GaussianBlur(1.0)).tobytes()
    river = Image.new("L", (TW, TH), 0)
    for points in RIVERS.get(area_id, []):
        # 折れ線が目立たないように、かどを丸める
        for _ in range(3):
            points = points[:1] + [tuple(p * (1 - k) + q * k for p, q in zip(a, b)) for a, b in zip(points, points[1:]) for k in (.25, .75)] + points[-1:]
        ImageDraw.Draw(river).line([to_px(*p, area, TW, TH) for p in points], fill=255, width=7, joint="curve")
    river = river.filter(ImageFilter.GaussianBlur(1.5)).tobytes()
    mount, rough = mountains(area_id, TW, TH).tobytes(), fbm(TW, TH, 16, 3).tobytes()
    warp = fbm(TW, TH, 64, 11).tobytes()
    # 乾き具合は粗く作って引き伸ばす
    cw, ch = 180, 72
    dry = bytearray()
    for y in range(ch):
        lat = NORTH - (y + .5) / ch * (NORTH - SOUTH)
        for x in range(cw):
            lon = WEST + (x + .5) / cw * area.span
            v = math.exp(-(((abs(lat) - 24) / 8.5) ** 2))
            for cx, cy, rx, ry, g in WET:
                v -= g * gauss(lon, lat, cx, cy, rx, ry)
            dry.append(max(0, min(255, int(v * 255))))
    dry = Image.frombytes("L", (cw, ch), bytes(dry)).resize((TW, TH), Image.BICUBIC).tobytes()

    pixels = bytearray()
    for y in range(TH):
        lat0 = NORTH - y / TH * (NORTH - SOUTH)
        for x in range(TW):
            i = y * TW + x
            n = rough[i] / 255 - .5
            # 海岸の境目は、海と陸の色を混ぜてなめらかにする
            solid = (mask[i] - 70) / 110
            if solid < 1:
                # 珊瑚の海の色は低緯度だけ
                shallow = min(1.0, shelf[i] / 110)
                sea = mix((28, 66, 104), mix((64, 150, 160), (48, 104, 132), (abs(lat0) - 25) / 20), shallow)
                c = sea
            if solid > 0:
                lat = abs(lat0 + (warp[i] / 255 - .5) * 12)
                c = mix((52, 112, 52), (112, 142, 62), (lat - 6) / 14)     # 熱帯雨林 → 草原
                c = mix(c, (92, 136, 66), (lat - 26) / 12)                 # → 温帯
                c = mix(c, (62, 100, 66), (lat - 48) / 8)                  # → 針葉樹林
                c = mix(c, (142, 142, 122), (lat - 63) / 6)                # → ツンドラ
                c = mix(c, (236, 240, 244), (lat - 71) / 5)                # → 氷
                c = mix(c, (218, 180, 116), (dry[i] / 255 - .3 + n * .3) * 2.4)
                # グリーンランドの氷床
                c = mix(c, (238, 242, 246), gauss(WEST + x / TW * area.span, lat0, -40, 74, 17, 12) * 2 - .5)
                t = mount[i] / 255
                c = mix(c, (128, 112, 94), t * 1.3 - .15 + n * .4)
                c = mix(c, (242, 243, 246), (t + n * .5 - .62) * 4)
                c = mix(c, (226, 206, 160), (170 - beach[i]) / 60)   # 砂浜
                c = tuple(v * (1 + n * .28) for v in c)
                if river[i]:
                    c = mix(c, (62, 118, 142), river[i] / 255)
                if solid < 1:
                    c = mix(sea, c, solid)
            c = mix(PAPER, c, edge(x, y, TW, TH))
            pixels += bytes(max(0, min(255, int(v))) for v in c)
    Image.frombytes("RGB", (TW, TH), bytes(pixels)).save(out / "Map.png", optimize=True)

    # 光の粒
    size = 64
    glow = bytearray()
    for y in range(size):
        for x in range(size):
            r = math.hypot(x - 31.5, y - 31.5) / 31.5
            a = max(0.0, 1 - r) ** 2
            glow += bytes((255, 255, 255, int(255 * a)))
    Image.frombytes("RGBA", (size, size), bytes(glow)).save(ASSETS / "World" / "Glow.png")


if __name__ == "__main__":
    main()
