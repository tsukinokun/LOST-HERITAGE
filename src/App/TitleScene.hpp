//----------------------------------------------------------------------------
//! @file   TitleScene.hpp
//! @brief  タイトルのシーン
//----------------------------------------------------------------------------
#pragma once
#include "App/ChoicePanel.hpp"
#include "App/ControlsView.hpp"
#include "App/JournalView.hpp"
#include "App/JourneyView.hpp"
#include "App/NameView.hpp"
#include "App/PageTurn.hpp"
#include "App/Sound.hpp"
#include "App/Atlas.hpp"
#include "Rules/GameData.hpp"
#include "Rules/SaveData.hpp"

#include <Tsukino/EngineIntegration/Scene/GameSceneBase.hpp>

#include <chrono>
#include <optional>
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
        enum class Next { None, NewMatch, Continue, Tutorial };

        //! メニューを作り直します。
        void ShowMenu();

        //! 設定の画面を出します。
        void ShowSettings();

        //! 旅に出ます。2人以上なら、先に操作の準備の画面を開きます。
        //! @param  [in] next   行き先
        //! @param  [in] humans 人の数
        void Depart(Next next, int humans);

        //! 旅の記録1つです。
        struct Save {
            int                                   slot = 0;    // 枠
            std::optional<SaveSummary>            summary;     // 見出し（読めなければ空）
            std::chrono::system_clock::time_point time;        // 最後に遊んだ時刻
        };

        //! 記録の一覧で選ぶ目的です。
        enum class SaveUse { Continue, Delete, Replace };

        //! 旅の記録を読み直し、最後に遊んだ順に並べます。
        void ReadSaves();

        //! 記録の一覧を出します。
        //! @param  [in] use  選ぶ目的
        //! @param  [in] page ページ
        void ShowSaves(SaveUse use, std::size_t page);

        //! 記録を消してよいか確かめます。
        //! @param  [in] use  選ぶ目的（消すか、入れ替えるか）
        //! @param  [in] page 戻る先のページ
        //! @param  [in] slot 枠
        void ShowConfirm(SaveUse use, std::size_t page, int slot);

        //! 記録の続きから始めます。今の盤で読めなければ、そう伝えます。
        //! @param  [in] page 戻る先のページ
        //! @param  [in] slot 枠
        void Continue(std::size_t page, int slot);

        //! 新しい旅に出ます。空いている枠が無ければ、入れ替える記録を選ばせます。
        void StartNewMatch();

        GameData                          m_data;                       // マスターデータ（記録が読めるかの確認と、地図の飾りに使う）
        Atlas                             m_world;                      // 地図
        Journal                           m_journal;                    // 旅の記録帳
        JournalView                       m_journalView;                // 記録帳の画面
        JourneyView                       m_journeyView;                // 旅先と旅の長さを選ぶ画面
        ControlsView                      m_controlsView;               // 操作の準備の画面
        NameView                          m_nameView;                   // プレイヤーの名前を書く画面
        ChoicePanel                       m_menu;                       // メニュー
        Sound                             m_sound;                      // 音
        PageTurn                          m_turn;                       // 場面の切り替え
        Tsukino::ECS::Entity              m_paper = entt::null;         // 題の紙
        Tsukino::ECS::Entity              m_tape  = entt::null;         // 題の紙を留めるテープ
        Tsukino::ECS::Entity              m_camera{};                   // カメラ
        std::vector<Tsukino::ECS::Entity> m_lights;                     // 色の戻る範囲
        std::vector<Save>                 m_saves;                      // 旅の記録（最後に遊んだ順）
        int                               m_slot = 0;                   // 選ばれた枠
        Next                              m_next   = Next::None;        // 行き先
        Next                              m_departure = Next::None;     // 操作の準備が済んだら向かう先（設定から開いたなら None）
        int                               m_humans = 1;                 // 人の数
        int                               m_years  = 3;                 // 年数
        std::string                       m_map    = "east_asia";       // 旅先の地図の id
        std::string                       m_mapName = "東アジア";       // 旅先の地図の名前
        int                               m_volume = 80;                // 音量
        float                             m_time   = 0.0f;              // 経過時間
    };

}    // namespace LostHeritage
