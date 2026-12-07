//----------------------------------------------------------------------------
//! @file   BoardScene.hpp
//! @brief  盤面のシーン
//! @detail 試合（Match）に操作を渡し、返ってきた出来事を順に演出として見せます。
//----------------------------------------------------------------------------
#pragma once
#include "App/ChoicePanel.hpp"
#include "App/Sound.hpp"
#include "App/WorldMap.hpp"
#include "Rules/CpuAgent.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Core/Time/Sequencer.hpp>
#include <Tsukino/Engine/Asset/AssetHandle.hpp>
#include <Tsukino/EngineIntegration/Scene/GameSceneBase.hpp>

#include <hlsl++.h>

#include <memory>
#include <random>
#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 試合の始め方です。
    struct MatchOptions {
        int          humans = 1;    // 人の数（残りは CPU で、合わせて4人）
        int          years  = 3;    // 年数
        Tsukino::u64 seed   = 1;    // 乱数の種

        bool autosave = false;    // 手番のたびに記録するか
        bool resume   = false;    // 記録の続きから始めるか（ほかの項目は使わない）
    };

    //! 盤面のシーンです。
    class BoardScene final : public Tsukino::EngineIntegration::GameSceneBase {
    public:
        //! 試合の始め方を指定して作ります。
        //! @param  [in] options 始め方
        explicit BoardScene(const MatchOptions& options)
            : m_options(options) {}

        //! 毎フレームの更新をします。
        //! @param  [in] api       エンジンの API
        //! @param  [in] deltaTime 経過時間（秒）
        void OnUpdate(Tsukino::EngineIntegration::EngineAPI& api, float deltaTime) override;

        //! シーンを終えます。
        void OnExit() override { m_sequencer.Clear(); }

    protected:
        //! シーンを作ります。
        //! @param  [in] api エンジンの API
        void OnInitialize(Tsukino::EngineIntegration::EngineAPI& api) override;

    private:
        using Entity = Tsukino::ECS::Entity;

        //! 地図・マス・コマを置きます。
        void CreateBoard();

        //! 画面の UI を置きます。
        void CreateHud();

        //! 遺産の建物・木立・明かりを置きます。
        void CreateLandmarks();

        //! 航路の線を置きます。地図の端をまたぐ線は、両端に分けて置きます。
        void CreateRoutes();

        //! 遺産の見た目を、修復度に近づけます。
        //! @param  [in] deltaTime 経過時間（秒）
        void AnimateRestoration(float deltaTime);

        //! カメラを動かします。
        //! @param  [in] deltaTime 経過時間（秒）
        void AnimateCamera(float deltaTime);

        //! 遺産の名前を置きます。重なる名前は、大事な方だけを見せます。
        void PlaceLabels();

        //! 光の粒を撒きます。
        //! @param  [in] position 位置
        //! @param  [in] count    粒の数
        void Sparkle(const hlslpp::float3& position, int count);

        //! 世界全体の修復度を返します。
        //! @return 修復度（0〜100）
        [[nodiscard]] i32 WorldRestoration() const;

        //! 操作を試合に渡し、起きたことの演出を予約します。
        //! @param  [in] command 操作
        void Submit(const Command& command);

        //! 手番の初めなら記録し、試合が終わっていれば記録を消します。
        void Autosave();

        //! 起きたことの演出を予約します。
        //! @param  [in] events 起きたこと
        void Play(const std::vector<GameEvent>& events);

        //! 人の操作を受け取ります。
        void HandleInput();

        //! マウスの下にある、隣のマスを探します。
        //! @return マスの番号（無ければ -1）
        i32 PickNeighbor();

        //! 矢印キーの向きにある、隣のマスを探します。
        //! @return マスの番号（押されていないか、その向きに無ければ -1）
        i32 NeighborFromArrowKeys();

        //! 表示を試合の状態に合わせます。
        void RefreshView();

        //! 段階に合わせて、選ぶ画面（投資・カード・売却）を作り直します。
        void RebuildPanel();

        //! 投資の画面を出します。
        void ShowInvestPanel();

        //! 手札の画面を出します。
        void ShowCardPanel();

        //! カードの対象を選ぶ画面を出します。
        void ShowTargetPanel();

        //! 事業を手放す画面を出します。
        void ShowSellPanel();

        //! 一休みの画面を出します。
        void ShowPausePanel();

        //! 成績表の1行です。
        struct LedgerRow {
            Entity bar{};             // 棒
            Entity text{};            // 金額
            float  target = 0.0f;     // 棒の長さ
            float  shown  = 0.0f;     // 今見せている棒の長さ
        };

        //! 成績表を出します。
        //! @param  [in] title   題
        //! @param  [in] players 上から並べるプレイヤーの番号
        //! @param  [in] ranked  順位を付けるか
        void OpenLedger(const std::string& title, const std::vector<u32>& players, bool ranked);

        //! 成績表の1行を書き換えます。
        //! @param  [in] row   何行目か
        //! @param  [in] text  金額の文
        //! @param  [in] ratio 棒の長さ（0〜1）
        //! @param  [in] jump  棒をすぐ伸ばすか
        void SetLedgerRow(std::size_t row, const std::string& text, float ratio, bool jump);

        //! 成績表を消します。
        void CloseLedger();

        //! 決算の演出を予約します。
        //! @param  [in]     events 起きたこと
        //! @param  [in,out] delay  演出を始める時間。演出の終わりまで進む
        void PlaySettlement(const std::vector<GameEvent>& events, float& delay);

        //! 結果発表の演出を予約します。
        //! @param  [in,out] delay 演出を始める時間。演出の終わりまで進む
        void PlayResult(float& delay);

        //! コマ・カメラ・遺産の名前を動かします。
        //! @param  [in] deltaTime 経過時間（秒）
        void Animate(float deltaTime);

        //! 文字を書き換えます。
        //! @param  [in] entity 文字のエンティティ
        //! @param  [in] text   文字
        void SetText(Entity entity, const std::string& text);

        //! 色を変えます。
        //! @param  [in] entity   エンティティ
        //! @param  [in] color    色（linear）
        //! @param  [in] emission 光の強さ
        void SetColor(Entity entity, const hlslpp::float4& color, float emission = 0.0f);

        //! マスの色を決めます。
        //! @param  [in] node マスの番号
        void UpdateNodeColor(u32 node);

        //! マスの名前を返します。
        //! @param  [in] node マスの番号
        //! @return 名前
        [[nodiscard]] std::string NodeName(u32 node) const;

        MatchOptions             m_options;      // 試合の始め方
        GameData                 m_data;         // マスターデータ（m_match より長生きさせる）
        std::unique_ptr<Match>   m_match;        // 試合（データが読めなければ空）
        CpuAgent                 m_cpu;          // CPU
        Tsukino::Core::Sequencer m_sequencer;    // 演出の段取り

        //! 遺産1つの見た目です。
        struct LandmarkView {
            Entity building{};       // 建物
            Entity grove{};          // 木立
            Entity light{};          // 色を戻す範囲と、明かり
            float  target = 0.0f;    // 修復度（0〜1）
            float  shown  = 0.0f;    // 今見せている修復度（0〜1）
        };

        WorldMap                    m_world;            // 地図
        std::vector<LandmarkView>   m_landmarks;        // 遺産の見た目（遺産の番号順）
        Entity                      m_beam{};           // 灯の光の柱
        Tsukino::Asset::AssetHandle m_glow{};           // 光の粒の絵
        std::mt19937                m_sparkleRandom;    // 光の粒のばらつき（試合の結果には関わらない）
        std::vector<hlslpp::float3> m_nodePositions;    // マスの位置
        std::vector<Entity>         m_nodes;            // マス
        std::vector<Entity>         m_pawns;            // コマ
        std::vector<u32>            m_shownNodes;       // 演出の上で、コマがいるマス
        u32                         m_shownTorch  = 0;  // 演出の上で、灯があるマス
        u32                         m_shownPlayer = 0;  // 演出の上で、手番のプレイヤー
        i32                         m_shownShadow = -1; // 演出の上で、影に憑かれたプレイヤー（いなければ -1）
        Entity                      m_shadow{};         // 忘却の影

        Entity                      m_camera{};                 // カメラ
        hlslpp::float3              m_focus{0.0f, 0.0f, 0.0f};  // カメラが見ている位置
        float                       m_zoom = 0.0f;              // 0 で手番のコマ、1 で世界全体
        float                       m_close = 0.0f;             // 1 で遺産に寄る
        i32                         m_lookNode = -1;            // カメラが見に行くマス（-1 なら手番のコマ）
        float                       m_time = 0.0f;              // 経過時間
        float                       m_diceTime = -1.0f;         // サイコロが転がる残り時間（負なら転がっていない）
        i64                         m_diceValue = 0;            // サイコロの出目

        Entity              m_statusPanel{};     // プレイヤーの一覧
        Entity              m_calendarText{};    // 年月
        std::vector<Entity> m_playerTexts;       // プレイヤーの所持金
        Entity              m_messageText{};     // 起きたこと
        Entity              m_guideText{};       // 操作の案内
        Entity              m_worldText{};       // 世界の修復度
        Entity              m_worldBar{};        // 世界の修復度の棒
        Entity              m_diceText{};        // サイコロの目
        std::vector<Entity> m_labels;            // 遺産の名前
        ChoicePanel            m_panel;               // 選ぶ画面
        Sound                  m_sound;               // 音
        std::vector<Entity>    m_ledger;              // 成績表の部品
        std::vector<LedgerRow> m_ledgerRows;          // 成績表の行
        bool                   m_paused  = false;     // 一休みしているか
        bool                   m_toTitle = false;     // タイトルへ戻るか
        float                  m_worldRatio = 0.0f;   // 見せている世界の修復度（0〜1）
        i32                 m_pendingCard = -1;  // 対象を選んでいる手札（-1 なら選んでいない）
        u32                 m_sellPage    = 0;   // 手放す事業の一覧のページ
        bool                m_viewDirty = true;  // 表示を合わせ直す必要があるか
    };

}    // namespace LostHeritage
