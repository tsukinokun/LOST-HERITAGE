//----------------------------------------------------------------------------
//! @file   Atlas.hpp
//! @brief  盤に並べた地図
//! @detail 地域の盤なら1枚、全世界の盤なら地図帳のページのように何枚も並べます。
//----------------------------------------------------------------------------
#pragma once
#include "App/WorldMap.hpp"

#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 盤に並べた地図です。真ん中が原点になります。
    class Atlas {
    public:
        //! 地図1枚です。
        struct Page {
            WorldMap    map;             // 地図
            std::string folder;          // 地図のフォルダ
            float       x = 0.0f;        // 真ん中の位置
            float       z = 0.0f;
            float       height = 1.0f;   // 見渡すカメラの高さの倍率（大きな地図ほど高くする）
        };

        //! 地面を作る単位です。ふつうは地図1枚、ひとつの世界の盤では区画です。
        struct Tile {
            std::size_t page = 0;                       // 地図の番号
            u32         column = 0, row = 0;            // 西から何列目、北から何行目か
            float       x = 0.0f, z = 0.0f;             // 真ん中の位置
            float       width = 1.0f, depth = 1.0f;     // 大きさ
        };

        //! 地図を読み込み、マスを置きます。
        //! @param  [in] data マスターデータ
        //! @return マスの位置（番号順）
        std::vector<hlslpp::float3> Load(const GameData& data);

        //! 地図を返します。
        //! @return 地図の並び
        [[nodiscard]] const std::vector<Page>& Pages() const noexcept { return m_pages; }

        //! 地面を作る単位を返します。
        //! @return 地面の並び
        [[nodiscard]] const std::vector<Tile>& Tiles() const noexcept { return m_tiles; }

        //! いちばん近い地面を返します。
        //! @param  [in] x 横の位置
        //! @param  [in] z 縦の位置
        //! @return 地面の番号
        [[nodiscard]] std::size_t TileAt(float x, float z) const;

        //! いちばん近い地図を返します。
        //! @param  [in] x 横の位置
        //! @param  [in] z 縦の位置
        //! @return 地図の番号
        [[nodiscard]] std::size_t PageAt(float x, float z) const;

        //! 横幅を返します。
        //! @return 横幅
        [[nodiscard]] float Width() const noexcept { return m_width; }

        //! 奥行きを返します。
        //! @return 奥行き
        [[nodiscard]] float Depth() const noexcept { return m_depth; }

        //! 地面の高さを返します。
        //! @param  [in] x 横の位置
        //! @param  [in] z 縦の位置
        //! @return 高さ（海と、地図の外は 0）
        [[nodiscard]] float Height(float x, float z) const;

        //! 範囲の中で、地面がいちばん高い所の高さを返します。
        //! @param  [in] x      中心の横の位置
        //! @param  [in] z      中心の縦の位置
        //! @param  [in] radius 範囲の半径
        //! @return 高さ
        [[nodiscard]] float Highest(float x, float z, float radius) const;

        //! 山をならして、マスや建物を置ける高さにします。
        //! @param  [in] x      中心の横の位置
        //! @param  [in] z      中心の縦の位置
        //! @param  [in] radius ならす半径
        void Flatten(float x, float z, float radius);

        //! 地図の端をまたぐ近道も考えた、横方向の差を返します。
        //! @param  [in] from 始点の X
        //! @param  [in] to   終点の X
        //! @return 差
        [[nodiscard]] float WrappedDelta(float from, float to) const { return m_pages.size() == 1 ? m_pages.front().map.WrappedDelta(from, to) : to - from; }

    private:
        std::vector<Page> m_pages;           // 地図
        std::vector<Tile> m_tiles;           // 地面
        float             m_width = 1.0f;    // 横幅
        float             m_depth = 1.0f;    // 奥行き
    };

}    // namespace LostHeritage
