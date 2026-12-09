//----------------------------------------------------------------------------
//! @file   Sound.hpp
//! @brief  音楽と効果音
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Engine/Asset/AssetHandle.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <array>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 効果音です。
    enum class Se {
        Dice,       // サイコロ
        Step,       // 1歩進む
        Gain,       // お金が増えた
        Loss,       // お金が減った
        Torch,      // 灯に着いた
        Restore,    // 修復した
        Shadow,     // 忘却の影
        Card,       // カード
        Event,      // 世界の出来事
        Blessing,   // 季節の恵み
        Result,     // 決算
        Select,     // 選んだ
        Count,
    };

    //! 音楽と効果音です。音楽は同じ長さの4本を同時に鳴らし、世界の修復度に合わせて楽器を増やします。
    class Sound {
    public:
        //! 音を読み込みます。前のシーンで鳴っている音楽は、そのまま続きます。
        //! @param  [in,out] scene シーン
        void Load(Tsukino::ECS::Scene& scene);

        //! 効果音を鳴らします。
        //! @param  [in,out] scene シーン
        //! @param  [in]     se    効果音
        void Play(Tsukino::ECS::Scene& scene, Se se);

        //! 音楽を進めます。
        //! @param  [in,out] scene       シーン
        //! @param  [in]     restoration 世界の修復度（0〜1）
        //! @param  [in]     deltaTime   経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, float restoration, float deltaTime);

        //! 音楽を静めるかを決めます。
        //! @param  [in] quiet 静めるなら true
        void SetQuiet(bool quiet) noexcept { m_quiet = quiet; }

    private:
        static constexpr int kLayers = 4;    // 風・ピアノ・弦・鐘

        std::array<Tsukino::Asset::AssetHandle, static_cast<std::size_t>(Se::Count)> m_effects{};    // 効果音
        std::array<Tsukino::Asset::AssetHandle, kLayers>                             m_music{};      // 音楽
        std::array<float, kLayers>                                                   m_volumes{};    // 音楽の今の音量
        bool                                                                         m_ready = false;    // 音楽がすべて読めているか
        bool                                                                         m_quiet = false;    // 音楽を静めているか
    };

}    // namespace LostHeritage
