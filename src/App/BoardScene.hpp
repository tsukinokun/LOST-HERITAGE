//----------------------------------------------------------------------------
//! @file   BoardScene.hpp
//! @brief  盤面のシーン（仮の見た目）
//! @detail 試合（Match）に操作を渡し、返ってきた出来事を順に演出として見せます。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Match.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Core/Time/Sequencer.hpp>
#include <Tsukino/EngineIntegration/Scene/GameSceneBase.hpp>

#include <hlsl++.h>

#include <memory>
#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 試合の始め方です。
    struct MatchOptions {
        int          humans = 1;    // 人の数（残りは CPU で、合わせて4人）
        int          years  = 3;    // 年数
        Tsukino::u64 seed   = 1;    // 乱数の種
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

        //! 2点を結ぶ航路の線を置きます。地図の端をまたぐときは、両端に分けて置きます。
        //! @param  [in] a    始点
        //! @param  [in] b    終点
        //! @param  [in] kind 航路の種類
        void CreateRouteLine(const hlslpp::float3& a, const hlslpp::float3& b, RouteKind kind);

        //! 操作を試合に渡し、起きたことの演出を予約します。
        //! @param  [in] command 操作
        void Submit(const Command& command);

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

        //! 投資の画面を作り直します。
        void RebuildInvestPanel();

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

        std::vector<hlslpp::float3> m_nodePositions;    // マスの位置
        std::vector<Entity>         m_nodes;            // マス
        std::vector<Entity>         m_pawns;            // コマ
        std::vector<u32>            m_shownNodes;       // 演出の上で、コマがいるマス
        u32                         m_shownTorch  = 0;  // 演出の上で、灯があるマス
        u32                         m_shownPlayer = 0;  // 演出の上で、手番のプレイヤー

        Entity                      m_camera{};                 // カメラ
        hlslpp::float3              m_focus{0.0f, 0.0f, 0.0f};  // カメラが見ている位置
        float                       m_zoom = 0.0f;              // 0 で手番のコマ、1 で世界全体
        float                       m_time = 0.0f;              // 経過時間

        Entity              m_calendarText{};    // 年月
        std::vector<Entity> m_playerTexts;       // プレイヤーの所持金
        Entity              m_messageText{};     // 起きたこと
        Entity              m_guideText{};       // 操作の案内
        std::vector<Entity> m_labels;            // 遺産の名前
        std::vector<Entity> m_investPanel;       // 投資の画面の部品
        std::vector<Entity> m_investButtons;     // 事業ごとのボタン
        Entity              m_investEnd{};       // 投資を終えるボタン
        bool                m_viewDirty = true;  // 表示を合わせ直す必要があるか
    };

}    // namespace LostHeritage
