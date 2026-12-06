//----------------------------------------------------------------------------
//! @file   GameData.hpp
//! @brief  JSON のマスターデータの型と読み込み
//! @detail Assets/Data の JSON を読み、参照切れや盤面の作りの誤りを調べます。読み込んだ後は書き換えません。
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

    //! 世界遺産1件です。
    struct HeritageData {
        std::string              id;              // 一度決めたら変えない id（セーブの鍵になる）
        std::string              name;            // 表示名
        std::string              region;          // 地域
        std::string              category;        // cultural / natural / mixed
        GeoPoint                 position;        // 緯度経度
        std::string              ruinText;        // 荒廃しているときの文
        std::string              restoredText;    // 修復し終えたときの文
        std::vector<ProjectData> projects;        // 修復事業

        //! 全事業の費用の合計を返します。
        //! @return 費用の合計（万）
        [[nodiscard]] Tsukino::i64 TotalCost() const;
    };

    //! 試合の長さごとの、お金の動きの大きさです。
    struct EconomyScale {
        i32 years   = 0;      // この年数以上の試合に使う
        i32 percent = 100;    // 初期資金・マスの増減・賞金に掛ける百分率
    };

    //! ゲームの調整値です。
    struct RuleSettings {
        std::string  startHeritage;                // 開始地点の遺産の id
        Tsukino::i64 initialCash            = 0;    // 初期資金
        Tsukino::i64 incomeMin              = 0;    // 収入マスの下限（1年目。2年目は2倍、と年数を掛ける）
        Tsukino::i64 incomeMax              = 0;    // 収入マスの上限
        Tsukino::i64 lossMin                = 0;    // 損失マスの下限
        Tsukino::i64 lossMax                = 0;    // 損失マスの上限
        Tsukino::i64 torchReward            = 0;    // 灯に一番乗りした賞金（1年目）
        Tsukino::i64 torchRewardPerYear     = 0;    // 1年ごとに増える賞金
        Tsukino::i32 soleRestorerMultiplier = 1;    // 単独復興のときの収益の倍率
        Tsukino::i32 diceSides              = 6;    // サイコロの面の数

        std::vector<EconomyScale> economy;    // 試合の長さごとの倍率（年数の小さい順。短い試合でも世界に色が戻るようにする）

        //! お金の動きに掛ける百分率を返します。
        //! @param  [in] years 試合の年数
        //! @return 百分率（当てはまる物が無ければ、最も短い試合の物）
        [[nodiscard]] i32 EconomyPercent(i32 years) const;
    };

    //! 読み込んだマスターデータ一式です。
    struct GameData {
        Tsukino::IO::DataTable<HeritageData> heritages;    // 世界遺産
        Board                                board;        // 盤面
        RuleSettings                         rules;        // 調整値
        std::string                          error;        // 読み込みに失敗した理由

        //! フォルダの中の JSON をすべて読みます。
        //! @param  [in] folder フォルダのパス（例 "Assets/Data"）
        //! @return 読めて、内容にも誤りが無ければ true。
        bool Load(const std::string& folder);
    };

}    // namespace LostHeritage
