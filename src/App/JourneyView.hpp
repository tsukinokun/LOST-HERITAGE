//----------------------------------------------------------------------------
//! @file   JourneyView.hpp
//! @brief  旅先と、旅の長さを選ぶ画面
//----------------------------------------------------------------------------
#pragma once
#include "App/Notebook.hpp"
#include "App/Sound.hpp"
#include "Rules/Journal.hpp"

#include <string>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 旅先と、旅の長さを選ぶ画面です。
    class JourneyView {
    public:
        //! 旅先を選ぶ画面を開きます。
        //! @param  [in] scene   シーン
        //! @param  [in] sound   音（閉じるまで残しておく）
        //! @param  [in] journal 記録帳
        //! @param  [in] map     今選んでいる地図の id
        void OpenMaps(Tsukino::ECS::Scene& scene, Sound& sound, const Journal& journal, const std::string& map);

        //! 旅の長さを選ぶ画面を開きます。
        //! @param  [in] scene  シーン
        //! @param  [in] sound  音（閉じるまで残しておく）
        //! @param  [in] years  今選んでいる年数
        //! @param  [in] humans 人の数（目安の時間を出すのに使う）
        void OpenYears(Tsukino::ECS::Scene& scene, Sound& sound, int years, int humans);

        //! 動かし、操作を受け取ります。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        //! @return 選び終えたら true（やめたときは閉じるだけ）
        bool Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return m_notebook.IsOpen(); }

        //! 年数を選ぶ画面かを返します。
        //! @return 年数なら true、旅先なら false
        [[nodiscard]] bool IsChoosingYears() const noexcept { return m_choosingYears; }

        //! 選んだ地図の id を返します。
        //! @return id
        [[nodiscard]] const std::string& Map() const noexcept { return m_map; }

        //! 選んだ年数を返します。
        //! @return 年数
        [[nodiscard]] int Years() const noexcept { return m_years; }

        //! 旅にかかる時間の目安を返します。
        //! @param  [in] years  年数
        //! @param  [in] humans 人の数
        //! @return 文（例 "約30分"）
        [[nodiscard]] static std::string TimeText(int years, int humans);

    private:
        using Entity = Tsukino::ECS::Entity;
        using Scene  = Tsukino::ECS::Scene;

        //! 年数を変えます。
        //! @param  [in] scene シーン
        //! @param  [in] years 年数
        void SetYears(Scene& scene, int years);

        Notebook    m_notebook;                 // 見開き
        Sound*      m_sound         = nullptr;  // 音
        bool        m_choosingYears = false;    // 年数を選んでいるか
        bool        m_done          = false;    // 選び終えたか
        bool        m_canceled      = false;    // やめたか
        std::string m_map;                      // 地図の id
        int         m_cursor = 0;               // 選んでいる地図
        Entity      m_mark{};                   // 選んでいる地図の判子
        int         m_years  = 3;               // 年数
        int         m_humans = 1;               // 人の数
        Entity      m_yearText{};               // 年数の文字
        Entity      m_timeText{};               // 目安の時間の文字
        Entity      m_sheet{};                  // めくられる1枚
        Entity      m_sheetText{};              // めくられる1枚の文字
        Entity      m_less{}, m_more{};         // 1年ずつ動かすテープ
        float       m_flip = 1.0f;              // めくり始めてからの時間
        float       m_held = 0.0f;              // 押し続けている時間
        float       m_next = 0.0f;              // 次に1年動かす時間
    };

}    // namespace LostHeritage
