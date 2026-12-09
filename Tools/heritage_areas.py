"""遺産をどの地図に入れるか、どの種別にするかの決まり。make_heritage.py が使う。"""
import re

# 抹消された物と、ほかの番号に統合された物
REMOVED = {654: "抹消", 1156: "抹消", 1150: "抹消", 133: "304 に統合", 161: "933 に統合", 291: "275 に統合", 790: "1582 に統合"}

# お金の対象にしない物（Docs/MemorySites.md）。MEMORY は記憶の地、WAITING は待つ地
MEMORY = {26, 31, 34, 761, 775, 916, 1227, 1259, 1306, 1339, 1484, 1548, 1567, 1581, 1586, 1676, 1681, 1698, 1748, 1750}
WAITING = {20, 21, 22, 23, 1229, 1348,                   # シリア
           192, 385, 611, 1700,                          # イエメン
           148, 1433, 1492, 1565, 1687, 1749, 1809,      # エルサレムとパレスチナ
           293, 294, 295, 299, 850, 1702, 1810,          # レバノン
           527, 865, 1330, 1411, 1703,                   # ウクライナ
           1073, 1336, 262, 1808,                        # スーダン、南スーダン
           116, 119, 516, 1139,                          # マリ
           208, 211, 18, 475, 180,                       # アフガニスタン、ラリベラ、中央アフリカ、ハイチ
           63, 136, 137, 280, 718}                       # コンゴ民主共和国

COUNTRIES = {
    "south_asia": "IN LK NP BD PK AF MV BT",
    "steppe": "RU KZ KG TJ TM UZ SU",
    "west_asia": "TR SY LB JO IL PS IQ SA YE OM AE BH QA IR GE AM AZ CY",
    "southern_seas": "TH VN ID PH MY KH LA MM SG AU NZ PG SB VU FJ FM PW MH KI",
    "africa_north": "MA DZ TN LY EG SD MR ML NE SN GM CV BF TD ET ER GW GN SL",
    "africa_south": "KE TZ UG RW CD CG GA CM CF NG BJ TG GH CI ZA LS NA BW ZW ZM MZ MW MG MU SC AO KM ST SS",
    "iberia": "ES PT AD",
    "france_benelux": "FR BE NL LU",
    "north_europe": "GB IE IS NO SE FI DK GL EE LV LT",
    "central_europe": "DE DD CH AT CZ PL SK HU",
    "italy_adriatic": "IT VA SM MT SI HR BA ME",
    "balkans": "GR BG RO RS AL MK UA MD BY",
    "north_america": "US CA MX",
    "south_america": "BR PE AR BO CL CO EC VE UY PY SR CU PA CR HN NI GT SV BZ JM HT DO KN LC DM BB AG CW",
    "east_asia": "CN JP KR KP MN",
}
# 飛び地や、国をまたぐ物
PLACE = {1115: "southern_seas", 1707: "southern_seas", 1529: "southern_seas", 1317: "africa_south", 1603: "africa_south", 577: "africa_south",
         1657: "south_america", 487: "southern_seas", 740: "africa_south", 983: "north_america", 266: "south_america", 409: "southern_seas",
         1326: "southern_seas", 1500: "iberia", 1140: "africa_south", 749: "africa_south", 155: "africa_south", 1746: "africa_south",
         1431: "africa_north", 768: "steppe", 1133: "central_europe", 1187: "north_europe", 994: "north_europe", 1321: "france_benelux",
         1363: "central_europe", 1613: "central_europe", 1276: "central_europe", 943: "france_benelux", 1533: "italy_adriatic",
         1313: "iberia", 866: "iberia", 773: "iberia", 898: "north_europe", 1314: "central_europe", 430: "north_europe",
         1584: "west_asia", 1490: "steppe", 914: "africa_south", 33: "central_europe", 1424: "central_europe", 99: "balkans", 588: "balkans",
         1525: "steppe", 1504: "italy_adriatic", 1351: "north_america", 1411: "balkans", 1459: "south_america", 72: "north_america", 1260: "italy_adriatic"}

