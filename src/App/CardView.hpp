//----------------------------------------------------------------------------
//! @file   CardView.hpp
//! @brief  記憶のカードをもらう演出
//----------------------------------------------------------------------------
#pragma once
#include "App/Sound.hpp"
#include "Rules/GameData.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>

#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 記憶のカードをもらう演出です。絵葉書が舞い降り、裏返ってその土地の姿が見えます。
    class CardView {
    public:
        //! 始めます。
        //! @param  [in] scene    シーン
        //! @param  [in] sound    音（終わるまで残しておく）
        //! @param  [in] heritage 遺産（終わるまで残しておく）
        void Open(Tsukino::ECS::Scene& scene, Sound& sound, const HeritageData& heritage);

        //! 動かし、操作を受け取ります。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 演出の最中かを返します。
        //! @return 最中なら true
        [[nodiscard]] bool IsOpen() const noexcept { return m_heritage != nullptr; }

    private:
        using Entity = Tsukino::ECS::Entity;

        const HeritageData* m_heritage = nullptr;    // 遺産
        Sound*              m_sound    = nullptr;    // 音
        std::vector<Entity> m_parts;                 // 置いた物
        Entity              m_veil{};                // 後ろを暗くする幕
        Entity              m_front{};               // カードの表
        Entity              m_back{};                // カードの裏
        bool                m_told    = false;       // 添える文を出したか
        float               m_time    = 0.0f;        // 始めてからの時間
        float               m_closing = -1.0f;       // しまい始めてからの時間（まだなら負）
    };

}    // namespace LostHeritage
