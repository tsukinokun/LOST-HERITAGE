"""全遺産の一覧を整え、地域の盤（遺産・航路）を作る。

    python -I Tools/make_heritage.py <ne_50m_land.geojson>

入力:
    Tools/source/wikidata.json      fetch_heritage.py が取った物
    Tools/heritage_areas.py         地図・種別・位置の決まり
    Tools/heritage_names.txt        名前の直し
    Tools/heritage_east_asia.csv    東アジアだけは、この表で決める
    Tools/heritage_types.json       種別ごとの事業名と文
出力:
    Tools/source/heritage.csv       全遺産の一覧
    Assets/Maps/<地域>/Heritage.json, Board.json
    Assets/Maps/atlas/Map.json, Board.json   全世界の盤（地図の並べ方と、間をつなぐ空路）
    Assets/Maps/earth/Board.json             ひとつの世界の盤（航路だけ。遺産は地域の物を使う）
要 Pillow（陸と海を見分ける）。
"""
import collections
import csv
import heapq
import json
import math
import pathlib
import random
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import heritage_areas as rules
from make_world import AREAS, land_mask, sites_of, to_px

TOOLS = pathlib.Path(__file__).resolve().parent
# 何が評価されたか（番号<TAB>文）。自分たちの言葉で書く
NOTES = {int(number): text.strip() for number, text in (line.split("\t", 1) for line in (TOOLS / "heritage_notes.txt").read_text(encoding="utf-8").splitlines()
                                                         if line.strip() and not line.startswith("#"))}
MAPS = TOOLS.parent / "Assets" / "Maps"
NATURAL = {"mountain", "lake", "karst", "forest", "ice", "bamboo", "volcano", "island", "mangrove", "wetland", "desert", "steppe", "fossil",
           "savanna", "canyon", "reef", "falls", "cave", "glacier", "dunes"}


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
    criteria = collections.defaultdict(set)
    for row in data["criteria"]:
        criteria[row["item"]].add(rules.CRITERIA[row["criterion"]])
    order = list(rules.CRITERIA.values())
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
        # 登録基準は本体の項目から。本体に無ければ、構成資産でない項目から集める
        marks = criteria[row["item"]] or set().union(*(criteria[r["item"]] for r in rows.values() if "-" not in r["id"]))
        sites[number] = {"number": number, "name": row.get("ja", ""), "english": row.get("en", ""), "countries": "/".join(sorted(countries[row["item"]])),
                         "year": str(rules.YEARS.get(number, "" if year == "9999" or year < "1978" else year)), "lat": lat, "lon": lon, "criteria": "/".join(sorted(marks, key=order.index)), "note": rules.REMOVED.get(number) or (number in rules.MEMORY and "記憶の地") or (number in rules.WAITING and "待つ地") or ""}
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


def country_names():
    """国の番号から、ふだんの呼び名へ"""
    votes = collections.defaultdict(collections.Counter)
    for row in json.loads((TOOLS / "source" / "wikidata.json").read_text(encoding="utf-8"))["countries"]:
        if "code" in row and "country" in row:
            votes[row["code"]][row["country"]] += 1
    names = {code: count.most_common(1)[0][0] for code, count in votes.items()}
    names.update(CN="中国", US="アメリカ", KR="韓国", KP="北朝鮮", GB="イギリス", CZ="チェコ", ZA="南アフリカ", DO="ドミニカ共和国", MK="北マケドニア", VA="バチカン", FM="ミクロネシア")
    return names


QUIET = "ここは、いま静けさを待っている。灯をひとつ、置いていく。"


def kind_of(number):
    return "memory" if number in rules.MEMORY else "waiting" if number in rules.WAITING else "normal"


def hush(source, number):
    """記憶の地と待つ地は、お金の対象にしない"""
    kind = kind_of(number)
    if kind != "normal":
        source.update(shape="cenotaph" if kind == "memory" else "lantern", ruinText="" if kind == "memory" else QUIET, restoredText="", projects=[])


def category_of(site, guess):
    """文化・自然・複合は、登録基準で決まる（(i)〜(vi) が文化、(vii)〜(x) が自然）。基準がわからなければ形から推した物"""
    marks = set(site["criteria"].split("/")) - {""}
    if not marks:
        return guess
    natural, cultural = bool(marks & {"vii", "viii", "ix", "x"}), bool(marks - {"vii", "viii", "ix", "x"})
    return "mixed" if natural and cultural else "natural" if natural else "cultural"


