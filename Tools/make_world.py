"""地図の高さと絵を作り直す道具。

    python -I Tools/make_world.py <陸地の geojson> <地図の id>

入力は Natural Earth の陸地データ（公有。世界は ne_110m_land、地域は ne_50m_land）。国境は使わない。要 Pillow。
出力:
    Assets/Maps/<id>/Map.json     範囲と縮尺
    Assets/Maps/<id>/Height.raw   高さ（1点1バイト、128 が海面）。上が北、左が西
    Assets/Maps/<id>/Map.png      色（同じ範囲）
    Assets/World/Glow.png         光の粒
id が earth（1枚の世界地図に全件を置く盤）なら、絵を区画に分けて Tile_<列>_<行>.png に書く。Map.png は見渡すときの絵。
"""
import json
import math
import multiprocessing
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
    "earth": Area("ひとつの世界", "kyoto", -30, 330, -60, 84, 6.0, 7.2, 3072, 1536, 14400),
    "east_asia": Area("東アジア", "kyoto", 77, 149, 18, 54, 3.6, 4.3, 720, 432, 3072),
    "south_asia": Area("南アジア", "taj_mahal", 66, 97, 5, 36, 6.0, 6.2, 489, 506, 2104),
    "steppe": Area("草原とオアシス", "samarkand", 26, 160, 35.5, 72, 2.1, 4.4, 741, 423, 2832),
    "west_asia": Area("西アジア", "w356", 25, 63, 11, 44, 6.5, 6.0, 650, 521, 2392),
    "southern_seas": Area("東南アジアと南の海", "angkor", 91, 193, -48.5, 28, 2.5, 2.5, 671, 503, 2472),
    "africa_north": Area("アフリカ 北", "giza", -26, 44.5, 2.5, 38.5, 3.8, 4.2, 705, 398, 2848),
    "africa_south": Area("アフリカ 南", "great_zimbabwe", -15, 61, -36.5, 14, 3.1, 3.4, 620, 452, 2512),
    "iberia": Area("イベリアと大洋の島", "alhambra", -13.5, 5.5, 34.6, 45, 12.5, 16, 625, 438, 2560),
    "france_benelux": Area("フランスと低地の国", "w600", -5.8, 10, 41.2, 54.2, 12.6, 14.5, 524, 496, 2200),
    "north_europe": Area("北ヨーロッパ", "stonehenge", -25, 31, 49.2, 71.4, 5, 8, 737, 467, 2688),
    "central_europe": Area("中央ヨーロッパ", "w616", 5, 25, 45.2, 55.4, 13.5, 18.5, 711, 497, 2560),
    "italy_adriatic": Area("イタリアとアドリア海", "rome", 6, 20.2, 35.2, 47.4, 14.5, 15.5, 542, 498, 2232),
    "balkans": Area("エーゲ海とカルパティア", "acropolis", 18.8, 31.5, 34.2, 49.2, 14, 12.5, 468, 493, 2088),
    "north_america": Area("北アメリカ", "w412", -143, -51, 14.5, 65.5, 3, 3.6, 726, 483, 2624),
    "south_america": Area("カリブと南アメリカ", "machu_picchu", -95.5, -32, -52.5, 25, 3.6, 2.75, 602, 561, 2216),
}
TILES = (12, 6)                         # earth の区画の数。src/Rules/GameData.hpp と揃えること
BORDER = 4                              # earth の区画の絵の、のりしろ（画素）。src/App/WorldMap.cpp と揃えること
PAPER = (206, 190, 156)                 # 地域の地図の縁（紙）。src/App/BoardScene.cpp と揃えること
ASSETS = pathlib.Path(__file__).resolve().parent.parent / "Assets"


def to_px(lon, lat, area, w, h):
    return (lon - area.west) / area.span * w, (area.north - lat) / (area.north - area.south) * h


def draw_wrapped(draw_fn, area, w, h):
    """東西の継ぎ目をまたぐ形のため、360 度ずらして3回描く"""
    for shift in (-360, 0, 360):
        draw_fn(lambda p: to_px(p[0] + shift, p[1], area, w, h))