# 世界の出来事で使う、地図の中の地方: (緯度, 経度, 名前)
DISTRICTS = {
    "south_asia": [(30, 78, "ヒマラヤの麓"), (27, 72, "砂漠と城の西"), (19, 75, "デカン高原"), (11, 78, "椰子の南"), (8, 81, "海の島"), (25, 88, "大河の東"), (32, 71, "インダスのほとり")],
    "steppe": [(58, 33, "北の森"), (55, 42, "ヴォルガのほとり"), (40, 64, "オアシスの道"), (45, 75, "草原と天山"), (55, 95, "大シベリア"), (55, 145, "極東の海"), (43, 44, "コーカサス")],
    "west_asia": [(39, 31, "アナトリア"), (41, 45, "コーカサスの麓"), (33, 35, "地中海の岸"), (34, 43, "二つの川の間"), (36, 52, "イラン高原"), (29, 55, "ペルシアの南"), (22, 48, "アラビアの砂海")],
    "southern_seas": [(16, 102, "大陸の森"), (-4, 112, "千の島"), (12, 122, "棚田の島"), (-20, 130, "赤い大地"), (-36, 148, "南の森"), (-43, 170, "長い雲の島"), (-12, 195, "珊瑚の海")],
    "africa_north": [(34, -5, "アトラスの麓"), (35, 9, "カルタゴの岸"), (27, 30, "ナイルのほとり"), (10, 39, "高原の国"), (20, 10, "大砂漠"), (14, -15, "サヘルの西岸")],
    "africa_south": [(7, 0, "黄金の岸"), (0, 15, "大密林"), (-2, 36, "大地溝帯"), (-8, 39, "帆船の岸"), (-20, 29, "石の国"), (-30, 24, "南の岬"), (-18, 52, "印度洋の島")],
    "iberia": [(42, -8, "緑の北西"), (40.5, -4.5, "中央の台地"), (37.5, -5, "アンダルシア"), (41.5, 1, "地中海の東"), (39, -8.7, "大西洋の岸"), (33, -20, "大洋の島")],
    "france_benelux": [(48.8, 2, "都のまわり"), (47.5, -1, "西の岸"), (44, 2, "南の陽だまり"), (46, 5, "ぶどうの丘"), (50.8, 4.5, "鐘楼の国"), (52.4, 5, "水の国")],
    "north_europe": [(51.8, -1.5, "イングランド"), (56.5, -4, "北の岬"), (53, -7, "緑の島"), (60, 8, "フィヨルド"), (59, 17, "森と湖"), (56, 10, "海峡の国"), (57, 25, "琥珀の岸"), (65, -30, "氷の島")],
    "central_europe": [(53, 11, "ハンザの岸"), (50, 8, "ライン"), (48.5, 11, "黒い森の国"), (46.8, 8.5, "アルプス"), (49.8, 15.5, "ボヘミア"), (51, 20, "北の平野"), (48, 18.5, "ドナウ")],
    "italy_adriatic": [(45.3, 8.5, "アルプスの麓"), (45.2, 11.5, "ポー川のほとり"), (43.3, 11.8, "丘の都"), (41, 14.5, "火の山の岸"), (37.5, 14, "神殿の島"), (43.8, 17, "アドリア海の岸")],
    "balkans": [(38, 23, "エーゲの岸"), (40.8, 21, "山の国"), (42.5, 25, "薔薇の谷"), (46, 25, "カルパティア"), (44, 20.5, "僧院の谷"), (52, 28, "白樺の森")],
    "north_america": [(50, -115, "大山脈"), (36, -110, "赤い谷"), (36, -85, "ミシシッピの東"), (47, -65, "海霧の岸"), (28, -110, "サボテンの荒野"), (20, -99, "銀の高原"), (19, -91, "密林の遺跡")],
    "south_america": [(20, -76, "カリブの島"), (12, -85, "地峡の国"), (5, -74, "コーヒーの山"), (-12, -74, "アンデス"), (-5, -60, "アマゾンの密林"), (-18, -44, "赤土の高原"), (-38, -68, "南の草原")],
}

