//----------------------------------------------------------------------------
//! @file   SaveData.hpp
//! @brief  試合の記録
//! @detail マス・遺産・カードは番号ではなく id で書くので、マスターデータの並びが変わっても読めます。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Match.hpp"

#include <optional>
#include <string>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 試合の状態を、記録する文字列にします。
    //! @param  [in] data  マスターデータ
    //! @param  [in] state 状態（サイコロを振る前で、カードもまだ使っていないこと）
    //! @return 文字列（JSON）
    [[nodiscard]] std::string WriteSave(const GameData& data, const MatchState& state);

    //! 記録した試合の見出しです。
    struct SaveSummary {
        std::string map;               // 地図の id
        i32         year       = 1;    // 年
        i32         month      = 1;    // 月
        i32         totalYears = 1;    // 旅の年数
        i32         humans     = 0;    // 人の数
    };

    //! 記録した試合の見出しだけを、マスターデータ無しで読みます。
    //! @param  [in] text 文字列（JSON）
    //! @return 見出し（読めなければ空。見出しが読めても、ReadSave で読めるとは限らない）
    [[nodiscard]] std::optional<SaveSummary> ReadSaveSummary(const std::string& text);

    //! 記録した文字列から、試合の状態を作ります。
    //! @param  [in]  data  マスターデータ
    //! @param  [in]  text  文字列（JSON）
    //! @param  [out] error 読めなかった理由
    //! @return 状態（読めなければ空）
    [[nodiscard]] std::optional<MatchState> ReadSave(const GameData& data, const std::string& text, std::string& error);

}    // namespace LostHeritage
