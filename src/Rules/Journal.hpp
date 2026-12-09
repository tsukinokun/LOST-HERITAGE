//----------------------------------------------------------------------------
//! @file   Journal.hpp
//! @brief  旅の記録帳（訪れた遺産と、修復した遺産の記録）
//! @detail 試合をまたいで残り、試合の有利不利には関わりません。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/GameData.hpp"

#include <map>
#include <string>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 遺産1件の記録です。
    struct JournalEntry {
        i32         visits  = 0;    // 人のプレイヤーが止まった回数（0 なら、まだページが無い）
        i32         percent = 0;    // これまでの旅でいちばん進んだ修復度（0〜100。CPU の修復も入る）
        std::string day;            // 初めて止まった日（例 "2026.12.7"）
        bool        heard = false;    // 記憶の地で、話を聴いたか
        bool        card  = false;    // 記憶のカードをもらったか
        bool        solved = false;   // クイズに正解したことがあるか
    };

    //! 旅の記録帳です。
    class Journal {
    public:
        //! 人のプレイヤーが遺産に止まったことを書きます。
        //! @param  [in] number 世界遺産の番号
        //! @param  [in] day    今日の日付
        //! @return 初めて止まったなら true
        bool Visit(i32 number, const std::string& day);

        //! 遺産の修復度を書きます。前より進んだときだけ変わります。
        //! @param  [in] number  世界遺産の番号
        //! @param  [in] percent 修復度（0〜100）
        //! @return 変わったら true
        bool Restore(i32 number, i32 percent);

        //! 記憶の地で話を聴いたことを書きます。
        //! @param  [in] number 世界遺産の番号
        void Hear(i32 number) { m_entries[number].heard = true; }

        //! 記憶のカードをもらったことを書きます。
        //! @param  [in] number 世界遺産の番号
        //! @return 初めてもらったなら true
        bool GiveCard(i32 number) { return !std::exchange(m_entries[number].card, true); }

        //! クイズに正解したことを書きます。
        //! @param  [in] number 世界遺産の番号
        //! @return 初めての正解なら true
        bool Solve(i32 number) { return !std::exchange(m_entries[number].solved, true); }

        //! クイズに正解した遺産の数を返します。
        //! @return 数
        [[nodiscard]] i32 SolvedCount() const;

        //! 遺産の記録を返します。
        //! @param  [in] number 世界遺産の番号
        //! @return 記録（無ければ空の記録）
        [[nodiscard]] JournalEntry Find(i32 number) const;

        //! 保存する文字列にします。
        //! @return 文字列（JSON）
        [[nodiscard]] std::string Write() const;

        //! 保存した文字列を読みます。読めなければ、空の記録帳になります。
        //! @param  [in] text 文字列
        //! @return 読めたら true（空の文字列も true）
        bool Read(const std::string& text);

    private:
        std::map<i32, JournalEntry> m_entries;    // 世界遺産の番号から記録
    };

}    // namespace LostHeritage
