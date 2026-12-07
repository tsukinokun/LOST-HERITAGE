//----------------------------------------------------------------------------
//! @file   SaveFile.hpp
//! @brief  記録と設定のファイル
//! @detail ユーザーごとのフォルダ（Windows なら %APPDATA%/LostHeritage）に置きます。
//----------------------------------------------------------------------------
#pragma once
#include <string>

// 名前空間 : LostHeritage::SaveFile
namespace LostHeritage::SaveFile {

    //! 旅の記録を書きます。
    //! @param  [in] text 記録（WriteSave の結果）
    void WriteMatch(const std::string& text);

    //! 旅の記録を読みます。
    //! @return 記録（無ければ空）
    [[nodiscard]] std::string ReadMatch();

    //! 旅の記録を消します。
    void DeleteMatch();

    //! 音量を書きます。
    //! @param  [in] percent 音量（0〜100）
    void WriteVolume(int percent);

    //! 音量を読みます。
    //! @return 音量（0〜100）
    [[nodiscard]] int ReadVolume();

}    // namespace LostHeritage::SaveFile
