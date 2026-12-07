//----------------------------------------------------------------------------
//! @file   WorldMap.hpp
//! @brief  世界地図の地形と、緯度経度から盤面への置き方
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Board.hpp"

#include <Tsukino/GraphicsCommon/Mesh/MeshData.hpp>

#include <hlsl++.h>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 世界地図です。高さのデータは Tools/make_world.py が作ります。
    class WorldMap {
    public:
        static constexpr float kWidth     = 180.0f;           // 地図の横幅
        static constexpr float kHalfWidth = kWidth * 0.5f;    // 横幅の半分

        //! 高さを読み込みます。読めなければ平らな地図になります。
        //! @param  [in] path ファイルのパス
        //! @return 読めたら true
        bool Load(const std::string& path);

        //! 地面の高さを返します。
        //! @param  [in] x 横の位置
        //! @param  [in] z 縦の位置
        //! @return 高さ（海は 0）
        [[nodiscard]] float Height(float x, float z) const;

        //! 地形のメッシュを作ります。
        //! @return メッシュ
        [[nodiscard]] Tsukino::GraphicsCommon::MeshData BuildMesh() const;

        //! マスを盤面に置きます。込み合う所は、見分けられる間隔まで広げ、足元の山はならします。
        //! @param  [in] board 盤面
        //! @return マスの位置（番号順）
        [[nodiscard]] std::vector<hlslpp::float3> LayOut(const Board& board);

        //! 地図の端をまたぐ近道も考えた、横方向の差を返します。
        //! @param  [in] from 始点の X
        //! @param  [in] to   終点の X
        //! @return 差
        [[nodiscard]] static float WrappedDelta(float from, float to);

    private:
        //! 山をならして、マスや建物を置ける高さにします。
        //! @param  [in] x      中心の横の位置
        //! @param  [in] z      中心の縦の位置
        //! @param  [in] radius ならす半径
        void Flatten(float x, float z, float radius);

        std::vector<float> m_heights;    // 高さ（128 が海面。北西から東へ）
    };

}    // namespace LostHeritage
