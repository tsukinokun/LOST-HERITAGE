//----------------------------------------------------------------------------
//! @file   Paper.cpp
//! @brief  手帳の絵と文字を置く道具の実装
//----------------------------------------------------------------------------
#include "App/Paper.hpp"

#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIMotionComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIRectComponent.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <cmath>

// 名前空間 : LostHeritage::Paper
namespace LostHeritage::Paper {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;

    //----------------------------------------------------------------------------
    //! 画像を置きます。
    //----------------------------------------------------------------------------
    Entity Picture(Scene& scene, const std::string& name, const float2& center, const float2& size, int order, Entity parent) {
        const Entity entity   = CreateUIPanel(scene, center, size, float4(1, 1, 1, 1), parent, order);
        auto&        registry = scene.GetRegistry();
        registry.GetComponent<SpriteComponent>(entity).textureHandle = LoadAsset(scene, "Assets/UI/" + name + ".png");
        registry.GetComponent<UIRectComponent>(entity).pivot         = float2(0.5f, 0.5f);
        registry.AddComponent<UIMotionComponent>(entity);
        return entity;
    }

    //----------------------------------------------------------------------------
    //! 文字を書きます。
    //----------------------------------------------------------------------------
    Entity Write(Scene&             scene,
                 const std::string& text,
                 const float2&      position,
                 const float4&      color,
                 float              scale,
                 int                order,
                 Entity             parent,
                 bool               title,
                 Align              align,
                 float              maxWidth) {
        const Entity entity  = CreateUIText(scene, text, position, color, parent, order, float2(0, 0), scale);
        auto&        font    = scene.GetRegistry().GetComponent<FontComponent>(entity);
        font.fontHandle      = LoadAsset(scene, title ? "Assets/Fonts/Title.dfont" : "Assets/Fonts/Hand.dfont");
        font.horizontalAlign = align == Align::Left ? HorizontalAlign::Left : align == Align::Center ? HorizontalAlign::Center : HorizontalAlign::Right;
        font.verticalAlign   = VerticalAlign::Middle;
        font.maxWidth        = maxWidth;
        scene.GetRegistry().AddComponent<UIMotionComponent>(entity);
        return entity;
    }

    //----------------------------------------------------------------------------
    //! 文字を書き換えます。
    //----------------------------------------------------------------------------
    void SetText(Scene& scene, Entity entity, const std::string& text) {
        scene.GetRegistry().GetComponent<FontComponent>(entity).text = text;
    }

    //----------------------------------------------------------------------------
    //! 文を折り返します。
    //----------------------------------------------------------------------------
    std::string Wrap(const std::string& text, int letters) {
        std::string out;
        int         count = 0;
        for(std::size_t at = 0; at < text.size();) {
            std::size_t next = at + 1;
            while(next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
            const std::string letter = text.substr(at, next - at);
            at                       = next;
            // 句読点や閉じ括弧は、行の頭に置かない
            const bool hanging = letter == "、" || letter == "。" || letter == "）" || letter == "」" || letter == "ー";
            if(letter == "　" || (count >= letters * 2 && !hanging)) {
                out += '\n';
                count = 0;
                if(letter == "　")
                    continue;
            }
            out += letter;
            count += letter.size() > 1 ? 2 : 1;
        }
        return out;
    }

    //----------------------------------------------------------------------------
    //! ずれ・傾き・大きさを変えます。
    //----------------------------------------------------------------------------
    void Pose(Scene& scene, Entity entity, const float2& offset, float rotation, float scale) {
        auto& motion    = scene.GetRegistry().GetComponent<UIMotionComponent>(entity);
        motion.offset   = offset;
        motion.rotation = rotation;
        motion.scale    = float2(scale, scale);
    }

    //----------------------------------------------------------------------------
    //! 揺れて止まる動きです。
    //----------------------------------------------------------------------------
    float Wobble(float time, float speed, float decay) {
        return std::sin(time * speed) * std::exp(-time * decay);
    }

}    // namespace LostHeritage::Paper
