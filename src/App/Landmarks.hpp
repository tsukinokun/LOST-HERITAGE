//----------------------------------------------------------------------------
//! @file   Landmarks.hpp
//! @brief  盤面に立てる遺産・コマ・木の形
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/GraphicsCommon/Mesh/MeshData.hpp>

#include <hlsl++.h>

#include <string>

// 名前空間 : LostHeritage::Landmarks
namespace LostHeritage::Landmarks {

    //! 遺産の見た目です。
    struct Landmark {
        Tsukino::GraphicsCommon::MeshData mesh;     // 形（足元が原点、幅はおよそ 2）
        hlslpp::float4                    color;    // 色（linear）
    };

    //! 遺産の見た目を作ります。
    //! @param  [in] heritageId 遺産の id（知らない id なら、ただの石碑になる）
    //! @return 見た目
    Landmark Build(const std::string& heritageId);

    //! コマの形を作ります。
    //! @return 形（足元が原点）
    Tsukino::GraphicsCommon::MeshData BuildPawn();

    //! 忘却の影の形を作ります。
    //! @return 形（足元が原点）
    Tsukino::GraphicsCommon::MeshData BuildShadow();

    //! マスの形を作ります。
    //! @param  [in] radius 半径
    //! @return 形（足元が原点）
    Tsukino::GraphicsCommon::MeshData BuildTile(float radius);

    //! 遺産を囲む木立の形を作ります。
    //! @return 形（真ん中が原点）
    Tsukino::GraphicsCommon::MeshData BuildGrove();

    //! 灯の光の柱の形を作ります。
    //! @return 形（足元が原点）
    Tsukino::GraphicsCommon::MeshData BuildBeam();

}    // namespace LostHeritage::Landmarks