# 種別を名前から決める。先に当たった物が勝つ
RULES = [
    ("rockart", r"岩絵|岩陰|Rock Art|Petroglyph|ナスカ"),
    ("cave", r"洞窟|地底|アルタミラ|カルスト洞|シュコツィアン|Cave"),
    ("vineyard", r"ブドウ|ワイン|プロセッコ|コーヒー|テキーラ|ホップ|サン＝テミリオン|シャンパーニュ|ドウロ|ラヴォー|クリマ|オリーブ"),
    ("rail", r"鉄道|ターミナス|駅"),
    ("falls", r"滝|イグアス|カナイマ"),
    ("reef", r"リーフ|珊瑚|環礁|岩礁|アルダブラ|海洋|トゥバタハ|コモド|ロックアイランド"),
    ("volcano", r"火山|エトナ|キリマンジャロ|テイデ|ピュイ|エオリア|サンガイ|トンガリロ|ピトン|スルツェイ|レユニオン"),
    ("glacier", r"氷河|グレイシャー|フィヨルド|イルリサット|ヴァトナ|ウランゲリ|プトラナ|グラシアレス|アレッチュ|イヌイット|アーシヴィ|ラポニア|南極|サンマルラ"),
    ("canyon", r"キャニオン|ヨセミテ|ドロミ|ウルル|パーヌルル|ワディ・ラム|レナ川の柱|イスチグアラスト|サルドナ|ツィンギ|メテオラ"),
    ("wetland", r"湿地|湿原|デルタ|パンタナル|ワッデン|鳥類|ドニャーナ|ケオラデオ|スレバルナ|エバーグレーズ|オカバンゴ|アフワール|バンダルガン|バン・ダル|イシュケル|スンダルバンス|シュンドルボン|カカドゥ|オケフェ"),
    ("savanna", r"セレンゲティ|ンゴロ|保護区複合|動物保護|猟獣|大移動|マナ・プールズ|ニョコロ|コモエ|パンジャリ|ケニア山|野生生物|サロンガ|ガランバ|チトワン|カジランガ|マナス|セラード|ホルトバージ|サリャルカ|ダウリア"),
    ("dunes", r"砂漠|砂海|ルート|テネレ|ウルーク|タッシリ|アクカス|ピナカテ|エネディ"),
    ("fossil", r"化石|恐竜|人類|サンギラン|ジョギンズ|ミステイクン|メッセル|アワッシュ|オモ川|アタプエルカ|断崖|クリント|ヒタン|ミグアシャ|ドーム$|コースト$|サン・ジョルジョ山"),
    ("lake", r"湖|湿潤|プリトヴィツェ|バイカル"),
    ("forest", r"森林|の森|原生林|多雨林|雨林|ブナ|熱帯|レッドウッド|木立|照葉樹|ガラホナイ"),
    ("stave", r"木造教会|木造聖堂|ウルネス|木造の|キジ島|ペタヤ|平和教会|教会街"),
    ("mosque", r"モスク|廟|ミナレット|スルタン|ジャーメ|セリミエ|バザール|キャラバン|サマルカンド|ブハラ|イチャン|シャフリサブス|イマーム|クトゥブ|アーグラ|タージ"),
    ("medina", r"旧市街|メディナ|カスバ|ケルアン|マラケシュ|フェズ|テトゥアン|メクネス|クスール|ムザブ|集落|ガダーミス"),
    ("stupa", r"仏教|サンチ|大菩提|サールナート|ルンビニ|バガン|ボロブドゥール|アヌラーダ|アヌラダ|ポロンナルワ|ダンブッラ|キャンディ|スコータイ|アユタヤ|ワット|ピュー|ナーランダ|ルアンパバーン|タキシラ"),
    ("hindu", r"寺院|アンコール|プランバナン|カジュラーホ|ハンピ|パッタダカル|マハーバリ|ミーソン|プレイ・クック|コ・ケー|プレアヴィヒア|ホイサラ|チョーラ"),
    ("grotto", r"石窟"),
    ("pyramid", r"マヤ|ティカル|パレンケ|テオティ|ウシュマル|チチェン|コパン|キリグア|カラクムル|タヒン|ショチカルコ|モンテ・アルバン|タカリク|カラル|ピラミッド|ティワナク|カホキア|チャン・チャン"),
    ("mission", r"伝道所|植民都市"),
    ("megalith", r"巨石|ドルメン|ストーンヘンジ|列石|石球|石碑|新石器|ブルー・ナ|タラヨ|ヌラージ|ステチュ|モアイ|ゲベクリ|ギョベクリ|サモア"),
    ("tomb", r"墓|墳|ネクロ|ネムルト|妖精の家|ミイラ|モイダム|ディルムン"),
    ("cathedral", r"大聖堂|聖堂|教会|司教|ドゥオモ|バシリカ|聖地"),
    ("abbey", r"修道院|僧院|アトス|アッシジ|サクリ・モンティ"),
    ("columns", r"ローマ|神殿|ギリシャ|アクロポリス|オリンピア|デルフィ|デロス|ミケーネ|エフェソス|ペルセポリス|レプティス|ティムガッド|ジェミラ|ティパサ|キュレネ|サブラータ|カルタゴ|ドゥッガ|ヴォルビリス|ポンペイ|バールベック|パルミラ|ペルガモン|アフロディシアス|ヒエラポリス|ピリッポイ|エピダウロス|アイガイ|ブトリント|クサントス|パフォス|メゾン・カレ|タッラコ|メリダ|アクイレイア|ヴェローナ|アグリジェント|闘技場|サモス"),
    ("fortress", r"城|要塞|砦|防|城塞|シタデル|クロンボー|スオメンリンナ|カルカソンヌ|ヴォーバン|フォート|円形要塞|リーメス|国境線|ロンドン塔|マサダ"),
    ("chateau", r"宮殿|王宮|邸|別荘|別邸|庭園|公園と|離宮|ヴェルサイユ|ロワール|サンスーシ|ポツダム|司教館|王の|歌劇場|劇場"),
    ("works", r"鉱山|炭|製鉄|工場|工業|産業|製塩|岩塩|銅山|銀山|銅|スレート|硝石|運河|水|工房|無線|ダーウェント|アイアンブリッジ|炭田|ニュー・ラナーク|鉱業|揚水|クレスピ|リューカン"),
    ("bridge", r"橋|ポン・デュ"),
    ("windmill", r"風車|干拓|スホクラント"),
    ("modern", r"モダニズム|近代|建築|バウハウス|ブラジリア|ル・アーヴル|テルアビブ|アール・デコ|オルタ|大学|邸宅|トゥーゲントハット|ファグス|ファン・ネレ|会館|ホール|展示|集合住宅|天文台|オペラ|見本市|博物館|プラネタリウム|アアルト|灯台"),
    ("garden", r"庭|キュー|植物園|ムスカウ"),
    ("terrace", r"棚田|農業|灌漑|文化的景観|ファラジ|カナート|バリ|景観"),
    ("mountain", r"山|アルプス|ヒマラヤ|サガルマータ|カンチェン|ピリン|ドゥルミトル|ワスカラン|ロッキー|オリンピック|イエローストーン"),
    ("island", r"島|ガラパゴス|諸島|海岸"),
    ("forest", r"国立公園|自然|保護"),
    ("ruins", r"遺跡|遺産|古代|先史|都市遺|遺丘|ダロ|チョガ|スーサ|ハトラ|アッシュール|バビロン"),
    ("route", r"道|巡礼"),
    ("town", r""),
]
TYPES = {1: "volcano", 4: "longhouse", 28: "volcano", 43: "rockart", 59: "town", 64: "pyramid", 75: "canyon", 80: "abbey", 81: "cathedral", 86: "pyramid",
         88: "columns", 94: "rockart", 114: "columns", 120: "glacier", 121: "stupa", 154: "reef", 158: "savanna", 166: "modern", 167: "dunes", 202: "fortress",
         252: "mosque", 273: "town", 274: "terrace", 286: "cathedral", 287: "rockart", 307: "modern", 326: "columns", 356: "mosque", 373: "megalith", 394: "town",
         402: "forest", 447: "canyon", 448: "tomb", 487: "reef", 492: "medina", 502: "town", 530: "columns", 551: "glacier", 561: "stupa", 590: "forest", 652: "cave",
         672: "karst", 700: "rockart", 715: "megalith", 722: "terrace", 787: "medina", 907: "columns", 936: "rockart", 1438: "karst", 849: "ruins", 1199: "mosque",
         1103: "mosque", 886: "ruins", 1018: "columns", 1042: "fortress", 1222: "rockart", 1280: "island", 1293: "tomb", 1328: "ruins", 1503: "ruins", 1505: "dunes",
         1587: "megalith", 1405: "ruins", 173: "medina", 144: "medina", 35: "village_africa", 323: "village_africa", 1140: "village_africa", 1713: "village_africa",
         1022: "village_africa", 950: "village_africa", 938: "village_africa", 1183: "rockart", 1021: "rockart", 1133: "forest", 1187: "modern", 1226: "megalith", 555: "longhouse",
         697: "rockart", 1660: "longhouse", 357: "grotto", 670: "grotto", 45: "grotto", 1152: "canyon", 369: "canyon", 1209: "vineyard", 1121: "vineyard", 818: "windmill",
         1459: "route", 1351: "route", 204: "town", 285: "fortress", 403: "volcano", 800: "mountain", 1115: "reef", 764: "reef", 185: "reef", 303: "falls", 355: "falls",
         701: "falls", 509: "falls", 1029: "fossil", 420: "town", 208: "grotto", 749: "savanna", 998: "forest", 999: "wetland", 1380: "forest", 155: "forest",
         749: "savanna", 280: "savanna", 407: "forest", 153: "savanna", 718: "forest", 1653: "falls", 1147: "forest", 1603: "glacier", 577: "glacier", 740: "island", 1192: "fortress"}

