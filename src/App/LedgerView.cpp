//----------------------------------------------------------------------------
//! @file   LedgerView.cpp
//! @brief  手帳の見開きに書く成績表の実装
//----------------------------------------------------------------------------
#include "App/LedgerView.hpp"

#include "App/Paper.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/Core/Math/Easing.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;
    using Tsukino::Core::Math::Easing::Damp;
    using Tsukino::ECS::Scene;

    //----------------------------------------------------------------------------
    //! 見開きを開きます。
    //----------------------------------------------------------------------------
    void LedgerView::Open(Scene& scene, const std::string& title, const std::string& note, float world, const std::vector<Entry>& entries) {
        Close(scene);
        m_time = 0.0f;
        m_book = Paper::Picture(scene, "Spread", float2(640, 318), float2(980, 560), 50);
        m_parts.push_back(m_book);
        auto& registry = scene.GetRegistry();
        // 左のページに題と器、右のページに行を書く
        m_parts.push_back(Paper::Write(scene, title, float2(-240, -180), kPen, 1.25f, 52, m_book, true, Paper::Align::Center, 380.0f));
        m_parts.push_back(Paper::Write(scene, note, float2(-240, -132), kPencil, 0.55f, 52, m_book, false, Paper::Align::Center, 380.0f));
        const Entity bowl = Paper::Picture(scene, "Bowl", float2(-240, 34), float2(270, 270), 51, m_book);
        m_parts.push_back(bowl);
        const int   stage = std::clamp(static_cast<int>(std::ceil(world * 9.0f - 0.02f)), 0, 9);
        const float left = 0.2f * static_cast<float>(stage % 5), upper = 0.5f * static_cast<float>(stage / 5);
        registry.GetComponent<SpriteComponent>(bowl).uvRect = float4(left, upper, left + 0.2f, upper + 0.5f);
        m_parts.push_back(Paper::Write(scene, "世界の修復　" + std::to_string(static_cast<int>(world * 100.0f + 0.5f)) + "%", float2(-240, 190), kPen, 0.62f, 52, m_book, false, Paper::Align::Center));
        for(std::size_t i = 0; i < entries.size(); ++i) {
            const float y = -190.0f + 112.0f * static_cast<float>(i);
            m_parts.push_back(Paper::Write(scene, entries[i].name, float2(52, y), kPen, 0.72f, 52, m_book, true, Paper::Align::Left, 240.0f));
            Row row;
            row.text = Paper::Write(scene, "", float2(52, y + 32), kPencil, 0.52f, 52, m_book, false, Paper::Align::Left, 310.0f);
            row.bar  = Paper::Picture(scene, "Stroke", float2(242, y + 62), float2(390, 22), 52, m_book);
            auto& bar      = registry.GetComponent<SpriteComponent>(row.bar);
            bar.tintColor  = entries[i].color;
            bar.fillMode   = SpriteFillMode::Horizontal;
            bar.fillAmount = 0.0f;
            row.stamp      = Paper::Picture(scene, "Postmark", float2(404, y + 14), float2(84, 84), 53, m_book);
            row.mark       = Paper::Write(scene, entries[i].stamp, float2(404, y + 13), kRed, 0.62f, 54, m_book, true, Paper::Align::Center, 50.0f);
            registry.GetComponent<SpriteComponent>(row.stamp).tintColor = kRed;
            for(const Entity entity : {row.text, row.bar, row.stamp, row.mark}) m_parts.push_back(entity);
            m_rows.push_back(row);
        }
        Update(scene, false, 0.0f);
    }

    //----------------------------------------------------------------------------
    //! 閉じます。
    //----------------------------------------------------------------------------
    void LedgerView::Close(Scene& scene) {
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        m_parts.clear();
        m_rows.clear();
    }

    //----------------------------------------------------------------------------
    //! 行を書き換えます。
    //----------------------------------------------------------------------------
    void LedgerView::SetRow(Scene& scene, std::size_t row, const std::string& text, float ratio, bool done, bool stamp) {
        if(row >= m_rows.size())
            return;
        Paper::SetText(scene, m_rows[row].text, text);
        m_rows[row].target = std::clamp(ratio, 0.0f, 1.0f);
        if(done && stamp)
            m_rows[row].pressed = 0.0f;
        else if(!done)
            m_rows[row].shown = m_rows[row].target;
    }

    //----------------------------------------------------------------------------
    //! 行に判子を押します。
    //----------------------------------------------------------------------------
    void LedgerView::Stamp(std::size_t row) {
        if(row < m_rows.size() && m_rows[row].pressed < 0.0f)
            m_rows[row].pressed = 0.0f;
    }

    //----------------------------------------------------------------------------
    //! 動かします。
    //----------------------------------------------------------------------------
    void LedgerView::Update(Scene& scene, bool hidden, float deltaTime) {
        if(m_parts.empty())
            return;
        m_time += deltaTime;
        m_aside           = Damp(m_aside, hidden ? 1.0f : 0.0f, 9.0f, deltaTime);
        const float enter = std::exp(-m_time * 6.0f);
        float       shake = 0.0f;
        for(Row& row : m_rows) {
            row.shown = Damp(row.shown, row.target, 3.0f, deltaTime);
            scene.GetRegistry().GetComponent<SpriteComponent>(row.bar).fillAmount = row.shown;
            if(row.pressed >= 0.0f)
                row.pressed += deltaTime;
            // 棒が伸びてから、判子が落ちてくる
            const float  t     = row.pressed - 0.35f;
            const float  press = std::clamp(t / 0.12f, 0.0f, 1.0f);
            const float2 away(t >= 0.0f ? 0.0f : 4000.0f, 0.0f);
            Paper::Pose(scene, row.stamp, away, -0.22f, 2.2f - 1.2f * press);
            Paper::Pose(scene, row.mark, away, -0.1f, 2.2f - 1.2f * press);
            if(t > 0.12f)
                shake += Paper::Wobble(t - 0.12f, 40.0f, 12.0f);
        }
        Paper::Pose(scene, m_book, float2(-1300.0f * m_aside, 760.0f * enter + shake * 5.0f), -0.01f - 0.12f * enter);
    }

}    // namespace LostHeritage