def facts(site, names):
    """記録帳に載せる事実"""
    number = site["number"]
    codes = [] if site["number"] == 724 else site["countries"].split("/") if site["countries"] else ["NL"]
    return {"number": number, "kind": kind_of(number), "year": int(site["year"] or 0), "criteria": [c for c in site["criteria"].split("/") if c], "note": NOTES.get(number, ""), "place": rules.PLACE_NAMES.get(number) or "・".join(names.get("NL", "オランダ") if c == "NL" else names[c] for c in codes if c in names or c == "NL")}


def rows_of(area_id, sites):
    """その地図に入れる遺産: 番号・名前・種別・地方・位置"""
    if (TOOLS / f"heritage_{area_id}.csv").exists():
        for row in csv.DictReader(open(TOOLS / f"heritage_{area_id}.csv", encoding="utf-8")):
            site = sites[int(row["number"])]
            yield site["number"], row["name"], row["type"], row["area"], float(row["lat"] or site["lat"]), float(row["lon"] or site["lon"])
        return
    names = {int(line.split(" ", 1)[0]): line.split(" ", 1)[1].strip() for line in open(TOOLS / "heritage_names.txt", encoding="utf-8") if line.strip()}
    area = AREAS[area_id]
    dx, dy = 8 / area.lon_scale, 8 / area.lat_scale
    for number, site in sites.items():
        if number in rules.REMOVED or rules.area_of(site) != area_id:
            continue
        lat, lon = rules.POSITION.get(number, (site["lat"], site["lon"]))
        lon += 360 if lon < area.west - 20 and area.east > 180 else 0
        # 地図からはみ出す離島は、縁に置く
        x, y = max(area.west + dx, min(area.east - dx, lon)), max(area.south + dy, min(area.north - dy, lat))
        if abs(x - lon) > 3 or abs(y - lat) > 3:
            print("moved", area_id, number, site["name"], lat, lon)
        name = names.get(number, site["name"])
        yield number, name, rules.type_of(number, name, site["english"], area_id), rules.district_of(area_id, lat, lon), y, x


def make_area(area_id, sites, land_path):
    area = AREAS[area_id]
    types = json.loads((TOOLS / "heritage_types.json").read_text(encoding="utf-8"))
    world = {row["id"]: row for row in json.loads((MAPS / "world" / "Heritage.json").read_text(encoding="utf-8"))["heritages"]}
    countries = country_names()
    used, heritages = collections.Counter(), []
    for number, name, kind, district, lat, lon in rows_of(area_id, sites):
        site = sites[number]
        assert number not in rules.REMOVED, (number, site["note"])
        assert area.south < lat < area.north and area.west < lon < area.east, (number, lat, lon)
        if number in rules.HANDMADE:
            source = dict(world[rules.HANDMADE[number]], region=district)
            source["name"] = name if area_id == "east_asia" else source["name"]
        else:
            small, middle, large, ruin, restored = types[kind]
            k = used[kind]
            used[kind] += kind_of(number) == "normal"
            source = {"id": f"w{number}", "name": name, "region": district, "category": "natural" if kind in NATURAL else "cultural", "shape": kind,
                      "lat": 0, "lon": 0, "ruinText": ruin[k % len(ruin)], "restoredText": restored[k % len(restored)],
                      "projects": make_projects(number, (small, middle, large))}
        source.update(lat=round(lat, 3), lon=round(lon - 360 if lon > 180 else lon, 3), **facts(site, countries))
        source["category"] = category_of(site, source["category"])
        hush(source, number)
        heritages.append(source)
    start = rules.START[area_id]
    heritages.sort(key=lambda row: row["number"] != start if area_id != "east_asia" else 0)
    assert area.start in {row["id"] for row in heritages}, area.start
    write_rows(MAPS / area_id / "Heritage.json", "heritages", heritages)

    w, h = 1400, int(1400 * area.depth / area.width)
    mask = land_mask(land_path, area, w, h)
    def east(site):
        return site["lon"] + (360 if site["lon"] < area.west else 0)

    points = [(east(site) * area.lon_scale, site["lat"] * area.lat_scale) for site in heritages]
    rng, routes = random.Random(7), []
    for i, j in connect(points):
        a, b = heritages[i], heritages[j]
        length = math.dist(points[i], points[j])
        wet = 0
        for k in range(1, 20):
            x, y = to_px(east(a) + (east(b) - east(a)) * k / 20, a["lat"] + (b["lat"] - a["lat"]) * k / 20, area, w, h)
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


