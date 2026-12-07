//----------------------------------------------------------------------------
//! @file   PageTurn.cpp
//! @brief  ページをめくる、場面の切り替えの実装
//----------------------------------------------------------------------------
#include "App/PageTurn.hpp"

#include "App/Paper.hpp"

#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIMotionComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIRectComponent.hpp>

#include <algorithm>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;

    //----------------------------------------------------------------------------
    //! 画面を覆った紙を、めくり始めます。
    //----------------------------------------------------------------------------
    void PageTurn::Reveal(Tsukino::ECS::Scene& scene) {
        // 画面の縦横比が違っても覆えるように、大きめに置く
        m_paper = Paper::Picture(scene, "Cover", float2(-300, 360), float2(1880, 1060), 1000);
        scene.GetRegistry().GetComponent<UIRectComponent>(m_paper).pivot         = float2(0.0f, 0.5f);
        scene.GetRegistry().GetComponent<SpriteComponent>(m_paper).raycastTarget = false;
    }

    //----------------------------------------------------------------------------
    //! 紙を動かします。
    //----------------------------------------------------------------------------
    bool PageTurn::Update(Tsukino::ECS::Scene& scene, float deltaTime) {
        // 読み込みの直後は経過時間が長いので、めくる所が飛ばないようにする
        const float step   = std::min(deltaTime, 1.0f / 30.0f) / 0.7f;
        m_amount           = std::clamp(m_amount + (m_covering ? step : -step), 0.0f, 1.0f);
        const float s      = m_amount * m_amount * (3.0f - 2.0f * m_amount);
        auto&       motion = scene.GetRegistry().GetComponent<UIMotionComponent>(m_paper);
        motion.scale       = float2(std::max(s, 0.0001f), 1.0f + 0.06f * (1.0f - s));
        motion.rotation    = -0.05f * (1.0f - s);
        motion.offset      = float2(s <= 0.0f ? -4000.0f : 0.0f, 0.0f);
        return m_covering && m_amount >= 1.0f;
    }

}    // namespace LostHeritage
