"""遺産の紹介と、日本語版 Wikipedia の記事名を Assets/Data/HeritageAbout.json に書く。

    python -I Tools/make_about.py

紹介は Tools/heritage_about.txt（自分たちの言葉で書いた物）から、記事名は Tools/source/wikidata.json の jawiki
（python -I Tools/fetch_heritage.py jawiki で取る。Wikidata は CC0）から取る。記事の文そのものは取らない。
記事名がわからない遺産は、ゲームが名前で Wikipedia を探すページを開く。
"""
import glob
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT  = ROOT / "Assets" / "Data" / "HeritageAbout.json"


def load_texts():
    texts = {}
    for line in (ROOT / "Tools" / "heritage_about.txt").read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        number, text = line.split("\t", 1)
        assert '"' not in text and int(number) not in texts, line
        texts[int(number)] = text.strip()
    return texts


def load_titles():
    data   = json.loads((ROOT / "Tools" / "source" / "wikidata.json").read_text(encoding="utf-8"))
    titles = {row["item"]: row["title"] for row in data.get("jawiki", [])}
    found  = {}
    # 遺産そのものの項目の記事だけを使う（構成資産の記事は、遺産の一部しか書いていないことがある）
    for site in data["sites"]:
        if site["id"].isdigit() and site["item"] in titles:
            found.setdefault(int(site["id"]), titles[site["item"]])
    return found


if __name__ == "__main__":
    texts   = load_texts()
    titles  = load_titles()
    numbers = set()
    for path in glob.glob(str(ROOT / "Assets" / "Maps" / "*" / "Heritage.json")):
        numbers |= {row["number"] for row in json.loads(pathlib.Path(path).read_text(encoding="utf-8"))["heritages"]}
    missing = sorted(set(texts) - numbers)
    assert not missing, ("heritage_about.txt has numbers that are not in any map", missing)
    rows = [{"id": str(n), "text": texts.get(n, ""), "wiki": titles.get(n, "")} for n in sorted(numbers) if n in texts or n in titles]
    body = ",\n".join("  " + json.dumps(row, ensure_ascii=False) for row in rows)
    OUT.write_text('{ "abouts": [\n%s\n] }\n' % body, encoding="utf-8")
    print(len(rows), "rows,", len(texts), "texts,", sum(1 for row in rows if row["wiki"]), "titles of", len(numbers))
