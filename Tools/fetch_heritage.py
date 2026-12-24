"""Wikidata から世界遺産の一覧を取り、Tools/source に書き出す。

    python -I Tools/fetch_heritage.py            全部を取り直す
    python -I Tools/fetch_heritage.py jawiki     名前を挙げた物だけ取り直し、ほかは今のまま残す

取るのは番号・名前・位置・種別・登録年などの事実だけ（CC0）。説明文や写真は取らない。
標準ライブラリだけで動く。ゲームは通信しないので、取り直すときだけ動かす。
"""
import json
import pathlib
import urllib.parse
import urllib.request

OUT = pathlib.Path(__file__).resolve().parent / "source" / "wikidata.json"
URL = "https://query.wikidata.org/sparql"

# P757 = 世界遺産の番号。P1435 = 登録の種類（Q9259 世界遺産、Q17278671 危機遺産 など）
QUERIES = {
    "sites": """
SELECT ?item ?id ?ja ?en ?coord WHERE {
  ?item wdt:P757 ?id .
  OPTIONAL { ?item wdt:P625 ?coord . }
  OPTIONAL { ?item rdfs:label ?ja . FILTER(LANG(?ja) = "ja") }
  OPTIONAL { ?item rdfs:label ?en . FILTER(LANG(?en) = "en") }
}""",
    "status": """
SELECT ?item ?status ?start ?end WHERE {
  ?item wdt:P757 ?id ; p:P1435 ?s .
  ?s ps:P1435 ?status .
  OPTIONAL { ?s pq:P580 ?start . }
  OPTIONAL { ?s pq:P582 ?end . }
}""",
    "criteria": "SELECT ?item ?criterion WHERE { ?item wdt:P757 ?id ; wdt:P2614 ?criterion . }",
    "kinds": """
SELECT ?item ?kind ?kindLabel WHERE {
  ?item wdt:P757 ?id ; wdt:P31 ?kind .
  ?kind rdfs:label ?kindLabel . FILTER(LANG(?kindLabel) = "en")
}""",
    "countries": """
SELECT ?item ?code ?country WHERE {
  ?item wdt:P757 ?id ; wdt:P17 ?c .
  OPTIONAL { ?c wdt:P297 ?code . }
  OPTIONAL { ?c rdfs:label ?country . FILTER(LANG(?country) = "ja") }
}""",
    # 日本語版 Wikipedia の記事名（ゲームでは記事へのリンクにだけ使い、記事の文は取らない）
    "jawiki": """
SELECT ?item ?title WHERE {
  ?item wdt:P757 ?id .
  ?article schema:about ?item ; schema:isPartOf <https://ja.wikipedia.org/> ; schema:name ?title .
}""",
    "parts": "SELECT ?item ?part ?coord WHERE { ?item wdt:P757 ?id ; wdt:P527 ?part . ?part wdt:P625 ?coord . }",
}


def ask(query):
    body = urllib.parse.urlencode({"query": query, "format": "json"}).encode()
    request = urllib.request.Request(URL, body, {"User-Agent": "heritage-list-tool/1.0", "Accept": "application/sparql-results+json"})
    with urllib.request.urlopen(request, timeout=120) as reply:
        rows = json.load(reply)["results"]["bindings"]
    return [{key: cell["value"].replace("http://www.wikidata.org/entity/", "") for key, cell in row.items()} for row in rows]


if __name__ == "__main__":
    import sys
    names  = sys.argv[1:] or list(QUERIES)
    result = json.loads(OUT.read_text(encoding="utf-8")) if sys.argv[1:] and OUT.exists() else {}
    for name in names:
        query = QUERIES[name]
        result[name] = ask(query)
        print(name, len(result[name]))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(result, ensure_ascii=False, indent=0), encoding="utf-8")
