//----------------------------------------------------------------------------
//! @file   Hud.cpp
//! @brief  盤面の上に広げた、旅の手帳の実装
//----------------------------------------------------------------------------
#include "App/Hud.hpp"

#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/TransformComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIMotionComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIRectComponent.hpp>
#include <Tsukino/Core/Math/Easing.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;
    using Tsukino::Core::Math::Easing::Damp;
    using Tsukino::ECS::Scene;

    namespace {
        constexpr float kScrapTilt[4] = {-0.030f, 0.018f, -0.012f, 0.034f};    // 紙片の傾き
        constexpr float kScrapX[4]    = {140.0f, 127.0f, 146.0f, 133.0f};      // 紙片の横の位置
        constexpr float kScrapY[4]    = {240.0f, 306.0f, 377.0f, 441.0f};      // 紙片の縦の位置
        constexpr float kSheetSeconds = 1.1f;                                  // 暦の紙が落ちきるまでの時間
        constexpr int   kBowlStages   = 9;                                     // 器の欠片の数
        constexpr float kWriteSpeed   = 70.0f;                                 // 1秒に書く文字数

        //! UTF-8 の文の、先頭から count 文字までのバイト数を返します。
        std::size_t BytesOf(const std::string& text, std::size_t count) {
            std::size_t at = 0;
            while(at < text.size() && count > 0) {
                ++at;
                while(at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) ++at;
                --count;
            }
            return at;
        }

        //! 揺れて止まる動きです。0 から始まり、しだいに収まります。
        float Wobble(float time, float speed, float decay) {
            return std::sin(time * speed) * std::exp(-time * decay);
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 手帳を広げます。
    //----------------------------------------------------------------------------
    void Hud::Create(Scene& scene, Tsukino::u32 players) {
        // 伝言の紙。下の端は画面の外にある
        m_page      = Picture(scene, "Page", float2(512, 681), float2(830, 150), 0, entt::null);
        m_message   = Write(scene, float2(-362, -26), kPen, 0.8f, 2, m_page, false, 0);
        m_guide     = Write(scene, float2(-360, 12), kPencil, 0.48f, 2, m_page, false, 0);
        m_torchTape = Picture(scene, "Tape0", float2(724, 606), float2(330, 30), 3, entt::null);
        m_torchText = Write(scene, float2(0, 0), kPen, 0.54f, 4, m_torchTape, false, 1);
        auto& registry = scene.GetRegistry();
        registry.GetComponent<FontComponent>(m_message).maxWidth   = 730.0f;
        registry.GetComponent<FontComponent>(m_guide).maxWidth     = 730.0f;
        registry.GetComponent<FontComponent>(m_torchText).maxWidth = 300.0f;

        // 荷札。紐は伝言の紙の下へもぐる
        m_string  = Picture(scene, "String", float2(985, 668), float2(22, 154), -1, entt::null);
        m_tag     = Picture(scene, "Tag", float2(1010, 636), float2(280, 95), 5, entt::null);
        m_tagText = Write(scene, float2(128, -14), kPen, 0.75f, 6, m_tag, false, 1);
        m_tagKey  = Write(scene, float2(128, 16), kRed, 0.45f, 6, m_tag, true, 1);
        registry.GetComponent<UIRectComponent>(m_tag).pivot    = float2(0.125f, 0.5f);    // 穴
        registry.GetComponent<UIRectComponent>(m_string).pivot = float2(0.5f, 0.0f);
        registry.AddComponent<PointerTargetComponent>(m_tag);

        // 暦
        m_calendar  = Picture(scene, "Calendar", float2(92, 98), float2(150, 175), 3, entt::null);
        m_yearText  = Write(scene, float2(-2, -34), kRed, 0.5f, 4, m_calendar, true, 1);
        m_monthText = Write(scene, float2(-2, 12), kPen, 1.75f, 4, m_calendar, true, 1);
        m_totalText = Write(scene, float2(-2, 54), kPencil, 0.42f, 4, m_calendar, false, 1);
        m_sheet     = Picture(scene, "CalendarSheet", float2(92, 98), float2(150, 175), 6, entt::null);
        m_sheetText = Write(scene, float2(-2, 12), kPen, 1.75f, 7, m_sheet, true, 1);

        // 器
        m_bowl     = Picture(scene, "Bowl", float2(248, 84), float2(146, 146), 2, entt::null);
        m_bowlTape = Picture(scene, "Tape1", float2(254, 168), float2(156, 28), 3, entt::null);
        m_bowlText = Write(scene, float2(0, 0), kPen, 0.45f, 4, m_bowlTape, false, 1);
        registry.GetComponent<SpriteComponent>(m_bowl).uvRect = float4(0.0f, 0.0f, 0.2f, 0.5f);

        // 判子
        m_stampPaper = Picture(scene, "CalendarSheet", float2(640, 96), float2(132, 148), 3, entt::null);
        m_stamp      = Picture(scene, "Postmark", float2(-2, 6), float2(112, 112), 4, m_stampPaper);
        m_stampText  = Write(scene, float2(-2, 4), kRed, 1.5f, 5, m_stampPaper, true, 1);
        registry.GetComponent<SpriteComponent>(m_stamp).tintColor = kRed;

        for(Tsukino::u32 i = 0; i < players; ++i) {
            Scrap     scrap;
            const int order = 10 + static_cast<int>(i) * 4;
            scrap.paper     = Picture(scene, "Scrap" + std::to_string(i % 4), float2(kScrapX[i % 4], kScrapY[i % 4]), float2(310, 78), order - 10, entt::null);
            scrap.thumb     = Picture(scene, "Thumb", float2(-82, -3), float2(40, 40), order - 9, scrap.paper);
            scrap.underline = Picture(scene, "Underline", float2(16, -2), float2(160, 12), order - 9, scrap.paper);
            scrap.name      = Write(scene, float2(-58, -18), kPen, 0.5f, order - 8, scrap.paper, false, 0);
            scrap.cash      = Write(scene, float2(-58, 11), kPen, 0.58f, order - 8, scrap.paper, true, 0);
            scrap.detail    = Write(scene, float2(128, 13), kPencil, 0.42f, order - 8, scrap.paper, false, 2);
            scrap.mark      = Write(scene, float2(132, -18), kRed, 0.42f, order - 8, scrap.paper, false, 2);
            registry.GetComponent<SpriteComponent>(scrap.thumb).uvRect = float4(0.25f * static_cast<float>(i % 4), 0.0f, 0.25f * static_cast<float>(i % 4 + 1), 1.0f);
            auto& line     = registry.GetComponent<SpriteComponent>(scrap.underline);
            line.tintColor = kPen;
            line.fillMode  = SpriteFillMode::Horizontal;
            m_scraps.push_back(scrap);
        }
        Update(scene, 0.0f, 0.0f);
    }

    //----------------------------------------------------------------------------
    //! 紙や札を動かします。
    //----------------------------------------------------------------------------
    void Hud::Update(Scene& scene, float overview, float deltaTime) {
        auto& registry = scene.GetRegistry();
        m_time += deltaTime;
        const float2 away(-460.0f * overview, 0.0f);

        // 手番の紙だけが滑り出て、下線が走る
        const int frame = static_cast<int>(m_time * 4.0f) % 3;
        for(Tsukino::u32 i = 0; i < m_scraps.size(); ++i) {
            Scrap& scrap = m_scraps[i];
            scrap.out    = Damp(scrap.out, i == m_current ? 1.0f : 0.0f, i == m_current ? 7.0f : 10.0f, deltaTime);
            Pose(scene, scrap.paper, away + float2(38.0f * scrap.out, -2.0f * scrap.out), kScrapTilt[i % 4] * (1.0f - 0.6f * scrap.out), 1.0f + 0.07f * scrap.out);
            auto& line      = registry.GetComponent<SpriteComponent>(scrap.underline);
            line.uvRect     = float4(0.0f, static_cast<float>(frame) / 3.0f, 1.0f, static_cast<float>(frame + 1) / 3.0f);
            line.fillAmount = std::clamp(scrap.out * 1.6f - 0.6f, 0.0f, 1.0f);
        }

        // 文は、書かれていくように出す
        m_written += deltaTime * kWriteSpeed;
        SetText(scene, m_message, m_words.substr(0, BytesOf(m_words, static_cast<std::size_t>(m_written))));
        Pose(scene, m_page, float2(0, 0), -0.006f, 1.0f);
        Pose(scene, m_torchTape, float2(0, registry.GetComponent<FontComponent>(m_torchText).text.empty() ? 200.0f : 0.0f), 0.022f, 1.0f);

        // 暦
        Pose(scene, m_calendar, away, -0.05f + std::sin(m_time * 0.9f) * 0.006f, 1.0f);
        float2 fall(-3000.0f, 0.0f);
        float  turn = 0.0f;
        if(m_sheetTime >= 0.0f) {
            m_sheetTime += deltaTime;
            const float t = m_sheetTime / kSheetSeconds;
            fall          = float2(150.0f * t + 24.0f * std::sin(t * 9.0f), 620.0f * t * t) + away;
            turn          = -0.05f + t * 1.5f + 0.25f * std::sin(t * 9.0f);
            if(t >= 1.0f)
                m_sheetTime = -1.0f;
        }
        Pose(scene, m_sheet, fall, turn, 1.0f);

        // 器は、欠片が継がれるたびに震える
        m_bowlTime += deltaTime;
        Pose(scene, m_bowl, away, Wobble(m_bowlTime, 17.0f, 3.2f) * 0.12f, 1.0f + Wobble(m_bowlTime, 9.0f, 5.0f) * 0.2f);
        Pose(scene, m_bowlTape, away, -0.035f, 1.0f);

        // 判子は、上から落ちて紙をたわませる
        m_stampTime += deltaTime;
        const float press = std::min(1.0f, m_stampTime / 0.12f);
        Pose(scene, m_stampPaper, float2(0, m_stampOn ? 0.0f : -320.0f), 0.04f + (press >= 1.0f ? Wobble(m_stampTime - 0.12f, 24.0f, 9.0f) * 0.05f : 0.0f), 1.0f);
        Pose(scene, m_stamp, float2(0, 0), -0.22f, 2.0f - press);
        Pose(scene, m_stampText, float2(0, 0), -0.06f, 2.0f - press);

        // 荷札は、穴を軸に揺れる。触ると起き上がる
        const bool hovered = registry.GetComponent<PointerTargetComponent>(m_tag).hovered;
        if(hovered && m_tagHover < 0.2f) {
            m_tagTime  = 0.0f;
            m_tagSwing = 0.09f;
        }
        m_tagTime += deltaTime;
        m_tagHover = Damp(m_tagHover, hovered ? 1.0f : 0.0f, 12.0f, deltaTime);
        m_tagOut   = Damp(m_tagOut, m_tagOn ? 1.0f : 0.0f, 9.0f, deltaTime);
        const float2 slide(340.0f * (1.0f - m_tagOut), 70.0f * (1.0f - m_tagOut));
        const float  swing = 0.035f + Wobble(m_tagTime, 13.0f, 2.6f) * m_tagSwing + std::sin(m_time * 1.7f) * 0.012f - 0.06f * m_tagHover;
        Pose(scene, m_tag, slide, swing, 1.0f + 0.05f * m_tagHover);
        Pose(scene, m_string, slide + float2(25, -32), 1.15f + swing * 0.5f, 1.0f);
    }

    //----------------------------------------------------------------------------
    //! 暦を書き換えます。
    //----------------------------------------------------------------------------
    void Hud::SetCalendar(Scene& scene, int year, int month, int totalYears) {
        if(m_month != 0 && m_month != month) {
            SetText(scene, m_sheetText, std::to_string(m_month) + "月");
            m_sheetTime = 0.0f;
        }
        m_month = month;
        SetText(scene, m_yearText, std::to_string(year) + " 年目");
        SetText(scene, m_monthText, std::to_string(month) + "月");
        SetText(scene, m_totalText, std::to_string(totalYears) + "年の旅");
    }

    //----------------------------------------------------------------------------
    //! プレイヤーの紙片を書き換えます。
    //----------------------------------------------------------------------------
    void Hud::SetPlayer(Scene& scene, Tsukino::u32 player, const PlayerNote& note) {
        const Scrap& scrap = m_scraps[player];
        SetText(scene, scrap.name, note.name);
        SetText(scene, scrap.cash, note.cash);
        SetText(scene, scrap.detail, note.detail);
        SetText(scene, scrap.mark, note.mark);
        scene.GetRegistry().GetComponent<SpriteComponent>(scrap.thumb).tintColor = note.color;
    }

    //----------------------------------------------------------------------------
    //! 起きたことを書きます。
    //----------------------------------------------------------------------------
    void Hud::Say(const std::string& text) {
        if(text == m_words)
            return;
        m_words   = text;
        m_written = 0.0f;
    }

    //----------------------------------------------------------------------------
    //! 操作の案内を書きます。
    //----------------------------------------------------------------------------
    void Hud::SetGuide(Scene& scene, const std::string& text) {
        SetText(scene, m_guide, text);
    }

    //----------------------------------------------------------------------------
    //! 灯の行き先を書きます。
    //----------------------------------------------------------------------------
    void Hud::SetTorch(Scene& scene, const std::string& text) {
        SetText(scene, m_torchText, text);
    }

    //----------------------------------------------------------------------------
    //! 判子の数を変えます。
    //----------------------------------------------------------------------------
    void Hud::SetStamp(Scene& scene, const std::string& text) {
        if(!text.empty() && scene.GetRegistry().GetComponent<FontComponent>(m_stampText).text != text) {
            SetText(scene, m_stampText, text);
            m_stampTime = 0.0f;
        }
        m_stampOn = !text.empty();
    }

    //----------------------------------------------------------------------------
    //! 荷札の文を変えます。
    //----------------------------------------------------------------------------
    void Hud::SetTag(Scene& scene, const std::string& text, const std::string& key) {
        const bool on = !text.empty();
        if(on) {
            SetText(scene, m_tagText, text);
            SetText(scene, m_tagKey, key);
        }
        if(on && !m_tagOn) {
            m_tagTime  = 0.0f;
            m_tagSwing = 0.22f;
        }
        m_tagOn = on;
    }

    //----------------------------------------------------------------------------
    //! 荷札が押されたかを返します。
    //----------------------------------------------------------------------------
    bool Hud::IsTagClicked(Scene& scene) const {
        return m_tagOn && scene.GetRegistry().GetComponent<PointerTargetComponent>(m_tag).clicked;
    }

    //----------------------------------------------------------------------------
    //! 世界の修復度を変えます。
    //----------------------------------------------------------------------------
    void Hud::SetWorld(Scene& scene, float ratio) {
        SetText(scene, m_bowlText, "世界の修復　" + std::to_string(static_cast<int>(ratio * 100.0f + 0.5f)) + "%");
        const int stage = std::clamp(static_cast<int>(std::ceil(ratio * kBowlStages - 0.02f)), 0, kBowlStages);
        if(stage == m_stage)
            return;
        if(stage > m_stage)
            m_bowlTime = 0.0f;
        m_stage           = stage;
        const float left  = 0.2f * static_cast<float>(stage % 5);
        const float upper = 0.5f * static_cast<float>(stage / 5);
        scene.GetRegistry().GetComponent<SpriteComponent>(m_bowl).uvRect = float4(left, upper, left + 0.2f, upper + 0.5f);
    }

    //----------------------------------------------------------------------------
    //! 画像を置きます。
    //----------------------------------------------------------------------------
    Hud::Entity Hud::Picture(Scene& scene, const std::string& name, const float2& center, const float2& size, int order, Entity parent) {
        const Entity entity   = CreateUIPanel(scene, center, size, float4(1, 1, 1, 1), parent, order);
        auto&        registry = scene.GetRegistry();
        auto&        sprite   = registry.GetComponent<SpriteComponent>(entity);
        sprite.textureHandle  = LoadAsset(scene, "Assets/UI/" + name + ".png");
        registry.GetComponent<UIRectComponent>(entity).pivot = float2(0.5f, 0.5f);
        registry.AddComponent<UIMotionComponent>(entity);
        return entity;
    }

    //----------------------------------------------------------------------------
    //! 文字を書きます。
    //----------------------------------------------------------------------------
    Hud::Entity Hud::Write(Scene& scene, const float2& position, const float4& color, float scale, int order, Entity parent, bool title, int align) {
        const Entity entity  = CreateUIText(scene, "", position, color, parent, order, float2(0, 0), scale);
        auto&        font    = scene.GetRegistry().GetComponent<FontComponent>(entity);
        font.fontHandle      = LoadAsset(scene, title ? "Assets/Fonts/Title.dfont" : "Assets/Fonts/Hand.dfont");
        font.horizontalAlign = static_cast<HorizontalAlign>(align);
        font.verticalAlign   = VerticalAlign::Middle;
        scene.GetRegistry().AddComponent<UIMotionComponent>(entity);
        return entity;
    }

    //----------------------------------------------------------------------------
    //! 文字を書き換えます。
    //----------------------------------------------------------------------------
    void Hud::SetText(Scene& scene, Entity entity, const std::string& text) {
        scene.GetRegistry().GetComponent<FontComponent>(entity).text = text;
    }

    //----------------------------------------------------------------------------
    //! ずれ・傾き・大きさを変えます。
    //----------------------------------------------------------------------------
    void Hud::Pose(Scene& scene, Entity entity, const float2& offset, float rotation, float scale) {
        auto& motion    = scene.GetRegistry().GetComponent<UIMotionComponent>(entity);
        motion.offset   = offset;
        motion.rotation = rotation;
        motion.scale    = float2(scale, scale);
    }

}    // namespace LostHeritage
