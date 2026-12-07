//----------------------------------------------------------------------------
//! @file   ChoicePanel.cpp
//! @brief  項目を並べて選ばせる画面の実装
//----------------------------------------------------------------------------
#include "App/ChoicePanel.hpp"

#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::ECS::Entity;
    using Tsukino::Input::KeyCode;

    //----------------------------------------------------------------------------
    //! 画面を出します。
    //----------------------------------------------------------------------------
    void ChoicePanel::Show(Tsukino::ECS::Scene&  scene,
                           const hlslpp::float2& position,
                           const std::string&    title,
                           const std::string&    value,
                           const std::string&    note,
                           std::vector<Choice>   choices,
                           Choice                last) {
        Clear(scene);
        constexpr float kRow   = 60.0f;
        const float     height = 176.0f + kRow * static_cast<float>(choices.size());
        const Entity    panel  = CreateUIPanel(scene, position, hlslpp::float2(464, height), kInk, entt::null, 10);
        m_parts.push_back(panel);
        const auto text = [&](const std::string& words, float x, float y, const hlslpp::float4& color, float scale) {
            m_parts.push_back(CreateUIText(scene, words, hlslpp::float2(x, y), color, panel, 12, hlslpp::float2(0, 0), scale));
            return m_parts.back();
        };
        const auto button = [&](float y, float size, bool enabled) {
            m_buttons.push_back(CreateUIPanel(scene,
                                              hlslpp::float2(16, y),
                                              hlslpp::float2(432, size),
                                              enabled ? FromSrgb8(64, 62, 58, 0.95f) : FromSrgb8(38, 38, 40, 0.95f),
                                              panel,
                                              11,
                                              enabled));
            m_parts.push_back(m_buttons.back());
        };

        text(title, 24, 14, kPaper, 0.8f);
        text(value, 24, 50, kGold, 0.55f);
        text(note, 24, 80, kDim, 0.5f);
        for(std::size_t i = 0; i < choices.size(); ++i) {
            const Choice& choice = choices[i];
            const float   y      = 112.0f + kRow * static_cast<float>(i);
            button(y, 54, choice.enabled);
            text(std::to_string(i + 1) + ". " + choice.label, 28, y + 4, choice.enabled ? kPaper : kDim, 0.55f);
            text(choice.detail, 44, y + 30, choice.gold ? kGold : kDim, 0.45f);
        }
        button(height - 52, 40, last.enabled);
        const Entity end = text(last.label, 232, height - 46, kPaper, 0.55f);
        scene.GetRegistry().GetComponent<FontComponent>(end).horizontalAlign = HorizontalAlign::Center;

        m_choices = std::move(choices);
        m_choices.push_back(std::move(last));
    }

    //----------------------------------------------------------------------------
    //! 画面を消します。
    //----------------------------------------------------------------------------
    void ChoicePanel::Clear(Tsukino::ECS::Scene& scene) {
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        m_parts.clear();
        m_buttons.clear();
        m_choices.clear();
    }

    //----------------------------------------------------------------------------
    //! 操作を受け取り、選ばれた物の処理を呼びます。
    //----------------------------------------------------------------------------
    bool ChoicePanel::Update(Tsukino::ECS::Scene& scene) {
        auto&       registry = scene.GetRegistry();
        const auto& input    = *GetEngineContext(scene).inputSystem;
        for(std::size_t i = 0; i < m_choices.size(); ++i) {
            const bool   last   = i + 1 == m_choices.size();
            const Entity button = m_buttons[i];
            bool         chosen = registry.IsValid(button) && registry.HasComponent<PointerTargetComponent>(button)
                          && registry.GetComponent<PointerTargetComponent>(button).clicked;
            if(last)
                chosen = chosen || input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter);
            else
                chosen = chosen || input.IsKeyPressed(static_cast<KeyCode>(static_cast<Tsukino::u32>(KeyCode::D1) + static_cast<Tsukino::u32>(i)));
            if(chosen && m_choices[i].enabled) {
                // 処理の中で画面が作り直されてもよいように、取り出してから呼ぶ
                const auto action = m_choices[i].action;
                action();
                return true;
            }
        }
        return false;
    }

}    // namespace LostHeritage
