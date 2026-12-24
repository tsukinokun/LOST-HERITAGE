//----------------------------------------------------------------------------
//! @file   ChoicePanel.cpp
//! @brief  項目を並べて選ばせる画面の実装
//----------------------------------------------------------------------------
#include "App/ChoicePanel.hpp"

#include "App/Controls.hpp"
#include "App/Paper.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIRectComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Math/Easing.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;
    using Tsukino::ECS::Scene;
    using Tsukino::Input::KeyCode;

    namespace {
        constexpr int kOrder = 60;    // 重なりの順（ルーレットや成績表より手前）

        const float4 kFaded(0.62f, 0.60f, 0.57f, 1.0f);    // 選べない物に掛ける色
        const float4 kChosen(1.0f, 0.86f, 0.55f, 1.0f);    // 方向で選んでいる物に掛ける色
    }    // namespace

    //----------------------------------------------------------------------------
    //! 画面を出します。
    //----------------------------------------------------------------------------
    void ChoicePanel::Show(Scene&              scene,
                           PanelLook           look,
                           const std::string&  title,
                           const std::string&  value,
                           const std::string&  note,
                           std::vector<Choice> choices,
                           Choice              last,
                           const std::string&  footer) {
        Clear(scene);
        // 同じ画面を作り直すだけなら、もう一度滑りこませない
        const bool same = m_title == title && m_look == look;
        if(!same)
            m_time = 0.0f;
        m_title = title;
        m_look  = look;
        for(Choice& choice : choices) {
            Item item;
            item.choice = std::move(choice);
            m_items.push_back(std::move(item));
        }
        if(look == PanelLook::Tickets)
            LayTickets(scene, title, value, note, footer);
        else if(look == PanelLook::Postcards)
            LayPostcards(scene, title, note);
        else
            LayTags(scene, title, value);

        auto& registry = scene.GetRegistry();
        Item  end;
        end.choice = std::move(last);
        if(!end.choice.label.empty()) {
            end.body = Paper::Picture(scene, "Tag", float2(1010, 636), float2(280, 95), kOrder + 20);
            end.tilt = 0.035f;
            m_parts.push_back(end.body);
            m_parts.push_back(Paper::Write(scene, end.choice.label, float2(128, -14), kPen, 0.75f, kOrder + 21, end.body, false, Paper::Align::Center, 200.0f));
            m_key = Paper::Write(scene, Controls::Get().Name(Act::Decide), float2(128, 16), kRed, 0.45f, kOrder + 21, end.body, true, Paper::Align::Center);
            m_parts.push_back(m_key);
            registry.GetComponent<UIRectComponent>(end.body).pivot = float2(0.125f, 0.5f);    // 穴
        }
        m_items.push_back(std::move(end));
        // 終わりの荷札が無い画面（クイズなど）では、選ぶまで決まらないようにする
        const int count = static_cast<int>(m_items.size());
        // 同じ遺産でも、クイズから投資へ変わったら選び直す（クイズで選んだ位置のまま、事業を買わせない）
        const std::string first = m_items.front().choice.label;
        const bool        kept  = same && (look != PanelLook::Tickets || first == m_first);
        m_first                 = first;
        if(!kept || m_focus >= count || (m_focus >= 0 && !m_items[static_cast<std::size_t>(m_focus)].choice.enabled)) {
            m_focus   = m_items.back().choice.enabled ? count - 1 : -1;
            m_steered = false;
            // 初めに選んでおく物があれば、そこから始める
            for(int i = 0; i < count; ++i) {
                const Choice& choice = m_items[static_cast<std::size_t>(i)].choice;
                if(choice.preferred && choice.enabled) {
                    m_focus   = i;
                    m_steered = true;
                    break;
                }
            }
        }
        for(const Item& item : m_items) {
            if(item.body == entt::null)
                continue;
            if(item.choice.enabled) {
                registry.AddComponent<PointerTargetComponent>(item.body);
            } else if(!item.choice.done) {
                registry.GetComponent<SpriteComponent>(item.body).tintColor = kFaded;
                if(item.stub != entt::null)
                    registry.GetComponent<SpriteComponent>(item.stub).tintColor = kFaded;
            }
        }
        Animate(scene, 0.0f);
    }

    //----------------------------------------------------------------------------
    //! 手帳の1枚と切符を置きます。
    //----------------------------------------------------------------------------
    void ChoicePanel::LayTickets(Scene& scene, const std::string& title, const std::string& value, const std::string& note, const std::string& footer) {
        m_base = Paper::Picture(scene, "Sheet", float2(1004, 318), float2(510, 560), kOrder);
        m_parts.push_back(m_base);
        m_parts.push_back(Paper::Write(scene, title, float2(-196, -226), kPen, 0.95f, kOrder + 1, m_base, true, Paper::Align::Left, 400.0f));
        m_parts.push_back(Paper::Write(scene, value, float2(-194, -188), kRed, 0.55f, kOrder + 1, m_base, false, Paper::Align::Left, 400.0f));
        m_parts.push_back(Paper::Write(scene, note, float2(-194, -156), kPencil, 0.5f, kOrder + 1, m_base, false, Paper::Align::Left, 410.0f));
        const float step = m_items.size() > 4 ? 63.0f : 68.0f;    // 数が多ければ詰め、下の添え書きを紙に収める
        for(std::size_t i = 0; i < m_items.size(); ++i) {
            Item&             item  = m_items[i];
            const std::string kind  = item.choice.paint ? "3" : std::to_string(i % 3);
            const float       x     = -38.0f + static_cast<float>((i * 7) % 5) * 4.0f;
            const float       y     = -98.0f + step * static_cast<float>(i);
            const float4      color = item.choice.enabled || item.choice.done ? kPen : kPencil;
            item.tilt               = static_cast<float>(static_cast<int>(i * 5 % 7) - 3) * 0.007f;
            item.body               = Paper::Picture(scene, "Ticket" + kind, float2(x, y), float2(386, 62), kOrder + 2, m_base);
            m_parts.push_back(item.body);
            if(item.choice.paint)
                scene.GetRegistry().GetComponent<SpriteComponent>(item.body).tintColor = *item.choice.paint;
            // 値段は右に大きく書き、その分だけ見出しを詰める
            const bool  priced = !item.choice.price.empty() && !item.choice.done;
            const float width  = priced ? 220.0f : 340.0f;
            m_parts.push_back(Paper::Write(scene, item.choice.label, float2(-172, -14), color, 0.58f, kOrder + 3, item.body, false, Paper::Align::Left, width));
            m_parts.push_back(Paper::Write(scene, item.choice.detail, float2(-172, 9), kPencil, 0.45f, kOrder + 3, item.body, false, Paper::Align::Left, width));
            if(priced)
                m_parts.push_back(Paper::Write(scene, item.choice.price, float2(180, -2), item.choice.enabled ? kRed : kPencil, 0.66f, kOrder + 3, item.body, true, Paper::Align::Right, 140.0f));
            if(item.choice.done) {
                const Entity mark = Paper::Picture(scene, "Postmark", float2(150, 2), float2(62, 62), kOrder + 4, item.body);
                scene.GetRegistry().GetComponent<SpriteComponent>(mark).tintColor = kRed;
                m_parts.push_back(mark);
                m_parts.push_back(Paper::Write(scene, "済", float2(150, 2), kRed, 0.6f, kOrder + 5, item.body, true, Paper::Align::Center));
                continue;
            }
            item.stub = Paper::Picture(scene, "TicketStub" + kind, float2(226, 0), float2(68, 62), kOrder + 4, item.body);
            m_parts.push_back(item.stub);
            m_parts.push_back(Paper::Write(scene, std::to_string(i + 1), float2(-3, -2), kRed, 0.8f, kOrder + 5, item.stub, true, Paper::Align::Center));
        }
        // 札の下の余白に、小さく添える
        if(!footer.empty()) {
            const float  y    = m_items.empty() ? -128.0f : -98.0f + step * static_cast<float>(m_items.size()) - 12.0f;
            const Entity text = Paper::Write(scene, footer, float2(-194, y), kPen, 0.5f, kOrder + 1, m_base, false, Paper::Align::Left, 420.0f);
            // 行が増えても、上の切符や見出しに重ならないように、下へ伸ばす
            scene.GetRegistry().GetComponent<FontComponent>(text).verticalAlign = VerticalAlign::Top;
            m_parts.push_back(text);
        }
    }

    //----------------------------------------------------------------------------
    //! 絵葉書を置きます。
    //----------------------------------------------------------------------------
    void ChoicePanel::LayPostcards(Scene& scene, const std::string& title, const std::string& note) {
        const std::size_t count   = m_items.size();
        const float       size    = count > 5 ? 0.7f : 1.0f;
        const float       spacing = count > 1 ? std::min(148.0f, 530.0f / static_cast<float>(count - 1)) : 0.0f;
        const float       middle  = static_cast<float>(count - 1) * 0.5f;
        const float       center  = 1168.0f - spacing * middle;
        m_base                    = Paper::Picture(scene, "Scrap1", float2(1080, 176), float2(330, 86), kOrder);
        m_parts.push_back(m_base);
        m_parts.push_back(Paper::Write(scene, title, float2(0, -14), kPen, 0.72f, kOrder + 1, m_base, true, Paper::Align::Center, 280.0f));
        m_parts.push_back(Paper::Write(scene, note, float2(0, 15), kPencil, 0.44f, kOrder + 1, m_base, false, Paper::Align::Center, 280.0f));
        for(std::size_t i = 0; i < count; ++i) {
            Item&       item = m_items[i];
            const float side = static_cast<float>(i) - middle;
            // 同じ物には、いつも同じ絵を使う
            std::size_t art = 0;
            for(const char c : item.choice.label) art = art * 31 + static_cast<unsigned char>(c);
            const int order = kOrder + 1 + static_cast<int>(i) * 2;
            item.tilt       = side * 0.045f;
            item.body       = Paper::Picture(scene, "Postcard" + std::to_string((count > 5 ? i : art) % 4), float2(center + side * spacing, 410.0f + side * side * 5.0f), float2(160.0f * size, 218.0f * size), order);
            m_parts.push_back(item.body);
            const auto write = [&](const std::string& text, float x, float y, const float4& color, float scale, bool mincho) {
                m_parts.push_back(Paper::Write(scene, text, float2(x * size, y * size), color, scale, order + 1, item.body, mincho, Paper::Align::Center, 122.0f * size));
            };
            write(std::to_string(i + 1), -60, -84, kRed, 0.6f, true);
            write(item.choice.label, -10, 24, kPen, 0.55f, false);
            write(Paper::Wrap(item.choice.detail, 9), -10, 68, kPencil, 0.42f, false);
        }
    }

    //----------------------------------------------------------------------------
    //! 荷札を置きます。
    //----------------------------------------------------------------------------
    void ChoicePanel::LayTags(Scene& scene, const std::string& title, const std::string& value) {
        constexpr float kX = 836.0f;
        const float     kY     = m_items.size() > 6 ? 192.0f : 206.0f;
        const float     kStep  = m_items.size() > 6 ? 60.0f : 74.0f;    // 数が多ければ詰める
        const float     length = kY + kStep * static_cast<float>(m_items.size()) + 20.0f;
        m_parts.push_back(Paper::Picture(scene, "String", float2(kX, length * 0.5f - 60.0f), float2(22, length), kOrder));
        m_base = Paper::Picture(scene, "Scrap0", float2(kX + 148.0f, 112), float2(330, 86), kOrder + 1);
        m_parts.push_back(m_base);
        m_parts.push_back(Paper::Write(scene, title, float2(6, value.empty() ? -2.0f : -14.0f), kPen, 0.78f, kOrder + 2, m_base, true, Paper::Align::Center, 270.0f));
        m_parts.push_back(Paper::Write(scene, value, float2(6, 16), kRed, 0.46f, kOrder + 2, m_base, false, Paper::Align::Center, 270.0f));
        for(std::size_t i = 0; i < m_items.size(); ++i) {
            Item& item = m_items[i];
            item.tilt  = static_cast<float>(static_cast<int>(i * 3 % 5) - 2) * 0.012f;
            item.body  = Paper::Picture(scene, "TagLong", float2(kX, kY + kStep * static_cast<float>(i)), float2(404, 68), kOrder + 2);
            scene.GetRegistry().GetComponent<UIRectComponent>(item.body).pivot = float2(0.068f, 0.46f);    // 穴
            m_parts.push_back(item.body);
            const bool   plain = item.choice.detail.empty();
            const float4 color = item.choice.enabled ? kPen : kPencil;
            m_parts.push_back(Paper::Write(scene, std::to_string(i + 1), float2(46, 0), kRed, 0.6f, kOrder + 3, item.body, true, Paper::Align::Center));
            m_parts.push_back(Paper::Write(scene, item.choice.label, float2(74, plain ? 0.0f : -12.0f), color, 0.62f, kOrder + 3, item.body, false, Paper::Align::Left, 280.0f));
            m_parts.push_back(Paper::Write(scene, item.choice.detail, float2(74, 10), kPencil, 0.42f, kOrder + 3, item.body, false, Paper::Align::Left, 280.0f));
        }
    }

    //----------------------------------------------------------------------------
    //! 画面を消します。
    //----------------------------------------------------------------------------
    void ChoicePanel::Clear(Scene& scene) {
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        m_parts.clear();
        m_items.clear();
        m_base = entt::null;
        m_key  = entt::null;
    }

    //----------------------------------------------------------------------------
    //! 選んでいる物を、選べる次の物へ動かします。
    //----------------------------------------------------------------------------
    void ChoicePanel::MoveFocus(int step) {
        const int count = static_cast<int>(m_items.size());
        int       next  = m_focus < 0 && step < 0 ? 0 : m_focus;
        for(int i = 0; i < count; ++i) {
            next = (next + step + count) % count;
            if(m_items[static_cast<std::size_t>(next)].choice.enabled) {
                m_focus   = next;
                m_steered = true;
                return;
            }
        }
    }

    //----------------------------------------------------------------------------
    //! 操作を受け取り、選ばれた物の処理を呼びます。
    //----------------------------------------------------------------------------
    bool ChoicePanel::Update(Scene& scene) {
        auto&       registry = scene.GetRegistry();
        const auto& input    = *GetEngineContext(scene).inputSystem;
        const auto& controls = Controls::Get();
        if(!IsOpen())
            return false;
        if(controls.IsPressed(input, Act::Down) || controls.IsPressed(input, Act::Right) || controls.IsPressed(input, Act::Next))
            MoveFocus(1);
        else if(controls.IsPressed(input, Act::Up) || controls.IsPressed(input, Act::Left) || controls.IsPressed(input, Act::Prev))
            MoveFocus(-1);
        for(std::size_t i = 0; i < m_items.size(); ++i) {
            Item&      item   = m_items[i];
            const bool last   = i + 1 == m_items.size();
            bool       chosen = controls.UsesKeyboard() && item.body != entt::null && registry.HasComponent<PointerTargetComponent>(item.body)
                          && registry.GetComponent<PointerTargetComponent>(item.body).clicked;
            chosen = chosen || (static_cast<int>(i) == m_focus && controls.IsPressed(input, Act::Decide));
            if(last)
                chosen = chosen || (item.choice.back && controls.IsPressed(input, Act::Back));
            else
                chosen = chosen || (controls.UsesKeyboard() && input.IsKeyPressed(static_cast<KeyCode>(static_cast<Tsukino::u32>(KeyCode::D1) + static_cast<Tsukino::u32>(i))));
            if(chosen && item.choice.enabled) {
                item.torn = 0.0f;
                // 処理の中で画面が作り直されてもよいように、取り出してから呼ぶ
                const auto action = item.choice.action;
                action();
                return true;
            }
        }
        return false;
    }

    //----------------------------------------------------------------------------
    //! 紙や札を動かします。
    //----------------------------------------------------------------------------
    void ChoicePanel::Animate(Scene& scene, float deltaTime) {
        if(!IsOpen()) {
            m_title.clear();
            return;
        }
        auto&      registry = scene.GetRegistry();
        const bool steered  = m_steered || Controls::Get().ShowsPad();
        m_time += deltaTime;
        if(m_key != entt::null)
            Paper::SetText(scene, m_key, m_steered && m_focus + 1 != static_cast<int>(m_items.size()) ? "" : Controls::Get().Name(Act::Decide));    // ほかの物を選んでいる間は、決める操作で選ばれない
        const float enter = std::exp(-m_time * 8.0f);
        if(m_look == PanelLook::Tickets)
            Paper::Pose(scene, m_base, float2(620.0f * enter, 0.0f), 0.012f + 0.12f * enter);
        else
            Paper::Pose(scene, m_base, float2(0.0f, -300.0f * enter), -0.03f);

        for(std::size_t i = 0; i < m_items.size(); ++i) {
            Item& item = m_items[i];
            if(item.body == entt::null)
                continue;
            const bool focused = steered && static_cast<int>(i) == m_focus;
            const bool hovered = focused || (Controls::Get().UsesKeyboard() && registry.HasComponent<PointerTargetComponent>(item.body) && registry.GetComponent<PointerTargetComponent>(item.body).hovered);
            if(item.choice.enabled)
                registry.GetComponent<SpriteComponent>(item.body).tintColor = focused ? kChosen : float4(1, 1, 1, 1);
            item.hover         = Tsukino::Core::Math::Easing::Damp(item.hover, hovered ? 1.0f : 0.0f, 14.0f, deltaTime);
            if(item.torn >= 0.0f)
                item.torn += deltaTime;
            // 1つずつ遅れて出てくる
            const float order = static_cast<float>(i);
            const float late  = std::exp(-std::max(0.0f, m_time - 0.05f * order) * 8.0f);
            const float swing = Paper::Wobble(m_time + 0.1f, 11.0f + order, 2.8f) * 0.1f + std::sin(m_time * 1.6f + order * 1.9f) * 0.008f;
            if(i + 1 == m_items.size()) {
                Paper::Pose(scene, item.body, float2(340.0f * late, 60.0f * late), item.tilt + swing - 0.06f * item.hover, 1.0f + 0.05f * item.hover);
            } else if(m_look == PanelLook::Tickets) {
                // 切符は紙の間から少し引き出される。半券は、くるくる回って落ちる
                Paper::Pose(scene, item.body, float2(120.0f * late - 16.0f * item.hover, 0.0f), item.tilt * (1.0f - item.hover), 1.0f + 0.02f * item.hover);
                if(item.stub != entt::null && item.torn >= 0.0f)
                    Paper::Pose(scene, item.stub, float2(70.0f * item.torn, -160.0f * item.torn + 900.0f * item.torn * item.torn), item.torn * 5.0f);
            } else if(m_look == PanelLook::Postcards) {
                // 絵葉書は束から扇に開き、触ると持ち上がる。使うと上へ飛んでいく
                const float used = std::max(0.0f, item.torn);
                Paper::Pose(scene,
                            item.body,
                            float2(0.0f, 420.0f * late - 26.0f * item.hover - 900.0f * used * used),
                            item.tilt * (1.0f - 0.7f * item.hover) * (1.0f - late) + used * 0.8f,
                            1.0f + 0.08f * item.hover);
            } else {
                // 荷札は、穴を軸に上から振れて下りる
                Paper::Pose(scene, item.body, float2(0.0f, -40.0f * late), item.tilt + swing * 0.6f - late * 1.2f - 0.02f * item.hover, 1.0f + 0.03f * item.hover);
            }
        }
    }

}    // namespace LostHeritage
