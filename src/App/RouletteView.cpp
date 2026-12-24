//----------------------------------------------------------------------------
//! @file   RouletteView.cpp
//! @brief  お金のルーレットの実装
//----------------------------------------------------------------------------
#include "App/RouletteView.hpp"

#include "App/Paper.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIRectComponent.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;

    namespace {
        constexpr float kTurn    = 6.2831853f;
        constexpr float kRate    = 13.0f;     // 1秒に回るコマ数
        constexpr float kSize    = 430.0f;    // 輪の大きさ
        constexpr float kCenterX = 640.0f;    // 輪の位置
        constexpr float kCenterY = 336.0f;
        constexpr float kHold    = 1.2f;      // 止まってから見せておく時間
    }    // namespace

    //----------------------------------------------------------------------------
    //! ルーレットを出して回し始めます。
    //----------------------------------------------------------------------------
    void RouletteView::Open(Tsukino::ECS::Scene& scene, RouletteKind kind, const Spin& spin, const std::vector<i64>& amounts, const std::vector<std::string>& labels) {
        Close(scene);
        m_open     = true;
        m_spin     = spin;
        m_amounts  = amounts;
        m_texts    = labels;
        m_time     = 0.0f;
        m_position = 0.0f;
        m_stop     = -1;
        m_want     = -1;
        m_rest     = -1.0f;
        m_flick    = 0.0f;

        const char* picture = kind == RouletteKind::Income ? "WheelIncome" : kind == RouletteKind::Loss ? "WheelLoss" : kind == RouletteKind::Card ? "WheelCard" : kind == RouletteKind::Leap ? "WheelLeap" : "WheelTorch";
        m_wheel             = Paper::Picture(scene, picture, float2(kCenterX, kCenterY), float2(kSize, kSize), 40);
        m_parts.push_back(m_wheel);
        const i64 best = *std::max_element(amounts.begin(), amounts.end());
        for(std::size_t i = 0; i < amounts.size(); ++i) {
            // 面の真ん中に、外から中心へ向けて書く
            const float  angle = kTurn * static_cast<float>(i) / static_cast<float>(amounts.size());
            const float2 at(std::sin(angle) * kSize * 0.335f, -std::cos(angle) * kSize * 0.335f);
            const std::string text  = i < labels.size() ? labels[i] : amounts[i] == 0 ? "まぬがれた" : Money(amounts[i] < 0 ? -amounts[i] : amounts[i]);
            const Entity      label = Paper::Write(scene, text, at, amounts[i] == best ? kRed : kPen, 0.47f, 41, m_wheel, true, Paper::Align::Center, kSize * 0.22f);
            Paper::Pose(scene, label, float2(0, 0), angle + kTurn * 0.25f);
            m_parts.push_back(label);
            m_labels.push_back(label);
        }
        m_needle = Paper::Picture(scene, "Needle", float2(kCenterX, kCenterY - kSize * 0.5f - 6.0f), float2(46, 92), 43);
        m_parts.push_back(m_needle);
        scene.GetRegistry().GetComponent<UIRectComponent>(m_needle).pivot = float2(0.5f, 0.2f);
        m_banner = Paper::Picture(scene, kind == RouletteKind::Loss ? "Scrap2" : "Scrap0", float2(kCenterX - 150.0f, 92.0f), float2(310, 78), 44);
        m_parts.push_back(m_banner);
        const char* title = kind == RouletteKind::Income ? "旅の支援" : kind == RouletteKind::Loss ? "嵐にあった" : kind == RouletteKind::Card ? "カードを引く" : kind == RouletteKind::Leap ? "ぶっ飛び！" : "灯の援助金";
        m_parts.push_back(Paper::Write(scene, title, float2(4, -3), kind == RouletteKind::Loss ? kRed : kPen,
                                       0.9f, 45, m_banner, true, Paper::Align::Center));
        Update(scene, 0.0f);
    }

    //----------------------------------------------------------------------------
    //! 片づけます。
    //----------------------------------------------------------------------------
    void RouletteView::Close(Tsukino::ECS::Scene& scene) {
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        for(const Scrap& scrap : m_scraps) scene.DestroyEntity(scrap.entity);
        m_parts.clear();
        m_labels.clear();
        m_scraps.clear();
        m_open = false;
    }

    //----------------------------------------------------------------------------
    //! 止めます。
    //----------------------------------------------------------------------------
    bool RouletteView::Stop() {
        if(!IsSpinning() || m_time < 0.35f)
            return false;
        m_stop     = static_cast<i32>(m_position + 0.5f);
        m_from     = m_position;
        m_stopTime = 0.0f;
        return true;
    }

    //----------------------------------------------------------------------------
    //! 止まったのが、いちばん良い面かを返します。
    //----------------------------------------------------------------------------
    bool RouletteView::IsBest() const {
        return m_rest >= 0.0f && m_amounts[static_cast<std::size_t>(m_spin.Result(StopCount()))] == *std::max_element(m_amounts.begin(), m_amounts.end());
    }

    //----------------------------------------------------------------------------
    //! 動かします。
    //----------------------------------------------------------------------------
    RouletteView::Signals RouletteView::Update(Tsukino::ECS::Scene& scene, float deltaTime) {
        Signals signals;
        if(!m_open)
            return signals;
        m_time += deltaTime;
        const i32 before = static_cast<i32>(m_position + 0.5f);
        if(m_stop < 0) {
            // 回り始めは、ゆっくり勢いをつける
            m_position += deltaTime * kRate * std::min(1.0f, 0.3f + m_time * 1.6f);
            if(m_want >= 0 && m_time > 0.6f && static_cast<i32>(m_position + 0.5f) % m_spin.faces == m_want % m_spin.faces && Stop())
                m_want = -1;
        } else if(m_rest < 0.0f) {
            const float distance = static_cast<float>(m_stop + m_spin.slip) - m_from;
            const float seconds  = 2.0f * distance / kRate;
            m_stopTime += deltaTime;
            const float t = std::min(1.0f, m_stopTime / seconds);
            m_position    = m_from + distance * (1.0f - (1.0f - t) * (1.0f - t));
            if(t >= 1.0f) {
                m_rest          = 0.0f;
                signals.settled = true;
                auto& font      = scene.GetRegistry().GetComponent<FontComponent>(m_labels[static_cast<std::size_t>(m_spin.Result(m_stop))]);
                font.scale      = 0.64f;
                font.maxWidth   = 0.0f;
                // 斜めの字は読みにくいので、止まった額を紙に書いて見せる
                const std::size_t face   = static_cast<std::size_t>(m_spin.Result(m_stop));
                const i64         amount = m_amounts[face];
                const bool        card   = face < m_texts.size();
                m_note                   = Paper::Picture(scene, "Scrap0", float2(kCenterX, kCenterY + 36.0f), float2(380, 96), 47);
                m_parts.push_back(m_note);
                m_parts.push_back(Paper::Write(scene, card ? m_texts[face] : amount == 0 ? "まぬがれた" : (amount > 0 ? "+" : "") + Money(amount), float2(4, -3), !card && amount < 0 ? kRed : kPen, 1.2f, 48, m_note, true,
                                               Paper::Align::Center, 320.0f));
                if(IsBest()) {
                    // 当たりは紙吹雪
                    for(int i = 0; i < 34; ++i) {
                        Scrap       scrap;
                        const float a = static_cast<float>(i) * 2.399f;
                        scrap.x       = kCenterX;
                        scrap.y       = kCenterY - 120.0f;
                        scrap.vx      = std::cos(a) * (140.0f + static_cast<float>(i * 37 % 260));
                        scrap.vy      = -260.0f - static_cast<float>(i * 53 % 320);
                        scrap.turn    = a;
                        scrap.entity  = Paper::Picture(scene, i % 2 ? "Tape0" : "Tape1", float2(0, 0), float2(10.0f + static_cast<float>(i % 3) * 4.0f, 9), 46);
                        scene.GetRegistry().GetComponent<SpriteComponent>(scrap.entity).uvRect = float4(0.3f, 0.3f, 0.36f, 0.7f);
                        m_scraps.push_back(scrap);
                    }
                }
            }
        } else {
            m_rest += deltaTime;
            signals.finished = m_rest >= kHold;
        }
        if(static_cast<i32>(m_position + 0.5f) != before) {
            signals.tick = true;
            m_flick      = 1.0f;
        }
        m_flick *= std::exp(-deltaTime * 14.0f);

        // 下から滑りこみ、終わると下へ引っこむ
        const float enter = std::exp(-m_time * 7.0f);
        const float leave = m_rest > kHold - 0.25f ? std::pow((m_rest - kHold + 0.25f) / 0.25f, 2.0f) : 0.0f;
        const float2 slide(0.0f, 620.0f * (enter + std::min(leave, 1.0f)));
        const float  faces = static_cast<float>(m_spin.faces);
        const float  pulse = m_rest >= 0.0f ? Paper::Wobble(m_rest, 14.0f, 4.0f) * 0.05f : 0.0f;
        Paper::Pose(scene, m_wheel, slide, -kTurn * (static_cast<float>(m_spin.start) + m_position) / faces, 1.0f + pulse);
        Paper::Pose(scene, m_needle, slide, m_flick * 0.42f);
        Paper::Pose(scene, m_banner, slide * 0.0f + float2(-900.0f * (enter + std::min(leave, 1.0f)), 0.0f), -0.05f + std::sin(m_time * 2.0f) * 0.008f, 1.0f);
        if(m_rest >= 0.0f)
            Paper::Pose(scene, m_note, slide, -0.04f, 1.0f + 0.6f * std::exp(-m_rest * 16.0f));
        for(Scrap& scrap : m_scraps) {
            scrap.vy += 620.0f * deltaTime;
            scrap.vx *= std::exp(-deltaTime * 0.8f);
            scrap.x += (scrap.vx + std::sin(m_time * 6.0f + scrap.turn) * 50.0f) * deltaTime;
            scrap.y += std::min(scrap.vy, 170.0f) * deltaTime;
            Paper::Pose(scene, scrap.entity, float2(scrap.x, scrap.y), scrap.turn + m_time * 5.0f);
        }
        return signals;
    }

}    // namespace LostHeritage
