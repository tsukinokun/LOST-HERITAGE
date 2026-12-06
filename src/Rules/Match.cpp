//----------------------------------------------------------------------------
//! @file   Match.cpp
//! @brief  1試合の進行の実装
//----------------------------------------------------------------------------
#include "Rules/Match.hpp"

#include <algorithm>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //----------------------------------------------------------------------------
    //! 試合を始めます。
    //----------------------------------------------------------------------------
    Match::Match(const GameData& data, const std::vector<PlayerSetup>& players, i32 years, Tsukino::u64 seed)
        : m_data(&data) {
        ConfigureMachine();
        m_state.random     = Tsukino::Core::Math::Random(seed);
        m_state.totalYears = std::max(years, 1);
        for(const HeritageData& heritage : data.heritages.Rows()) m_state.owners.emplace_back(heritage.projects.size(), -1);

        // 遺産の番号とマスの番号は同じ（Board::Build が遺産を先に並べる）
        const u32 start = data.heritages.IndexOf(data.rules.startHeritage).value_or(0);
        for(const PlayerSetup& player : players) m_state.players.push_back({player.name, player.isCpu, Scale(data.rules.initialCash), start});

        m_state.torchNode = start;
        MoveTorch();
        m_machine.Start(Phase::TurnStart, *this);
        m_state.phase   = *m_machine.Current();
        m_openingEvents = std::move(m_events);
        m_events.clear();
    }

    //----------------------------------------------------------------------------
    //! 保存した状態から続きを始めます。
    //----------------------------------------------------------------------------
    Match::Match(const GameData& data, MatchState state)
        : m_data(&data)
        , m_state(std::move(state)) {
        ConfigureMachine();
        m_machine.Restore(m_state.phase);
    }

    //----------------------------------------------------------------------------
    //! 段階ごとの処理を登録します。
    //----------------------------------------------------------------------------
    void Match::ConfigureMachine() {
        // 処理は Match を引数で受け取り、this を捕まえない（Match をコピーしても正しく動くように）
        const auto onEnter = [this](Phase phase, void (*function)(Match&)) { m_machine.Configure(phase, {function, {}, {}}); };

        onEnter(Phase::TurnStart, [](Match& m) {
            m.m_state.dice = 0;
            m.m_state.path.clear();
            m.Emit({EventType::TurnStarted, m.m_state.currentPlayer, m.Player().node});
            m.Go(Phase::AwaitAction);
        });

        onEnter(Phase::Landing, [](Match& m) {
            if(m.Player().node == m.m_state.torchNode)
                m.Go(Phase::Arrival);
            else if(m.CurrentHeritage() >= 0)
                m.Go(Phase::AwaitInvest);
            else
                m.Go(Phase::SpaceEffect);
        });

        onEnter(Phase::Arrival, [](Match& m) {
            const RuleSettings& rules  = m.m_data->rules;
            const i64           reward = m.Scale(rules.torchReward + rules.torchRewardPerYear * (m.m_state.year - 1));
            m.Player().cash += reward;
            m.Emit({EventType::TorchReached, m.m_state.currentPlayer, m.m_state.torchNode, 0, reward});
            m.MoveTorch();
            m.Go(Phase::AwaitInvest);
        });

        onEnter(Phase::AwaitInvest, [](Match& m) {
            // 買える物が1つも無ければ、待たずに手番を終える
            const u32 heritage = static_cast<u32>(m.CurrentHeritage());
            for(u32 i = 0; i < m.m_state.owners[heritage].size(); ++i) {
                if(m.CanBuy(heritage, i))
                    return;
            }
            m.Go(Phase::TurnEnd);
        });

        onEnter(Phase::SpaceEffect, [](Match& m) {
            const RuleSettings& rules = m.m_data->rules;
            const SpaceType     type  = m.m_data->board.Node(m.Player().node).type;
            if(type == SpaceType::Income || type == SpaceType::Loss) {
                const bool income = type == SpaceType::Income;
                const i64  base   = m.m_state.random.NextInt(static_cast<i32>(income ? rules.incomeMin : rules.lossMin),
                                                          static_cast<i32>(income ? rules.incomeMax : rules.lossMax));
                const i64  amount = m.Scale((income ? base : -base) * m.m_state.year);
                m.Player().cash += amount;
                m.Emit({EventType::CashChanged, m.m_state.currentPlayer, m.Player().node, 0, amount});
            }
            m.Go(Phase::TurnEnd);
        });

        onEnter(Phase::TurnEnd, [](Match& m) {
            m.m_state.path.clear();
            if(m.m_state.currentPlayer + 1 < m.m_state.players.size()) {
                ++m.m_state.currentPlayer;
                m.Go(Phase::TurnStart);
            } else {
                m.Go(Phase::MonthEnd);
            }
        });

        onEnter(Phase::MonthEnd, [](Match& m) {
            if(m.m_state.month == 12) {
                m.Go(Phase::YearSettlement);
                return;
            }
            ++m.m_state.month;
            m.m_state.currentPlayer = 0;
            m.Emit({EventType::MonthStarted});
            m.Go(Phase::TurnStart);
        });

        onEnter(Phase::YearSettlement, [](Match& m) {
            for(u32 i = 0; i < m.m_state.players.size(); ++i) {
                const i64 income = m.YearlyIncome(i);
                m.m_state.players[i].cash += income;
                m.Emit({EventType::YearSettled, i, 0, 0, income});
            }
            if(m.m_state.year >= m.m_state.totalYears) {
                m.Go(Phase::MatchEnd);
                return;
            }
            ++m.m_state.year;
            m.m_state.month         = 1;
            m.m_state.currentPlayer = 0;
            m.Emit({EventType::MonthStarted});
            m.Go(Phase::TurnStart);
        });

        onEnter(Phase::MatchEnd, [](Match& m) { m.Emit({EventType::MatchEnded}); });
    }

    //----------------------------------------------------------------------------
    //! 手番のプレイヤーの操作を行います。
    //----------------------------------------------------------------------------
    CommandResult Match::Submit(const Command& command) {
        CommandResult result;
        m_events.clear();
        result.reason   = std::visit([this](const auto& c) { return Handle(c); }, command);
        result.accepted = result.reason.empty();
        if(result.accepted)
            Advance();
        result.events = std::move(m_events);
        m_events.clear();
        return result;
    }

    //----------------------------------------------------------------------------
    //! 予約された段階へ、入力待ちになるまで進めます。
    //----------------------------------------------------------------------------
    void Match::Advance() {
        m_machine.ApplyPending(*this);
        m_state.phase = *m_machine.Current();
    }

    //----------------------------------------------------------------------------
    //! サイコロを振ります。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const RollDice&) {
        if(m_state.phase != Phase::AwaitAction)
            return "the dice cannot be rolled now";
        m_state.dice = m_state.random.NextInt(1, m_data->rules.diceSides);
        m_state.path = {Player().node};
        Emit({EventType::DiceRolled, m_state.currentPlayer, Player().node, 0, m_state.dice});
        Go(Phase::AwaitMove);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 隣のマスへ1歩進みます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const StepTo& command) {
        if(m_state.phase != Phase::AwaitMove)
            return "the player cannot move now";
        // 来た道を指したら、1歩の取り消しとして扱う
        if(m_state.path.size() >= 2 && command.node == m_state.path[m_state.path.size() - 2])
            return Handle(StepBack{});
        if(m_state.StepsLeft() <= 0)
            return "no steps are left";
        if(!m_data->board.IsNeighbor(m_state.path.back(), command.node))
            return "the space is not next to the player";
        m_state.path.push_back(command.node);
        Player().node = command.node;
        Emit({EventType::Stepped, m_state.currentPlayer, command.node});
        return {};
    }

    //----------------------------------------------------------------------------
    //! 1歩戻ります。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const StepBack&) {
        if(m_state.phase != Phase::AwaitMove)
            return "the player cannot move now";
        if(m_state.path.size() < 2)
            return "the player has not moved yet";
        m_state.path.pop_back();
        Player().node = m_state.path.back();
        Emit({EventType::Stepped, m_state.currentPlayer, Player().node});
        return {};
    }

    //----------------------------------------------------------------------------
    //! 止まるマスを確定します。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const ConfirmMove&) {
        if(m_state.phase != Phase::AwaitMove)
            return "there is no move to confirm";
        if(m_state.StepsLeft() != 0)
            return "steps are still left";
        Go(Phase::Landing);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 今いる遺産の修復事業を買います。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const BuyProject& command) {
        if(m_state.phase != Phase::AwaitInvest)
            return "the player cannot invest now";
        const u32 heritage = static_cast<u32>(CurrentHeritage());
        if(!CanBuy(heritage, command.project))
            return "the project is sold, too expensive, or does not exist";

        const u32 node = Player().node;
        const i64 cost = m_data->heritages.Rows()[heritage].projects[command.project].cost;
        Player().cash -= cost;
        m_state.owners[heritage][command.project] = static_cast<i32>(m_state.currentPlayer);
        Emit({EventType::ProjectBought, m_state.currentPlayer, node, command.project, cost});
        if(SoleRestorer(heritage) >= 0)
            Emit({EventType::SoleRestored, m_state.currentPlayer, node});
        // 入り直すと、買える物が無くなったときに手番が終わる
        Go(Phase::AwaitInvest);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 投資を終えます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const EndInvest&) {
        if(m_state.phase != Phase::AwaitInvest)
            return "the player is not investing now";
        Go(Phase::TurnEnd);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 灯を別の遺産へ移します。
    //----------------------------------------------------------------------------
    void Match::MoveTorch() {
        // 今の灯を除いた中から選び、番号が今の灯以上なら1つずらす
        const u32 count = static_cast<u32>(m_data->heritages.Rows().size());
        u32       next  = m_state.random.NextIndex(count - 1);
        if(next >= m_state.torchNode)
            ++next;
        m_state.torchNode = next;
        Emit({EventType::TorchMoved, 0, next});
    }

    //----------------------------------------------------------------------------
    //! 総資産を返します。
    //----------------------------------------------------------------------------
    i64 Match::TotalAssets(u32 player) const {
        i64 total = m_state.players[player].cash;
        for(u32 h = 0; h < m_state.owners.size(); ++h) {
            for(u32 p = 0; p < m_state.owners[h].size(); ++p) {
                if(m_state.owners[h][p] == static_cast<i32>(player))
                    total += m_data->heritages.Rows()[h].projects[p].cost;
            }
        }
        return total;
    }

    //----------------------------------------------------------------------------
    //! 遺産の修復度を返します。
    //----------------------------------------------------------------------------
    i32 Match::RestorationPercent(u32 heritage) const {
        const HeritageData& data     = m_data->heritages.Rows()[heritage];
        i64                 invested = 0;
        for(u32 p = 0; p < data.projects.size(); ++p) {
            if(m_state.owners[heritage][p] >= 0)
                invested += data.projects[p].cost;
        }
        return static_cast<i32>(invested * 100 / data.TotalCost());
    }

    //----------------------------------------------------------------------------
    //! 遺産の全事業を1人で持っている人を返します。
    //----------------------------------------------------------------------------
    i32 Match::SoleRestorer(u32 heritage) const {
        const auto& owners = m_state.owners[heritage];
        const bool  same   = std::all_of(owners.begin(), owners.end(), [&](i32 owner) { return owner == owners.front(); });
        return same ? owners.front() : -1;
    }

    //----------------------------------------------------------------------------
    //! 1年分の収益を返します。
    //----------------------------------------------------------------------------
    i64 Match::YearlyIncome(u32 player) const {
        i64 total = 0;
        for(u32 h = 0; h < m_state.owners.size(); ++h) {
            const i64 multiplier = SoleRestorer(h) == static_cast<i32>(player) ? m_data->rules.soleRestorerMultiplier : 1;
            for(u32 p = 0; p < m_state.owners[h].size(); ++p) {
                if(m_state.owners[h][p] != static_cast<i32>(player))
                    continue;
                const ProjectData& project = m_data->heritages.Rows()[h].projects[p];
                total += project.cost * project.yieldPercent / 100 * multiplier;
            }
        }
        return total;
    }

    //----------------------------------------------------------------------------
    //! 手番のプレイヤーが今その事業を買えるかを返します。
    //----------------------------------------------------------------------------
    bool Match::CanBuy(u32 heritage, u32 project) const {
        const auto& projects = m_data->heritages.Rows()[heritage].projects;
        return project < projects.size() && m_state.owners[heritage][project] < 0 && Current().cash >= projects[project].cost;
    }

    //----------------------------------------------------------------------------
    //! 次の操作を決めます。
    //----------------------------------------------------------------------------
    Command CpuAgent::Decide(const Match& match) {
        const MatchState& state = match.State();
        const Board&      board = match.Data().board;

        if(state.phase == Phase::AwaitMove) {
            if(state.StepsLeft() == 0)
                return ConfirmMove{};
            // 灯に最も近付ける道を選ぶ。同じ近さなら、遺産に止まれる方を取る
            std::vector<u32> best;
            u32              bestScore = Board::GraphType::kUnreachable;
            for(auto& path : board.PathsExactly(state.path.front(), static_cast<u32>(state.dice))) {
                const u32 end   = path.back();
                const u32 score = board.Distance(end, state.torchNode) * 2 + (board.Node(end).heritage >= 0 ? 0 : 1);
                if(score < bestScore) {
                    bestScore = score;
                    best      = std::move(path);
                }
            }
            // 同じ計算を毎歩やり直すので、ここまでの道は必ず best の前半と一致する（人から引き継いだ場合だけずれる）
            if(!std::equal(state.path.begin(), state.path.end(), best.begin()))
                return StepBack{};
            return StepTo{best[state.path.size()]};
        }

        if(state.phase == Phase::AwaitInvest) {
            const u32   heritage = static_cast<u32>(match.CurrentHeritage());
            const auto& projects = match.Data().heritages.Rows()[heritage].projects;
            i32         best     = -1;
            for(u32 i = 0; i < projects.size(); ++i) {
                const bool affordable = match.CanBuy(heritage, i) && projects[i].cost <= match.Current().cash / 2;
                if(affordable && (best < 0 || projects[i].yieldPercent > projects[best].yieldPercent))
                    best = static_cast<i32>(i);
            }
            if(best >= 0)
                return BuyProject{static_cast<u32>(best)};
            return EndInvest{};
        }

        return RollDice{};
    }

}    // namespace LostHeritage
