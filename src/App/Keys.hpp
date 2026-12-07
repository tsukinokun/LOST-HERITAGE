//----------------------------------------------------------------------------
//! @file   Keys.hpp
//! @brief  いくつかのキーを、同じ操作として読む関数
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/Input/InputSystem.hpp>

// 名前空間 : LostHeritage::Keys
namespace LostHeritage::Keys {

    //! 向きです。
    enum class Way { Up, Down, Left, Right };

    //! 向きに当たるキーの組です。
    struct Pair {
        Tsukino::Input::KeyCode arrow;     // 矢印キー
        Tsukino::Input::KeyCode letter;    // WASD
    };

    //! 向きに当たるキーを返します。
    //! @param  [in] way 向き
    //! @return キーの組
    [[nodiscard]] constexpr Pair Of(Way way) noexcept {
        using Tsukino::Input::KeyCode;
        switch(way) {
            case Way::Up: return {KeyCode::Up, KeyCode::W};
            case Way::Down: return {KeyCode::Down, KeyCode::S};
            case Way::Left: return {KeyCode::Left, KeyCode::A};
            default: return {KeyCode::Right, KeyCode::D};
        }
    }

    //! 押された瞬間かを返します。
    //! @param  [in] input 入力
    //! @param  [in] way   向き
    //! @return 押された瞬間なら true
    [[nodiscard]] inline bool IsPressed(const Tsukino::Input::InputSystem& input, Way way) {
        return input.IsKeyPressed(Of(way).arrow) || input.IsKeyPressed(Of(way).letter);
    }

    //! 戻る操作（Backspace か右クリック）が押された瞬間かを返します。
    //! @param  [in] input 入力
    //! @return 押された瞬間なら true
    [[nodiscard]] inline bool IsBackPressed(const Tsukino::Input::InputSystem& input) {
        return input.IsKeyPressed(Tsukino::Input::KeyCode::Backspace) || input.IsKeyPressed(Tsukino::Input::KeyCode::RButton);
    }

    //! 押されているかを返します。
    //! @param  [in] input 入力
    //! @param  [in] way   向き
    //! @return 押されていれば true
    [[nodiscard]] inline bool IsDown(const Tsukino::Input::InputSystem& input, Way way) {
        return input.IsKeyDown(Of(way).arrow) || input.IsKeyDown(Of(way).letter);
    }

}    // namespace LostHeritage::Keys
