"""記憶のカードに使う写真を、Wikimedia Commons から集める。

使えるのは public domain・CC0・CC BY・CC BY-SA（版は問わない）だけ。NC・ND・GFDL だけの物は使わない。
CC BY と CC BY-SA は、撮った人とライセンスを必ずカードの下に書く（Credits.json に残し、ゲームが表示する）。

    python -I Tools/fetch_cards.py find <作業フォルダ>     候補を探す（作業フォルダの found.json に途中まで残る）
    python -I Tools/fetch_cards.py count <作業フォルダ>    取る枚数と大きさの見込みを出す（何も落とさない）
    python -I Tools/fetch_cards.py meta <作業フォルダ>     取ってある写真の素性（作者・ライセンス）だけを読み直す
    python -I Tools/fetch_cards.py get <作業フォルダ>      候補の縮小版を取る（<作業フォルダ>/raw/<番号>.jpg、選んだ物は got.json）

目で見て外した写真は Tools/source/cards_rejected.txt に「番号<TAB>ファイル名」で書く。find と get をもう一度回すと、
外した番号には次の候補を探して取る。
相手に負担をかけないよう間隔を空け、待てと言われたら（429）待つ。途中で止めても続きから始まる。
"""
import html
import json
import pathlib
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
AGENT = {"User-Agent": "heritage-list-tool/1.1"}
API = "https://commons.wikimedia.org/w/api.php?"
# public domain・CC0・CC BY・CC BY-SA（NC や ND は Commons に無いが、念のため外す）
FREE = re.compile(r"^(public domain|cc0|pd\b|cc[ -]by(-sa)?[ -]\d)", re.I)
UNFREE = re.compile(r"\bnc\b|\bnd\b|non.?commercial|no.?deriv", re.I)
# 写真や絵でない物、その場所の姿でない物、ユネスコの物
SKIP = re.compile(r"\bmap\b|\bplan\b|logo|flag|coat.of|\bstamp\b|coin|portrait|banknote|diagram|chart|karte|plano|mapa|landsat|satellite|\bISS\d*\b|STS\d|NASA|sentinel|manuscript|signature|model|drone strike|corpse|bodies|dead\b|soldier|prisoner|unesco|whc\b|plaque|\bsign\b|poster", re.I)
FIELDS = "LicenseShortName|LicenseUrl|Artist|Attribution|Credit|DateTimeOriginal|Restrictions"
AVERAGE = 210_000    # 縮小版1枚のおよその大きさ（前に集めた 500 枚の平均）
wait = 2.0


def fetch(url, body=None):
    global wait
    for _ in range(6):
        time.sleep(wait)
        try:
            with urllib.request.urlopen(urllib.request.Request(url, body, AGENT), timeout=120) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code not in (429, 503):
                raise
            pause = e.headers.get("Retry-After", "")
            pause = int(pause) if pause.isdigit() else 60
            wait = min(wait * 1.5, 30)
            print("told to wait", pause, flush=True)
            time.sleep(pause + 5)
    raise SystemExit("refused too many times; try again later")


def ask(**query):
    return json.loads(fetch(API + urllib.parse.urlencode({"action": "query", "format": "json", "prop": "imageinfo", "iiprop": "url|size|mime|extmetadata|user", "iiurlwidth": 960,
                                                          "iiextmetadatafilter": FIELDS, "maxlag": 5, **query})))


def rejected():
    """目で見て外した写真（番号 → ファイル名の集まり）"""
    out = {}
    for line in (ROOT / "Tools/source/cards_rejected.txt").read_text(encoding="utf-8").splitlines():
        number, _, title = line.partition("\t")
        if number.isdigit() and title:
            out.setdefault(number, set()).add(title.strip())
    return out


