//----------------------------------------------------------------------------
//! @file   Match.hpp
//! @brief  1試合の進行（ターンのステートマシン）
//! @detail 人も CPU も Submit に Command を渡して進めます。ルールの結果はその場で決まり、
//!         起きたことを GameEvent の列で返すので、表示側は後からそれを演出として再生します。
//!         描画を知らないため、テストや自動対戦では窓を出さずに回せます。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/GameData.hpp"

#include <Tsukino/Core/Math/Random.hpp>
#include <Tsukino/Core/State/StateMachine.hpp>

#include <string>
#include <variant>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 進行の段階です。Await で始まる物と MatchEnd だけが止まり、ほかは次へ自動で進みます。
    enum class Phase {
        TurnStart,         // 手番の始まり
        AwaitAction,       // 【待ち】サイコロを振る
        AwaitMove,         // 【待ち】1マスずつ進む
        Landing,           // 止まった
        Arrival,           // 灯に着いた
        AwaitInvest,       // 【待ち】修復に投資する
        SpaceEffect,       // マスの効果
        TurnEnd,           // 手番の終わり
        MonthEnd,          // 全員の手番が済んだ
        YearSettlement,    // 年末決算
        MatchEnd,          // 【終わり】
    };

    //! サイコロを振る操作です。
    struct RollDice {};
    //! 隣のマスへ1歩進む操作です（直前のマスを指すと、1歩戻る）。
    struct StepTo {
        u32 node;    // 行き先のマス
    };
    //! 1歩戻る操作です。
    struct StepBack {};
    //! 止まるマスを確定する操作です。
    struct ConfirmMove {};
    //! 今いる遺産の修復事業を買う操作です。
    struct BuyProject {
        u32 project;    // 事業の番号
    };
    //! 投資を終える操作です。
    struct EndInvest {};

    //! プレイヤーの操作です。
    using Command = std::variant<RollDice, StepTo, StepBack, ConfirmMove, BuyProject, EndInvest>;

    //! 起きたことの種類です。
    enum class EventType {
        TurnStarted,       // 手番が始まった
        DiceRolled,        // サイコロを振った（amount: 出目）
        Stepped,           // 1歩進んだ・戻った（node: 今のマス）
        CashChanged,       // マスの効果で所持金が変わった（amount: 増減）
        TorchReached,      // 灯に着いた（node: 灯のマス、amount: 賞金）
        TorchMoved,        // 灯が移った（node: 新しい灯のマス）
        ProjectBought,     // 事業を買った（node: 遺産のマス、index: 事業の番号、amount: 費用）
        SoleRestored,      // 1人で全事業をそろえた（node: 遺産のマス）
        MonthStarted,      // 月が変わった
        YearSettled,       // 年末決算（amount: 収益。プレイヤーごとに1つ）
        MatchEnded,        // 試合が終わった
    };

    //! 起きたこと1つです。使わない項目は 0 のままになります。
    struct GameEvent {
        EventType type;          // 種類
        u32       player = 0;    // プレイヤーの番号
        u32       node   = 0;    // マスの番号
        u32       index  = 0;    // 種類ごとの番号
        i64       amount = 0;    // 種類ごとの量
    };

    //! プレイヤー1人の状態です。
    struct PlayerState {
        std::string name;             // 名前
        bool        isCpu = false;    // CPU か
        i64         cash  = 0;        // 所持金（万。負にもなる）
        u32         node  = 0;        // 止まっているマス
    };

    //! 試合の状態です。ここにある値だけで、試合の続きを再現できます。
    struct MatchState {
        Phase                         phase = Phase::TurnStart;    // 進行の段階
        Tsukino::Core::Math::Random   random;                      // 乱数
        std::vector<PlayerState>      players;                     // プレイヤー
        std::vector<std::vector<i32>> owners;                      // [遺産][事業] の持ち主（いなければ -1）
        u32                           currentPlayer = 0;           // 手番のプレイヤー
        u32                           torchNode     = 0;           // 灯のあるマス
        i32                           year          = 1;           // 今の年（1 から）
        i32                           totalYears    = 3;           // 試合の年数
        i32                           month         = 1;           // 今の月（1〜12）
        i32                           dice          = 0;           // サイコロの出目
        std::vector<u32>              path;                        // この手番で通ったマス（先頭は出発したマス）

        //! 残りの歩数を返します。
        //! @return 残りの歩数
        [[nodiscard]] i32 StepsLeft() const { return path.empty() ? 0 : dice - static_cast<i32>(path.size() - 1); }
    };

    //! 操作の結果です。
    struct CommandResult {
        bool                   accepted = false;    // 受け付けたか（false なら状態は変わっていない）
        std::string            reason;              // 受け付けなかった理由
        std::vector<GameEvent> events;              // 起きたこと（起きた順）
    };

    //! 試合の参加者です。
    struct PlayerSetup {
        std::string name;             // 名前
        bool        isCpu = false;    // CPU か
    };

    //! 1試合を進めます。
    class Match {
    public:
        //! 試合を始めます。
        //! @param  [in] data    マスターデータ（試合より長生きすること）
        //! @param  [in] players 参加者（1〜4人）
        //! @param  [in] years   試合の年数（1 以上）
        //! @param  [in] seed    乱数の種。同じ種で同じ操作をすれば、必ず同じ結果になる
        Match(const GameData& data, const std::vector<PlayerSetup>& players, i32 years, Tsukino::u64 seed);

        //! 保存した状態から続きを始めます。
        //! @param  [in] data  マスターデータ（試合より長生きすること）
        //! @param  [in] state 状態（入力待ちの段階で取り出した物）
        Match(const GameData& data, MatchState state);

        //! 手番のプレイヤーの操作を行います。
        //! @param  [in] command 操作
        //! @return 結果
        CommandResult Submit(const Command& command);

        //! 試合の状態を返します。
        //! @return 状態
        [[nodiscard]] const MatchState& State() const noexcept { return m_state; }

        //! マスターデータを返します。
        //! @return マスターデータ
        [[nodiscard]] const GameData& Data() const noexcept { return *m_data; }

        //! 試合の始まりに起きたことを返します。
        //! @return 起きたこと
        [[nodiscard]] const std::vector<GameEvent>& OpeningEvents() const noexcept { return m_openingEvents; }

        //! 手番のプレイヤーを返します。
        //! @return プレイヤー
        [[nodiscard]] const PlayerState& Current() const { return m_state.players[m_state.currentPlayer]; }

        //! 手番のプレイヤーがいる遺産の番号を返します。
        //! @return 遺産の番号（遺産にいなければ -1）
        [[nodiscard]] i32 CurrentHeritage() const { return m_data->board.Node(Current().node).heritage; }

        //! 総資産（所持金＋投資額）を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 総資産（万）
        [[nodiscard]] i64 TotalAssets(u32 player) const;

        //! 遺産の修復度を返します。
        //! @param  [in] heritage 遺産の番号
        //! @return 修復度（0〜100）
        [[nodiscard]] i32 RestorationPercent(u32 heritage) const;

        //! 遺産の全事業を1人で持っている人を返します。
        //! @param  [in] heritage 遺産の番号
        //! @return プレイヤーの番号（いなければ -1）
        [[nodiscard]] i32 SoleRestorer(u32 heritage) const;

        //! 1年分の収益を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 収益（万）
        [[nodiscard]] i64 YearlyIncome(u32 player) const;

        //! 手番のプレイヤーが今その事業を買えるかを返します。
        //! @param  [in] heritage 遺産の番号
        //! @param  [in] project  事業の番号
        //! @return 買えれば true。
        [[nodiscard]] bool CanBuy(u32 heritage, u32 project) const;

    private:
        using Machine = Tsukino::Core::StateMachine<Phase, Match>;

        //! 段階ごとの処理を登録します。
        void ConfigureMachine();

        //! 操作ごとの処理です。
        //! @param  [in] command 操作
        //! @return 受け付けなかった理由（受け付けたら空）
        std::string Handle(const RollDice& command);
        std::string Handle(const StepTo& command);
        std::string Handle(const StepBack& command);
        std::string Handle(const ConfirmMove& command);
        std::string Handle(const BuyProject& command);
        std::string Handle(const EndInvest& command);

        //! 次の段階を予約します。
        //! @param  [in] phase 段階
        void Go(Phase phase) { m_machine.RequestChange(phase); }

        //! 予約された段階へ、入力待ちになるまで進めます。
        void Advance();

        //! 起きたことを記録します。
        //! @param  [in] event 起きたこと
        void Emit(GameEvent event) { m_events.push_back(event); }

        //! 金額に、試合の長さに応じた倍率を掛けます。
        //! @param  [in] amount 金額（万）
        //! @return 倍率を掛けた金額
        [[nodiscard]] i64 Scale(i64 amount) const { return amount * m_data->rules.EconomyPercent(m_state.totalYears) / 100; }

        //! 灯を別の遺産へ移します。
        void MoveTorch();

        //! 手番のプレイヤーを返します。
        //! @return プレイヤー
        PlayerState& Player() { return m_state.players[m_state.currentPlayer]; }

        const GameData*        m_data;             // マスターデータ
        MatchState             m_state;            // 状態
        Machine                m_machine;          // 段階の切り替え
        std::vector<GameEvent> m_events;           // 今の操作で起きたこと
        std::vector<GameEvent> m_openingEvents;    // 試合の始まりに起きたこと
    };

    //! 操作を決める人です。
    class IPlayerAgent {
    public:
        virtual ~IPlayerAgent() = default;

        //! 次の操作を決めます。
        //! @param  [in] match 試合（入力待ちの段階で呼ぶ）
        //! @return 操作
        virtual Command Decide(const Match& match) = 0;
    };

    //! 灯を目指し、資金の半分までで収益率の高い事業を買う CPU です。
    class CpuAgent final : public IPlayerAgent {
    public:
        //! 次の操作を決めます。
        //! @param  [in] match 試合（入力待ちの段階で呼ぶ）
        //! @return 操作
        Command Decide(const Match& match) override;
    };

}    // namespace LostHeritage
