//----------------------------------------------------------------------------
//! @file   SaveFile.hpp
//! @brief  記録と設定のファイル
//! @detail ユーザーごとのフォルダ（Windows なら %APPDATA%/LostHeritage）に置きます。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Journal.hpp"

#include <chrono>
#include <string>
#include <vector>

// 名前空間 : LostHeritage::SaveFile
namespace LostHeritage::SaveFile {

    inline constexpr int kMatchSlots = 10;    // 旅の記録を残せる数

    //! 旅の記録を書きます。
    //! @param  [in] slot 枠（0〜kMatchSlots-1）
    //! @param  [in] text 記録（WriteSave の結果）
    void WriteMatch(int slot, const std::string& text);

    //! 旅の記録を読みます。
    //! @param  [in] slot 枠
    //! @return 記録（無ければ空）
    [[nodiscard]] std::string ReadMatch(int slot);

    //! 旅の記録を最後に書いた時刻を返します。
    //! @param  [in] slot 枠
    //! @return 時刻（分からなければ、時計の始まり）
    [[nodiscard]] std::chrono::system_clock::time_point MatchTime(int slot);

    //! 読めない旅の記録の写しを、match_broken.json に残します。
    //! @param  [in] slot 枠
    void KeepBrokenMatch(int slot);

    //! 旅の記録を消します。
    //! @param  [in] slot 枠
    void DeleteMatch(int slot);

    //! 旅の記録帳を書きます。
    //! @param  [in] journal 記録帳
    void WriteJournal(const Journal& journal);

    //! 旅の記録帳を読みます。壊れていれば、写しを残して空の記録帳から始めます。
    //! @return 記録帳
    [[nodiscard]] Journal ReadJournal();

    //! タイトルで選んだ旅のしたくです。
    struct Preparation {
        std::string map     = "east_asia";    // 旅先の地図の id
        std::string mapName = "東アジア";     // 旅先の地図の名前
        int         humans  = 1;              // 人の数
        int         years   = 3;              // 年数
    };

    //! 旅のしたくを書きます。
    //! @param  [in] preparation 旅のしたく
    void WritePreparation(const Preparation& preparation);

    //! 旅のしたくを読みます。
    //! @return 旅のしたく（無いか、壊れていれば既定の値）
    [[nodiscard]] Preparation ReadPreparation();

    //! 音量を書きます。
    //! @param  [in] percent 音量（0〜100）
    void WriteVolume(int percent);

    //! 音量を読みます。
    //! @return 音量（0〜100）
    [[nodiscard]] int ReadVolume();

    //! クイズを出すかを書きます。
    //! @param  [in] on 出すなら true
    void WriteQuizzes(bool on);

    //! クイズを出すかを読みます。
    //! @return 出すなら true（書いていなければ true）
    [[nodiscard]] bool ReadQuizzes();

    //! プレイヤーの名前を書きます。
    //! @param  [in] names 1人目からの名前（空なら、決まった呼び名）
    void WriteNames(const std::vector<std::string>& names);

    //! プレイヤーの名前を読みます。
    //! @param  [in] count 人数
    //! @return 1人目からの名前（書いていなければ「プレイヤー 1」など）
    [[nodiscard]] std::vector<std::string> ReadNames(int count);

    //! CPU の番の速さを書きます。
    //! @param  [in] level 速さの段（0：ふつう、1：速い、2：とても速い）
    void WriteCpuSpeed(int level);

    //! CPU の番の速さを読みます。
    //! @return 速さの段（0〜2。書いていなければ 0）
    [[nodiscard]] int ReadCpuSpeed();

    //! 歩き終えたら自動で止まるかを書きます。
    //! @param  [in] on 自動で止まるなら true
    void WriteAutoStop(bool on);

    //! 歩き終えたら自動で止まるかを読みます。
    //! @return 自動で止まるなら true（書いていなければ false。Enter で決める）
    [[nodiscard]] bool ReadAutoStop();

    //! はじめての案内の設定と、もう見た案内です。
    struct HintSettings {
        bool                     on = true;    // 案内を出すか
        std::vector<std::string> seen;         // もう見た案内の id
    };

    //! はじめての案内の設定を書きます。
    //! @param  [in] hints 設定
    void WriteHints(const HintSettings& hints);

    //! はじめての案内の設定を読みます。
    //! @return 設定（書いていなければ、出す・何も見ていない）
    [[nodiscard]] HintSettings ReadHints();

    //! 操作の割り当てを書きます。
    //! @param  [in] text 割り当て（Controls::Write の結果）
    void WriteControls(const std::string& text);

    //! 操作の割り当てを読みます。
    //! @return 割り当て（無ければ空）
    [[nodiscard]] std::string ReadControls();

}    // namespace LostHeritage::SaveFile