def read(page):
    """使える写真なら、その素性を返す"""
    info = (page.get("imageinfo") or [None])[0]
    if not info or info["mime"] != "image/jpeg":
        return None
    meta = {k: re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", "", str(v["value"])))).strip() for k, v in info.get("extmetadata", {}).items()}
    license = meta.get("LicenseShortName", "")
    if not FREE.match(license) or UNFREE.search(license) or SKIP.search(page["title"]):
        return None
    if re.search("unesco", meta.get("Artist", "") + meta.get("Credit", ""), re.I):
        return None
    if info["width"] < 900 or not 1.15 < info["width"] / info["height"] < 2.1:
        return None
    return {"title": page["title"][5:], "license": license, "license_url": meta.get("LicenseUrl", ""), "artist": meta.get("Artist", "")[:120],
            "attribution": meta.get("Attribution", "")[:120], "user": info.get("user", ""), "date": meta.get("DateTimeOriginal", "")[:40],
            "page": info["descriptionurl"], "thumb": info["thumburl"], "index": page.get("index", 0)}


def find(work):
    state_path = work / "found.json"
    state = json.loads(state_path.read_text(encoding="utf-8")) if state_path.exists() else {"lead": None, "done": [], "found": {}}

    def keep():
        state_path.write_text(json.dumps(state, ensure_ascii=False, indent=0), encoding="utf-8")

    if state["lead"] is None:
        query = "SELECT ?id ?i ?c WHERE { ?item wdt:P757 ?id . OPTIONAL { ?item wdt:P18 ?i } OPTIONAL { ?item wdt:P373 ?c } }"
        rows = json.loads(fetch("https://query.wikidata.org/sparql", urllib.parse.urlencode({"query": query, "format": "json"}).encode()))["results"]["bindings"]
        lead = {}
        for row in rows:
            number = re.match(r"\d+", row["id"]["value"])
            if not number:
                continue
            number = number.group()
            spot = lead.setdefault(number, {"main": [], "files": [], "categories": []})
            main = "-" not in row["id"]["value"]
            if "i" in row:
                name = urllib.parse.unquote(row["i"]["value"].rsplit("/", 1)[1])
                if name not in spot["files"]:
                    spot["files"].insert(0 if main else len(spot["files"]), name)
            if "c" in row and main and row["c"]["value"] not in spot["categories"]:
                spot["categories"].append(row["c"]["value"])
        state["lead"] = lead
        keep()
    lead = state["lead"]
    # まず、代表の写真（1件につき4枚まで）
    names = [(number, name) for number, spot in lead.items() for name in spot["files"][:4]]
    for k in range(0, len(names), 40):
        if f"lead{k}" in state["done"]:
            continue
        part = names[k:k + 40]
        data = ask(titles="|".join("File:" + name for _, name in part))["query"]
        normal = {n["from"]: n["to"] for n in data.get("normalized", [])}
        pages = {page["title"]: page for page in data["pages"].values()}
        for number, name in part:
            page = pages.get(normal.get("File:" + name, "File:" + name))
            item = page and read(page)
            if item and item["title"] not in {i["title"] for i in state["found"].get(number, [])}:
                state["found"].setdefault(number, []).append(item)
        state["done"].append(f"lead{k}")
        keep()
    print("lead images:", len(state["found"]), flush=True)
    # 使える物が無ければ、分類の中から探す
    out = rejected()
    for number, spot in sorted(lead.items(), key=lambda row: int(row[0])):
        usable = [i for i in state["found"].get(number, []) if i["title"] not in out.get(number, set())]
        if usable or f"cat{number}" in state["done"] or not spot["categories"]:
            continue
        data = ask(generator="search", gsrnamespace=6, gsrlimit=20, gsrsearch=f'deepcat:"{spot["categories"][0]}" filemime:jpeg')
        items = sorted(filter(None, map(read, data.get("query", {}).get("pages", {}).values())), key=lambda item: item["index"])
        seen = {i["title"] for i in state["found"].get(number, [])}
        state["found"].setdefault(number, []).extend(i for i in items[:6] if i["title"] not in seen)
        state["done"].append(f"cat{number}")
        keep()
        if len(state["done"]) % 50 == 0:
            print(len(state["done"]), "asked,", sum(1 for v in state["found"].values() if v), "found", flush=True)
    print("found", sum(1 for v in state["found"].values() if v))


def wanted(work):
    """取るべき物（番号 → 候補）。取ってある物が外されていなければ、そのまま"""
    found = json.loads((work / "found.json").read_text(encoding="utf-8"))["found"]
    got_path = work / "got.json"
    got = json.loads(got_path.read_text(encoding="utf-8")) if got_path.exists() else {}
    out = rejected()
    plan = {}
    for number, items in found.items():
        if number in got and got[number]["title"] not in out.get(number, set()) and (work / "raw" / f"{number}.jpg").exists():
            continue
        usable = [i for i in items if i["title"] not in out.get(number, set())]
        if usable:
            plan[number] = usable[0]
    return got, plan


def count(work):
    got, plan = wanted(work)
    print(len(got), "kept,", len(plan), "to get, about", len(plan) * AVERAGE // 1_000_000, "MB")


def refresh(got):
    """取ってある写真の素性を、Commons から読み直す（投稿者などが欠けている物）"""
    titles = [(number, item["title"]) for number, item in got.items() if "user" not in item]
    for k in range(0, len(titles), 40):
        part = titles[k:k + 40]
        data = ask(titles="|".join("File:" + t for _, t in part))["query"]
        normal = {n["from"]: n["to"] for n in data.get("normalized", [])}
        pages = {page["title"]: page for page in data["pages"].values()}
        for number, title in part:
            page = pages.get(normal.get("File:" + title, "File:" + title))
            item = page and read(page)
            if item:
                got[number] = item
            else:
                print(number, title, "is no longer usable", flush=True)
                got.pop(number)


def meta(work):
    """取ってある写真の素性だけを読み直す（写真は落とさない）"""
    got_path = work / "got.json"
    got = json.loads(got_path.read_text(encoding="utf-8"))
    refresh(got)
    got_path.write_text(json.dumps(got, ensure_ascii=False, indent=0), encoding="utf-8")
    print("have", len(got), "images")


def get(work):
    (work / "raw").mkdir(exist_ok=True)
    got, plan = wanted(work)
    got_path = work / "got.json"
    refresh(got)
    for number in [n for n in got if n in plan or not (work / "raw" / f"{n}.jpg").exists()]:
        got.pop(number)
    for number, item in sorted(plan.items(), key=lambda row: int(row[0])):
        try:
            (work / "raw" / f"{number}.jpg").write_bytes(fetch(item["thumb"]))
            got[number] = item
        except (urllib.error.HTTPError, urllib.error.URLError) as e:
            print(number, e, flush=True)
        if len(got) % 50 == 0:
            got_path.write_text(json.dumps(got, ensure_ascii=False, indent=0), encoding="utf-8")
    got_path.write_text(json.dumps(got, ensure_ascii=False, indent=0), encoding="utf-8")
    print("have", len(got), "images,", sum(p.stat().st_size for p in (work / "raw").glob("*.jpg")) // 1000000, "MB")


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    {"find": find, "count": count, "meta": meta, "get": get}[sys.argv[1]](folder)