def land_mask(path, area, w, h):
    SS = 1 if w > 8000 else 2                                   # 描くときの拡大率。大きな絵は、そのまま描く
    image = Image.new("L", (w * SS, h * SS), 0)
    d = ImageDraw.Draw(image)
    for feature in json.load(open(path, encoding="utf-8"))["features"]:
        g = feature["geometry"]
        for poly in g["coordinates"] if g["type"] == "MultiPolygon" else [g["coordinates"]]:
            for i, ring in enumerate(poly):
                draw_wrapped(lambda f: d.polygon([tuple(v * SS for v in f(p)) for p in ring], fill=0 if i else 255), area, w, h)
    # 110m の地図に無い小島（ラパ・ヌイ、珊瑚礁）
    for lon, lat, r in () if area is AREAS["earth"] else ((-109.3, -27.1, 1.3), (147.7, -18.3, 0.7), (-155.5, 19.6, 1.0), (-176, -13, 0.6)):
        draw_wrapped(lambda f: d.polygon([tuple(v * SS for v in f((lon + r * math.cos(a / 8 * math.pi), lat + r * 0.8 * math.sin(a / 8 * math.pi)))) for a in range(16)], fill=255), area, w, h)
    return image if SS == 1 else image.resize((w, h), Image.LANCZOS)


def sites_of(area_id):
    """その地図の遺産。earth には、地域の地図の遺産をすべて置く"""
    ids = [key for key in AREAS if key not in ("world", "earth")] if area_id == "earth" else [area_id]
    sites = [site for key in ids for site in json.loads((ASSETS / "Maps" / key / "Heritage.json").read_text(encoding="utf-8"))["heritages"]]
    moved = ASSETS / "Maps" / area_id / "Positions.json"        # 地域の地図に収めるためにずらした物の、本来の位置
    if moved.exists():
        places = {row["id"]: row for row in json.loads(moved.read_text(encoding="utf-8"))["positions"]}
        sites = [{**site, **places.get(site["id"], {})} for site in sites]
    return sites


