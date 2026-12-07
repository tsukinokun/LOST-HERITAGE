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