FIX = {
    "ruins": "27 90 138 144 330 353 377 560 675 848 883 1077 1093 1099 1106 1107 1141 1242 1435 1450 1456 1518 1537 1560 1568 1624 1645 1680 1507 1662 1712 1716 1721 1733",
    "grotto": "242 243 244 1423", "abbey": "96 511 632 724 757 905 942 974 1318 1447", "chateau": "97 169 288 400 426 723 763 860 901 931 1044 1413 1726",
    "modern": "78 320 804 965 1005 1052 1131 1136 1298 1338 1375 1473 1614 1625 1752", "longhouse": "157 1363 1536 1553", "tower": "15 709 1312 1398",
    "pyramid": "1689", "town": "131 217 599 733 830 876 956 1078 1245 1270 1387 1551 1636 1656 125 787 1349 492 1582 689 747", "medina": "750 1401 1640 1769",
    "tomb": "579 743 1669", "fossil": "13 1758", "rockart": "306 606 1076 1145 1174 1255 1597 1622 1724 985", "cave": "951 1013 1370 1393 1578 1735",
    "reef": "578 854 1326", "island": "417 820 889 994 1100 554 1399", "savanna": "1035 1545", "steppe": "1589 1102 474", "lake": "99", "garden": "930 1220 1563 1618",
    "forest": "181 486 548 766 917 928 1203 1231 1415 1469 256 608 692 711 159 195 839 967 259 1526", "mountain": "9 100 111 225 333 335 419 682 684 806 900 955 1012 1160 1230 1252 1265 1406 1513 1201",
    "canyon": "24 1116", "dunes": "1010 1611", "wetland": "1577 1404", "hamlet": "401 622 861 1282 1695", "village_africa": "1407", "palace": "678 1671", "temple": "1732",
    "megalith": "744 1529", "works": "803 1006 1214 1412 1564", "canal": "770 856 1221 1315 1580", "bridge": "1303 1463 946", "vineyard": "970 1026 1066 1240 840 826",
    "fortress": "314 398 987 430 1608 1631 1718 1208 1739", "columns": "491 832 1253 1471", "hindu": "922", "route": "1704 1675", "works ": "203 687",
    "mosque": "89 143 255 276 313 1101 1188", "cathedral": "312 378 456 545 604 708 783 788 980 1446 1487 1590 1623 174",
}
for kind, numbers in FIX.items():
    TYPES.update({int(n): kind.strip() for n in numbers.split()})