def make_atlas():
    """全部の地図を、地図帳のページのように並べて空路でつなぐ"""
    pages = []
    for row, ids in enumerate(rules.PAGES):
        pages += [{"id": area_id, "x": (column - 2) * 310.0, "z": (1 - row) * 245.0} for column, area_id in enumerate(ids)]
    body = ",\n".join("  " + json.dumps(page) for page in pages)
    (MAPS / "atlas").mkdir(exist_ok=True)
    (MAPS / "atlas" / "Map.json").write_text('{ "pages": [\n%s\n] }\n' % body, encoding="utf-8")
    data = {page["id"]: json.loads((MAPS / page["id"] / "Heritage.json").read_text(encoding="utf-8"))["heritages"] for page in pages}

    def far(a, b):
        p, q, d = math.radians(a["lat"]), math.radians(b["lat"]), math.radians(a["lon"] - b["lon"])
        return math.acos(max(-1, min(1, math.sin(p) * math.sin(q) + math.cos(p) * math.cos(q) * math.cos(d))))

    rng, used, routes = random.Random(11), collections.Counter(), []
    for one, two, count in rules.AIR:
        near = sorted((far(a, b) * (1 + used[a["id"]] + used[b["id"]]) + 0.05 * (used[a["id"]] + used[b["id"]]), a["id"], b["id"]) for a in data[one] for b in data[two])
        # 2本目からは、離れた所どうしを結ぶ
        taken = []
        for _, a, b in near[::max(1, len(near) // 400)] if count > 1 else near[:1]:
            if len(taken) < count and not used[a] and not used[b]:
                taken.append((a, b))
                used[a] += 1
                used[b] += 1
        for a, b in taken:
            spaces = [rng.choice(("income", "card", "income")) for _ in range(rng.choice((2, 3)))]
            routes.append({"id": f"{a}~{b}", "from": a, "to": b, "kind": "air", "spaces": spaces})
    write_rows(MAPS / "atlas" / "Board.json", "routes", routes)
    print("atlas", sum(len(rows) for rows in data.values()), "heritages,", len(routes), "air routes")


def place_earth(sources):
    """地域の地図に収めるためにずらした遺産を、1枚の世界地図では本来の位置へ戻す"""
    path, rows = MAPS / "earth" / "Positions.json", []
    path.parent.mkdir(exist_ok=True)
    path.unlink(missing_ok=True)
    for site in sites_of("earth"):
        source = sources[site["number"]]
        if source["lat"] is None or site["number"] in rules.SCATTERED:
            continue
        lon = (site["lon"] - source["lon"] + 180) % 360 - 180
        if abs(lon) > 0.3 or abs(site["lat"] - source["lat"]) > 0.3:
            rows.append({"id": site["id"], "lat": round(source["lat"], 3), "lon": round(source["lon"], 3)})
    write_rows(path, "positions", rows)
    print("earth", len(rows), "positions restored", [row["id"] for row in rows])


def make_earth(land_path):
    """1枚の世界地図に、全部の遺産を置いてつなぐ。遺産の表は地域の物をそのまま使う"""
    area = AREAS["earth"]
    sites = sites_of("earth")
    n, full = len(sites), area.width

    def apart(a, b):
        dx = (b[0] - a[0] + full / 2) % full - full / 2
        return dx, b[1] - a[1]

    points = [((s["lon"] + (360 if s["lon"] < area.west else 0)) * area.lon_scale, s["lat"] * area.lat_scale) for s in sites]
    dist = [[math.hypot(*apart(a, b)) for b in points] for a in points]
    near = [sorted(range(n), key=row.__getitem__)[1:] for row in dist]
    pairs = sorted((dist[i][j], i, j) for i in range(n) for j in range(i + 1, n))
    links = [set() for _ in range(n)]

    def add(i, j):
        links[i].add(j)
        links[j].add(i)

    for d, i, j in pairs:                                       # 相対近傍グラフ（必ず全部つながる）
        for k in near[i]:
            if dist[i][k] >= d:
                add(i, j)
                break
            if dist[j][k] < d:
                break

    def free(i, j):
        """ほかの線と交わらないか。i のまわりで、東西の端をならして調べる"""
        p, q = (0, 0), apart(points[i], points[j])
        for a in range(n):
            for b in links[a]:
                if a < b and not {a, b} & {i, j}:
                    c = apart(points[i], points[a])
                    e = apart(points[a], points[b])
                    if crosses(p, q, c, (c[0] + e[0], c[1] + e[1])):
                        return False
        return True

    def roundabout(i, j, limit):
        """今ある線では limit より遠回りになるか"""
        best, todo = {i: 0.0}, [(0.0, i)]
        while todo:
            d, k = heapq.heappop(todo)
            if k == j:
                return False
            for m in links[k]:
                e = d + dist[k][m]
                if e < best.get(m, limit):
                    best[m] = e
                    heapq.heappush(todo, (e, m))
        return True

    for d, i, j in pairs:                                       # 行き止まりをなくす
        if (len(links[i]) < 2 or len(links[j]) < 2) and j not in links[i] and free(i, j):
            add(i, j)
    for d, i, j in pairs:                                       # 遠回りしかない所に近道を足す
        if d >= 60:
            break
        if j not in links[i] and roundabout(i, j, d * 4) and free(i, j):
            add(i, j)
    assert all(len(link) >= 2 for link in links)

    ids = {s["id"]: i for i, s in enumerate(sites)}
    flights = set()                                             # 大洋を渡る空路は、全世界の盤の物をもらう
    for route in json.loads((MAPS / "atlas" / "Board.json").read_text(encoding="utf-8"))["routes"]:
        i, j = sorted((ids[route["from"]], ids[route["to"]]))
        if dist[i][j] > 150 and j not in links[i]:
            flights.add((i, j))

    w, h = 3600, int(3600 * area.depth / area.width)
    mask = land_mask(land_path, area, w, h)
    rng, routes = random.Random(17), []
    for i, j in [(i, j) for i in range(n) for j in sorted(links[i]) if i < j] + sorted(flights):
        length, (dx, dy) = dist[i][j], apart(points[i], points[j])
        wet = 0
        for k in range(1, 20):
            lon = (points[i][0] + dx * k / 20) / area.lon_scale
            lon = (lon - area.west) % 360 + area.west
            x, y = to_px(lon, (points[i][1] + dy * k / 20) / area.lat_scale, area, w, h)
            wet += mask.getpixel((min(w - 1, int(x)), min(h - 1, int(y)))) < 128
        flight = (i, j) in flights
        kind = "air" if flight or (wet >= 7 and length > 60) else "land" if wet < 7 else "sea"
        # 遺産がまばらな所の長い道には、マスを多く置き、良いことの起きるマスを増やす
        sparse = length > 20
        count = 5 if flight else min(12, 5 + round((length - 20) / 14)) if sparse else max(1, min(5, round(length / 3.6) - 1))
        names, weights = ("income", "loss", "card", "bonus", "event"), (22, 12, 22, 22, 22) if sparse else (45, 28, 27, 0, 0)
        spaces = []
        while len(spaces) < count:
            space = rng.choices(names, weights)[0]
            if not spaces or space != spaces[-1] or (space == "income" and not sparse):
                spaces.append(space)
        routes.append({"id": f'{sites[i]["id"]}-{sites[j]["id"]}', "from": sites[i]["id"], "to": sites[j]["id"], "kind": kind, "spaces": spaces})
    (MAPS / "earth").mkdir(exist_ok=True)
    write_rows(MAPS / "earth" / "Board.json", "routes", routes)
    print("earth", n, "heritages,", len(routes), "routes,", n + sum(len(r["spaces"]) for r in routes), "spaces", collections.Counter(r["kind"] for r in routes),
          collections.Counter(s for r in routes for s in r["spaces"]), "flights", len(flights))


def mark_world(sites):
    """手作りの28件にも、記録帳に載せる事実を書き込む"""
    path, countries = MAPS / "world" / "Heritage.json", country_names()
    text = re.sub(r' "number": \d+,(?: "kind": "\w+",)? "year": \d+,(?: "criteria": \[[^\]]*\],)?(?: "note": "[^"]*",)? "place": "[^"]*",', "", path.read_text(encoding="utf-8"))
    for number, key in rules.HANDMADE.items():
        fact = json.dumps(facts(sites[number], countries), ensure_ascii=False)[1:-1]
        assert f'{{ "id": "{key}",' in text, key
        text = text.replace(f'{{ "id": "{key}",', f'{{ "id": "{key}", {fact},')
    for number, key in rules.HANDMADE.items():
        if kind_of(number) == "normal":
            continue
        row = next(row for row in json.loads(text)["heritages"] if row["id"] == key)
        hush(row, number)
        start = text.index(f'{{ "id": "{key}",')
        end = json.JSONDecoder().raw_decode(text, start)[1]
        text = text[:start] + json.dumps(row, ensure_ascii=False) + text[end:]
        text = text.replace(f'{{"id": "{key}",', f'{{ "id": "{key}",')
    path.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    sites = load_sites()
    with open(TOOLS / "source" / "heritage.csv", "w", encoding="utf-8", newline="") as file:
        writer = csv.DictWriter(file, list(next(iter(sites.values()))))
        writer.writeheader()
        writer.writerows(sites.values())
    live = [s for s in sites.values() if s["number"] not in rules.REMOVED]
    print("all", len(live), "/ no position", sum(s["lat"] is None for s in live), "/ no japanese name", sum(not s["name"] for s in live))
    mark_world(sites)
    for area_id in rules.START:
        make_area(area_id, sites, sys.argv[1])
    make_atlas()
    place_earth(sites)
    make_earth(sys.argv[1])
