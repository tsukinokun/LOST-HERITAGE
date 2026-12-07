//----------------------------------------------------------------------------
//! @file   CardView.cpp
//! @brief  記憶のカードをもらう演出の実装
//----------------------------------------------------------------------------
#include "App/CardView.hpp"

#include "App/CardArt.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIMotionComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;
    using Tsukino::ECS::Scene;
    using Tsukino::Input::KeyCode;

    namespace {
        constexpr int   kOrder = 90;        // 重なりの順（盤の手帳より上、見開きより下）
        constexpr float kPi    = 3.14159f;
        constexpr float kFall  = 1.1f;      // 舞い降りる時間
        constexpr float kFlip  = 0.6f;      // 裏返る時間
        constexpr float kClose = 0.45f;     // 手帳に挟む時間
        constexpr float kWidth = 640.0f;    // カードの幅
    }    // namespace

    //----------------------------------------------------------------------------
    //! 始めます。
    //----------------------------------------------------------------------------
    void CardView::Open(Scene& scene, Sound& sound, const HeritageData& heritage) {
        m_heritage = &heritage;
        m_sound    = &sound;
        m_told     = false;
        m_time     = 0.0f;
        m_closing  = -1.0f;
        const float2 center(640, 356);
        m_veil = Paper::Picture(scene, "Cover", float2(640, 360), float2(1900, 1080), kOrder);
        m_parts.push_back(m_veil);
        m_front = CardArt::Place(scene, heritage, center, kWidth, kOrder + 2, entt::null, m_parts);
        m_back  = Paper::Picture(scene, "CardBack", center, float2(kWidth, kWidth * CardArt::kAspect), kOrder + 2);
        m_parts.push_back(m_back);
        m_parts.push_back(Paper::Write(scene, "記憶のカード", float2(-kWidth * 0.23f, 0.0f), kPen, 0.8f, kOrder + 4, m_back, true, Paper::Align::Center, kWidth * 0.36f));
        m_parts.push_back(Paper::Write(scene, "旅人へ", float2(kWidth * 0.21f, kWidth * 0.005f), kPencil, 0.7f, kOrder + 4, m_back, false, Paper::Align::Center));
        sound.Play(scene, Se::Card);
        Update(scene, 0.0f);
    }

    //----------------------------------------------------------------------------
    //! 動かし、操作を受け取ります。
    //----------------------------------------------------------------------------
    void CardView::Update(Scene& scene, float deltaTime) {
        if(!IsOpen())
            return;
        // 写真を読み込んだ直後は経過時間が長いので、演出が飛ばないようにする
        deltaTime            = std::min(deltaTime, 1.0f / 30.0f);
        auto&       registry = scene.GetRegistry();
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        m_time += deltaTime;
        if(m_closing >= 0.0f)
            m_closing += deltaTime;

        // 揺れながら落ち、裏返り、最後は手帳の方へ滑っていく
        const float  fall = std::clamp(m_time / kFall, 0.0f, 1.0f);
        const float  high = (1.0f - fall) * (1.0f - fall);
        const float  flip = std::clamp((m_time - kFall) / kFlip, 0.0f, 1.0f);
        const float  turn = std::cos(flip * kPi);    // 1 で裏、-1 で表
        const float  away = std::clamp(m_closing / kClose, 0.0f, 1.0f);
        const float  size = (1.0f + 0.1f * std::sin(flip * kPi)) * (1.0f - 0.7f * away);
        const float  tilt = 0.5f * std::sin(fall * 7.0f + 0.6f) * high - 0.02f - 0.3f * away;
        const float2 offset(130.0f * std::sin(fall * 7.0f) * high - 520.0f * away * away, -760.0f * high + 480.0f * away * away);
        for(const Entity entity : {m_back, m_front}) {
            const bool seen = (entity == m_front) == (turn < 0.0f);
            Paper::Pose(scene, entity, seen ? offset : float2(4000, 0), tilt);
            registry.GetComponent<UIMotionComponent>(entity).scale = float2(size * std::max(std::abs(turn), 0.01f), size);
        }
        registry.GetComponent<SpriteComponent>(m_veil).tintColor = float4(0.02f, 0.018f, 0.015f, 0.8f * std::min(1.0f, m_time * 2.0f) * (1.0f - away));

        if(flip >= 1.0f && !m_told) {
            m_told = true;
            // 記憶の地と待つ地では、祝わない
            const bool normal = m_heritage->kind == HeritageKind::Normal;
            if(normal)
                m_sound->Play(scene, Se::Restore);
            const std::string head = normal ? "甦った土地の記憶を、受け取った" : "この土地の姿を、受け取った";
            m_parts.push_back(Paper::Write(scene, head, float2(640, 48), kPaper, 0.85f, kOrder + 5, entt::null, true, Paper::Align::Center, 1100.0f));
            m_parts.push_back(Paper::Write(scene, "Space／クリック：手帳に挟む", float2(640, 98), kPaper, 0.5f, kOrder + 5, entt::null, false, Paper::Align::Center));
            m_parts.push_back(Paper::Write(scene, CardArt::Credit(*m_heritage), float2(640, 598), kPaper, 0.38f, kOrder + 5, entt::null, false, Paper::Align::Center, 1200.0f));
        }
        const bool press = input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter) || input.IsKeyPressed(KeyCode::LButton);
        if(press && m_closing < 0.0f && m_time > 0.3f) {
            if(flip < 1.0f) {
                m_time = kFall + kFlip;    // 待ちきれないときは、すぐに表を見せる
            } else {
                m_closing = 0.0f;
                m_sound->Play(scene, Se::Card);
            }
        }
        if(away >= 1.0f) {
            for(const Entity entity : m_parts) scene.DestroyEntity(entity);
            m_parts.clear();
            m_heritage = nullptr;
        }
    }

}    // namespace LostHeritage
