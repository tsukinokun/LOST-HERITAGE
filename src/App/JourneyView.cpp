//----------------------------------------------------------------------------
//! @file   JourneyView.cpp
//! @brief  旅先と、旅の長さを選ぶ画面の実装
//----------------------------------------------------------------------------
#include "App/JourneyView.hpp"

#include "App/Catalog.hpp"
#include "App/Controls.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <iterator>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using Paper::Align;
    using Tsukino::ECS::Entity;
    using Tsukino::ECS::Scene;

    namespace {
        constexpr int kColumns = 6, kPerPage = 3;    // 地図の横の数と、片側のページの横の数
        constexpr int kMaxYears = 100;               // いちばん長い旅

        //! 地図を貼る位置を返します。見開きをまたいで横に並べます。
        float2 PlaceOf(int index) {
            const int column = index % kColumns;
            return float2((column < kPerPage ? -468.0f : 106.0f) + 181.0f * static_cast<float>(column % kPerPage), -150.0f + 160.0f * static_cast<float>(index / kColumns));
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 旅にかかる時間の目安を返します。
    //----------------------------------------------------------------------------
    std::string JourneyView::TimeText(int years, int humans) {
        // 人の手番は25秒、CPU の手番は8秒ほど
        const int minutes = years * 12 * (humans * 25 + (4 - humans) * 8) / 60;
        if(minutes < 55)
            return "約" + std::to_string(std::max(1, (minutes + 4) / 5) * 5) + "分";
        return "約" + std::to_string((minutes + 30) / 60) + "時間";
    }

    //----------------------------------------------------------------------------
    //! 旅先を選ぶ画面を開きます。
    //----------------------------------------------------------------------------
    void JourneyView::OpenMaps(Scene& scene, Sound& sound, const Journal& journal, const std::string& map) {
        m_sound         = &sound;
        m_choosingYears = false;
        m_done          = false;
        m_canceled      = false;
        m_map           = map;
        m_cursor        = 0;
        m_notebook.Turn(scene);
        m_sound->Play(scene, Se::Card);
        m_notebook.Write(scene, "旅先をえらぶ", float2(-540, -262), kPen, 1.0f, Align::Left, 0, true);
        m_notebook.Write(scene, Controls::Get().MoveName() + (Controls::Get().ShowsPad() ? "" : "・クリック") + "：えらぶ　" + Controls::Get().Name(Act::Decide) + "：決める", float2(540, -262), kPencil, 0.45f, Align::Right);
        const auto& maps = Catalog::Get().maps;
        for(int i = 0; i < static_cast<int>(maps.size()); ++i) {
            const Catalog::Map&     entry    = maps[static_cast<std::size_t>(i)];
            const Catalog::Progress progress = Catalog::Count(entry, journal);
            if(entry.id == map)
                m_cursor = i;
            const std::string detail = std::to_string(entry.heritages.size()) + "の遺産" + (progress.percent > 0 ? "　修復 " + std::to_string(progress.percent) + "%" : "");
            m_notebook.Photo(scene, "Map_" + entry.id, PlaceOf(i), 144, entry.name, detail, [this, i] {
                m_cursor = i;
                m_done   = true;
            });
        }
        m_mark               = m_notebook.Picture(scene, "Postmark", float2(0, 0), float2(84, 84), 8);
        auto& sprite         = scene.GetRegistry().GetComponent<SpriteComponent>(m_mark);
        sprite.tintColor     = kRed;
        sprite.raycastTarget = false;
        m_notebook.Tape(scene, "もどる（" + Controls::Get().Name(Act::Back) + "）", float2(-420, 284), 270, [this] { m_canceled = true; });
    }

    //----------------------------------------------------------------------------
    //! 旅の長さを選ぶ画面を開きます。
    //----------------------------------------------------------------------------
    void JourneyView::OpenYears(Scene& scene, Sound& sound, int years, int humans) {
        m_sound         = &sound;
        m_choosingYears = true;
        m_done          = false;
        m_canceled      = false;
        m_humans        = humans;
        m_years         = years;
        m_flip          = 1.0f;
        m_held          = 0.0f;
        m_notebook.Turn(scene);
        m_sound->Play(scene, Se::Card);

        // 左のページに日めくり
        const Entity calendar = m_notebook.Picture(scene, "Calendar", float2(-290, -30), float2(330, 385));
        m_notebook.Write(scene, "旅の長さ", float2(-4, -88), kRed, 0.7f, Align::Center, 0, true, calendar);
        m_yearText  = m_notebook.Write(scene, "", float2(-4, 24), kPen, 3.2f, Align::Center, 260, true, calendar);
        m_sheet     = m_notebook.Picture(scene, "CalendarSheet", float2(-290, -30), float2(330, 385), 20);
        m_sheetText = Paper::Write(scene, "", float2(-4, 24), kPen, 3.2f, Notebook::kOrder + 21, m_sheet, true, Align::Center, 260);
        m_notebook.Keep(m_sheetText);
        scene.GetRegistry().GetComponent<SpriteComponent>(m_sheet).raycastTarget = false;
        m_less = m_notebook.Tape(scene, "1年短く", float2(-400, 200), 150, [] {});
        m_more = m_notebook.Tape(scene, "1年長く", float2(-180, 200), 150, [] {});

        // 右のページに付箋
        m_notebook.Write(scene, "何年の旅に出ますか", float2(60, -222), kPen, 0.95f, Align::Left, 0, true);
        m_timeText = m_notebook.Write(scene, "", float2(60, -172), kPencil, 0.5f, Align::Left, 480);
        const std::pair<int, const char*> notes[] = {{3, "短い旅"}, {5, "ふつうの旅"}, {10, "長い旅"}, {30, "一世代の旅"}, {100, "百年の旅"}};
        for(std::size_t i = 0; i < std::size(notes); ++i) {
            const float2 at(216.0f + 14.0f * static_cast<float>(i % 2), -110.0f + 58.0f * static_cast<float>(i));
            m_notebook.Tape(scene, std::to_string(notes[i].first) + "年　" + notes[i].second, at, 300, [this, &scene, year = notes[i].first] { SetYears(scene, year); });
        }
        m_notebook.Write(scene, "左右（" + Controls::Get().Name(Act::Left) + "・" + Controls::Get().Name(Act::Right) + "）：1年ずつ（押し続けると速く）", float2(60, 196), kPencil, 0.46f);
        m_notebook.Tape(scene, "決める（" + Controls::Get().Name(Act::Decide) + "）", float2(440, 270), 200, [this] { m_done = true; });
        m_notebook.Tape(scene, "もどる（" + Controls::Get().Name(Act::Back) + "）", float2(-420, 284), 270, [this] { m_canceled = true; });
        SetYears(scene, years);
    }

    //----------------------------------------------------------------------------
    //! 年数を変えます。
    //----------------------------------------------------------------------------
    void JourneyView::SetYears(Scene& scene, int years) {
        years = std::clamp(years, 1, kMaxYears);
        if(years != m_years) {
            Paper::SetText(scene, m_sheetText, std::to_string(m_years) + "年");
            m_flip = 0.0f;
            m_sound->Play(scene, Se::Step);
        }
        m_years = years;
        Paper::SetText(scene, m_yearText, std::to_string(years) + "年");
        Paper::SetText(scene, m_timeText, "遊ぶ時間の目安　" + TimeText(years, m_humans) + "（途中でやめても、続きから遊べます）");
    }

    //----------------------------------------------------------------------------
    //! 動かし、操作を受け取ります。
    //----------------------------------------------------------------------------
    bool JourneyView::Update(Scene& scene, float deltaTime) {
        const auto& input    = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        const auto& controls = Controls::Get();
        if(m_choosingYears) {
            if(controls.IsPressed(input, Act::Right) || controls.IsPressed(input, Act::Left))
                m_notebook.SetFocus(-1);
            // 押し続けると、しだいに速くめくれる
            const int step = controls.IsDown(input, Act::Right) || m_notebook.IsHeld(scene, m_more) ? 1 : controls.IsDown(input, Act::Left) || m_notebook.IsHeld(scene, m_less) ? -1 : 0;
            if(step == 0) {
                m_held = 0.0f;
                m_next = 0.0f;
            } else {
                m_held += deltaTime;
                if(m_held >= m_next) {
                    SetYears(scene, m_years + step);
                    m_next = m_held + (m_next == 0.0f ? 0.4f : m_held > 1.8f ? 0.04f : 0.12f);
                }
            }
            m_flip += deltaTime;
            const float t = m_flip * 2.2f;
            Paper::Pose(scene, m_sheet, t < 1.0f ? float2(90.0f * t, -60.0f * t + 700.0f * t * t) : float2(4000, 0), t * 0.7f);
        } else {
            const int  count = static_cast<int>(Catalog::Get().maps.size());
            const auto move  = [&](Act way, int step) {
                if(controls.IsPressed(input, way) && m_cursor + step >= 0 && m_cursor + step < count) {
                    m_notebook.SetFocus(-1);
                    m_cursor += step;
                    m_sound->Play(scene, Se::Step);
                }
            };
            move(Act::Right, 1);
            move(Act::Left, -1);
            move(Act::Down, kColumns);
            move(Act::Up, -kColumns);
            Paper::Pose(scene, m_mark, PlaceOf(m_cursor) + float2(44, 22), -0.2f);
        }
        const bool focused = m_notebook.Focus() >= 0;    // 貼った物を選んでいれば、決める操作はそちらへ渡す
        m_notebook.Update(scene, deltaTime);

        const bool canceled = m_canceled || Controls::IsPausePressed(input) || controls.IsPressed(input, Act::Back);
        const bool decided  = !canceled && (m_done || (!focused && controls.IsPressed(input, Act::Decide)));
        if(!canceled && !decided)
            return false;
        const auto& maps = Catalog::Get().maps;
        if(decided && !m_choosingYears && m_cursor < static_cast<int>(maps.size()))
            m_map = maps[static_cast<std::size_t>(m_cursor)].id;
        m_notebook.Close(scene);
        m_sound->Play(scene, Se::Select);
        return decided;
    }

}    // namespace LostHeritage
