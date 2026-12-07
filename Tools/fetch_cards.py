"""記憶のカードに使う絵を、Wikimedia Commons の public domain / CC0 から集める。

    python -I Tools/fetch_cards.py find <作業フォルダ>     候補を探す（作業フォルダの found.json に途中まで残る）
    python -I Tools/fetch_cards.py get <作業フォルダ>      候補の縮小版を取る（<作業フォルダ>/raw/<番号>.jpg、最大 500 枚）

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

AGENT = {"User-Agent": "heritage-list-tool/1.0"}
API = "https://commons.wikimedia.org/w/api.php?"
FREE = re.compile(r"^(public domain|cc0|pd\b)", re.I)
# 写真や絵でない物、その場所の姿でない物
SKIP = re.compile(r"\bmap\b|\bplan\b|logo|flag|coat.of|\bstamp\b|coin|portrait|banknote|diagram|chart|karte|plano|mapa|landsat|satellite|\bISS\b|STS\d|NASA|sentinel|manuscript|signature|model|drone strike|corpse|bodies|dead\b|soldier|prisoner", re.I)
LIMIT = 500
wait = 5.0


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
    return json.loads(fetch(API + urllib.parse.urlencode({"action": "query", "format": "json", "prop": "imageinfo", "iiprop": "url|size|mime|extmetadata", "iiurlwidth": 960,
                                                          "iiextmetadatafilter": "LicenseShortName|Artist|DateTimeOriginal|Restrictions", "maxlag": 5, **query})))


def read(page):
    """使える絵なら、その素性を返す"""
    info = (page.get("imageinfo") or [None])[0]
    if not info or info["mime"] != "image/jpeg":
        return None
    meta = {k: re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", "", str(v["value"])))).strip() for k, v in info.get("extmetadata", {}).items()}
    if not FREE.match(meta.get("LicenseShortName", "")) or SKIP.search(page["title"]):
        return None
    if info["width"] < 900 or not 1.15 < info["width"] / info["height"] < 2.1:
        return None
    return {"title": page["title"][5:], "license": meta["LicenseShortName"], "artist": meta.get("Artist", "")[:80], "date": meta.get("DateTimeOriginal", "")[:40],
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
            number = re.match(r"\d+", row["id"]["value"]).group()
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
    # まず、代表の写真（1件につき3枚まで）
    names = [(number, name) for number, spot in lead.items() for name in spot["files"][:3]]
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
            if item:
                state["found"].setdefault(number, []).append(item)
        state["done"].append(f"lead{k}")
        keep()
    print("lead images:", len(state["found"]), flush=True)
    # 無ければ、分類の中から探す
    for number, spot in sorted(lead.items(), key=lambda row: int(row[0])):
        if number in state["found"] or f"cat{number}" in state["done"] or not spot["categories"]:
            continue
        data = ask(generator="search", gsrnamespace=6, gsrlimit=20,
                   gsrsearch=f'deepcat:"{spot["categories"][0]}" filemime:jpeg haswbstatement:P6216=Q19652|P275=Q6938433')
        items = sorted(filter(None, map(read, data.get("query", {}).get("pages", {}).values())), key=lambda item: item["index"])
        if items:
            state["found"][number] = items[:4]
        state["done"].append(f"cat{number}")
        keep()
        if len(state["done"]) % 50 == 0:
            print(len(state["done"]), "asked,", len(state["found"]), "found", flush=True)
    print("found", len(state["found"]))


def get(work):
    global wait
    wait = 2.0
    (work / "raw").mkdir(exist_ok=True)
    found = json.loads((work / "found.json").read_text(encoding="utf-8"))["found"]
    count = len(list((work / "raw").glob("*.jpg")))
    for number, items in sorted(found.items(), key=lambda row: int(row[0])):
        path = work / "raw" / f"{number}.jpg"
        if path.exists() or count >= LIMIT:
            continue
        try:
            path.write_bytes(fetch(items[0]["thumb"]))
            count += 1
        except (urllib.error.HTTPError, urllib.error.URLError) as e:
            print(number, e, flush=True)
    print("got", count, "images,", sum(p.stat().st_size for p in (work / "raw").glob("*.jpg")) // 1000000, "MB")


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    {"find": find, "get": get}[sys.argv[1]](folder)
