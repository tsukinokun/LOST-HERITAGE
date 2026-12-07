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

    //! 記録した試合の、地図の id を返します。
    //! @param  [in] text 文字列（JSON）
    //! @return id（読めなければ空）
    [[nodiscard]] std::string ReadSaveMap(const std::string& text);

    //! 記録した文字列から、試合の状態を作ります。
    //! @param  [in]  data  マスターデータ
    //! @param  [in]  text  文字列（JSON）
    //! @param  [out] error 読めなかった理由
    //! @return 状態（読めなければ空）
    [[nodiscard]] std::optional<MatchState> ReadSave(const GameData& data, const std::string& text, std::string& error);

}    // namespace LostHeritage
