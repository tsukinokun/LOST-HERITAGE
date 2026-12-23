//----------------------------------------------------------------------------
//! @file   WorldMap.hpp
//! @brief  地図の地形と、緯度経度から盤面への置き方
//----------------------------------------------------------------------------
#pragma once
#include "Rules/GameData.hpp"

#include <Tsukino/GraphicsCommon/Mesh/MeshData.hpp>

#include <hlsl++.h>

#include <string>
#include <utility>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 地図1枚です。真ん中が原点になります。高さのデータは Tools/make_world.py が作ります。
    class WorldMap {
    public:
        static constexpr float kTileFoot = 0.6f;    // マスの高さを決めるときに見る、周りの半径

        //! 高さを読み込みます。読めなければ平らな地図になります。
        //! @param  [in] map    地図の範囲と縮尺
        //! @param  [in] folder 地図のフォルダ
        //! @return 読めたら true
        bool Load(const MapData& map, const std::string& folder);

        //! 横幅を返します。
        //! @return 横幅
        [[nodiscard]] float Width() const noexcept { return m_width; }

        //! 奥行きを返します。
        //! @return 奥行き
        [[nodiscard]] float Depth() const noexcept { return m_depth; }

        //! 地面の高さを返します。
        //! @param  [in] x 横の位置
        //! @param  [in] z 縦の位置
        //! @return 高さ（海は 0）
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

        //! 地形のメッシュを作ります。
        //! @param  [in] step 升目をいくつずつまとめるか
        //! @return メッシュ
        [[nodiscard]] Tsukino::GraphicsCommon::MeshData BuildMesh(u32 step = 1) const;

        //! 地形を区画に分けた、1区画のメッシュを作ります。真ん中が原点になります。
        //! @param  [in] column 西から何列目か
        //! @param  [in] row    北から何行目か
        //! @return メッシュ（絵には、のりしろがある物とする）
        [[nodiscard]] Tsukino::GraphicsCommon::MeshData BuildTile(u32 column, u32 row) const;

        //! マスを盤面に置きます。込み合う所は、見分けられる間隔まで広げ、足元の山はならします。
        //! @param  [in] board 盤面
        //! @param  [in] page  この地図が何枚目か（ほかの地図のマスは置かない）
        //! @return マスの番号と位置
        [[nodiscard]] std::vector<std::pair<u32, hlslpp::float3>> LayOut(const Board& board, i32 page);

        //! 地図の端をまたぐ近道も考えた、横方向の差を返します。
        //! @param  [in] from 始点の X
        //! @param  [in] to   終点の X
        //! @return 差
        [[nodiscard]] float WrappedDelta(float from, float to) const;

    private:
        MapData            m_map;               // 範囲と縮尺
        float              m_width = 1.0f;      // 横幅
        float              m_depth = 1.0f;      // 奥行き
        std::vector<float> m_heights;    // 高さ（128 が海面。北西から東へ）
    };

}    // namespace LostHeritage
