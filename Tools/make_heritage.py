"""全遺産の一覧を整え、地域の盤（遺産・航路）を作る。

    python -I Tools/make_heritage.py <ne_50m_land.geojson>

入力:
    Tools/source/wikidata.json      fetch_heritage.py が取った物
    Tools/heritage_<地域>.csv       その地域に入れる遺産（名前・種別・位置を手で直す表）
    Tools/heritage_types.json       種別ごとの事業名と文
出力:
    Tools/source/heritage.csv       全遺産の一覧
    Assets/Maps/<地域>/Heritage.json, Board.json
要 Pillow（陸と海を見分ける）。
"""
import collections
import csv
import json
import math
import pathlib
import random
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_world import AREAS, land_mask, to_px

TOOLS = pathlib.Path(__file__).resolve().parent
MAPS = TOOLS.parent / "Assets" / "Maps"
# 抹消された物と、ほかの番号に統合された物
REMOVED = {654: "抹消", 1156: "抹消", 1150: "抹消", 133: "304 に統合", 161: "933 に統合", 291: "275 に統合"}
# 記憶の地として扱いを確かめるまで、盤に出さない物（段階F）
HELD = {775: "原爆ドーム", 1484: "明治日本の産業革命遺産", 1698: "佐渡島の金山"}
# 手作りの文と事業を、世界の盤から借りる物
HANDMADE = {688: "kyoto", 438: "great_wall"}
NATURAL = {"mountain", "lake", "karst", "forest", "ice", "bamboo", "volcano", "island", "mangrove", "wetland", "desert", "steppe", "fossil"}


def load_sites():
    """番号ごとに1件へまとめる"""
    data = json.loads((TOOLS / "source" / "wikidata.json").read_text(encoding="utf-8"))
    countries, years, parts = collections.defaultdict(set), {}, {}
    for row in data["countries"]:
        if "code" in row:
            countries[row["item"]].add(row["code"])
    for row in data["status"]:
        if row["status"] == "Q9259":
            year = row.get("start", "")[:4]
            years[row["item"]] = min(years.get(row["item"], "9999"), year or "9999")
    for row in data["parts"]:
        parts.setdefault(row["item"], row["coord"])
    groups = collections.defaultdict(dict)
    for row in data["sites"]:
        groups[int(re.match(r"\d+", row["id"]).group())].setdefault(row["item"], row)
    sites = {}
    for number, rows in sorted(groups.items()):
        # 構成資産（-001 など）より本体、地物より世界遺産の項目を選ぶ
        row = min(rows.values(), key=lambda r: ("-" in r["id"], r["item"] not in years, "coord" not in r, "ja" not in r, int(r["item"][1:])))
        coord = row.get("coord") or next((r["coord"] for r in rows.values() if "coord" in r), parts.get(row["item"], ""))
        lon, lat = (float(v) for v in coord[6:-1].split()) if coord.startswith("Point(") else (None, None)
        year = years.get(row["item"], "")
        sites[number] = {"number": number, "name": row.get("ja", ""), "english": row.get("en", ""), "countries": "/".join(sorted(countries[row["item"]])),
                         "year": "" if year == "9999" else year, "lat": lat, "lon": lon, "note": REMOVED.get(number, HELD.get(number) and "記憶の地の候補" or "")}
    return sites


