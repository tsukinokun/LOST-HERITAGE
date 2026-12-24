//----------------------------------------------------------------------------
//! @file   RouletteView.hpp
//! @brief  お金のルーレット
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Match.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! お金のルーレットです。
    class RouletteView {
    public:
        //! 動かした結果です。
        struct Signals {
            bool tick     = false;    // 針が札を弾いた
            bool settled  = false;    // 止まった
            bool finished = false;    // 見せ終わった
        };

        //! ルーレットを出して回し始めます。
        //! @param  [in] scene   シーン
        //! @param  [in] kind    種類
        //! @param  [in] spin    面の並び
        //! @param  [in] amounts 面ごとの金額（いちばん大きい面が当たり）
        //! @param  [in] labels  面ごとの文字（空なら金額を書く）
        void Open(Tsukino::ECS::Scene& scene, RouletteKind kind, const Spin& spin, const std::vector<i64>& amounts, const std::vector<std::string>& labels = {});

        //! 片づけます。
        //! @param  [in] scene シーン
        void Close(Tsukino::ECS::Scene& scene);

        //! 止めます。
        //! @return 止められたら true
        bool Stop();

        //! 回っている面が want になったら、ひとりでに止まるようにします。
        //! @param  [in] want コマ数
        void StopAt(i32 want) { m_want = want; }

        //! 動かします。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        //! @return 結果
        Signals Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 出ているかを返します。
        //! @return 出ていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return m_open; }

        //! 回っていて、止められるかを返します。
        //! @return 止められるなら true
        [[nodiscard]] bool IsSpinning() const noexcept { return m_open && m_stop < 0; }

        //! 回り始めてからの時間を返します。
        //! @return 時間（秒）
        [[nodiscard]] float Time() const noexcept { return m_time; }

        //! 押したコマ数を返します。
        //! @return 押したコマ数
        [[nodiscard]] i32 StopCount() const noexcept { return m_stop < 0 ? 0 : m_stop; }

        //! 止まったのが、いちばん良い面かを返します。
        //! @return いちばん良い面なら true
        [[nodiscard]] bool IsBest() const;

    private:
        using Entity = Tsukino::ECS::Entity;

        //! 舞う紙1枚です。
        struct Scrap {
            Entity entity{};
            float  x = 0.0f, y = 0.0f, vx = 0.0f, vy = 0.0f, turn = 0.0f;
        };

        std::vector<Entity> m_parts;           // 部品
        std::vector<Entity> m_labels;          // 面の金額
        std::vector<Scrap>  m_scraps;          // 舞う紙
        Entity              m_wheel{};         // 輪
        Entity              m_needle{};        // 針
        Entity              m_banner{};        // 題の紙
        Entity              m_note{};          // 止まった額の紙
        Spin                m_spin;            // 面の並び
        std::vector<i64>    m_amounts;         // 面ごとの金額
        std::vector<std::string> m_texts;      // 面ごとの文字（空なら金額）
        bool                m_open     = false;
        float               m_time     = 0.0f;    // 回り始めてからの時間
        float               m_position = 0.0f;    // 回ったコマ数
        float               m_from     = 0.0f;    // 押したときのコマ数
        i32                 m_stop     = -1;      // 押したコマ数（押していなければ -1）
        i32                 m_want     = -1;      // ひとりでに止まるコマ数（止まらないなら -1）
        float               m_stopTime = 0.0f;    // 押してからの時間
        float               m_rest     = -1.0f;   // 止まってからの時間（止まっていなければ負）
        float               m_flick    = 0.0f;    // 針の振れ
    };

}    // namespace LostHeritage
