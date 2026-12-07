//----------------------------------------------------------------------------
//! @file   Catalog.hpp
//! @brief  すべての地図と遺産の目録
//----------------------------------------------------------------------------
#pragma once
#include "Rules/GameData.hpp"
#include "Rules/Journal.hpp"

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! すべての地図と遺産の目録です。
    struct Catalog {
        //! 地図1枚です。
        struct Map {
            std::string                      id;           // 地図の id
            std::string                      name;         // 表示名
            std::vector<const HeritageData*> heritages;    // 遺産
        };

        //! 集めた数です。
        struct Progress {
            int visited = 0;    // ページのある遺産の数
            int percent = 0;    // 修復した割合（0〜100）
        };

        GameData         data;      // 全世界の盤のデータ
        GameData         first;     // 世界（手作りの遺産だけの盤）のデータ
        std::vector<Map> regions;    // 地域の地図
        std::vector<Map> maps;       // 旅先に選べる地図（全世界・世界・地域の順）

        //! 集めた数を数えます。
        //! @param  [in] map     地図
        //! @param  [in] journal 記録帳
        //! @return 集めた数
        [[nodiscard]] static Progress Count(const Map& map, const Journal& journal);

        //! 目録を返します。初めて呼んだときに読み込みます。
        //! @return 目録（読めなければ地図は空）
        [[nodiscard]] static const Catalog& Get();
    };

}    // namespace LostHeritage