def crosses(a, b, c, d):
    def side(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    return side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0


def connect(points):
    """近い遺産どうしを、交わらない線で結ぶ。全部つながり、どこも2本以上になる"""
    n = len(points)
    dist = [[math.dist(a, b) for b in points] for a in points]
    pairs = sorted((dist[i][j], i, j) for i in range(n) for j in range(i + 1, n))
    edges = set()
    for d, i, j in pairs:                                       # 相対近傍グラフ（必ず全部つながる）
        if all(max(dist[i][k], dist[j][k]) >= d for k in range(n) if k != i and k != j):
            edges.add((i, j))

    def free(i, j):
        return all({i, j} & {a, b} or not crosses(points[i], points[j], points[a], points[b]) for a, b in edges)

    def degree(i):
        return sum(i in e for e in edges)

    def route(i, goal):
        best, todo = {i: 0}, {i}
        while todo:
            k = min(todo, key=best.get)
            todo.discard(k)
            if k == goal:
                return best[k]
            for a, b in edges:
                if k in (a, b):
                    other = a + b - k
                    if best[k] + dist[k][other] < best.get(other, 1e9):
                        best[other] = best[k] + dist[k][other]
                        todo.add(other)
        return 1e9

    for d, i, j in pairs:                                       # 行き止まりをなくす
        if (i, j) not in edges and (degree(i) < 2 or degree(j) < 2) and free(i, j):
            edges.add((i, j))
    for d, i, j in pairs:                                       # 遠回りしかない所に近道を足す
        if d < 22 and (i, j) not in edges and free(i, j) and route(i, j) > d * 4:
            edges.add((i, j))
    assert all(degree(i) >= 2 for i in range(n))
    return sorted(edges)


def make_projects(number, names):
    rng = random.Random(number)
    small, middle, large = rng.choice((1000, 1500, 2000, 2500)), rng.randrange(5000, 12001, 1000), rng.choice((16000, 20000, 24000, 30000, 40000))
    costs = (small, middle, large)
    yields = (45 - small // 100, 17 - middle // 2000, 10 - large // 20000)
    return [{"id": key, "name": name, "cost": c, "yieldPercent": y} for key, name, c, y in zip(("small", "middle", "large"), names, costs, yields)]


def write_rows(path, key, rows):
    body = ",\n".join("  " + json.dumps(row, ensure_ascii=False) for row in rows)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text('{ "%s": [\n%s\n] }\n' % (key, body), encoding="utf-8")


def make_area(area_id, sites, land_path):
    area = AREAS[area_id]
    types = json.loads((TOOLS / "heritage_types.json").read_text(encoding="utf-8"))
    world = {row["id"]: row for row in json.loads((MAPS / "world" / "Heritage.json").read_text(encoding="utf-8"))["heritages"]}
    used, heritages = collections.Counter(), []
    for row in csv.DictReader(open(TOOLS / f"heritage_{area_id}.csv", encoding="utf-8")):
        number, kind = int(row["number"]), row["type"]
        site = sites[number]
        assert not site["note"], (number, site["note"])
        lat, lon = float(row["lat"] or site["lat"]), float(row["lon"] or site["lon"])
        assert area.south < lat < area.north and area.west < lon < area.east, (number, lat, lon)
        if number in HANDMADE:
            source = dict(world[HANDMADE[number]], region=row["area"], name=row["name"])
        else:
            small, middle, large, ruin, restored = types[kind]
            k = used[kind]
            used[kind] += 1
            source = {"id": f"w{number}", "name": row["name"], "region": row["area"], "category": "natural" if kind in NATURAL else "cultural", "shape": kind,
                      "lat": 0, "lon": 0, "ruinText": ruin[k % len(ruin)], "restoredText": restored[k % len(restored)],
                      "projects": make_projects(number, (small, middle, large))}
        source.update(lat=round(lat, 3), lon=round(lon, 3))
        heritages.append(source)
    write_rows(MAPS / area_id / "Heritage.json", "heritages", heritages)

    w, h = 1400, int(1400 * area.depth / area.width)
    mask = land_mask(land_path, area, w, h)
    points = [(site["lon"] * area.lon_scale, site["lat"] * area.lat_scale) for site in heritages]
    rng, routes = random.Random(7), []
    for i, j in connect(points):
        a, b = heritages[i], heritages[j]
        length = math.dist(points[i], points[j])
        wet = 0
        for k in range(1, 20):
            x, y = to_px(a["lon"] + (b["lon"] - a["lon"]) * k / 20, a["lat"] + (b["lat"] - a["lat"]) * k / 20, area, w, h)
            wet += mask.getpixel((min(w - 1, int(x)), min(h - 1, int(y)))) < 128
        kind = "land" if wet < 7 else ("air" if length > 22 else "sea")
        count = max(1, min(5, round(length / 3.6) - 1))
        spaces = []
        while len(spaces) < count:
            space = rng.choices(("income", "loss", "card"), (45, 28, 27))[0]
            if not spaces or space != spaces[-1] or space == "income":
                spaces.append(space)
        routes.append({"id": f'{a["id"]}-{b["id"]}', "from": a["id"], "to": b["id"], "kind": kind, "spaces": spaces})
    write_rows(MAPS / area_id / "Board.json", "routes", routes)
    print(area_id, len(heritages), "heritages,", len(routes), "routes,", len(heritages) + sum(len(r["spaces"]) for r in routes), "spaces",
          collections.Counter(r["kind"] for r in routes))


if __name__ == "__main__":
    sites = load_sites()
    with open(TOOLS / "source" / "heritage.csv", "w", encoding="utf-8", newline="") as file:
        writer = csv.DictWriter(file, list(next(iter(sites.values()))))
        writer.writeheader()
        writer.writerows(sites.values())
    live = [s for s in sites.values() if s["number"] not in REMOVED]
    print("all", len(live), "/ no position", sum(s["lat"] is None for s in live), "/ no japanese name", sum(not s["name"] for s in live))
    for area_id in AREAS:
        if (TOOLS / f"heritage_{area_id}.csv").exists():
            make_area(area_id, sites, sys.argv[1])
