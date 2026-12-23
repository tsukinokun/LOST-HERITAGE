//----------------------------------------------------------------------------
//! @file   NameView.cpp
//! @brief  プレイヤーの名前を書く画面の実装
//----------------------------------------------------------------------------
#include "App/NameView.hpp"

#include "App/Controls.hpp"
#include "App/Paper.hpp"
#include "App/SaveFile.hpp"
#include "App/Sound.hpp"
#include "App/Style.hpp"
#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Input/TextInputSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;
    using Tsukino::Input::KeyCode;

    namespace {
        constexpr int   kOrder = 70;                                     // 重なりの順（メニューより手前）
        const float4    kChosen(1.0f, 0.86f, 0.55f, 1.0f);               // 選んでいる行に掛ける色
        constexpr float kRowY[NameView::kPlayers] = {-90, -20, 50, 120};    // 行の高さ（台紙の中心から）
    }    // namespace

    //----------------------------------------------------------------------------
    //! 画面を開きます。
    //----------------------------------------------------------------------------
    void NameView::Open(Scene& scene, Sound& sound) {
        m_sound = &sound;
        const auto names = SaveFile::ReadNames(kPlayers);
        std::copy(names.begin(), names.end(), m_names.begin());
        m_cursor  = 0;
        m_editing = -1;
        m_time    = 0.0f;
        m_sheet   = Paper::Picture(scene, "Sheet", float2(640, 360), float2(510, 560), kOrder);
        m_parts.push_back(m_sheet);
        m_parts.push_back(Paper::Write(scene, "プレイヤーの名前", float2(-196, -200), kPen, 0.95f, kOrder + 1, m_sheet, true, Paper::Align::Left, 400.0f));
        for(int i = 0; i < kPlayers; ++i) {
            m_rows[static_cast<std::size_t>(i)] = Paper::Picture(scene, "Ticket3", float2(-10, kRowY[i]), float2(400, 60), kOrder + 2, m_sheet);
            scene.GetRegistry().AddComponent<PointerTargetComponent>(m_rows[static_cast<std::size_t>(i)]);
            m_parts.push_back(m_rows[static_cast<std::size_t>(i)]);
            m_parts.push_back(Paper::Write(scene, std::to_string(i + 1), float2(-170, 0), kRed, 0.7f, kOrder + 3, m_rows[static_cast<std::size_t>(i)], true, Paper::Align::Center));
            m_texts[static_cast<std::size_t>(i)] = Paper::Write(scene, "", float2(-140, 0), kPen, 0.62f, kOrder + 3, m_rows[static_cast<std::size_t>(i)], false, Paper::Align::Left, 320.0f);
            m_parts.push_back(m_texts[static_cast<std::size_t>(i)]);
        }
        m_guide = Paper::Write(scene, "", float2(-196, 196), kPencil, 0.45f, kOrder + 1, m_sheet, false, Paper::Align::Left, 420.0f);
        m_parts.push_back(m_guide);
        Refresh(scene);
    }

    //----------------------------------------------------------------------------
    //! 行の文字を書き直します。
    //----------------------------------------------------------------------------
    void NameView::Refresh(Scene& scene) {
        const auto& text = *GetEngineContext(scene).textInputSystem;
        for(int i = 0; i < kPlayers; ++i) {
            const auto  row  = static_cast<std::size_t>(i);
            std::string name = m_names[row];
            if(i == m_editing) {
                // 書いている行は、変換中の文字と、点滅する印を続ける
                name = text.GetText() + text.GetComposition() + (std::fmod(m_time, 1.0f) < 0.5f ? "｜" : "");
            }
            Paper::SetText(scene, m_texts[row], name);
            scene.GetRegistry().GetComponent<SpriteComponent>(m_rows[row]).tintColor = i == m_cursor ? kChosen : float4(1, 1, 1, 1);
        }
        const auto& controls = Controls::Get();
        Paper::SetText(scene,
                       m_guide,
                       m_editing >= 0 ? "キーボードで書く（" + std::to_string(kLength) + "文字まで）　Enter：決める　Esc：やめる"
                                      : controls.Name(Act::Decide) + "／クリック：書き直す　" + controls.Name(Act::Back) + "：もどる\n空にすると「プレイヤー 1」などに戻る");
    }

    //----------------------------------------------------------------------------
    //! 書き始めます。
    //----------------------------------------------------------------------------
    void NameView::BeginEdit(Scene& scene, int row) {
        auto& text = *GetEngineContext(scene).textInputSystem;
        m_cursor   = row;
        m_editing  = row;
        m_composed = false;
        text.Begin(kLength);
        // 決まった呼び名のままなら、空から書き始める
        const std::string& name = m_names[static_cast<std::size_t>(row)];
        text.SetText(name == "プレイヤー " + std::to_string(row + 1) ? std::string() : name);
        m_sound->Play(scene, Se::Select);
    }

    //----------------------------------------------------------------------------
    //! 書き終えます。
    //----------------------------------------------------------------------------
    void NameView::EndEdit(Scene& scene, bool keep) {
        auto& text = *GetEngineContext(scene).textInputSystem;
        if(keep) {
            std::string name = text.GetText();
            // 前後の空白は取る
            while(!name.empty() && name.back() == ' ') name.pop_back();
            while(!name.empty() && name.front() == ' ') name.erase(name.begin());
            m_names[static_cast<std::size_t>(m_editing)] = name.empty() ? "プレイヤー " + std::to_string(m_editing + 1) : name;
        }
        text.End();
        m_editing = -1;
        m_sound->Play(scene, Se::Select);
    }

    //----------------------------------------------------------------------------
    //! 画面を閉じ、名前を保存します。
    //----------------------------------------------------------------------------
    void NameView::Close(Scene& scene) {
        SaveFile::WriteNames({m_names.begin(), m_names.end()});
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        m_parts.clear();
        m_sound->Play(scene, Se::Select);
    }

    //----------------------------------------------------------------------------
    //! 動かし、操作を受け取ります。
    //----------------------------------------------------------------------------
    void NameView::Update(Scene& scene, float deltaTime) {
        if(!IsOpen())
            return;
        m_time += deltaTime;
        const auto& input    = *GetEngineContext(scene).inputSystem;
        const auto& text     = *GetEngineContext(scene).textInputSystem;
        const auto& controls = Controls::Get();
        auto&       registry = scene.GetRegistry();
        Paper::Pose(scene, m_sheet, float2(0, -300.0f * std::exp(-m_time * 8.0f)), -0.02f);

        if(m_editing >= 0) {
            // 書いている間は、キーが文字になるので、Enter と Esc だけを見る
            const bool composing = !text.GetComposition().empty();
            if(input.IsKeyPressed(KeyCode::Escape))
                EndEdit(scene, false);
            else if(input.IsKeyPressed(KeyCode::Enter) && !composing && !m_composed)
                EndEdit(scene, true);
            m_composed = composing;
            Refresh(scene);
            return;
        }
        if(controls.IsPressed(input, Act::Down) || controls.IsPressed(input, Act::Next))
            m_cursor = (m_cursor + 1) % kPlayers;
        else if(controls.IsPressed(input, Act::Up) || controls.IsPressed(input, Act::Prev))
            m_cursor = (m_cursor + kPlayers - 1) % kPlayers;
        for(int i = 0; i < kPlayers; ++i) {
            if(registry.GetComponent<PointerTargetComponent>(m_rows[static_cast<std::size_t>(i)]).clicked) {
                BeginEdit(scene, i);
                Refresh(scene);
                return;
            }
        }
        if(controls.IsPressed(input, Act::Decide)) {
            BeginEdit(scene, m_cursor);
        } else if(controls.IsPressed(input, Act::Back) || input.IsKeyPressed(KeyCode::Escape)) {
            Close(scene);
            return;
        }
        Refresh(scene);
    }

}    // namespace LostHeritage