def islets(area_id, w, h):
    """海の上になった遺産のための小島"""
    area, image = AREAS[area_id], Image.new("L", (w, h), 0)
    if area_id in ("world", "east_asia"):
        return image
    draw = ImageDraw.Draw(image)
    for site in sites_of(area_id):
        x, y = to_px(site["lon"] + (360 if site["lon"] < area.west else 0), site["lat"], area, w, h)
        points = []
        for k in range(24):
            a = k / 12 * math.pi
            r = (2.0 + 0.5 * math.sin(a * 3 + site["lat"]) + 0.3 * math.sin(a * 5 + site["lon"])) * w / area.width
            points.append((x + r * math.cos(a), y + r * math.sin(a)))
        draw.polygon(points, fill=255)
    return image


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
# 太平洋の島々の湿り気（earth だけ。ほかの地図の絵は変えない）
WET_EARTH = [(-158, 21, 12, 7, 1), (-145, -19, 28, 12, 1), (172, -19, 16, 10, 1)]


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
    (0.7, 70, [(135.6, 34.1), (136, 34)]), (0.6, 110, [(120.9, 23.2), (121.3, 24.4)]), (0.6, 70, [(126.5, 33.36), (126.6, 33.37)])],
    "south_asia": [(1.2, 90, [(73.6, 21), (74, 17), (75.4, 13), (77, 9.5)]), (1, 60, [(84, 19.5), (80, 16), (78.5, 12)]), (0.7, 80, [(80.6, 7.2), (80.8, 6.8)]), (1.2, 60, [(73, 24.5), (75, 27)]), (1.2, 50, [(74, 22), (80, 22.6)]), (1, 110, [(67, 26), (68, 30), (69.5, 33)])],
    "steppe": [(2, 120, [(60, 38), (66, 38), (70, 39)]), (2.5, 110, [(84, 52), (90, 53), (98, 53)]), (2, 90, [(104, 52), (110, 55), (118, 56)]), (2, 130, [(157, 52), (160, 56)])],
    "west_asia": [(1.4, 130, [(29.5, 37), (33, 37), (37, 38)]), (1.2, 110, [(32, 41), (37, 40.6), (41, 40.8)]), (1, 160, [(43.8, 39.6), (44.4, 39.7)]), (1.1, 140, [(49, 37), (52, 36), (56, 37)]), (1, 120, [(43, 14.5), (43.5, 18), (40, 21.5)]), (0.8, 90, [(35.8, 33), (36.2, 34.4)]), (0.8, 90, [(57, 23.4), (59, 23)])],
    "southern_seas": [(2, 120, [(98, 26), (98.5, 19)]), (1.6, 90, [(104, 20), (107.5, 15), (108.5, 12)]), (1.4, 90, [(120.8, 17), (121, 15.5)]), (1.4, 90, [(116.5, 6), (114.5, 2)]), (1.6, 100, [(172, -43.4), (168, -45.2)])],
    "africa_north": [(2, 120, [(6, 23), (9, 25)]), (1.6, 110, [(17, 20), (18.5, 21)]), (1.4, 70, [(33, 27.5), (35.5, 22)])],
    "africa_south": [(1.4, 150, [(37.2, -3.1), (37.4, -3.05)]), (1.2, 110, [(29.8, 0), (30, 0.6)]), (1.8, 80, [(19, -33.5), (24, -33.2)]), (1.4, 80, [(47, -14), (47, -23)]), (1.2, 100, [(9.5, 5), (11, 7)])],
    "iberia": [(0.55, 190, [(-1.4, 43), (0.6, 42.7), (2.4, 42.4)]), (0.5, 130, [(-7, 43), (-4.6, 43.1), (-3, 43)]), (0.5, 110, [(-6.6, 40.3), (-4.6, 40.6), (-3.4, 41.2)]), (0.45, 170, [(-4, 37), (-2.8, 37.2)]), (0.5, 80, [(-6.5, 38.2), (-3.5, 38.4)]), (0.5, 80, [(-2.8, 42), (-1, 40.8), (-0.8, 40)])],
    "france_benelux": [(0.9, 200, [(6.6, 44.2), (6.9, 45.6), (8, 46.4), (9.6, 46.6)]), (0.7, 100, [(2.8, 44.4), (2.9, 45.6), (3.6, 45)]), (0.6, 190, [(-1, 43), (1, 42.7), (2.4, 42.4)]), (0.4, 80, [(6.9, 47.8), (7.2, 48.4)]), (0.4, 90, [(5.9, 46.3), (6.8, 47.2)]), (0.3, 130, [(9, 41.8), (9.1, 42.4)])],
    "north_europe": [(0.9, 90, [(-5, 56.6), (-3.6, 57.2)]), (0.6, 70, [(-3.9, 52.6), (-3.8, 53.1)]), (0.6, 60, [(-2.4, 54), (-2.6, 55.2)]), (1.4, 130, [(7.5, 60), (9, 62), (13, 64.5), (17, 67.5)]), (1.4, 130, [(-19, 64.5), (-17, 64.6)])],
    "central_europe": [(0.9, 190, [(7, 45.9), (9.5, 46.6), (12, 47), (14, 47.2)]), (0.5, 80, [(8, 47.8), (8.2, 48.6)]), (0.4, 70, [(12.6, 50.4), (14.6, 50.8)]), (0.4, 70, [(13, 49.2), (13.8, 48.8)]), (0.5, 160, [(19.2, 49.2), (20.4, 49.2)]), (0.5, 90, [(22, 49), (24, 48.4)]), (0.4, 60, [(10.4, 51.7), (10.8, 51.8)])],
    "italy_adriatic": [(0.8, 190, [(7, 45), (7.2, 45.9), (9.5, 46.4), (12, 46.7), (13.6, 46.4)]), (0.45, 110, [(9, 44.4), (11.4, 44), (13.2, 42.6), (14.6, 41.4), (15.8, 40.2), (16.4, 38.8)]), (0.3, 170, [(14.98, 37.7), (15.05, 37.8)]), (0.5, 120, [(15, 45), (17, 43.8), (19, 43)]), (0.3, 80, [(9.2, 39.8), (9.4, 40.2)])],
    "balkans": [(0.5, 120, [(20.6, 41.4), (21.2, 39.6), (22, 38.4)]), (0.4, 130, [(23.4, 41.8), (23.6, 42.2)]), (0.4, 90, [(23, 43.1), (25.4, 42.8), (27, 42.8)]), (0.6, 130, [(22.6, 45.3), (25, 45.6), (26, 46.4), (25, 47.6), (23.6, 48.6)]), (0.3, 150, [(22.3, 40.05), (22.4, 40.1)]), (0.35, 90, [(22.2, 37.2), (22.4, 37.8)]), (0.25, 110, [(24, 35.3), (24.9, 35.2)])],
    "north_america": [(2, 130, [(-105, 26), (-103, 22)]), (1.6, 120, [(-99, 27), (-98, 20), (-96.5, 17)])],
    "south_america": [(1.2, 120, [(-91, 15), (-86, 13), (-83, 9.4)]), (1.6, 70, [(-44, -22.5), (-46, -24)]), (1, 70, [(-76.5, 20), (-75.5, 20.1)]), (2, 70, [(-63, 5), (-60, 4)])]}

