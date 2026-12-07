//----------------------------------------------------------------------------
//! @file   Paper.hpp
//! @brief  手帳の絵と文字を置く道具
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <hlsl++.h>

#include <string>

// 名前空間 : LostHeritage::Paper
namespace LostHeritage::Paper {
    using Tsukino::ECS::Entity;
    using Tsukino::ECS::Scene;

    //! 文字の揃えです。
    enum class Align { Left, Center, Right };

    //! 画像を置きます。
    //! @param  [in] scene  シーン
    //! @param  [in] name   画像の名前（Assets/UI の中。拡張子は書かない）
    //! @param  [in] center 中心の位置（親がいれば、親の中心から）
    //! @param  [in] size   大きさ
    //! @param  [in] order  重なりの順
    //! @param  [in] parent 親
    //! @return エンティティ
    Entity Picture(Scene& scene, const std::string& name, const hlslpp::float2& center, const hlslpp::float2& size, int order, Entity parent = entt::null);

    //! 文字を書きます。上下は真ん中に揃えます。
    //! @param  [in] scene    シーン
    //! @param  [in] text     文
    //! @param  [in] position 位置（親がいれば、親の中心から）
    //! @param  [in] color    色（linear）
    //! @param  [in] scale    大きさ
    //! @param  [in] order    重なりの順
    //! @param  [in] parent   親
    //! @param  [in] title    明朝で書くか（false なら手書き）
    //! @param  [in] align    揃え
    //! @param  [in] maxWidth 収める幅（0 なら制限なし）
    //! @return エンティティ
    Entity Write(Scene&                scene,
                 const std::string&    text,
                 const hlslpp::float2& position,
                 const hlslpp::float4& color,
                 float                 scale,
                 int                   order,
                 Entity                parent,
                 bool                  title    = false,
                 Align                 align    = Align::Left,
                 float                 maxWidth = 0.0f);

    //! 文字を書き換えます。
    //! @param  [in] scene  シーン
    //! @param  [in] entity 文字のエンティティ
    //! @param  [in] text   文
    void SetText(Scene& scene, Entity entity, const std::string& text);

    //! 文を全角 letters 文字ごとに折り返します。全角の空白でも折り返します。
    //! @param  [in] text    文
    //! @param  [in] letters 1行の文字数（全角）
    //! @return 折り返した文
    [[nodiscard]] std::string Wrap(const std::string& text, int letters);

    //! ずれ・傾き・大きさを変えます。
    //! @param  [in] scene    シーン
    //! @param  [in] entity   エンティティ
    //! @param  [in] offset   ずれ
    //! @param  [in] rotation 傾き（ラジアン。時計回りが正）
    //! @param  [in] scale    大きさの倍率
    void Pose(Scene& scene, Entity entity, const hlslpp::float2& offset, float rotation, float scale = 1.0f);

    //! 揺れて止まる動きです。0 から始まり、しだいに収まります。
    //! @param  [in] time  始まってからの時間
    //! @param  [in] speed 揺れる速さ
    //! @param  [in] decay 収まる速さ
    //! @return 揺れ（-1〜1）
    [[nodiscard]] float Wobble(float time, float speed, float decay);

}    // namespace LostHeritage::Paper