# 位置がわからない・地図からはみ出す物の、地図の上での置き場所: (緯度, 経度)
POSITION = {1035: (-14.0, -47.68), 1313: (38.77, -4.84), 1117: (38.4, -12.2), 206: (39.3, -11.8), 934: (36.9, -12.4), 380: (35.9, -12.6), 1258: (35.6, -11.8),
            929: (36.0, -11.0), 1578: (35.5, -10.4), 625: (48.4, 26.6), 1196: (48.2, 27.6), 715: (-27.1, -92.5), 1: (-0.7, -90.5), 1149: (69.6, -23.6),
            1557: (67.8, -24.0), 1536: (65.9, -24.2), 487: (-26, 190.5), 1707: (-10, 191), 1529: (-17.5, 188.5), 409: (19.4, 190.5), 1326: (24, 189), 1325: (-3.7, 187),
            629: (-46.0, 159), 877: (-46.3, 172.5), 577: (-34.5, 57), 1603: (-32, 58), 740: (-34.6, -11), 1023: (70.5, 157), 909: (9, 160),
            1317: (-21.1, 55.5), 983: (32.3, -64.8)}
# いくつもの場所に散らばっていて、Wikidata の位置より、地図に置いた位置のほうがふさわしい物
SCATTERED = {439, 1443, 1495, 1313, 1035}
# 登録基準の Wikidata の項目（P2614）と、(i)〜(x) の対応。ラベルを Wikidata で確かめた
CRITERIA = {"Q23038972": "i", "Q23038976": "ii", "Q23038977": "iii", "Q23038978": "iv", "Q23038979": "v",
            "Q23038980": "vi", "Q23038981": "vii", "Q23038983": "viii", "Q23038985": "ix", "Q23038986": "x"}