# 川（目印になる大きな物だけ）
RIVERS = {"east_asia": [
    [(96, 34.8), (100.3, 33.8), (102, 34), (100.9, 35.4), (103.8, 36.1), (106.3, 38.4), (107, 40.4), (109.8, 40.5), (111.1, 39.6), (110.5, 36.4), (110.3, 34.6), (113.7, 34.9), (116.8, 36.6), (118.9, 37.7)],
    [(94, 33.6), (98.8, 30), (100.2, 26.9), (102, 26.1), (104.6, 28.8), (106.6, 29.6), (110.3, 31), (112.3, 30.2), (114.3, 30.6), (116.1, 29.8), (118.4, 31.4), (119.5, 32.2), (121.6, 31.7)],
    [(103.5, 25.5), (106.5, 24.9), (108.6, 23.1), (111.3, 23.5), (113.4, 22.7)], [(107.6, 48.9), (113, 49.6), (118, 49.8), (122, 53.3)]],
    "south_asia": [[(78.5, 30.2), (78, 27.5), (80.4, 26.4), (83, 25.3), (86, 25.3), (88.2, 24.4), (90.4, 23.2), (90.7, 22)], [(96, 28), (92, 26.4), (89.8, 25.4), (89.8, 23.8)], [(74, 35.4), (72, 33.8), (70.8, 30), (68.4, 27), (67.6, 24)]],
    "steppe": [[(34, 57), (40, 57.6), (44, 56.2), (49, 55.6), (48.5, 52), (45, 48.6), (48, 46)], [(84, 52), (83, 56), (74, 60), (68, 61), (66.5, 66.5)], [(92, 53), (92, 60), (88, 65), (84, 71)], [(108, 54), (118, 60), (129, 62), (125, 68), (127, 72)], [(73, 40.6), (67, 42), (62, 46)], [(71, 37.4), (65, 38), (60.5, 42), (59.5, 44)]],
    "west_asia": [[(39, 39.6), (38.4, 37), (40, 35.4), (43, 33.6), (45.4, 31.4), (47.6, 30.8), (48.5, 30)], [(41, 37.6), (43, 36.2), (44.2, 33.6), (46.4, 32.2), (47.6, 30.8)]],
    "southern_seas": [[(100, 22), (102, 18), (105, 16), (106, 12), (106.6, 9.8)], [(97.4, 25.4), (95, 21), (95.2, 16)]],
    "africa_north": [[(33, 3), (31.6, 8), (32.5, 15.6), (33.5, 19), (30.6, 20), (32.8, 24), (31.2, 28), (31.2, 31.4)], [(37.4, 12), (35, 11), (32.5, 15.6)], [(-10, 10), (-6, 14), (-3, 16.8), (0, 16.5), (3, 12), (6, 7), (6, 4.5)]],
    "africa_south": [[(27, -11), (26, -4), (25, 1), (20, 1.8), (17, -2), (15.4, -4.4), (12.4, -6)], [(23, -14), (25.8, -17.9), (29, -16.6), (32, -16), (36.2, -18.8)], [(27.6, -30), (23, -29), (16.5, -28.6)]],
    "iberia": [[(-2.6, 41.8), (-5, 41.5), (-6.8, 41), (-8.6, 41.1)], [(-2, 40.4), (-4, 39.9), (-7, 39.6), (-9.1, 38.7)], [(-3, 38), (-5, 37.8), (-6.3, 36.9)], [(-4, 43), (-1, 41.8), (0.7, 40.7)]],
    "france_benelux": [[(4, 45), (3, 47), (1.8, 47.9), (0, 47.4), (-2, 47.3)], [(4.4, 47.6), (3, 48.4), (1.6, 49), (0.2, 49.4)], [(6.2, 46.3), (4.8, 45.7), (4.7, 43.5)], [(8, 47.6), (7.7, 49), (6.9, 50.9), (6, 51.9), (4.2, 51.9)], [(0.8, 43), (0.6, 44.2), (-0.9, 45.2)]],
    "north_europe": [[(-2, 51.7), (0, 51.5), (0.8, 51.5)], [(27, 56), (24, 56.9)]],
    "central_europe": [[(8.6, 47.8), (11.4, 48.8), (13.4, 48.6), (16.4, 48.2), (18.8, 47.8), (19, 46), (19, 45.2)], [(8.4, 47.6), (7.7, 49), (8.3, 50), (6.9, 51), (6, 51.9)], [(15.4, 50.2), (14.4, 50.4), (13.7, 51), (11.8, 52.4), (9.8, 53.6)], [(19.2, 50), (21, 51.4), (21, 52.3), (18.8, 53), (18.9, 54.4)], [(18, 50), (17, 51.2), (14.6, 52.4), (14.4, 53.6)]],
    "italy_adriatic": [[(7.2, 44.8), (9, 45.1), (11, 45), (12.4, 44.95)], [(11.8, 43.7), (11.2, 43.8), (10.3, 43.7)], [(12.2, 43.4), (12.4, 42), (12.3, 41.75)]],
    "balkans": [[(19, 45.3), (20.5, 44.8), (22.6, 44.2), (26, 43.9), (28, 45.2), (29.6, 45.1)]],
    "north_america": [[(-94, 47), (-91, 43), (-90, 38.6), (-89.2, 35), (-91, 31), (-89.6, 29.2)], [(-112, 46), (-104, 47.8), (-100, 44), (-95.6, 41), (-90.4, 38.7)], [(-108, 39.6), (-111.4, 37), (-114, 36), (-114.6, 32)], [(-107, 37.6), (-106.5, 32), (-102, 29.4), (-97.4, 26)], [(-83, 42.3), (-76.4, 44.2), (-71, 46.9), (-66, 49.4)]],
    "south_america": [[(-74, -10), (-73, -4), (-67, -3), (-60, -3.2), (-54, -2), (-50.4, -0.4)], [(-47, -19), (-53, -22), (-54.6, -25.6), (-58.6, -27.4), (-60, -32), (-58.4, -34.2)], [(-66, 3), (-67, 7), (-62, 8.4), (-60.8, 9)]]}


