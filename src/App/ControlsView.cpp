//----------------------------------------------------------------------------
//! @file   ControlsView.cpp
//! @brief  だれが、どの機器の、どのボタンで操作するかを決める画面の実装
//----------------------------------------------------------------------------
#include "App/ControlsView.hpp"

#include "App/SaveFile.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using hlslpp::float2;
    using Paper::Align;
    using Tsukino::BuiltIn::ECS::FontComponent;
    using Tsukino::ECS::Entity;
    using Tsukino::ECS::Scene;
    using Tsukino::Input::GamepadButton;
    using Tsukino::Input::KeyCode;

    //----------------------------------------------------------------------------
    //! 文字を後から変えられるテープを、押せるように貼ります。
    //----------------------------------------------------------------------------
    Entity ControlsView::Label(Scene& scene, const float2& center, float width, std::function<void()> action) {
        const int    index = m_notebook.ItemCount();
        const Entity body  = m_notebook.Picture(scene, "Tape" + std::to_string(index % 2), center, float2(width, 38), 4);
        const Entity text  = m_notebook.Write(scene, "", float2(0, 0), kPen, 0.5f, Align::Center, width - 24.0f, true, body);
        m_notebook.Button(scene, body, index % 2 == 0 ? 0.012f : -0.01f, std::move(action));
        return text;
    }

    //----------------------------------------------------------------------------
    //! 開きます。
    //----------------------------------------------------------------------------
    void ControlsView::Open(Scene& scene, Sound& sound, int players, bool departing) {
        auto&       controls = Controls::Get();
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        controls.AssignDevices(input);
        m_sound     = &sound;
        m_players   = std::clamp(players, 1, Controls::kPlayers);
        m_selected  = 0;
        m_waiting   = -1;
        m_departing = departing;
        m_done      = false;
        m_canceled  = false;
        m_names.clear();
        m_devices.clear();
        m_plugs.clear();
        m_notebook.Turn(scene);
        m_sound->Play(scene, Se::Card);

        // 左のページに、プレイヤーと機器
        m_notebook.Write(scene, "操作の準備", float2(-540, -262), kPen, 1.0f, Align::Left, 0, true);
        m_notebook.Write(scene, m_players > 1 ? "だれが、どれで操作しますか。同じ物を、交代で使ってもよい" : "1人の旅では、どの機器でも操作できます", float2(-540, -214), kPencil, 0.46f, Align::Left, 490);
        for(int i = 0; i < m_players; ++i) {
            const float y = -156.0f + 72.0f * static_cast<float>(i);
            m_names.push_back(Label(scene, float2(-460, y), 160, [this, i] { m_selected = i; }));
            m_devices.push_back(Label(scene, float2(-218, y), 270, [this, i] {
                auto& changed = Controls::Get();
                m_selected    = i;
                changed.SetDevice(i, (changed.Player(i).device + 1) % Controls::kDevices);
            }));
            m_plugs.push_back(m_notebook.Write(scene, "", float2(-218, y + 32.0f), kRed, 0.42f, Align::Center));
        }
        m_notebook.Write(scene, "コントローラー（ボタンを押すと、その番号が光る）", float2(-540, 142), kPencil, 0.44f);
        for(int device = 1; device < Controls::kDevices; ++device)
            m_numbers[static_cast<std::size_t>(device)] = m_notebook.Write(scene, std::to_string(device), float2(-520.0f + 70.0f * static_cast<float>(device - 1), 182), kPencil, 0.9f, Align::Center, 0, true);
        m_note = m_notebook.Write(scene, "", float2(-540, 230), kRed, 0.46f, Align::Left, 490);

        // 右のページに、選んだ人のボタン
        m_heading = m_notebook.Write(scene, "", float2(60, -258), kPen, 0.72f, Align::Left, 480, true);
        for(std::size_t i = 0; i < kActCount; ++i) {
            const float y = -208.0f + 42.0f * static_cast<float>(i);
            m_notebook.Write(scene, Controls::ActName(static_cast<Act>(i)), float2(66, y), kPen, 0.5f);
            m_buttons[i] = Label(scene, float2(430, y), 220, [this, i] { m_waiting = static_cast<int>(i); });
        }
        m_notebook.Tape(scene, "はじめに戻す", float2(150, 228), 190, [this] { Controls::Get().Reset(m_selected); });
        m_notebook.Tape(scene, m_departing ? "旅に出る" : "決める", float2(430, 280), 220, [this] { m_done = true; });
        if(m_departing)
            m_notebook.Tape(scene, "もどる", float2(-440, 284), 200, [this] { m_canceled = true; });
        m_notebook.SetFocus(m_players * 2 + static_cast<int>(kActCount) + 1);    // 変えなくてよければ、すぐに決められる
        // つながっていない人がいれば、その人の機器を変えるところから
        if(const int unplugged = FindUnplugged(scene); unplugged >= 0) {
            m_selected = unplugged;
            m_notebook.SetFocus(unplugged * 2 + 1);
        }
        Refresh(scene);
    }

    //----------------------------------------------------------------------------
    //! つながっていない機器を選んでいる人を探します。
    //----------------------------------------------------------------------------
    int ControlsView::FindUnplugged(Scene& scene) const {
        const auto& input = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        for(int i = 0; i < m_players; ++i) {
            if(!Controls::IsConnected(input, Controls::Get().Player(i).device))
                return i;
        }
        return -1;
    }

    //----------------------------------------------------------------------------
    //! 文字を今の割り当てに合わせます。
    //----------------------------------------------------------------------------
    void ControlsView::Refresh(Scene& scene) {
        const auto& controls = Controls::Get();
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        const auto  color    = [&](Entity text, const hlslpp::float4& value) { scene.GetRegistry().GetComponent<FontComponent>(text).color = value; };
        for(int i = 0; i < m_players; ++i) {
            const std::size_t at = static_cast<std::size_t>(i);
            Paper::SetText(scene, m_names[at], "プレイヤー " + std::to_string(i + 1));
            color(m_names[at], i == m_selected ? kRed : kPen);
            Paper::SetText(scene, m_devices[at], Controls::DeviceName(controls.Player(i).device));
            Paper::SetText(scene, m_plugs[at], Controls::IsConnected(input, controls.Player(i).device) ? "" : "つながっていません");
        }
        for(int device = 1; device < Controls::kDevices; ++device) {
            const auto& pad  = input.GetGamepad(static_cast<Tsukino::u32>(device - 1));
            bool        down = false;
            for(int button = 0; button < static_cast<int>(GamepadButton::Count); ++button) down = down || pad.IsButtonDown(static_cast<GamepadButton>(button));
            const Entity number = m_numbers[static_cast<std::size_t>(device)];
            color(number, pad.IsConnected() ? (down ? kRed : kPen) : hlslpp::float4(kPencil.x, kPencil.y, kPencil.z, 0.3f));
            scene.GetRegistry().GetComponent<FontComponent>(number).scale = down ? 1.3f : 0.9f;
        }
        Paper::SetText(scene, m_heading, "プレイヤー " + std::to_string(m_selected + 1) + " のボタン");
        for(std::size_t i = 0; i < kActCount; ++i) {
            const bool waiting = static_cast<int>(i) == m_waiting;
            Paper::SetText(scene, m_buttons[i], waiting ? "使うボタンを押す" : controls.BindingText(m_selected, static_cast<Act>(i)));
            color(m_buttons[i], waiting ? kRed : kPen);
        }
        const int unplugged = FindUnplugged(scene);
        if(m_waiting >= 0)
            Paper::SetText(scene, m_note, std::string("使うボタンを押してください（") + controls.PauseName() + "：やめる）");
        else if(unplugged >= 0)
            Paper::SetText(scene, m_note, Controls::DeviceName(controls.Player(unplugged).device) + "をつなぐか、機器を変えてください");
        else
            Paper::SetText(scene, m_note, "");
    }

    //----------------------------------------------------------------------------
    //! 選んでいる物を、押された向きへ動かします。
    //----------------------------------------------------------------------------
    void ControlsView::Steer(Scene& scene) {
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        const auto& controls = Controls::Get();
        const int   people   = m_players * 2;                               // 左のページ：名前と機器が交互に並ぶ
        const int   focus    = m_notebook.Focus();
        const int   last     = m_notebook.ItemCount() - 1;
        int         next     = focus;
        if(focus < 0) {
            if(controls.IsPressed(input, Act::Up) || controls.IsPressed(input, Act::Down) || controls.IsPressed(input, Act::Left) || controls.IsPressed(input, Act::Right))
                next = 0;
        } else if(controls.IsPressed(input, Act::Down)) {
            next = focus >= people ? std::min(focus + 1, last) : focus + 2 < people ? focus + 2 : m_departing ? last : focus;
        } else if(controls.IsPressed(input, Act::Up)) {
            next = focus == last && m_departing ? people - 2 : focus > people ? focus - 1 : focus >= 2 && focus < people ? focus - 2 : focus;
        } else if(controls.IsPressed(input, Act::Right)) {
            next = focus == last && m_departing ? last - 1 : focus >= people ? focus : focus % 2 == 0 ? focus + 1 : people;
        } else if(controls.IsPressed(input, Act::Left)) {
            next = focus >= people ? m_selected * 2 + 1 : focus - focus % 2;
        }
        if(next != focus)
            m_notebook.SetFocus(next);
    }

    //----------------------------------------------------------------------------
    //! 使うボタンが押されるのを待ちます。
    //----------------------------------------------------------------------------
    void ControlsView::Listen(Scene& scene) {
        auto&       controls = Controls::Get();
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        const int   device   = controls.Player(m_selected).device;
        const Act   act      = static_cast<Act>(m_waiting);
        bool        finished = Controls::IsPausePressed(input) || !Controls::IsConnected(input, device);
        if(device == 0) {
            for(int key = 0; key < 256 && !finished; ++key) finished = input.IsKeyPressed(static_cast<KeyCode>(key)) && controls.Rebind(m_selected, act, static_cast<KeyCode>(key));
        } else {
            const auto& pad = input.GetGamepad(static_cast<Tsukino::u32>(device - 1));
            for(int button = 0; button < static_cast<int>(GamepadButton::Count) && !finished; ++button)
                finished = pad.IsButtonPressed(static_cast<GamepadButton>(button)) && controls.Rebind(m_selected, act, static_cast<GamepadButton>(button));
        }
        if(finished) {
            m_waiting = -1;
            m_sound->Play(scene, Se::Select);
        }
    }

    //----------------------------------------------------------------------------
    //! 動かし、操作を受け取ります。
    //----------------------------------------------------------------------------
    bool ControlsView::Update(Scene& scene, float deltaTime) {
        auto&       controls = Controls::Get();
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        if(m_waiting >= 0) {
            // 決めたボタンが、そのまま次の操作にならないように、このフレームは何も受け取らない
            Listen(scene);
            m_notebook.Update(scene, deltaTime, false);
        } else {
            Steer(scene);
            // 人を選んだら、右のページもその人にする
            if(const int focus = m_notebook.Focus(); focus >= 0 && focus < m_players * 2)
                m_selected = focus / 2;
            const int before = controls.Player(m_selected).device;
            m_notebook.Update(scene, deltaTime);
            if(before != controls.Player(m_selected).device)
                m_sound->Play(scene, Se::Step);
            if(m_waiting < 0 && (Controls::IsPausePressed(input) || controls.IsPressed(input, Act::Back)))
                (m_departing ? m_canceled : m_done) = true;
        }
        Refresh(scene);
        if(m_departing && m_done && FindUnplugged(scene) >= 0) {
            m_done = false;
            m_sound->Play(scene, Se::Step);
        }
        if(!m_done && !m_canceled)
            return false;
        controls.Keep();
        SaveFile::WriteControls(controls.Write());
        m_notebook.Close(scene);
        m_sound->Play(scene, Se::Select);
        return m_done;
    }

}    // namespace LostHeritage