# Wikidata に登録年が無い・違う物
YEARS = {1: 1978, 83: 1979, 84: 1979, 87: 1979, 162: 1981, 204: 1982, 252: 1983, 373: 1986, 438: 1987, 482: 1988, 509: 1989, 658: 1993, 156: 1981, 778: 1996, 791: 1996,
         811: 1997, 948: 1999, 1055: 2001, 1070: 2003, 1110: 2005, 1137: 2004, 1196: 2005, 1270: 2008, 1317: 2010, 1453: 2014, 1455: 2015, 1513: 2016, 1618: 2021,
         262: 2016, 761: 2003, 1687: 2023, 1809: 2026, 1744: 2025, 1746: 2025, 1748: 2025}
# 国の名前の代わりに書く場所
PLACE_NAMES = {148: "エルサレム", 1411: "ウクライナ"}
START = {"south_asia": 252, "steppe": 603, "west_asia": 356, "southern_seas": 668, "africa_north": 86, "africa_south": 364, "iberia": 314, "france_benelux": 600,
         "north_europe": 373, "central_europe": 616, "italy_adriatic": 91, "balkans": 404, "north_america": 412, "south_america": 274, "east_asia": 688}

# 手作りの28件（世界の盤の id）
HANDMADE = {86: "giza", 119: "timbuktu", 18: "lalibela", 364: "great_zimbabwe", 404: "acropolis", 91: "rome", 80: "mont_saint_michel", 373: "stonehenge", 314: "alhambra",
            688: "kyoto", 438: "great_wall", 668: "angkor", 252: "taj_mahal", 592: "borobudur", 603: "samarkand", 326: "petra", 307: "statue_of_liberty", 75: "grand_canyon",
            483: "chichen_itza", 274: "machu_picchu", 715: "rapa_nui", 166: "sydney_opera", 1: "galapagos", 303: "iguazu", 509: "victoria_falls", 1152: "thingvellir",
            154: "great_barrier_reef", 551: "te_wahipounamu"}

# 全世界の盤での、地図の並べ方（地図帳のページ）と、ページをつなぐ空路の本数
PAGES = [["north_america", "north_europe", "france_benelux", "central_europe", "steppe"],
         ["south_america", "iberia", "italy_adriatic", "balkans", "east_asia"],
         ["africa_north", "africa_south", "west_asia", "south_asia", "southern_seas"]]
AIR = [("north_europe", "france_benelux", 2), ("north_europe", "central_europe", 2), ("north_europe", "steppe", 1), ("north_europe", "north_america", 1),
       ("france_benelux", "central_europe", 3), ("france_benelux", "iberia", 2), ("france_benelux", "italy_adriatic", 1), ("central_europe", "italy_adriatic", 2),
       ("central_europe", "balkans", 2), ("central_europe", "steppe", 1), ("italy_adriatic", "balkans", 2), ("italy_adriatic", "africa_north", 1),
       ("iberia", "africa_north", 2), ("balkans", "west_asia", 2), ("west_asia", "africa_north", 2), ("west_asia", "steppe", 2), ("west_asia", "south_asia", 2),
       ("africa_north", "africa_south", 3), ("south_asia", "steppe", 1), ("south_asia", "east_asia", 2), ("south_asia", "southern_seas", 2), ("steppe", "east_asia", 2),
       ("east_asia", "southern_seas", 2), ("north_america", "south_america", 3), ("north_america", "east_asia", 1), ("south_america", "iberia", 1),
       ("south_america", "africa_south", 1), ("south_america", "southern_seas", 1), ("africa_south", "south_asia", 1)]


def type_of(number, name, english, area):
    if number in TYPES:
        return TYPES[number]
    for kind, pattern in RULES:
        if re.search(pattern, name) or (kind == "cave" and "Cave" in english):
            # 旧市街は、土の迷路の町がある地域だけ
            return "town" if kind == "medina" and "旧市街" in name and area not in ("africa_north", "west_asia") else kind


def area_of(site):
    if site["number"] in PLACE:
        return PLACE[site["number"]]
    codes = site["countries"].split("/")
    if codes == [""]:
        return "france_benelux"                          # オランダは Wikidata の国名に番号が無い
    for code in codes:
        for area, members in COUNTRIES.items():
            if code in members.split():
                return area


def district_of(area, lat, lon):
    return min(DISTRICTS[area], key=lambda d: (d[0] - lat) ** 2 + ((d[1] - lon + 540) % 360 - 180) ** 2)[2]