def details(table, area_id):
    """地図ごとに書き足した物。earth には、すべて描く"""
    return sum(table.values(), []) if area_id == "earth" else table.get(area_id, [])


def mountains(area_id, w, h):
    area = AREAS[area_id]
    if w > 4000:                                                # 大きな絵は、粗く描いて引き伸ばす
        return mountains(area_id, w // 4, h // 4).resize((w, h), Image.BICUBIC)
    out = Image.new("L", (w, h), 0)
    for width, height, points in RANGES + details(DETAIL, area_id):
        layer = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(layer)
        draw_wrapped(lambda f: d.line([f(p) for p in points], fill=height, width=max(1, int(width * w / area.span)), joint="curve"), area, w, h)
        out = ImageChops.lighter(out, layer.filter(ImageFilter.GaussianBlur(width * w / area.span * 0.45)))
    return out


def paint(layers, lons, lats, paper=None):
    """地形の層から、色を塗る"""
    mask, beach, shelf, river, mount, rough, warp, dry = layers
    w, pixels = len(lons), bytearray()
    for y, lat0 in enumerate(lats):
        for x, lon0 in enumerate(lons):
            i = y * w + x
            n = rough[i] / 255 - .5
            # 海岸の境目は、海と陸の色を混ぜてなめらかにする
            solid = (mask[i] - 70) / 110
            if solid < 1:
                # 珊瑚の海の色は低緯度だけ
                if solid <= 0 and not shelf[i] and not paper:
                    pixels += b"\x1c\x42\x68"
                    continue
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
                c = mix(c, (238, 242, 246), gauss(lon0, lat0, -40, 74, 17, 12) * 2 - .5)
                t = mount[i] / 255
                c = mix(c, (128, 112, 94), t * 1.3 - .15 + n * .4)
                c = mix(c, (242, 243, 246), (t + n * .5 - .62) * 4)
                c = mix(c, (226, 206, 160), (170 - beach[i]) / 60)   # 砂浜
                c = tuple(v * (1 + n * .28) for v in c)
                if river[i]:
                    c = mix(c, (62, 118, 142), river[i] / 255)
                if solid < 1:
                    c = mix(sea, c, solid)
            if paper:
                c = mix(PAPER, c, paper[i] / 255)
            pixels += bytes(max(0, min(255, int(v))) for v in c)
    return Image.frombytes("RGB", (w, len(lats)), bytes(pixels))


def paint_tile(job):
    path, layers, lons, lats = job
    paint(layers, lons, lats).save(path, optimize=True)


def paint_tiles(out, area, w, h, layers):
    """区画ごとに塗る。隣とのつなぎ目が出ないように、のりしろを付ける"""
    images = [Image.frombytes("L", (w, h), layer) for layer in layers]
    tw, th = w // TILES[0], h // TILES[1]

    def jobs():
        for row in range(TILES[1]):
            for column in range(TILES[0]):
                left, top = column * tw - BORDER, row * th - BORDER
                right, bottom = left + tw + BORDER * 2, top + th + BORDER * 2
                lons = [area.west + x / w * area.span for x in range(left, right)]
                lats = [area.north - y / h * (area.north - area.south) for y in range(top, bottom)]
                yield out / f"Tile_{column}_{row}.png", [image.crop((left, top, right, bottom)).tobytes() for image in images], lons, lats

    with multiprocessing.Pool() as pool:
        for _ in pool.imap_unordered(paint_tile, jobs()):
            pass
    whole = Image.new("RGB", (2048, 2048 * h // w // 4 * 4))
    for row in range(TILES[1]):
        for column in range(TILES[0]):
            tile = Image.open(out / f"Tile_{column}_{row}.png").crop((BORDER, BORDER, BORDER + tw, BORDER + th))
            x0, x1 = column * whole.width // TILES[0], (column + 1) * whole.width // TILES[0]
            y0, y1 = row * whole.height // TILES[1], (row + 1) * whole.height // TILES[1]
            whole.paste(tile.resize((x1 - x0, y1 - y0), Image.LANCZOS), (x0, y0))
    whole.save(out / "Map.png", optimize=True)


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
    grain = None if area.wraps else fbm(TW, TH, 96, 21).tobytes()

    def edge(x, y, w, h):
        """地図の縁からの距離で 0（紙）〜 1（地図）"""
        if area.wraps:
            return 1.0
        u, v = x / (w - 1), y / (h - 1)
        n = grain[min(TH - 1, int(v * TH)) * TW + min(TW - 1, int(u * TW))] / 255
        return max(0.0, min(1.0, (min(u, 1 - u, (v if v < .5 else 1 - v) * area.depth / area.width) - 0.012 - 0.03 * n) / 0.022))

    # 高さ
    mask = ImageChops.lighter(land_mask(source, area, HW, HH), islets(area_id, HW, HH)).filter(ImageFilter.GaussianBlur(1.2))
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
    mask = ImageChops.lighter(land_mask(source, area, TW, TH), islets(area_id, TW, TH))
    beach = mask.filter(ImageFilter.GaussianBlur(2.5)).tobytes()
    shelf = mask.filter(ImageFilter.GaussianBlur(14)).tobytes()
    mask = mask.filter(ImageFilter.GaussianBlur(1.0)).tobytes()
    river = Image.new("L", (TW, TH), 0)
    for points in details(RIVERS, area_id):
        # 折れ線が目立たないように、かどを丸める
        for _ in range(3):
            points = points[:1] + [tuple(p * (1 - k) + q * k for p, q in zip(a, b)) for a, b in zip(points, points[1:]) for k in (.25, .75)] + points[-1:]
        draw_wrapped(lambda f: ImageDraw.Draw(river).line([f(p) for p in points], fill=255, width=5 if area.wraps else 7, joint="curve"), area, TW, TH)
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
            for cx, cy, rx, ry, g in WET + (WET_EARTH if area_id == "earth" else []):
                v -= g * gauss(lon, lat, cx, cy, rx, ry)
            dry.append(max(0, min(255, int(v * 255))))
    dry = Image.frombytes("L", (cw, ch), bytes(dry)).resize((TW, TH), Image.BICUBIC).tobytes()

    layers = [mask, beach, shelf, river, mount, rough, warp, dry]
    if area_id == "earth":
        paint_tiles(out, area, TW, TH, layers)
        return
    paper = bytes(int(255 * edge(x, y, TW, TH)) for y in range(TH) for x in range(TW)) if not area.wraps else None
    lons = [WEST + x / TW * area.span for x in range(TW)]
    lats = [NORTH - y / TH * (NORTH - SOUTH) for y in range(TH)]
    paint(layers, lons, lats, paper).save(out / "Map.png", optimize=True)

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
