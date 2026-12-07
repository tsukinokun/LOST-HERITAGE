"""集めた絵から、記憶のカードの写真を作る。

    python -I Tools/make_cards.py <作業フォルダ>

fetch_cards.py の作業フォルダの raw/<番号>.jpg と found.json を使う。目で見て外すと決めた番号は Tools/source/cards_rejected.txt に書く。
作る物は Assets/Cards/<番号>.jpg と、出どころの Assets/Cards/Credits.json。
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


def plain(text):
    """ゲームの書体にある字だけにする"""
    text = unicodedata.normalize("NFKD", text)
    return re.sub(r"\s+", " ", "".join(c for c in text if " " <= c <= "~")).strip(" ,;:-")


def credit(item):
    artist = re.sub(r"^user:\s*|\s*at \w+ Wikipedia.*", "", plain(item["artist"]), flags=re.I)
    if not re.search("[A-Za-z]", artist) or re.search("unknown|anonym", artist, re.I):
        artist = "作者不詳"
    year = re.search(r"\b(1[5-9]\d\d|20\d\d)\b", item["date"])
    license = "CC0" if item["license"].upper().startswith("CC0") else "パブリックドメイン"
    return f"{artist[:48]}{'、' + year.group(1) + '年' if year else ''}　{license}（Wikimedia Commons）"


def tone(image):
    """印刷した絵葉書のように、紙の色になじませる"""
    image = ImageOps.autocontrast(image, cutoff=.3)
    image = ImageEnhance.Color(image).enhance(.82)
    image = Image.blend(image, ImageChops.multiply(image, Image.new("RGB", image.size, (255, 240, 214))), .75)
    return image.point(lambda v: int(18 + v * .92))


if __name__ == "__main__":
    work = pathlib.Path(sys.argv[1])
    found = json.loads((work / "found.json").read_text(encoding="utf-8"))["found"]
    rejected = set(re.findall(r"^\d+", (ROOT / "Tools/source/cards_rejected.txt").read_text(encoding="utf-8"), re.M))
    numbers = set()
    for path in (ROOT / "Assets/Maps").glob("*/Heritage.json"):
        numbers |= {str(row["number"]) for row in json.loads(path.read_text(encoding="utf-8"))["heritages"]}
    OUT.mkdir(exist_ok=True)
    for old in OUT.glob("*.jpg"):
        old.unlink()
    rows = []
    for path in sorted((work / "raw").glob("*.jpg"), key=lambda p: int(p.stem)):
        number = path.stem
        if number in rejected or number not in numbers:
            continue
        item = found[number][0]
        image = ImageOps.exif_transpose(Image.open(path)).convert("RGB")
        tone(ImageOps.fit(image, SIZE, Image.LANCZOS, bleed=.035, centering=(.5, .45))).save(OUT / f"{number}.jpg", quality=84)
        rows.append({"id": number, "credit": credit(item), **{k: item[k] for k in ("title", "artist", "date", "license", "page")}})
    body = ",\n".join("    " + json.dumps(row, ensure_ascii=False) for row in rows)
    (OUT / "Credits.json").write_text('{ "cards": [\n' + body + "\n] }\n", encoding="utf-8")
    print(len(rows), "cards,", sum(p.stat().st_size for p in OUT.glob("*.jpg")) // 1000000, "MB")
