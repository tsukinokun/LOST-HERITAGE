//----------------------------------------------------------------------------
//! @file   Tutorial.hpp
//! @brief  はじめての旅（遊び方を学ぶ短い旅）の始まりと、学ぶ場面に合う出目
//! @detail ひとつの世界の盤で、種を決めた1年だけの旅にします。9月から始まり、12月の決算で終わります。
//!         サイコロは、プレイヤーが止めた後に少し長く滑らせて、学ぶ場面に合う目で止めます（Spin::StopFor）。
//!         出目のほかは、ふつうの試合と同じ決まりで進みます。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Match.hpp"

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! はじめての旅で、進む先の決め方です。
    enum class TutorialGoal {
        Heritage,    // 決めた遺産
        Torch,       // 灯
        Income,      // 出発したマスの隣の、収入のマス
    };

    //! はじめての旅の、1回のサイコロと進む先です。
    struct TutorialLeg {
        i32          dice;        // 出す目（0 なら、進む先までのマス数）
        TutorialGoal goal;        // 進む先の決め方
        const char*  heritage;    // 進む先の遺産の id（goal が Heritage のときだけ）
    };

    // 名前空間 : Tutorial
    namespace Tutorial {
        inline constexpr const char*  kMap  = "world";    // 盤
        inline constexpr Tsukino::u64 kSeed = 7;          // 乱数の種（途中で灯が動かず、出目に足す数も付かない種。テストで確かめる）

        //! 学ぶ順の、サイコロと進む先です。
        inline constexpr TutorialLeg kLegs[] = {
            {3, TutorialGoal::Heritage, "great_wall"},    // 1番目の番：旗とカーソルで進み、遺産に止まる（止まってから割引のカードを使う）
            {0, TutorialGoal::Torch, ""},                 // 2番目の番：サイコロの前にカードを使って2個にし、灯へ
            {1, TutorialGoal::Income, ""},                // 3番目の番：収入のマスで、ルーレット
        };

        //! はじめての旅の、始まりの状態を作ります。
        //! @param  [in] data   マスターデータ（ひとつの世界の盤）
        //! @param  [in] player 人のプレイヤーの名前
        //! @param  [in] cpu    いっしょに旅をする CPU の名前
        //! @param  [in] seed   乱数の種（テストで、ほかの種を試すときだけ変える）
        //! @return 状態（人の番の、サイコロを振る前）
        [[nodiscard]] MatchState Start(const GameData& data, const std::string& player, const std::string& cpu, Tsukino::u64 seed = kSeed);

        //! 進む先のマスを返します。
        //! @param  [in] match 試合
        //! @param  [in] leg   サイコロと進む先
        //! @return マスの番号（無ければ -1）
        [[nodiscard]] i32 Goal(const Match& match, const TutorialLeg& leg);

        //! 出す目を返します。
        //! @param  [in] match 試合
        //! @param  [in] leg   サイコロと進む先
        //! @return 目の合計（決まらなければ 0）
        [[nodiscard]] i32 Dice(const Match& match, const TutorialLeg& leg);

        //! 目の合計を出す、サイコロごとの目を返します。
        //! @param  [in] match 試合（サイコロを振る前）
        //! @param  [in] total 目の合計（次のサイコロに足す数も含む）
        //! @return サイコロごとの目（1 から。出せなければ空）
        [[nodiscard]] std::vector<i32> Faces(const Match& match, i32 total);
    }    // namespace Tutorial

}    // namespace LostHeritage
