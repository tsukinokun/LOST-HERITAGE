//----------------------------------------------------------------------------
//! @file   Landmarks.hpp
//! @brief  盤面に立てる遺産・コマ・木の形
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/GraphicsCommon/Mesh/MeshData.hpp>

#include <hlsl++.h>

#include <string>
#include <vector>

// 名前空間 : LostHeritage::Landmarks
namespace LostHeritage::Landmarks {

    //! 遺産の見た目です。
    struct Landmark {
        Tsukino::GraphicsCommon::MeshData mesh;     // 形（足元が原点、幅はおよそ 2）
        hlslpp::float4                    color;    // 色（linear）
    };

    //! 形の id を返します。
    //! @return id の並び（名前の順）
    std::vector<std::string> Shapes();

    //! 別の形を借りる種別なら、その形の id にします。
    //! @param  [in] kind 種別
    //! @return 形の id
    std::string ShapeOf(const std::string& kind);

    //! 遺産の見た目を作ります。
    //! @param  [in] shape 形の id（知らない id なら、ただの石碑になる）
    //! @param  [in] footing 斜面の谷側のすき間を埋める台を、足元の下に付けるか
    //! @return 見た目
    Landmark Build(const std::string& shape, bool footing = false);

    //! コマの形を作ります。
    //! @return 形（足元が原点）
    Tsukino::GraphicsCommon::MeshData BuildPawn();

    //! 行き先の目印の旗の形を作ります。
    //! @return 形（足元が原点）
    Tsukino::GraphicsCommon::MeshData BuildFlag();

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
