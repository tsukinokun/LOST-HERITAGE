//----------------------------------------------------------------------------
//! @file   PageTurn.hpp
//! @brief  ページをめくる、場面の切り替え
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! ページをめくる、場面の切り替えです。
    class PageTurn {
    public:
        //! 画面を覆った紙を、めくり始めます。場面の初めに呼びます。
        //! @param  [in] scene シーン
        void Reveal(Tsukino::ECS::Scene& scene);

        //! 画面に紙をかぶせ始めます。場面の終わりに呼びます。
        void Cover() { m_covering = true; }

        //! 紙を動かします。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        //! @return かぶせ終えたら true
        bool Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! かぶせている途中かを返します。
        //! @return 途中なら true
        [[nodiscard]] bool IsCovering() const noexcept { return m_covering; }

    private:
        Tsukino::ECS::Entity m_paper{};             // 紙
        bool                 m_covering = false;    // かぶせている途中か
        float                m_amount   = 1.0f;     // 覆っている割合
    };

}    // namespace LostHeritage
