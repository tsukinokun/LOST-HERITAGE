//----------------------------------------------------------------------------
//! @file   CardArt.hpp
//! @brief  記憶のカードの絵
//----------------------------------------------------------------------------
#pragma once
#include "App/Paper.hpp"
#include "Rules/GameData.hpp"

#include <string>
#include <vector>

// 名前空間 : LostHeritage::CardArt
namespace LostHeritage::CardArt {
    using Paper::Entity;
    using Paper::Scene;

    inline constexpr float kAspect = 530.0f / 720.0f;    // カードの、幅に対する高さ

    //! 記憶のカードの表を置きます。写真の無い遺産は、切手の絵で描きます。
    //! @param  [in]     scene    シーン
    //! @param  [in]     heritage 遺産
    //! @param  [in]     center   位置（親がいれば、親の中心から）
    //! @param  [in]     width    幅
    //! @param  [in]     order    重なりの順（order + 2 まで使う）
    //! @param  [in]     parent   親
    //! @param  [in,out] parts    置いた物を足す先
    //! @return カード
    Entity Place(Scene& scene, const HeritageData& heritage, const hlslpp::float2& center, float width, int order, Entity parent, std::vector<Entity>& parts);

    //! 写真の出どころを返します。
    //! @param  [in] heritage 遺産
    //! @return 文（写真が無ければ空）
    [[nodiscard]] std::string Credit(const HeritageData& heritage);

}    // namespace LostHeritage::CardArt
