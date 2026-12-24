"""遺産ごとに、名高さ（fame）と修復事業の数を決めて、各地図の Heritage.json に書き込む。

- 名高い遺産（約3割）は、事業の費用が 1.5〜2.5 倍、収益率が少し高く、事業が 4〜5 件になる
- そのあと地図ごとに費用をそろえ、地図の費用の合計は前と同じにする（名高い遺産が高く、ほかが少し安くなる）
- 登録基準が1つだけの小さな遺産は、事業が 1〜2 件になる
- 消した事業は "retired" に id と費用を残す（その事業を持つ古いセーブは、費用を返して読む）
- すでに "fame" が書いてある遺産には触れないので、何度実行しても同じ結果になる

遺産の番号で決めるので、同じ遺産はどの地図でも同じになる。make_heritage.py で作り直した後にも実行する。
"""
import hashlib
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAPS = ROOT / "Assets" / "Maps"

# 名高い遺産に足す事業の名前（文化と自然）。費用は大きな事業に掛ける割合
EXTRA = {
    "cultural": ["古い記録の書庫", "職人の学び舎", "巡礼の道の修繕", "礎石の補強", "灯りの回廊", "保存の研究所"],
    "natural": ["森の見張り小屋", "水辺の再生", "生きものの調査", "山道の付け替え", "種の保存庫", "風よけの植林"],
}
EXTRA_COST = (0.3, 0.6)
FAME_COST = {1: 1.0, 2: 1.5, 3: 2.0, 4: 2.5}
EXTRA_YIELD = (9, 7)


def mix(number, salt):
    """番号から決まる、0 以上 1 未満の数"""
    digest = hashlib.sha256(f"{salt}:{number}".encode()).digest()
    return int.from_bytes(digest[:8], "big") / 2**64


def score(row):
    return len(row["criteria"]) + (2 if row["category"] == "mixed" else 0)


def decide(rows):
    """番号ごとに、名高さと事業の数を決める"""
    normal = sorted({r["number"]: r for r in rows if r["kind"] == "normal"}.values(), key=lambda r: (-score(r), mix(r["number"], "fame")))
    tenth = round(len(normal) / 10)
    fame = {}
    for rank, row in enumerate(normal):
        fame[row["number"]] = 4 if rank < tenth else 3 if rank < tenth * 2 else 2 if rank < tenth * 3 else 1
    count = {}
    for row in normal:
        n = row["number"]
        count[n] = 5 if fame[n] >= 3 else 4 if fame[n] == 2 else (1 if mix(n, "count") < 0.5 else 2) if score(row) <= 1 else 3
    return fame, count


def round_cost(value):
    step = 1000 if value < 20000 else 5000
    return max(step, int(round(value / step)) * step)


def tune(row, fame, count):
    if "fame" in row:
        return row
    out = {}
    for key, value in row.items():
        out[key] = value
        if key == "kind":
            out["fame"] = fame.get(row["number"], 1) if row["kind"] == "normal" else 1
    if row["kind"] != "normal":
        out["retired"] = []
        return out
    n, f, projects = row["number"], out["fame"], [dict(p) for p in row["projects"]]
    want = count[n]
    retired = []
    # 小さな遺産は、真ん中の事業を残す（1件）か、小さな事業と真ん中の事業を残す（2件）
    if want < len(projects):
        keep = {"middle"} if want == 1 else {"small", "middle"}
        if not keep & {p["id"] for p in projects}:
            keep = {p["id"] for p in projects[:want]}
        retired = [{"id": p["id"], "cost": p["cost"]} for p in projects if p["id"] not in keep]
        projects = [p for p in projects if p["id"] in keep]
    # 名高い遺産は、費用を上げ、事業を足す
    if f >= 2:
        largest = max(p["cost"] for p in projects)
        pool = EXTRA["natural" if row["category"] == "natural" else "cultural"] + (EXTRA["natural"] if row["category"] == "mixed" else [])
        start = int(mix(n, "extra") * len(pool))
        for k in range(want - len(projects)):
            projects.append({"id": f"extra{k + 1}", "name": pool[(start + k * 2) % len(pool)], "cost": round_cost(largest * EXTRA_COST[k % 2]), "yieldPercent": EXTRA_YIELD[k % 2]})
        for p in projects:
            p["cost"] = p["cost"] * FAME_COST[f]
            p["yieldPercent"] += 2
        projects.sort(key=lambda p: p["cost"])
    out["projects"] = projects
    out["retired"] = retired
    return out


def pretty(row):
    """手作りの地図の書き方: 事実の行、文の行、事業を1件ずつ"""
    dump = lambda value: json.dumps(value, ensure_ascii=False)
    head = ", ".join(f"{dump(k)}: {dump(v)}" for k, v in row.items() if k not in ("ruinText", "restoredText", "projects", "retired"))
    text = f'"ruinText": {dump(row["ruinText"])}, "restoredText": {dump(row["restoredText"])}'
    if not row["projects"]:
        return f"  {{ {head},\n    {text}, \"projects\": [], \"retired\": {dump(row['retired'])}}}"
    projects = ",\n".join("      " + dump(p).replace('{"', '{ "').replace('}', ' }').replace('": ', '": ').replace(', "', ', "') for p in row["projects"])
    return f"  {{ {head},\n    {text},\n    \"projects\": [\n{projects} ],\n    \"retired\": {dump(row['retired'])} }}"


def rewrite(path, fame, count):
    """地図の書き方（1行に1遺産か、手作りの書き方か）を保ったまま、遺産の行を書き換える"""
    text = path.read_text(encoding="utf-8")
    old = json.loads(text)["heritages"]
    fresh = [r for r in old if "fame" not in r]
    rows = [tune(r, fame, count) for r in old]
    # 書き換えた遺産の費用の合計を、前と同じにそろえる
    before = sum(p["cost"] for r in fresh for p in r["projects"])
    after = sum(p["cost"] for r in rows if r["number"] in {f["number"] for f in fresh} for p in r["projects"])
    scale = before / after if after else 1.0
    for r in rows:
        if r["number"] in {f["number"] for f in fresh}:
            for p in r["projects"]:
                p["cost"] = round_cost(p["cost"] * scale)
    if '"projects": [\n' in text:
        body = ",\n".join(pretty(row) for row in rows)
    else:
        body = ",\n".join("  " + json.dumps(row, ensure_ascii=False) for row in rows)
    path.write_text('{ "heritages": [\n%s\n] }\n' % body, encoding="utf-8")


def main():
    paths = sorted(MAPS.glob("*/Heritage.json"))
    rows = [r for p in paths for r in json.loads(p.read_text(encoding="utf-8"))["heritages"]]
    fame, count = decide([r for r in rows if "fame" not in r])
    for path in paths:
        rewrite(path, fame, count)
    tuned = {r["number"]: r for p in paths for r in json.loads(p.read_text(encoding="utf-8"))["heritages"] if r["kind"] == "normal"}
    famous = sum(1 for r in tuned.values() if r["fame"] >= 2)
    sizes = {}
    for r in tuned.values():
        sizes[len(r["projects"])] = sizes.get(len(r["projects"]), 0) + 1
    print(f"{len(tuned)} heritages, {famous} famous, projects per heritage {dict(sorted(sizes.items()))}")


if __name__ == "__main__":
    main()
