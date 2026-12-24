"""集めた写真から、記憶のカードの写真を作る。

    python -I Tools/make_cards.py <作業フォルダ>

fetch_cards.py の作業フォルダの raw/<番号>.jpg と got.json を使う。目で見て外すと決めた写真は Tools/source/cards_rejected.txt に書く。
作る物は Assets/Cards/<番号>.jpg と、出どころの Assets/Cards/Credits.json（撮った人・ライセンスとその URL・Commons のページ）。
ゲームはカードの下に「撮影 <by> ／ <ライセンス>（Wikimedia Commons）」と書く。
"""
import json
import pathlib
import re
import sys
import unicodedata

from PIL import Image, ImageChops, ImageEnhance, ImageOps

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "Assets/Cards"
SIZE = (720, 480)


CYRILLIC = dict(zip("абвгдеёжзийклмнопрстуфхцчшщъыьэюяіїєґў",
                    "a b v g d e yo zh z i y k l m n o p r s t u f kh ts ch sh shch _ y _ e yu ya i yi ye g u".split()))
# 書体に無い字で書かれた名前（ローマ字に直せない物）
NAMES = {"문화재청 (공공누리 제1유형)": "Cultural Heritage Administration (Korea)", "문화재청": "Cultural Heritage Administration (Korea)",
         "കാക്കര": "Kakkara", "جواد یوسفی": "Javad Yousefi", "Σ64": "Sigma64"}
JAPANESE = re.compile(r"[\u3040-\u30ff\u4e00-\u9fff]")


def latin(text):
    """キリル文字をローマ字に直す"""
    out = []
    for c in text:
        t = CYRILLIC.get(c.lower())
        t = "" if t == "_" else t
        out.append(c if t is None else t.capitalize() if c.isupper() else t)
    return "".join(out)


# 目で見て絵・版画だった物（題や日付からは見分けられない）。値は描いた人で、空なら作者欄のまま
WORKS = {"38": "", "59": "", "89": "", "93": "", "97": "", "129": "", "132": "", "373": "", "585": "", "905": "",
         "696": "Johan Christian Dahl", "842": "William Turner"}


def plain(text):
    """ゲームの書体にある字だけにする（英字と日本語。キリル文字はローマ字に）"""
    for k, v in NAMES.items():
        text = text.replace(k, v)
    text = re.sub("[‐-―]", "-", text)    # 年の間の横線を落とさない
    text = unicodedata.normalize("NFC", latin(text))
    kept = "".join(c if " " <= c <= "~" or JAPANESE.match(c) else "".join(d for d in unicodedata.normalize("NFKD", c) if " " <= d <= "~") for c in text)
    return re.sub(r"\s+", " ", kept).strip(" ,;:-")


def author(item):
    """撮った人（作った人）。ゲームの書体で書ける形にする"""
    # 作者欄が無ければ、Commons に載せた人（撮った本人とは限らないので maker() は「提供」と書く）
    name = plain(item.get("attribution") or "") or plain(item["artist"]) or plain(item.get("user", ""))
    name = re.sub(r"^no machine-readable author provided\. (.*) assumed.*$", r"\1", name, flags=re.I)
    name = re.sub(r"^(user|photo|photograph|photographer|author|by)\s*:\s*|\s*at \w+ Wikipedia.*|,?\s*(photographer|own work)$|^\(?c\)?\s+|\s*,?\s*licen[sc]e.*$", "", name, flags=re.I).strip(" ,;:-")
    if not re.search("[A-Za-z]", name) and not JAPANESE.search(name) or re.search("unknown|anonym", name, re.I):
        return ""
    return name if len(name) <= 40 else name[:39].rstrip(" ,;:-") + "…"


def license_of(item):
    """ライセンスの短い名前と URL"""
    name = item["license"]
    if name.upper().startswith("CC0"):
        return "CC0", item.get("license_url") or "https://creativecommons.org/publicdomain/zero/1.0/"
    m = re.match(r"cc[ -]by(-sa)?[ -](\d\.\d)(.*)", name, re.I)
    if m:
        kind = "by-sa" if m.group(1) else "by"
        rest = m.group(3).replace("-", " ").strip().upper()
        url = item.get("license_url") or f"https://creativecommons.org/licenses/{kind}/{m.group(2)}/"
        return f"CC {kind.upper()} {m.group(2)}" + (" " + rest if rest else ""), url
    return "パブリックドメイン", item.get("license_url", "")


def maker(item):
    """「撮影」か「作」か（写真の無かった頃の絵は「作」）。作者欄が無く、載せた人の名を出すときは「提供」"""
    if not plain(item.get("attribution") or "") and not plain(item["artist"]):
        return "提供"
    year = re.search(r"\b(1[5-9]\d\d|20\d\d)\b", item.get("date", ""))
    old = year and int(year.group(1)) < 1840
    return "作" if old or re.search(r"engraving|lithograph|painting|drawing|gravure|watercolou?r", item["title"], re.I) else "撮影"


def tone(image):
    """印刷した絵葉書のように、紙の色になじませる"""
    image = ImageOps.autocontrast(image, cutoff=.3)
    image = ImageEnhance.Color(image).enhance(.82)
    image = Image.blend(image, ImageChops.multiply(image, Image.new("RGB", image.size, (255, 240, 214))), .75)
    return image.point(lambda v: int(18 + v * .92))


if __name__ == "__main__":
    work = pathlib.Path(sys.argv[1])
    got = json.loads((work / "got.json").read_text(encoding="utf-8"))
    rejected = {}
    for line in (ROOT / "Tools/source/cards_rejected.txt").read_text(encoding="utf-8").splitlines():
        number, _, title = line.partition("\t")
        if number.isdigit():
            rejected.setdefault(number, set()).add(title.strip())
    numbers = set()
    for path in (ROOT / "Assets/Maps").glob("*/Heritage.json"):
        numbers |= {str(row["number"]) for row in json.loads(path.read_text(encoding="utf-8"))["heritages"]}
    OUT.mkdir(exist_ok=True)
    for old in OUT.glob("*.jpg"):
        old.unlink()
    rows = []
    for path in sorted((work / "raw").glob("*.jpg"), key=lambda p: int(p.stem)):
        number = path.stem
        item = got.get(number)
        if not item or number not in numbers or item["title"] in rejected.get(number, set()):
            continue
        name, url = license_of(item)
        who = WORKS.get(number) or author(item)
        if not who and name.startswith("CC BY"):
            print(number, "has no author to credit; skipped")
            continue
        image = ImageOps.exif_transpose(Image.open(path)).convert("RGB")
        tone(ImageOps.fit(image, SIZE, Image.LANCZOS, bleed=.035, centering=(.5, .45))).save(OUT / f"{number}.jpg", quality=84)
        rows.append({"id": number, "by": ("作" if number in WORKS else maker(item)) if who else "", "author": who or "作者不詳", "license": name, "license_url": url,
                     "title": item["title"], "page": item["page"], "artist": item["artist"], "date": item["date"]})
    body = ",\n".join("    " + json.dumps(row, ensure_ascii=False) for row in rows)
    (OUT / "Credits.json").write_text('{ "cards": [\n' + body + "\n] }\n", encoding="utf-8")
    print(len(rows), "cards,", sum(p.stat().st_size for p in OUT.glob("*.jpg")) // 1000000, "MB")
