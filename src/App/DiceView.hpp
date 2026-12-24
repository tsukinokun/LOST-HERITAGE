//----------------------------------------------------------------------------
//! @file   DiceView.hpp
//! @brief  盤の上で転がるサイコロ
//! @detail 手の中で振り（Shake）、放り（Throw）、1個ずつ止めます（Stop）。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Spin.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <hlsl++.h>

#include <utility>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 盤の上で転がるサイコロです。
    class DiceView {
    public:
        //! サイコロを作ります。
        //! @param  [in] scene シーン
        void Create(Tsukino::ECS::Scene& scene);

        //! 手の中で振り始めます。
        //! @param  [in] count サイコロの数
        void Shake(std::size_t count);

        //! 放ります。止めるまで転がり続けます。
        //! @param  [in] spins サイコロの並び
        void Throw(const std::vector<Spin>& spins);

        //! 止めたときに出す目を決めます（はじめての旅で、学ぶ場面に合う目にする）。止めた後に少し長く滑って、その目で止まります。
        //! @param  [in] faces サイコロごとの目（1 から。空なら、止めた所の目）
        void Aim(std::vector<Tsukino::i32> faces) { m_aim = std::move(faces); }

        //! 出目の決まったサイコロを放ります。ひとりでに止まります。
        //! @param  [in] faces 出目の並び（1 から）
        void Show(const std::vector<Tsukino::i32>& faces);

        //! 転がっているサイコロを1個止めます。
        //! @return 止める物があれば true
        bool Stop();

        //! 振るのをやめて、しまいます。
        void Cancel();

        //! サイコロを動かします。
        //! @param  [in] scene     シーン
        //! @param  [in] floor     転がす場所
        //! @param  [in] deltaTime 経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, const hlslpp::float3& floor, float deltaTime);

        //! 手の中で振っているかを返します。
        //! @return 振っていれば true
        [[nodiscard]] bool IsShaking() const noexcept { return m_mode == Mode::Shaking; }

        //! 止められるサイコロが残っているかを返します。
        //! @return 残っていれば true
        [[nodiscard]] bool IsRolling() const;

        //! 放ってから、1個でも止めたかを返します。
        //! @return 止めていれば true
        [[nodiscard]] bool HasStopped() const;

        //! 振り始めてから、すべて止まるまでの間かを返します。
        //! @return その間なら true
        [[nodiscard]] bool IsBusy() const;

        //! 今の動きになってからの時間を返します。
        //! @return 時間（秒）
        [[nodiscard]] float Time() const noexcept { return m_time; }

        //! サイコロごとの、押したコマ数を返します。
        //! @return 押したコマ数の並び
        [[nodiscard]] std::vector<Tsukino::i32> Stops() const;

    private:
        static constexpr std::size_t kMax = 4;    // サイコロの数の上限

        enum class Mode { Hidden, Shaking, Rolling };

        //! サイコロ1個です。
        struct Die {
            Tsukino::ECS::Entity body{};         // 本体と目
            Tsukino::ECS::Entity pips{};
            Tsukino::ECS::Entity one{};
            Spin                 spin;           // 面の並び
            float                position = 0.0f;    // 転がったコマ数
            float                from     = 0.0f;    // 押したときのコマ数
            Tsukino::i32         stop     = -1;      // 押したコマ数（押していなければ -1）
            float                stopTime = 0.0f;    // 押してからの時間
        };

        //! 押したサイコロが止まりきったかを返します。
        //! @param  [in] die サイコロ
        //! @return 止まりきったら true
        [[nodiscard]] static bool IsSettled(const Die& die);

        std::vector<Die>          m_dice;            // サイコロ
        std::vector<Tsukino::i32> m_aim;             // 止めたときに出す目（空なら、止めた所の目）
        std::size_t      m_count = 0;                // 使っている数
        Mode             m_mode  = Mode::Hidden;     // 今の動き
        bool             m_auto  = false;            // ひとりでに止まるか
        float            m_time  = 0.0f;             // 今の動きになってからの時間
        float            m_rest  = 0.0f;             // すべて止まってからの時間
        hlslpp::float3   m_floor{0.0f, 0.0f, 0.0f};  // 転がす場所
    };

}    // namespace LostHeritage
