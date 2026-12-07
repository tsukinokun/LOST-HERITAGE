//----------------------------------------------------------------------------
//! @file   Style.hpp
//! @brief  画面の色と、文字の書き方
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/Math/Color.hpp>
#include <Tsukino/Core/typedef.hpp>

#include <hlsl++.h>

#include <string>

// 名前空間 : LostHeritage
namespace LostHeritage {

    inline const hlslpp::float4 kGold  = Tsukino::Core::Math::Color::FromSrgb8(226, 182, 92);         // 金は「灯と修復」だけに使う
    inline const hlslpp::float4 kInk   = Tsukino::Core::Math::Color::FromSrgb8(24, 24, 28, 0.82f);    // パネル
    inline const hlslpp::float4 kPaper = Tsukino::Core::Math::Color::FromSrgb8(226, 220, 206);        // 文字
    inline const hlslpp::float4 kDim   = Tsukino::Core::Math::Color::FromSrgb8(150, 146, 136);        // 目立たせない文字

    // 紙の上に書く色
    inline const hlslpp::float4 kPen    = Tsukino::Core::Math::Color::FromSrgb8(52, 38, 30);       // ペン
    inline const hlslpp::float4 kPencil = Tsukino::Core::Math::Color::FromSrgb8(84, 66, 50);      // 鉛筆
    inline const hlslpp::float4 kRed    = Tsukino::Core::Math::Color::FromSrgb8(150, 48, 38);      // 朱

    //! 金額を読みやすい文字にします。
    //! @param  [in] value 金額（万）
    //! @return 文字（例 "1億2000万"）
    [[nodiscard]] inline std::string Money(Tsukino::i64 value) {
        const std::string  sign = value < 0 ? "-" : "";
        const Tsukino::i64 size = value < 0 ? -value : value;
        if(size < 10000)
            return sign + std::to_string(size) + "万";
        const std::string rest = size % 10000 == 0 ? "" : std::to_string(size % 10000) + "万";
        return sign + std::to_string(size / 10000) + "億" + rest;
    }

}    // namespace LostHeritage
