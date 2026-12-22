//----------------------------------------------------------------------------
//! @file   Notebook.cpp
//! @brief  画面いっぱいに開く手帳の見開きの実装
//----------------------------------------------------------------------------
#include "App/Notebook.hpp"

#include "App/Controls.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Math/Easing.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;

    //----------------------------------------------------------------------------
    //! 新しい見開きにします。
    //----------------------------------------------------------------------------
    void Notebook::Turn(Scene& scene, const std::string& paper) {
        Clear(scene);
        m_time = 0.0f;
        if(IsOpen())
            return;
        m_open = 0.0f;
        m_book = Paper::Picture(scene, paper, float2(640, 360), float2(1176, 672), kOrder);
        Paper::Pose(scene, m_book, float2(0.0f, 900.0f), 0.0f);
    }

    //----------------------------------------------------------------------------
    //! 閉じます。
    //----------------------------------------------------------------------------
    void Notebook::Close(Scene& scene) {
        Clear(scene);
        if(IsOpen())
            scene.DestroyEntity(m_book);
        m_book = entt::null;
    }

    //----------------------------------------------------------------------------
    //! 貼った物を剥がします。
    //----------------------------------------------------------------------------
    void Notebook::Clear(Scene& scene) {
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        m_parts.clear();
        m_items.clear();
        m_focus = -1;
    }

    //----------------------------------------------------------------------------
    //! 画像を貼ります。
    //----------------------------------------------------------------------------
    Tsukino::ECS::Entity Notebook::Picture(Scene& scene, const std::string& name, const float2& center, const float2& size, int depth, Entity parent) {
        m_parts.push_back(Paper::Picture(scene, name, center, size, kOrder + depth, parent == entt::null ? m_book : parent));
        return m_parts.back();
    }

    //----------------------------------------------------------------------------
    //! 文字を書きます。
    //----------------------------------------------------------------------------
    Tsukino::ECS::Entity Notebook::Write(Scene&             scene,
                                         const std::string& text,
                                         const float2&      position,
                                         const float4&      color,
                                         float              scale,
                                         Paper::Align       align,
                                         float              maxWidth,
                                         bool               title,
                                         Entity             parent) {
        m_parts.push_back(Paper::Write(scene, text, position, color, scale, kOrder + 10, parent == entt::null ? m_book : parent, title, align, maxWidth));
        return m_parts.back();
    }

    //----------------------------------------------------------------------------
    //! 貼った物を、押せるようにします。
    //----------------------------------------------------------------------------
    void Notebook::Button(Scene& scene, Entity body, float tilt, std::function<void()> action) {
        scene.GetRegistry().AddComponent<PointerTargetComponent>(body);
        Paper::Pose(scene, body, float2(0, 0), tilt, 1.0f);
        m_items.push_back({body, tilt, 0.0f, scene.GetRegistry().GetComponent<SpriteComponent>(body).tintColor, std::move(action)});
    }

    //----------------------------------------------------------------------------
    //! 文字を書いたテープを、押せるように貼ります。
    //----------------------------------------------------------------------------
    Tsukino::ECS::Entity Notebook::Tape(Scene& scene, const std::string& text, const float2& center, float width, std::function<void()> action) {
        const Entity body = Picture(scene, "Tape" + std::to_string(m_items.size() % 2), center, float2(width, 42), 4);
        Write(scene, text, float2(0, 0), kPen, 0.52f, Paper::Align::Center, width - 24.0f, true, body);
        Button(scene, body, (m_items.size() % 2 == 0 ? 0.02f : -0.016f), std::move(action));
        return body;
    }

    //----------------------------------------------------------------------------
    //! 題を添えた写真を、押せるように貼ります。
    //----------------------------------------------------------------------------
    Tsukino::ECS::Entity Notebook::Photo(Scene&                scene,
                                         const std::string&    picture,
                                         const float2&         center,
                                         float                 width,
                                         const std::string&    caption,
                                         const std::string&    detail,
                                         std::function<void()> action) {
        const float  height = width / 1.5f;
        const bool   even   = m_items.size() % 2 == 0;
        const Entity body   = Picture(scene, picture, center, float2(width, height), 2);
        const Entity tape   = Picture(scene, even ? "Tape0" : "Tape1", float2(0, -height * 0.5f), float2(width * 0.34f, 14), 5, body);
        Paper::Pose(scene, tape, float2(0, 0), even ? -0.05f : 0.04f);
        Write(scene, caption, float2(0, height * 0.5f + 14.0f), kPen, 0.46f, Paper::Align::Center, width + 26.0f, false, body);
        Write(scene, detail, float2(0, height * 0.5f + 33.0f), kPencil, 0.38f, Paper::Align::Center, width + 26.0f, false, body);
        Button(scene, body, static_cast<float>(static_cast<int>(m_items.size() * 5 % 7) - 3) * 0.008f, std::move(action));
        return body;
    }

    //----------------------------------------------------------------------------
    //! 選んでいる物を、次か前へ動かします。
    //----------------------------------------------------------------------------
    void Notebook::MoveFocus(int step) {
        const int count = ItemCount();
        if(count > 0)
            m_focus = m_focus < 0 ? (step > 0 ? 0 : count - 1) : (m_focus + step + count) % count;
    }

    //----------------------------------------------------------------------------
    //! その物が押され続けているかを返します。
    //----------------------------------------------------------------------------
    bool Notebook::IsHeld(Scene& scene, Entity body) const {
        const auto& input = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        return scene.GetRegistry().GetComponent<PointerTargetComponent>(body).pressed
               || (m_focus >= 0 && m_items[static_cast<std::size_t>(m_focus)].body == body && Controls::Get().IsDown(input, Act::Decide));
    }

    //----------------------------------------------------------------------------
    //! 動かし、押された物の処理を呼びます。
    //----------------------------------------------------------------------------
    void Notebook::Update(Scene& scene, float deltaTime, bool listen) {
        if(!IsOpen())
            return;
        auto& registry = scene.GetRegistry();
        // 読み込みの直後は経過時間が長いので、開く所が飛ばないようにする
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);
        m_open += deltaTime;
        m_time += deltaTime;
        const auto& input = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        const auto& controls = Controls::Get();
        if(listen && (controls.IsPressed(input, Act::Next) || (controls.UsesKeyboard() && input.IsKeyPressed(Tsukino::Input::KeyCode::Tab))))
            MoveFocus(1);
        else if(listen && controls.IsPressed(input, Act::Prev))
            MoveFocus(-1);
        const float enter = std::exp(-m_open * 7.0f);
        Paper::Pose(scene, m_book, float2(0.0f, 900.0f * enter), 0.1f * enter);
        for(std::size_t i = 0; i < m_items.size(); ++i) {
            Item&       item   = m_items[i];
            const auto& target = registry.GetComponent<PointerTargetComponent>(item.body);
            const bool  focused = static_cast<int>(i) == m_focus;
            item.hover         = Tsukino::Core::Math::Easing::Damp(item.hover, (target.hovered && controls.UsesKeyboard()) || focused ? 1.0f : 0.0f, 14.0f, deltaTime);
            registry.GetComponent<SpriteComponent>(item.body).tintColor = focused ? float4(1.0f, 0.86f, 0.55f, 1.0f) : item.tint;
            // 1枚ずつ、上から置くように貼られていく
            const float late = std::exp(-std::max(0.0f, m_time - 0.018f * static_cast<float>(i)) * 14.0f);
            Paper::Pose(scene, item.body, float2(0.0f, -26.0f * late), item.tilt * (1.0f - 0.6f * item.hover) + 0.15f * late, 1.0f + 0.06f * item.hover + 0.12f * late);
            if(listen && ((target.clicked && controls.UsesKeyboard()) || (focused && controls.IsPressed(input, Act::Decide))) && m_time > 0.1f) {
                // 処理の中でめくられてもよいように、取り出してから呼ぶ
                const auto action = item.action;
                action();
                return;
            }
        }
    }

}    // namespace LostHeritage
