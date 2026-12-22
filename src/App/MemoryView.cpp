//----------------------------------------------------------------------------
//! @file   MemoryView.cpp
//! @brief  記憶の地で、立ち止まって聴く画面の実装
//----------------------------------------------------------------------------
#include "App/MemoryView.hpp"

#include "App/Controls.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using hlslpp::float2;
    using Paper::Align;
    using Tsukino::BuiltIn::ECS::FontComponent;
    using Tsukino::ECS::Scene;

    //----------------------------------------------------------------------------
    //! 開きます。
    //----------------------------------------------------------------------------
    void MemoryView::Open(Scene& scene, const HeritageData& heritage, const MemoryData& memory) {
        m_heritage = &heritage;
        m_memory   = &memory;
        m_telling  = false;
        m_listen   = false;
        m_time     = 0.0f;
        m_result.reset();
        m_lines.clear();
        m_notebook.Turn(scene, "Quiet");
        m_notebook.Write(scene, heritage.name, float2(0, -110), kPen, 1.2f, Align::Center, 900, true);
        m_notebook.Write(scene, heritage.place, float2(0, -56), kPencil, 0.6f, Align::Center, 900);
        m_notebook.Write(scene, "ここに、残された記憶がある。", float2(0, 20), kPen, 0.7f, Align::Center);
        m_notebook.Tape(scene, "聴く（" + Controls::Get().Name(Act::Decide) + "）", float2(-130, 120), 210, [this] { m_listen = true; });
        m_notebook.Tape(scene, "先へ進む（" + Controls::Get().Name(Act::Back) + "）", float2(130, 120), 210, [this] { m_result = false; });
    }

    //----------------------------------------------------------------------------
    //! 話を書きます。
    //----------------------------------------------------------------------------
    void MemoryView::Tell(Scene& scene) {
        m_telling = true;
        m_time    = 0.0f;
        m_notebook.Turn(scene);
        m_notebook.Write(scene, m_heritage->name, float2(0, -262), kPencil, 0.7f, Align::Center, 900, true);

        // 1文ずつ、読む速さに合わせて浮かばせる
        const std::string mark  = "。";
        float             start = 0.6f;
        float             y     = -206.0f;
        for(std::size_t at = 0; at < m_memory->text.size();) {
            const std::size_t found    = m_memory->text.find(mark, at);
            const std::size_t next     = found == std::string::npos ? m_memory->text.size() : found + mark.size();
            const std::string sentence = m_memory->text.substr(at, next - at);
            const std::string wrapped  = Paper::Wrap(sentence, 30);
            const float       height   = 36.0f * static_cast<float>(1 + std::count(wrapped.begin(), wrapped.end(), '\n'));
            m_lines.push_back({m_notebook.Write(scene, wrapped, float2(-340, y + height * 0.5f), kPen, 0.68f, Align::Left, 760), start});
            at = next;
            y += height + 14.0f;
            start += 1.0f + static_cast<float>(sentence.size()) * 0.022f;
        }
        m_lines.push_back({m_notebook.Write(scene, m_memory->question, float2(0, 180), kPen, 0.72f, Align::Center, 1000, true), start + 0.8f});
        m_lines.push_back({m_notebook.Write(scene, "出典：" + m_memory->source, float2(0, 226), kPencil, 0.42f, Align::Center, 900), start + 1.4f});
        m_end = start + 2.6f;
        m_notebook.Tape(scene, "手帳に残して、先へ進む（" + Controls::Get().Name(Act::Decide) + "）", float2(0, 278), 360, [this] { m_result = true; });
    }

    //----------------------------------------------------------------------------
    //! 動かし、操作を受け取ります。
    //----------------------------------------------------------------------------
    std::optional<bool> MemoryView::Update(Scene& scene, float deltaTime) {
        constexpr float kPause = 0.7f;    // 止まる操作の続きで、うっかり選ばないようにする時間
        const auto&     input  = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        m_time += std::min(deltaTime, 1.0f / 30.0f);
        for(const Line& line : m_lines)
            scene.GetRegistry().GetComponent<FontComponent>(line.entity).color.w = std::clamp((m_time - line.start) / 1.2f, 0.0f, 1.0f);
        m_notebook.Update(scene, deltaTime);
        if(m_time > kPause && Controls::Get().IsPressed(input, Act::Decide)) {
            if(!m_telling)
                m_listen = true;
            else if(m_time < m_end)
                m_time = m_end;    // 読むのが速い人には、すべて見せる
            else
                m_result = true;
        }
        if(m_time > kPause && !m_telling && (Controls::IsPausePressed(input) || Controls::Get().IsPressed(input, Act::Back)))
            m_result = false;
        if(m_result) {
            m_lines.clear();
            m_notebook.Close(scene);
        } else if(m_listen && !m_telling) {
            Tell(scene);
        }
        return m_result;
    }

}    // namespace LostHeritage
