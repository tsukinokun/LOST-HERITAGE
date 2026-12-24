//----------------------------------------------------------------------------
//! @file   GameData.hpp
//! @brief  JSON のマスターデータの型と読み込み
//! @detail Assets/Data と Assets/Maps の JSON を読み、参照切れや盤面の作りの誤りを調べます。読み込んだ後は書き換えません。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Board.hpp"

#include <Tsukino/Core/IO/DataTable.hpp>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 遺産の修復事業1件です。
    struct ProjectData {
        std::string  id;                  // 遺産の中で一意の id
        std::string  name;                // 表示名
        Tsukino::i64 cost         = 0;    // 費用（万）
        Tsukino::i32 yieldPercent = 0;    // 年末に入る収益（費用に対する百分率）
    };

    //! データから消した修復事業です（その事業を持つ古いセーブを読むときに、費用を返す）。
    struct RetiredProject {
        std::string  id;          // 消した事業の id
        Tsukino::i64 cost = 0;    // 消す前の費用（万）
    };

    //! 遺産の扱いです。
    enum class HeritageKind {
        Normal,     // 修復に投資できる
        Memory,     // 記憶の地。お金の対象にせず、立ち止まって聴く
        Waiting,    // 待つ地。いま争いの中にある所。お金の対象にせず、灯を置いていく
    };

    //! 記憶の地で聴く話です。
    struct MemoryData {
        std::string id;          // 世界遺産の番号
        std::string text;        // 起きたこと
        std::string question;    // 答えの無い問い
        std::string source;      // 出典
    };

    //! 遺産の紹介です（Tools/make_about.py が作る）。
    struct AboutData {
        std::string id;      // 世界遺産の番号
        std::string text;    // 自分たちの言葉で書いた短い紹介（書いていなければ空）
        std::string wiki;    // 日本語版 Wikipedia の記事名（わからなければ空。そのときは名前で探す）
    };

    //! 世界遺産1件です。
    struct HeritageData {
        std::string              id;              // 一度決めたら変えない id（セーブの鍵になる）
        std::string              name;            // 表示名
        std::string              region;          // 地域
        std::string              category;        // cultural / natural / mixed
        std::string              shape;           // 建物の形の id
        GeoPoint                 position;        // 緯度経度
        std::string              ruinText;        // 荒廃しているときの文
        std::string              restoredText;    // 修復し終えたときの文
        std::vector<ProjectData> projects;        // 修復事業
        i32                      number = 0;      // 世界遺産の番号（地図が違っても同じ）
        i32                      year   = 0;      // 登録年（わからなければ 0）
        std::string              place;           // ある国
        std::vector<std::string> criteria;        // 登録基準（"i"〜"x"）
        std::string              note;            // 何が評価されたか（書いていなければ空）
        HeritageKind             kind = HeritageKind::Normal;    // 扱い
        i32                      fame = 1;        // 名高さ（1＝ふつう、2〜4＝名高い遺産。事業の費用はこの倍になっている）
        std::vector<RetiredProject> retired;      // データから消した事業

        //! 全事業の費用の合計を返します。
        //! @return 費用の合計（万）
        [[nodiscard]] Tsukino::i64 TotalCost() const;
    };

    //! カードの効果です。
    enum class CardEffect {
        Dice,        // サイコロを amount 個振る
        Choose,      // 出目を選ぶ（対象: 出目）
        Warp,        // どこかの遺産へ飛び、そこに止まる
        Swap,        // 場所を入れ替える（対象: 相手）
        Cash,        // amount を受け取る
        Discount,    // この手番の修復を amount % 引きにする
        Banish,      // 自分に憑いた影を押し付ける（対象: 相手）
        Slow,        // 次のサイコロの目を半分までにする（対象: 相手）
        Shield,      // 自分への影のいたずらを1回防ぐ
        Yield,       // 自分の投資額の amount % を受け取る
        Toll,        // 相手から amount を受け取る（対象: 相手）
    };

    //! カード1種類です。
    struct CardData {
        std::string id;                           // 一度決めたら変えない id
        std::string name;                         // 表示名
        std::string text;                         // 説明
        CardEffect  effect = CardEffect::Cash;    // 効果
        i64         amount = 0;                   // 効果の量
        i32         weight = 0;                   // 引きやすさ

        //! 相手を選ぶカードかを返します。
        //! @return 相手を選ぶなら true。
        [[nodiscard]] bool TargetsPlayer() const { return effect == CardEffect::Swap || effect == CardEffect::Banish || effect == CardEffect::Slow || effect == CardEffect::Toll; }
    };

    //! 世界の出来事の効果です。
    enum class WorldEffect {
        CashAll,        // 全員が amount を受け取る
        CashLast,       // 総資産が最も少ない人が amount を受け取る
        RegionBonus,    // ある地域への投資額の amount % を受け取る
        RegionLoss,     // ある地域への投資額の amount % を失う
        TorchMoves,     // 灯が別の遺産へ移る
        CardAll,        // 全員がカードを1枚引く
        DiscountAll,    // この月は、全員の修復が amount % 引き
        ShadowRest,     // この月は、影がいたずらをしない
        YieldAll,       // 全員が、自分の投資額の amount % を受け取る
        DiceAll,        // 全員の次のサイコロの目に amount を足す
    };

    //! 世界の出来事1種類です。
    struct WorldEventData {
        std::string id;                                // id
        std::string text;                              // 表示する文（{region} は地域の名前になる）
        WorldEffect effect = WorldEffect::CashAll;     // 効果
        i64         amount = 0;                        // 効果の量
        i32         weight = 0;                        // 起きやすさ
    };

    //! 世界遺産の登録基準1つです。
    struct CriterionData {
        std::string id;       // "i"〜"x"
        std::string label;    // 短い名前（例「歴史の見本」）
        std::string text;     // 意味
    };

    //! 季節の恵み1種類です。当てはまる遺産に事業を持つ人が、決まった月に受け取ります。
    struct BlessingData {
        std::string              id;                     // id
        std::string              name;                   // 短い名前（投資の画面に出す）
        std::string              text;                   // 表示する文（{heritage} は遺産の名前になる）
        std::vector<i32>         months;                 // 起きる月（北半球の暦）
        i32                      percent    = 0;         // 起きる確率
        i64                      amount     = 0;         // その遺産への投資額の何%を受け取るか
        bool                     hemisphere = false;     // 南半球の遺産では、月を6か月ずらすか
        std::vector<std::string> shapes;                 // 当てはまる遺産の形
        std::vector<std::string> heritages;              // 当てはまる遺産の id
    };

    //! 遺産の出来事の効果の種類です。
    enum class PlaceEffect {
        Cash,        // amount（1年目の万）を受け取る。負なら払う
        Card,        // カードを amount 枚引く
        Discount,    // この手番の修復を amount % 引きにする
        Yield,       // この遺産の持ち主それぞれが、投資額の amount % を受け取る（負なら失う）
        Slow,        // 自分の次のサイコロの目が半分までになる
        Dice,        // 自分の次のサイコロの目に amount を足す
    };

    //! 遺産の出来事の効果1つです。
    struct PlaceEffectData {
        PlaceEffect kind   = PlaceEffect::Cash;    // 種類
        i64         amount = 0;                    // 量
    };

    //! 遺産の出来事の選択肢1つです。
    struct PlaceChoiceData {
        std::string                  label;      // 選択肢の名前
        std::string                  text;       // 選んだ後に出す文
        std::vector<PlaceEffectData> effects;    // 効果（空なら何も起きない）
    };

    //! 遺産の出来事1種類です。当てはまる遺産に止まったとき、percent の確率で起きます。
    struct PlaceEventData {
        std::string                  id;                    // id
        std::string                  name;                  // 短い名前（投資の画面に出す）
        std::string                  text;                  // 表示する文（{heritage} は遺産の名前になる）
        std::vector<i32>             months;                // 起きる月（北半球の暦。空なら一年中）
        i32                          percent    = 0;        // 起きる確率
        bool                         hemisphere = false;    // 南半球の遺産では、月を6か月ずらすか
        std::vector<std::string>     shapes;                // 当てはまる遺産の形
        std::vector<std::string>     heritages;             // 当てはまる遺産の id
        std::vector<PlaceEffectData> effects;               // 選択肢が無いときの効果
        std::vector<PlaceChoiceData> choices;               // 選択肢（空なら effects がすぐ効く）
    };

    //! 試合の長さごとの、お金の動きの大きさです。
    struct EconomyScale {
        i32 years   = 0;      // この年数以上の試合に使う
        i32 percent = 100;    // 初期資金・マスの増減・賞金に掛ける百分率
    };

    //! ゲームの調整値です。
    struct RuleSettings {
        Tsukino::i64 initialCash            = 0;    // 初期資金
        Tsukino::i64 incomeMin              = 0;    // 収入マスの下限（1年目。2年目は2倍、と年数を掛ける）
        Tsukino::i64 incomeMax              = 0;    // 収入マスの上限
        Tsukino::i64 lossMin                = 0;    // 損失マスの下限
        Tsukino::i64 lossMax                = 0;    // 損失マスの上限
        Tsukino::i64 torchReward            = 0;    // 灯に一番乗りした賞金（1年目）
        Tsukino::i64 torchRewardPerYear     = 0;    // 1年ごとに増える賞金
        Tsukino::i32 soleRestorerMultiplier = 1;    // 単独復興のときの収益の倍率
        Tsukino::i32 diceSides              = 6;    // サイコロの面の数
        u32          torchRange             = 0;    // 灯を移す先の、みんなからの平均のマス数の上限

        i32 handLimit           = 5;     // 持てるカードの枚数
        i32 eventPercent        = 0;     // 月の初めに世界の出来事が起きる確率
        i32 sellPercent         = 50;    // 事業を手放したときに戻る金額（費用に対する百分率）
        i32 priceGrowthPercent  = 25;    // 1年ごとに事業の値打ちが上がる分（初めの費用に対する百分率。収入の伸びは 100）
        i64 shadowTaxMin        = 0;     // 忘却の影が奪う金額の下限（1年目。年数を掛ける）
        i64 shadowTaxMax        = 0;     // 忘却の影が奪う金額の上限
        i32 shadowTaxWeight     = 1;     // 影が金を奪う起きやすさ
        i32 shadowWeatherWeight = 0;     // 影が事業を風化させる起きやすさ
        i32 shadowIdleWeight    = 0;     // 影が何もしない起きやすさ

        // お金のルーレットの面。平均の金額（マスなら上限と下限の真ん中）に対する百分率で、平均が 100 になるように書く
        std::vector<i64> rouletteIncome;    // 収入
        std::vector<i64> rouletteLoss;      // 損失
        std::vector<i64> rouletteTorch;     // 灯の援助金

        std::vector<EconomyScale> economy;    // 試合の長さごとの倍率（年数の小さい順。短い試合でも世界に色が戻るようにする）

        //! お金の動きに掛ける百分率を返します。
        //! @param  [in] years 試合の年数
        //! @return 百分率（当てはまる物が無ければ、最も短い試合の物）
        [[nodiscard]] i32 EconomyPercent(i32 years) const;
    };

    //! 地図1枚の範囲と縮尺です（Tools/make_world.py が作る）。
    struct MapData {
        std::string id;               // id（Assets/Maps の中のフォルダの名前）
        std::string name;             // 表示名
        std::string startHeritage;    // 開始地点の遺産の id
        double      west = 0.0, east = 0.0, south = 0.0, north = 0.0;    // 範囲（度。east は 180 を超えてよい）
        double      lonScale = 1.0, latScale = 1.0;                      // 1度の長さ
        u32         columns = 0, rows = 0;                               // 高さの升目の数

        //! 絵を区画に分けてあるときの、区画の数を返します（Tools/make_world.py と揃える）。
        //! @return 横と縦の数
        [[nodiscard]] std::pair<u32, u32> Tiles() const { return id == "earth" ? std::pair<u32, u32>{12, 6} : std::pair<u32, u32>{1, 1}; }

        //! 東西の端がつながっているかを返します。
        //! @return 世界一周の地図なら true
        [[nodiscard]] bool Wraps() const noexcept { return east - west >= 360.0; }

        //! 地図のフォルダのパスを返します。
        //! @return パス
        [[nodiscard]] std::string Folder() const { return "Assets/Maps/" + id; }
    };

    //! 盤に並べる地図1枚です。
    struct MapPage {
        MapData map;         // 地図
        float   x = 0.0f;    // 置く場所（真ん中の位置）
        float   z = 0.0f;
    };

    //! 全部の地図を並べた、全世界の盤の id です。
    inline constexpr const char* kAtlas = "atlas";

    //! 1枚の世界地図に全部の遺産を置いた、ひとつの世界の盤の id です。
    inline constexpr const char* kEarth = "earth";

    //! 読み込んだマスターデータ一式です。
    struct GameData {
        Tsukino::IO::DataTable<HeritageData>   heritages;    // 世界遺産
        Tsukino::IO::DataTable<CardData>       cards;        // カード
        Tsukino::IO::DataTable<WorldEventData> events;       // 世界の出来事
        Tsukino::IO::DataTable<MemoryData>     memories;     // 記憶の地の話
        Tsukino::IO::DataTable<AboutData>      abouts;       // 遺産の紹介と記事名
        Tsukino::IO::DataTable<BlessingData>   blessings;    // 季節の恵み
        Tsukino::IO::DataTable<CriterionData>  criteria;     // 世界遺産の登録基準
        std::vector<std::vector<u32>>          blessed;      // [恵み] 当てはまる遺産の番号（記憶の地と待つ地は除く）
        std::vector<std::vector<u32>>          blessingsOf;  // [遺産] 当てはまる恵みの番号
        Tsukino::IO::DataTable<PlaceEventData> placeEvents;    // 遺産の出来事
        std::vector<std::vector<u32>>          placeEventsOf;  // [遺産] 当てはまる遺産の出来事の番号（記憶の地と待つ地は除く）
        std::vector<std::string>               regions;      // 地域（遺産の表に出てくる順）
        MapData                                map;          // 地図（全世界の盤なら、開始地点のある地図の物。id と名前だけ違う）
        std::vector<MapPage>                   pages;        // 盤に並べる地図（地域の盤なら1枚）
        Board                                  board;        // 盤面
        RuleSettings                           rules;        // 調整値
        std::string                            error;        // 読み込みに失敗した理由

        //! 共通の JSON と、地図1枚ぶんの JSON をすべて読みます。
        //! @param  [in] assets 素材のフォルダのパス（例 "Assets"）
        //! @param  [in] mapId  地図の id
        //! @return 読めて、内容にも誤りが無ければ true。
        bool Load(const std::string& assets, const std::string& mapId);

        //! 記憶の地の話を返します。
        //! @param  [in] heritage 遺産
        //! @return 話（記憶の地でなければ null）
        //! 遺産の紹介を返します。
        //! @param  [in] heritage 遺産
        //! @return 紹介（無ければ nullptr）
        [[nodiscard]] const AboutData* AboutOf(const HeritageData& heritage) const { return abouts.Find(std::to_string(heritage.number)); }

        //! 遺産の Wikipedia のページのアドレスを返します（記事名がわからなければ、名前で探すページ）。
        //! @param  [in] heritage 遺産
        //! @return https:// で始まるアドレス
        [[nodiscard]] std::string WikipediaUrl(const HeritageData& heritage) const;

        [[nodiscard]] const MemoryData* MemoryOf(const HeritageData& heritage) const { return heritage.kind == HeritageKind::Memory ? memories.Find(std::to_string(heritage.number)) : nullptr; }

        //! 登録基準を「(ii)(iv)」の形で返します。
        //! @param  [in] heritage 遺産
        //! @return 登録基準（無ければ空）
        [[nodiscard]] static std::string CriteriaMarks(const HeritageData& heritage);

        //! 何が評価されたかを返します。書いていなければ、登録基準の短い名前を並べた物です。
        //! @param  [in] heritage 遺産
        //! @return 評価の説明（登録基準も無ければ空）
        [[nodiscard]] std::string Appraisal(const HeritageData& heritage) const;

        //! 季節の恵みが、その遺産でその月に起き得るかを返します。
        //! @param  [in] blessing 恵みの番号
        //! @param  [in] heritage 遺産の番号（blessed に入っている物）
        //! @param  [in] month    月（1〜12）
        //! @return 起き得るなら true
        [[nodiscard]] bool BlessesIn(u32 blessing, u32 heritage, i32 month) const;

        //! 遺産の出来事が、その遺産でその月に起き得るかを返します。
        //! @param  [in] event    出来事の番号
        //! @param  [in] heritage 遺産の番号（placeEventsOf に入っている物）
        //! @param  [in] month    月（1〜12）
        //! @return 起き得るなら true
        [[nodiscard]] bool PlaceEventIn(u32 event, u32 heritage, i32 month) const;

        //! 全世界の盤（地図を何枚も並べた物）かを返します。
        //! @return 全世界の盤なら true
        [[nodiscard]] bool IsAtlas() const noexcept { return pages.size() > 1; }

        //! ひとつの世界の盤かを返します。
        //! @return ひとつの世界の盤なら true
        [[nodiscard]] bool IsEarth() const { return map.id == kEarth; }

        //! 全部の遺産を置いた、広い盤かを返します。
        //! @return 広い盤なら true
        [[nodiscard]] bool IsLarge() const { return IsAtlas() || IsEarth(); }
    };

}    // namespace LostHeritage
