//----------------------------------------------------------------------------
//! @file   BoardScene.hpp
//! @brief  盤面のシーン
//! @detail 試合（Match）に操作を渡し、返ってきた出来事を順に演出として見せます。
//----------------------------------------------------------------------------
#pragma once
#include "App/Atlas.hpp"
#include "App/CardView.hpp"
#include "App/ChoicePanel.hpp"
#include "App/ControlsView.hpp"
#include "App/DiceView.hpp"
#include "App/Hints.hpp"
#include "App/Hud.hpp"
#include "App/JournalView.hpp"
#include "App/LedgerView.hpp"
#include "App/MemoryView.hpp"
#include "App/PageTurn.hpp"
#include "App/RouletteView.hpp"
#include "App/Sound.hpp"
#include "Rules/CpuAgent.hpp"
#include "Rules/Journal.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Core/Time/Sequencer.hpp>
#include <Tsukino/Engine/Asset/AssetHandle.hpp>
#include <Tsukino/EngineIntegration/Scene/GameSceneBase.hpp>
#include <Tsukino/Renderer/GpuHandles.hpp>

#include <hlsl++.h>

#include <memory>
#include <random>
#include <string>
#include <array>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 試合の始め方です。
    struct MatchOptions {
        int          humans = 1;    // 人の数（残りは CPU で、合わせて4人）
        int          years  = 3;    // 年数
        Tsukino::u64 seed   = 1;    // 乱数の種
        std::string  map    = "east_asia";    // 地図の id

        bool autosave = false;    // 手番のたびに記録するか
        bool resume   = false;    // 記録の続きから始めるか（枠のほかの項目は使わない）
        int  slot     = 0;        // 記録する枠
        bool tutorial = false;    // はじめての旅か（ひとつの世界の盤で、決めた種の短い旅。記録帳にも旅の記録にも残さない）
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
        void OnExit() override;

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

        //! 遺産の建物を置く場所を決めます。ほかのマスや航路、建物に掛からず、マスを後ろに隠さない向きを選びます。
        void PlaceBuildings();

        //! 航路の線を置きます。地図の端をまたぐ線は、両端に分けて置きます。
        void CreateRoutes();

        //! 遺産の見た目を、修復度に近づけます。
        //! @param  [in] deltaTime 経過時間（秒）
        void AnimateRestoration(float deltaTime);

        //! 全世界の盤で、カメラの近くの物だけを見せます。地面は、近づいたときに作ります。
        void ShowNearby();

        //! ひとつの世界の盤で、カメラの近くの物だけを見せます。
        void ShowNearbyOnEarth();

        //! 地図1枚の地面を作ります。
        //! @param  [in] page 地図の番号
        void CreateGround(std::size_t index);

        //! 色を戻す絵を、遺産の見た目に合わせて描き直します。
        void PaintColor();

        //! カメラを動かします。
        //! @param  [in] deltaTime 経過時間（秒）
        void AnimateCamera(float deltaTime);

        //! 遺産の名前を置きます。重なる名前は、大事な方だけを見せます。
        void PlaceLabels();

        //! 灯が画面の外にあるとき、画面の端にその向きを示す印を置きます。
        void PlaceTorchMark();

        //! 光の粒を撒きます。
        //! @param  [in] position 位置
        //! @param  [in] count    粒の数
        void Sparkle(const hlslpp::float3& position, int count, const hlslpp::float4& colorA = hlslpp::float4(2.4f, 1.6f, 0.6f, 1.0f),
                     const hlslpp::float4& colorB = hlslpp::float4(2.0f, 1.1f, 0.3f, 1.0f));

        //! 演出の速さを返します。
        //! @param  [in] player 演出の上で、手番のプレイヤー
        //! @return 速さ（ふだんは 1）
        [[nodiscard]] float PlaySpeed(u32 player);

        //! CPU の番の速さを1段変えて、記録します。いちばん速い次は、ふつうに戻ります。
        void ChangeCpuSpeed();

        //! CPU の番の案内を返します。
        //! @return 文
        [[nodiscard]] std::string CpuGuide() const;

        //! 今の場面に合う、はじめての案内の id を返します。
        //! @return 先に出す物から順に（人の番でなければ空）
        [[nodiscard]] std::vector<std::string> HintIds() const;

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

        //! サイコロを手に取って振り始めます。
        void StartDice();

        //! サイコロを振るのをやめて、番の初めの画面に戻します。
        void CancelDice();

        //! サイコロを振っている間の、下の案内を返します。
        //! @return 案内
        [[nodiscard]] std::string DiceGuide() const;

        //! 振っている・転がっているサイコロの操作を受け取ります。
        void HandleDice();

        //! 回っているルーレットを進め、止める操作を受け取ります。
        //! @param  [in] deltaTime 経過時間（秒）
        void HandleRoulette(float deltaTime);

        //! 進む操作と戻る操作を受け取ります。一気に進んでいる間は、1歩ずつ続けます。
        //! @param  [in] confirm 止まると決めたか
        void HandleMove(bool confirm);

        //! 1クリックで行けるマス（隣のマスと、旗のマス）を返します。
        //! @return マスの番号の並び
        [[nodiscard]] std::vector<u32> Targets() const;

        //! 残りの歩数でちょうど止まれる、そのマスへの道を返します。
        //! @param  [in] node 止まるマス
        //! @return 道（無ければ nullptr）
        [[nodiscard]] const std::vector<u32>* WayTo(u32 node) const;

        //! マウスの下にある、1クリックで行けるマスを探します。
        //! @return マスの番号（無ければ -1）
        i32 PickTarget();

        //! 人が進む先を選ぶ段階かを返します。
        //! @return 選ぶ段階なら true
        [[nodiscard]] bool IsChoosingWay() const;

        //! 今クリックで選べるマス（明るいマス）かを返します。
        //! @param  [in] node マスの番号
        //! @return 選べれば true
        [[nodiscard]] bool IsReachable(u32 node) const;

        //! 進む先のどれかが、画面の外か、紙の下に隠れているかを返します。
        //! @return 隠れていれば true
        [[nodiscard]] bool IsTargetHidden();

        //! コマと旗が、紙に隠れずにちょうど入る画角を求めます。
        //! @param  [in] node 旗のマス
        //! @return カメラが見る位置と、そこからカメラまでの距離（y）
        [[nodiscard]] hlslpp::float3 FitFlag(u32 node);

        //! 進む先がすべて入る、見渡し方を求めます。
        //! @param  [in] page 地図1枚を見渡すときの、真ん中の位置と高さの倍率（y）
        //! @return 真ん中の位置と高さの倍率（y）
        [[nodiscard]] hlslpp::float3 FitReachable(const hlslpp::float3& page) const;

        //! 明るいマスと旗を、引いて見ても狙える大きさにし、選んでいる道を光らせます。
        void AnimateReachable();

        //! 上下左右の操作の向きにある、隣のマスを探します。
        //! @return マスの番号（押されていないか、その向きに無ければ -1）
        i32 NeighborFromArrowKeys();

        //! 表示を試合の状態に合わせます。
        void RefreshView();

        //! 段階に合わせて、選ぶ画面（投資・カード・売却）を作り直します。
        void RebuildPanel();

        //! 遺産に止まったときに開く画面です。
        enum class VisitPage {
            Menu,      // 何をするかを選ぶ
            Invest,    // 事業を買う
            About,     // 遺産を知る（紹介と Wikipedia）
            Criteria,  // 遺産を知る（登録基準とその意味）
        };

        //! 遺産に止まったときの画面を切り替えます。
        //! @param  [in] page 開く画面
        void OpenVisitPage(VisitPage page);

        //! 遺産の登録基準と、その意味を読む画面を出します。
        void ShowCriteriaPanel();

        //! 遺産に止まって、何をするかを選ぶ画面を出します。
        void ShowVisitPanel();

        //! 投資の画面を出します。
        void ShowInvestPanel();

        //! 遺産の登録基準と、その意味を読む画面を出します。
        void ShowAboutPanel();

        //! クイズの画面を出します。
        void ShowQuizPanel();

        //! 遺産の出来事で、どうするかを選ぶ画面を出します。
        void ShowPlaceChoicePanel();

        //! 遺産の出来事の効果を、短い文にします。
        //! @param  [in] effect 効果
        //! @return 文（例「+2400万」「次のサイコロ +2」）
        [[nodiscard]] std::string PlaceEffectText(const PlaceEffectData& effect) const;

        //! 遺産の出来事の文を、遺産の名前を入れて返します。
        //! @param  [in] event 出来事の番号
        //! @param  [in] node  遺産のマス
        //! @return 文
        [[nodiscard]] std::string PlaceEventText(u32 event, u32 node) const;

        //! 手札の画面を出します。
        void ShowCardPanel();

        //! カードの対象を選ぶ画面を出します。
        void ShowTargetPanel();

        //! 事業を手放す画面を出します。
        void ShowSellPanel();

        //! すべて修復し終えて、旅を終えるかを選ぶ画面を出します。
        void ShowFarewellPanel();

        //! 今の操作を、人が決めるかを返します。
        //! @return 人が決めるなら true
        [[nodiscard]] bool IsHumanDeciding() const;

        //! 記憶の地の画面を進め、選ばれた物を試合に渡します。
        //! @param  [in] deltaTime 経過時間（秒）
        void HandleMemory(float deltaTime);

        //! その遺産のカードを今もらったなら、もらう演出を予約します。
        //! @param  [in]     heritage 遺産の番号
        //! @param  [in,out] delay    演出を始める時間
        void PlayCard(u32 heritage, float& delay);

        //! 起きたことを、旅の記録帳に書きます。
        //! @param  [in] events 起きたこと
        void KeepJournal(const std::vector<GameEvent>& events);

        //! 一休みの画面を出します。
        void ShowPausePanel();

        //! 設定の画面を出します。
        void ShowSettingsPanel();

        //! 今操作してよい人を決めます。番の人だけが動かせます（CPU の番・一休み・結果発表は、だれでも）。
        void UpdateOwner();

        //! 人の数を返します。
        //! @return 人の数
        [[nodiscard]] int Humans() const;

        //! 番の人のコントローラーが抜けているかを返します。
        //! @return 抜けていれば true
        [[nodiscard]] bool IsUnplugged();

        //! 前・次の操作で、行き先の旗を選びます。
        void AimFlag();

        //! 操作の一覧を開きます。
        void OpenHelp();

        //! 決算の演出を予約します。
        //! @param  [in]     events 起きたこと
        //! @param  [in,out] delay  演出を始める時間。演出の終わりまで進む
        void PlaySettlement(const std::vector<GameEvent>& events, float& delay);

        //! 決算の帳面で、人がそれぞれ見終えたかを受け取ります。全員が済めば、演出の続きに戻ります。
        void HandleLedgerWait();

        //! 結果発表の演出を予約します。
        //! @param  [in,out] delay 演出を始める時間。演出の終わりまで進む
        void PlayResult(float& delay);

        //! コマ・カメラ・遺産の名前を動かします。
        //! @param  [in] deltaTime 経過時間（秒）
        void Animate(float deltaTime);


        //! 色を変えます。
        //! @param  [in] entity   エンティティ
        //! @param  [in] color    色（linear）
        //! @param  [in] emission 光の強さ
        void SetColor(Entity entity, const hlslpp::float4& color, float emission = 0.0f);

        //! マスの色を決めます。
        //! @param  [in] node マスの番号
        //! @param  [in] lit  選べるマスでなくても光らせるか
        void UpdateNodeColor(u32 node, bool lit = false);

        //! 事業を持つ人の色の旗を、遺産の建物の脇に立て直します（1人で全部持てば大きな旗を1本）。
        void UpdateOwnerFlags();

        //! 灯が移るとき、候補の遺産を順に光らせ、だんだん遅くして新しい灯で止める演出を予約します。
        //! @param  [in] node  新しい灯のマス
        //! @param  [in] delay 始める時刻（秒）
        //! @return 演出の長さ（秒）
        float PlayTorchPick(u32 node, float delay);

        //! 進む先を選ぶカーソルを動かし、合っているマスを返します（カーソルで選ぶときだけ）。
        //! @param  [in] deltaTime 経過時間（秒）
        void MoveCursor(float deltaTime);

        //! 手番の人が、カーソルで進む先を選ぶかを返します（旗で選ぶ人は false）。
        [[nodiscard]] bool UsesCursor() const;

        //! マスの名前を返します。
        //! @param  [in] node マスの番号
        //! @return 名前
        [[nodiscard]] std::string NodeName(u32 node) const;

        //! はじめての旅で、付箋の通りにするまで止めておく操作です。
        enum class TutorialLock {
            Dice,      // サイコロを振る
            Card,      // カードを使う
            Invest,    // 修復に投資する
            Leave,     // 遺産を発って、旅を続ける
        };

        //! はじめての旅の付箋を、済んだら次の場面へ進め、今の場面に合わせて書き直します。
        //! @param  [in] deltaTime 経過時間（秒）
        void UpdateTutorial(float deltaTime);

        //! はじめての旅で、付箋を読む場面なら、読み終える操作を受け取ります。
        //! @return 盤の操作を止めるなら true（はじめての旅でなければ false）
        bool HandleTutorial();

        //! はじめての旅の付箋を、次の場面にします。
        void NextLesson();

        //! はじめての旅で、今その操作をしてよいかを返します。
        //! @param  [in] lock 操作
        //! @param  [in] card カードの番号（カードを使うときだけ）
        //! @return してよければ true（はじめての旅でなければ、いつも true）
        [[nodiscard]] bool TutorialAllows(TutorialLock lock, u32 card = 0) const;

        //! はじめての旅で、進む先のマスを返します。
        //! @return マスの番号（決めていなければ -1）
        [[nodiscard]] i32 TutorialGoal() const;

        //! はじめての旅で、サイコロごとに出す目を返します。
        //! @return 目の並び（決めていなければ空）
        [[nodiscard]] std::vector<i32> TutorialFaces() const;

        MatchOptions             m_options;      // 試合の始め方
        GameData                 m_data;         // マスターデータ（m_match より長生きさせる）
        std::unique_ptr<Match>   m_match;        // 試合（データが読めなければ空）
        CpuAgent                 m_cpu;          // CPU
        Tsukino::Core::Sequencer m_sequencer;    // 演出の段取り

        //! 決算を見終えるのを待っている人です。
        struct LedgerWait {
            u32         player = 0;    // プレイヤー
            std::size_t row    = 0;    // 決算の行
        };
        std::vector<LedgerWait> m_ledgerWait;    // 決算を見終えていない人（空なら待たない）

        //! 遺産1つの見た目です。
        struct LandmarkView {
            Entity building{};       // 建物
            Entity grove{};          // 木立
            Entity light{};          // 明かり
            float  target = 0.0f;    // 修復度（0〜1）
            float  shown  = 0.0f;    // 今見せている修復度（0〜1）
            float  bloom  = 0.0f;    // 季節の恵みで、ひととき色が広がる残り（1 → 0）

            HeritageKind kind = HeritageKind::Normal;    // 扱い
        };

        Tsukino::Renderer::TextureHandle m_colorMask{};            // 色を戻す絵
        u32                              m_maskWidth  = 0;         // 色を戻す絵の幅
        u32                              m_maskHeight = 0;         // 色を戻す絵の高さ
        std::vector<float>               m_faded;                  // 画素ごとの、褪せたまま残る割合
        std::vector<Tsukino::u8>         m_maskPixels;             // 色を戻す絵の画素

        Atlas                       m_world;            // 地図
        std::vector<Entity>         m_ground;           // 地図ごとの地面（まだ作っていなければ null）
        hlslpp::float3              m_shownFocus{1.0e6f, 0.0f, 0.0f};    // 近くの物だけを見せ直したときの、カメラが見ていた位置
        hlslpp::float3              m_lastLook{0.0f, 0.0f, 0.0f};          // 1つ前のフレームで、カメラが見ていた位置
        float                       m_shownReach = -1.0f;                 // 同じく、見せている範囲
        std::vector<bool>           m_visited;          // 誰かが訪れた遺産（全世界の盤では、訪れた所から色が戻る）
        std::vector<LandmarkView>   m_landmarks;        // 遺産の見た目（遺産の番号順）
        Entity                      m_beam{};           // 灯の光の柱
        Tsukino::Asset::AssetHandle m_glow{};           // 光の粒の絵
        std::mt19937                m_sparkleRandom;    // 光の粒のばらつき（試合の結果には関わらない）
        std::vector<hlslpp::float3> m_nodePositions;    // マスの位置
        std::vector<hlslpp::float3> m_buildingSpots;    // [マス] 遺産の建物を置く場所（遺産のマスでなければマスの位置）
        std::vector<Entity>         m_nodes;            // マス
        std::vector<Entity>         m_pawns;            // コマ
        std::vector<u32>            m_shownNodes;       // 演出の上で、コマがいるマス
        u32                         m_shownTorch  = 0;  // 演出の上で、灯があるマス
        u32                         m_shownPlayer = 0;  // 演出の上で、手番のプレイヤー
        i32                         m_shownShadow = -1; // 演出の上で、影に憑かれたプレイヤー（いなければ -1）
        i32                         m_shownShadowLevel = 0; // 演出の上での、影の育ち具合
        float                       m_shadowSize = 1.0f;    // 影の大きさ（育ち具合へ近づける）
        Entity                      m_shadow{};         // 忘却の影

        Entity                      m_camera{};                 // カメラ
        hlslpp::float3              m_focus{0.0f, 0.0f, 0.0f};  // カメラが見ている位置
        float                       m_zoom = 0.0f;              // 0 で手番のコマ、1 で世界全体
        float                       m_pull = 0.0f;              // ホイールで引いた量（0〜1）
        hlslpp::float3              m_sky{0.0f, -1.0f, 0.0f};   // 見渡すときの、真ん中の位置と高さの倍率（y。まだ決めていなければ負）
        bool                        m_pulled = false;           // この移動で、人がホイールを動かしたか
        float                       m_lower = 0.0f;             // 1 で、コマを少し上に映す
        bool                        m_turnBack = false;         // 一気に進んでいる途中で、戻る操作をしたか
        std::vector<u32>            m_enlarged;                 // 大きさや明るさを変えて見せているマス
        std::vector<Entity>         m_flags;                    // 行き先の旗（使い回す）
        Tsukino::Asset::AssetHandle m_flagModel{};              // 旗の形
        std::vector<std::vector<u32>> m_ways;                   // 残りの歩数でちょうど止まれるマスへの道
        std::vector<u32>            m_walk;                     // 一気に進んでいる道の、残り（後ろから順に進む）
        i32                         m_aim = -1;                 // 前・次の操作で選んでいる旗のマス（選んでいなければ -1）
        i32                         m_frameNode = -1;           // コマと一緒に映している旗のマス（映していなければ -1）
        float                       m_frame = 0.0f;             // 1 で、コマと旗がちょうど入る画角
        hlslpp::float3              m_frameAt{0.0f, 0.0f, 0.0f};    // その画角で、カメラが見る位置
        float                       m_frameFar = 0.0f;          // その画角での、見る位置からカメラまでの距離
        std::size_t                 m_jump = 0;                 // 一気に進む前の、道の長さ（進んでいなければ 0）
        std::size_t                 m_undo = 0;                 // 戻っている先の、道の長さ（戻っていなければ 0）
        float                       m_close = 0.0f;             // 1 で遺産に寄る
        i32                         m_lookNode = -1;            // カメラが見に行くマス（-1 なら手番のコマ）
        float                       m_time = 0.0f;              // 経過時間

        DiceView            m_dice;              // サイコロ
        RouletteView        m_roulette;          // お金のルーレット
        bool                m_rolling = false;   // 人がサイコロを振っている最中か
        bool                m_autoStop = false;  // 人が歩き終えたら、決める操作を待たずに止まるか（記録して次の試合でも使う）
        int                 m_cpuSpeed = 0;      // CPU の番の速さの段（0：ふつう、1：速い、2：とても速い。記録して次の試合でも使う）
        float               m_rattle  = 0.0f;    // 次に手の中で鳴る時刻
        Hud                 m_hud;               // 旅の手帳
        std::vector<Entity> m_labels;            // 名札（近くの遺産に使い回す）
        Entity              m_torchMark{};       // 灯が画面の外にあるとき、その向きを示す印
        i32                 m_torchFlash = -1;   // 灯を決める演出で、今光っている遺産のマス（-1 なら演出していない）
        bool                m_torchShow  = false;    // 灯を決める演出の間か（カメラを少し引く）
        float               m_beamBoost  = 0.0f;     // 灯に着いたときの、光の柱の強さ（0〜1）
        float               m_arrival    = -1.0f;    // 灯に着いた演出の経過時間（-1 なら演出していない）
        std::vector<Entity> m_ownerFlags;            // 事業を持つ人の色の旗（使い回す）
        std::array<bool, 4> m_flagMode{};            // [プレイヤー] 進む先を旗で選ぶか（初めはカーソル）
        hlslpp::float3      m_cursor{};              // 進む先を選ぶカーソルの位置
        bool                m_cursorOn   = false;    // カーソルを出しているか
        i32                 m_cursorPick = -1;       // カーソルが合っているマス
        Entity              m_cursorMark{};          // カーソルの輪
        std::vector<float>  m_labelWidths;       // 遺産の名前の幅の半分
        ChoicePanel            m_panel;               // 選ぶ画面
        Sound                  m_sound;               // 音
        Journal                m_journal;             // 旅の記録帳
        JournalView            m_journalView;         // 記録帳の画面
        MemoryView             m_memoryView;          // 記憶の地の画面
        ControlsView           m_controlsView;        // 操作の準備の画面
        CardView               m_cardView;            // 記憶のカードの演出
        std::vector<u32>       m_newCards;            // 今の操作でもらったカード（遺産の番号）
        LedgerView             m_ledger;              // 成績表
        PageTurn               m_turn;                // 場面の切り替え
        Notebook               m_help;                // 操作の一覧
        Hints                  m_hints;               // はじめての人への案内
        std::size_t            m_lesson      = 0;     // はじめての旅の、今の場面
        i32                    m_lessonMonth = 0;     // その場面になった月
        std::size_t            m_lessonOwned = 0;     // その場面になったときに、人が持っていた事業の数
        float                  m_looked      = 0.0f;  // 世界を見渡していた時間（秒）
        bool                   m_knew        = false; // その場面で、遺産を知る画面を開いたか
        std::vector<Entity>    m_lessonNote;          // はじめての旅の付箋と、その上の物
        std::string            m_lessonText;          // 付箋に書いている見出しと文
        bool                   m_lessonEnding = false;    // 付箋を、旅の終わりの場所に置いているか
        bool                   m_closeHelp = false;   // 操作の一覧を閉じるか
        bool                   m_unplugged = false;   // 番の人のコントローラーが抜けて、操作の準備を開いているか
        bool                   m_paused  = false;     // 一休みしているか
        bool                   m_toTitle = false;     // タイトルへ戻るか
        float                  m_worldRatio = 0.0f;   // 見せている世界の修復度（0〜1）
        i32                 m_pendingCard = -1;  // 対象を選んでいる手札（-1 なら選んでいない）
        u32                 m_sellPage    = 0;   // 手放す事業の一覧のページ
        VisitPage           m_visitPage   = VisitPage::Menu;    // 遺産に止まったときに開いている画面
        bool                m_viewDirty = true;  // 表示を合わせ直す必要があるか
    };

}    // namespace LostHeritage
