//----------------------------------------------------------------------------
//! @file   TitleScene.hpp
//! @brief  タイトルのシーン
//----------------------------------------------------------------------------
#pragma once
#include "App/ChoicePanel.hpp"
#include "App/JournalView.hpp"
#include "App/JourneyView.hpp"
#include "App/PageTurn.hpp"
#include "App/Sound.hpp"
#include "App/Atlas.hpp"
#include "Rules/GameData.hpp"

#include <Tsukino/EngineIntegration/Scene/GameSceneBase.hpp>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! タイトルのシーンです。
    class TitleScene final : public Tsukino::EngineIntegration::GameSceneBase {
    public:
        //! 毎フレームの更新をします。
        //! @param  [in] api       エンジンの API
        //! @param  [in] deltaTime 経過時間（秒）
        void OnUpdate(Tsukino::EngineIntegration::EngineAPI& api, float deltaTime) override;

        //! シーンを終えます。
        void OnExit() override {}

    protected:
        //! シーンを作ります。
        //! @param  [in] api エンジンの API
        void OnInitialize(Tsukino::EngineIntegration::EngineAPI& api) override;

    private:
        //! 選ばれた行き先です。
        enum class Next { None, NewMatch, Continue };

        //! メニューを作り直します。
        void ShowMenu();

        //! 前の旅の記録を消してよいか確かめます。
        void ShowConfirm();

        GameData                          m_data;                       // マスターデータ（記録が読めるかの確認と、地図の飾りに使う）
        Atlas                             m_world;                      // 地図
        Journal                           m_journal;                    // 旅の記録帳
        JournalView                       m_journalView;                // 記録帳の画面
        JourneyView                       m_journeyView;                // 旅先と旅の長さを選ぶ画面
        ChoicePanel                       m_menu;                       // メニュー
        Sound                             m_sound;                      // 音
        PageTurn                          m_turn;                       // 場面の切り替え
        Tsukino::ECS::Entity              m_paper = entt::null;         // 題の紙
        Tsukino::ECS::Entity              m_tape  = entt::null;         // 題の紙を留めるテープ
        Tsukino::ECS::Entity              m_camera{};                   // カメラ
        std::vector<Tsukino::ECS::Entity> m_lights;                     // 色の戻る範囲
        std::string                       m_saveNote;                   // 記録の説明（続けられなければ空）
        bool                              m_saveBroken = false;         // 記録はあるが、読めないか
        Next                              m_next   = Next::None;        // 行き先
        int                               m_humans = 1;                 // 人の数
        int                               m_years  = 3;                 // 年数
        std::string                       m_map    = "east_asia";       // 旅先の地図の id
        std::string                       m_mapName = "東アジア";       // 旅先の地図の名前
        int                               m_volume = 80;                // 音量
        float                             m_time   = 0.0f;              // 経過時間
    };

}    // namespace LostHeritage
