//----------------------------------------------------------------------------
//! @file   Match.cpp
//! @brief  1試合の進行の実装
//----------------------------------------------------------------------------
#include "Rules/Match.hpp"

#include <algorithm>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {

    namespace {
        // 押してから止まるまでに滑るコマ数
        constexpr i32 kDiceSlipMin     = 2;
        constexpr i32 kDiceSlipMax     = 4;
        constexpr i32 kRouletteSlipMin = 9;
        constexpr i32 kRouletteSlipMax = 14;
    }    // namespace

    //----------------------------------------------------------------------------
    //! 試合を始めます。
    //----------------------------------------------------------------------------
    Match::Match(const GameData& data, const std::vector<PlayerSetup>& players, i32 years, Tsukino::u64 seed)
        : m_data(&data) {
        ConfigureMachine();
        m_state.random     = Tsukino::Core::Math::Random(seed);
        m_state.totalYears = std::max(years, 1);
        for(const HeritageData& heritage : data.heritages.Rows()) m_state.owners.emplace_back(heritage.projects.size(), -1);
        m_state.quizzed.assign(data.heritages.Rows().size(), false);

        // 遺産の番号とマスの番号は同じ（Board::Build が遺産を先に並べる）
        const u32 start = data.heritages.IndexOf(data.map.startHeritage).value_or(0);
        for(const PlayerSetup& player : players) m_state.players.push_back({player.name, player.isCpu, Scale(data.rules.initialCash), start, player.style, {}});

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
            m.m_state.dice      = 0;
            m.m_state.cardUsed  = false;
            m.m_state.diceCount = 1;
            m.m_state.fixedDice = 0;
            m.m_state.discount  = 0;
            m.m_state.path.clear();
            m.Emit({EventType::TurnStarted, m.m_state.currentPlayer, m.Player().node});
            m.Go(Phase::AwaitAction);
        });

        onEnter(Phase::Landing, [](Match& m) {
            m.PassShadow();
            HeritageKind kind = HeritageKind::Normal;
            if(m.CurrentHeritage() >= 0) {
                kind = m.m_data->heritages.Rows()[static_cast<u32>(m.CurrentHeritage())].kind;
                m.Emit({EventType::HeritageVisited, m.m_state.currentPlayer, m.Player().node});
            }
            const i32 heritage = m.CurrentHeritage();
            if(kind == HeritageKind::Memory) {
                m.Go(Phase::AwaitListen);
            } else if(kind == HeritageKind::Waiting) {
                m.Go(Phase::ShadowTurn);
            } else if(heritage >= 0 && m.m_state.quizzes && !m.Player().isCpu && !m.m_state.quizzed[static_cast<u32>(heritage)]) {
                // 人が初めて止まった遺産では、先にクイズを出す
                m.MakeQuiz(static_cast<u32>(heritage));
                m.Go(Phase::AwaitQuiz);
            } else {
                m.AfterVisit();
            }
        });

        onEnter(Phase::AwaitQuiz, [](Match&) {});

        onEnter(Phase::AwaitPlaceChoice, [](Match&) {});

        onEnter(Phase::Arrival, [](Match& m) { m.StartRoulette(RouletteKind::Torch); });

        onEnter(Phase::AwaitInvest, [](Match& m) {
            // 人は、買える物が無くても遺産の状況と説明を見られるように待つ
            if(!m.Player().isCpu && m.CurrentHeritage() >= 0)
                return;
            // CPU は、買える物が1つも無ければ、待たずに次へ進む
            const u32 heritage = static_cast<u32>(m.CurrentHeritage());
            for(u32 i = 0; i < m.m_state.owners[heritage].size(); ++i) {
                if(m.CanBuy(heritage, i))
                    return;
            }
            m.Go(Phase::ShadowTurn);
        });

        onEnter(Phase::SpaceEffect, [](Match& m) {
            const SpaceType type = m.m_data->board.Node(m.Player().node).type;
            if(type == SpaceType::Income || type == SpaceType::Bonus || type == SpaceType::Loss) {
                m.StartRoulette(type == SpaceType::Loss ? RouletteKind::Loss : RouletteKind::Income);
                return;
            }
            // 起こせる出来事が無ければ、代わりにカードを引く
            if(type == SpaceType::Card || (type == SpaceType::Event && !m.StartWorldEvent()))
                m.DrawCard(m.m_state.currentPlayer);
            m.Go(Phase::ShadowTurn);
        });

        onEnter(Phase::ShadowTurn, [](Match& m) {
            if(m.m_state.shadowPlayer == static_cast<i32>(m.m_state.currentPlayer) && !m.m_state.shadowResting)
                m.ShadowMischief();
            m.Go(Phase::AwaitSell);
        });

        onEnter(Phase::AwaitSell, [](Match& m) {
            // 負債が無いか、手放せる物が無ければ、待たずに手番を終える
            if(m.Player().cash >= 0 || m.OwnedProjects(m.m_state.currentPlayer).empty())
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
            m.m_state.monthDiscount = 0;
            m.m_state.shadowResting = false;
            m.Emit({EventType::MonthStarted});
            m.Bless();
            if(m.m_state.random.NextInt(1, 100) <= m.m_data->rules.eventPercent)
                m.StartWorldEvent();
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
            m.m_state.currentPlayer = 0;
            if(!m.m_state.lingering && m.IsEverythingRestored())
                m.Go(Phase::AwaitFarewell);
            else
                m.StartYear();
        });

        onEnter(Phase::AwaitListen, [](Match&) {});

        onEnter(Phase::AwaitFarewell, [](Match&) {});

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
    //! 次の年を始めます。
    //----------------------------------------------------------------------------
    void Match::StartYear() {
        ++m_state.year;
        m_state.month         = 1;
        m_state.currentPlayer = 0;
        m_state.monthDiscount = 0;
        m_state.shadowResting = false;
        Emit({EventType::MonthStarted});
        Bless();
        Go(Phase::TurnStart);
    }

    //----------------------------------------------------------------------------
    //! 盤をすべて修復し終えた後の、旅を終えるか続けるかを決めます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const Farewell& command) {
        if(m_state.phase != Phase::AwaitFarewell)
            return "the journey cannot be ended now";
        m_state.lingering = !command.end;
        if(command.end)
            Go(Phase::MatchEnd);
        else
            StartYear();
        return {};
    }

    //----------------------------------------------------------------------------
    //! 記憶の地で、聴くか先へ進みます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const Listen& command) {
        if(m_state.phase != Phase::AwaitListen)
            return "there is nothing to listen to";
        if(command.listen) {
            Emit({EventType::MemoryHeard, m_state.currentPlayer, Player().node});
            // 覚えていることが、忘却を遠ざける
            if(m_state.shadowPlayer == static_cast<i32>(m_state.currentPlayer)) {
                m_state.shadowPlayer = -1;
                Emit({EventType::ShadowLeft, m_state.currentPlayer});
            }
        }
        Go(Phase::ShadowTurn);
        return {};
    }

    //----------------------------------------------------------------------------
    //! クイズに答えます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const AnswerQuiz& command) {
        if(m_state.phase != Phase::AwaitQuiz)
            return "there is no quiz to answer";
        if(command.choice >= m_state.quiz.choices.size())
            return "the choice is out of range";
        const bool right                        = command.choice == m_state.quiz.answer;
        m_state.quizzed[m_state.quiz.heritage] = true;
        Emit({EventType::QuizAnswered, m_state.currentPlayer, Player().node, command.choice, right ? 1 : 0});
        if(right)
            ChangeCash(EventType::CashGiven, m_state.currentPlayer, QuizReward());
        AfterVisit();
        return {};
    }

    //----------------------------------------------------------------------------
    //! 遺産に止まった後の続きへ進みます。
    //----------------------------------------------------------------------------
    void Match::AfterVisit() {
        if(Player().node == m_state.torchNode)
            Go(Phase::Arrival);
        else if(CurrentHeritage() >= 0)
            Go(StartPlaceEvent() ? Phase::AwaitPlaceChoice : Phase::AwaitInvest);
        else
            Go(Phase::SpaceEffect);
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事で、どうするかを選びます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const ChoosePlace& command) {
        if(m_state.phase != Phase::AwaitPlaceChoice || m_state.placeEvent < 0)
            return "there is nothing to choose";
        const PlaceEventData& event = m_data->placeEvents.Rows()[static_cast<u32>(m_state.placeEvent)];
        if(command.choice >= event.choices.size())
            return "the choice is out of range";
        Emit({EventType::PlaceChosen, m_state.currentPlayer, Player().node, static_cast<u32>(m_state.placeEvent), command.choice});
        m_state.placeEvent = -1;
        ApplyPlaceEffects(event.choices[command.choice].effects);
        Go(Phase::AwaitInvest);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 今いる遺産の出来事を抽選します。
    //----------------------------------------------------------------------------
    bool Match::StartPlaceEvent() {
        const u32        heritage = static_cast<u32>(CurrentHeritage());
        std::vector<u32> candidates;
        for(const u32 e : m_data->placeEventsOf[heritage]) {
            if(m_data->PlaceEventIn(e, heritage, m_state.month))
                candidates.push_back(e);
        }
        // 当てはまる出来事が無ければ乱数を使わない（出来事の無い遺産で、試合の流れが変わらないように）
        if(candidates.empty())
            return false;
        const u32 index = candidates[static_cast<std::size_t>(m_state.random.NextInt(0, static_cast<i32>(candidates.size()) - 1))];
        const PlaceEventData& event = m_data->placeEvents.Rows()[index];
        if(m_state.random.NextInt(1, 100) > event.percent)
            return false;
        Emit({EventType::PlaceEvent, m_state.currentPlayer, Player().node, index});
        if(!event.choices.empty()) {
            m_state.placeEvent = static_cast<i32>(index);
            return true;
        }
        ApplyPlaceEffects(event.effects);
        return false;
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事の効果を起こします。
    //----------------------------------------------------------------------------
    void Match::ApplyPlaceEffects(const std::vector<PlaceEffectData>& effects) {
        const u32 heritage = static_cast<u32>(CurrentHeritage());
        const u32 player   = m_state.currentPlayer;
        const auto noted   = [&](const PlaceEffectData& effect) { Emit({EventType::PlaceEffected, player, Player().node, static_cast<u32>(effect.kind), effect.amount}); };
        for(const PlaceEffectData& effect : effects) {
            switch(effect.kind) {
                case PlaceEffect::Cash: ChangeCash(EventType::CashGiven, player, PlaceCash(effect.amount)); break;
                case PlaceEffect::Card:
                    for(i64 i = 0; i < effect.amount; ++i) DrawCard(player);
                    break;
                case PlaceEffect::Discount:
                    m_state.discount = static_cast<i32>(std::min<i64>(m_state.discount + effect.amount, 90));
                    noted(effect);
                    break;
                case PlaceEffect::Yield: {
                    std::vector<i64> invested(m_state.players.size(), 0);
                    for(u32 p = 0; p < m_state.owners[heritage].size(); ++p) {
                        if(const i32 owner = m_state.owners[heritage][p]; owner >= 0)
                            invested[static_cast<u32>(owner)] += m_data->heritages.Rows()[heritage].projects[p].cost;
                    }
                    noted(effect);
                    for(u32 i = 0; i < invested.size(); ++i) {
                        if(const i64 amount = invested[i] * effect.amount / 100; amount != 0)
                            ChangeCash(EventType::CashGiven, i, amount);
                    }
                    break;
                }
                case PlaceEffect::Slow:
                    Player().slowed = true;
                    noted(effect);
                    break;
                case PlaceEffect::Dice:
                    Player().boost += static_cast<i32>(effect.amount);
                    noted(effect);
                    break;
            }
        }
    }

    //----------------------------------------------------------------------------
    //! 今いる遺産のクイズを作ります。問いと答えは表から組み立てるので、書き間違いが入らない。
    //----------------------------------------------------------------------------
    void Match::MakeQuiz(u32 heritage) {
        const auto&         rows = m_data->heritages.Rows();
        const HeritageData& self = rows[heritage];
        auto&               rng  = m_state.random;
        Quiz                quiz;
        quiz.heritage = heritage;

        // 出せる問いを集める
        std::vector<QuizKind> kinds;
        std::vector<std::string> places;    // ほかの遺産のある国（同じ地域を先に）
        if(!self.place.empty()) {
            for(const bool same : {true, false}) {
                for(const HeritageData& other : rows) {
                    if((other.region == self.region) == same && !other.place.empty() && other.place.find(self.place) == std::string::npos
                       && self.place.find(other.place) == std::string::npos && std::find(places.begin(), places.end(), other.place) == places.end())
                        places.push_back(other.place);
                }
                if(places.size() >= 3)
                    break;
            }
            if(places.size() >= 3)
                kinds.push_back(QuizKind::Place);
        }
        if(!self.criteria.empty() && self.criteria.size() <= m_data->criteria.Rows().size() - 3)
            kinds.push_back(QuizKind::Criterion);
        kinds.push_back(QuizKind::Category);
        quiz.kind = kinds[static_cast<std::size_t>(rng.NextInt(0, static_cast<i32>(kinds.size()) - 1))];

        // 正解と、ほかの選択肢
        std::string              right;
        std::vector<std::string> others;
        const auto               criterion = [this](const std::string& id) { return "(" + id + ") " + m_data->criteria.Find(id)->label; };
        switch(quiz.kind) {
            case QuizKind::Place:
                right = self.place;
                // 同じ地域の国を多めに混ぜる
                for(std::size_t i = 0; i < places.size() && others.size() < 3; ++i) {
                    const std::size_t pick = i + static_cast<std::size_t>(rng.NextInt(0, static_cast<i32>(std::min<std::size_t>(places.size() - i, 6)) - 1));
                    std::swap(places[i], places[pick]);
                    others.push_back(places[i]);
                }
                break;
            case QuizKind::Criterion: {
                quiz.criterion = self.criteria[static_cast<std::size_t>(rng.NextInt(0, static_cast<i32>(self.criteria.size()) - 1))];
                right          = criterion(quiz.criterion);
                std::vector<std::string> rest;
                for(const CriterionData& row : m_data->criteria.Rows()) {
                    if(std::find(self.criteria.begin(), self.criteria.end(), row.id) == self.criteria.end())
                        rest.push_back(criterion(row.id));
                }
                while(others.size() < 3) {
                    const std::size_t pick = static_cast<std::size_t>(rng.NextInt(0, static_cast<i32>(rest.size()) - 1));
                    others.push_back(rest[pick]);
                    rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(pick));
                }
                break;
            }
            case QuizKind::Category:
                right  = self.category == "natural" ? "自然遺産" : self.category == "mixed" ? "複合遺産" : "文化遺産";
                for(const char* name : {"文化遺産", "自然遺産", "複合遺産"}) {
                    if(right != name)
                        others.push_back(name);
                }
                break;
        }
        // 正解の場所を混ぜる
        quiz.choices = std::move(others);
        quiz.answer  = static_cast<u32>(rng.NextInt(0, static_cast<i32>(quiz.choices.size())));
        quiz.choices.insert(quiz.choices.begin() + quiz.answer, right);
        m_state.quiz = std::move(quiz);
    }

    //----------------------------------------------------------------------------
    //! サイコロを振ります。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const RollDice& command) {
        if(m_state.phase != Phase::AwaitAction)
            return "the dice cannot be rolled now";
        if(std::any_of(command.stops.begin(), command.stops.end(), [](i32 stop) { return stop < 0; }))
            return "a stop must not be negative";
        m_state.diceFaces.clear();
        const std::vector<Spin> dice = MakeDice(m_state.random);
        for(std::size_t i = 0; i < dice.size(); ++i) m_state.diceFaces.push_back(dice[i].Result(i < command.stops.size() ? command.stops[i] : 0) + 1);
        if(m_state.fixedDice > 0)
            m_state.diceFaces = {m_state.fixedDice};
        m_state.dice = 0;
        for(const i32 face : m_state.diceFaces) m_state.dice += face;
        m_state.dice += Player().boost;
        Player().boost  = 0;
        Player().slowed = false;
        m_state.path = {Player().node};
        Emit({EventType::DiceRolled, m_state.currentPlayer, Player().node, 0, m_state.dice});
        Go(Phase::AwaitMove);
        return {};
    }

    //----------------------------------------------------------------------------
    //! ルーレットを止めます。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const StopRoulette& command) {
        if(m_state.phase != Phase::AwaitRoulette)
            return "the roulette is not spinning";
        if(command.stop < 0)
            return "a stop must not be negative";
        const std::vector<i64> amounts = RouletteAmounts();
        const Spin             spin    = Spin::Make(m_state.random, static_cast<i32>(amounts.size()), kRouletteSlipMin, kRouletteSlipMax);
        const i64              amount  = amounts[static_cast<std::size_t>(spin.Result(command.stop))];
        if(m_state.roulette != RouletteKind::Torch) {
            ChangeCash(EventType::CashChanged, m_state.currentPlayer, amount);
            Go(Phase::ShadowTurn);
            return {};
        }
        Player().cash += amount;
        Emit({EventType::TorchReached, m_state.currentPlayer, m_state.torchNode, 0, amount});
        AttachShadow();
        MoveTorch();
        Go(Phase::AwaitInvest);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 手番のプレイヤーがこれから振るサイコロを返します。
    //----------------------------------------------------------------------------
    std::vector<Spin> Match::DiceSpins() const {
        auto random = m_state.random;    // 先を覗くだけなので、写しを進める
        return MakeDice(random);
    }

    //----------------------------------------------------------------------------
    //! サイコロを乱数から作ります。
    //----------------------------------------------------------------------------
    std::vector<Spin> Match::MakeDice(Tsukino::Core::Math::Random& random) const {
        std::vector<Spin> dice;
        if(m_state.fixedDice > 0)
            return dice;
        const i32 sides = Current().slowed ? (m_data->rules.diceSides + 1) / 2 : m_data->rules.diceSides;
        for(i32 i = 0; i < m_state.diceCount; ++i) dice.push_back(Spin::Make(random, sides, kDiceSlipMin, kDiceSlipMax));
        return dice;
    }

    //----------------------------------------------------------------------------
    //! 今回しているルーレットを返します。
    //----------------------------------------------------------------------------
    Spin Match::RouletteSpin() const {
        auto random = m_state.random;    // 先を覗くだけなので、写しを進める
        return Spin::Make(random, static_cast<i32>(RoulettePercents().size()), kRouletteSlipMin, kRouletteSlipMax);
    }

    //----------------------------------------------------------------------------
    //! ルーレットの面ごとの百分率を返します。
    //----------------------------------------------------------------------------
    const std::vector<i64>& Match::RoulettePercents() const {
        const RuleSettings& rules = m_data->rules;
        return m_state.roulette == RouletteKind::Income ? rules.rouletteIncome : m_state.roulette == RouletteKind::Loss ? rules.rouletteLoss : rules.rouletteTorch;
    }

    //----------------------------------------------------------------------------
    //! 今回しているルーレットの、面ごとの金額を返します。
    //----------------------------------------------------------------------------
    std::vector<i64> Match::RouletteAmounts() const {
        const RuleSettings& rules = m_data->rules;
        i64                 base  = 0;    // 百分率が 100 のときの金額
        switch(m_state.roulette) {
            case RouletteKind::Income:
                base = (rules.incomeMin + rules.incomeMax) / 2 * Growth();
                if(m_data->board.Node(Current().node).type == SpaceType::Bonus)
                    base *= 2;
                break;
            case RouletteKind::Loss: base = -(rules.lossMin + rules.lossMax) / 2 * Growth(); break;
            case RouletteKind::Torch: base = rules.torchReward + rules.torchRewardPerYear * (Growth() - 1); break;
        }
        std::vector<i64> amounts;
        for(const i64 percent : RoulettePercents()) amounts.push_back(Scale(base) * percent / 100);
        return amounts;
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
        const i64 cost = Price(heritage, command.project);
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
        Go(Phase::ShadowTurn);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 灯を別の遺産へ移します。
    //----------------------------------------------------------------------------
    void Match::MoveTorch() {
        // 広い盤で遠すぎて着けなくならないように、みんなの近くから選ぶ
        const u32        count = static_cast<u32>(m_data->heritages.Rows().size());
        std::vector<std::pair<u32, u32>> choices;    // みんなからのマス数の合計と、遺産の番号
        for(u32 i = 0; i < count; ++i) {
            if(i == m_state.torchNode || m_data->heritages.Rows()[i].kind != HeritageKind::Normal)
                continue;
            u32 sum = 0;
            for(const PlayerState& player : m_state.players) sum += m_data->board.Distance(i, player.node);
            choices.push_back({sum, i});
        }
        std::sort(choices.begin(), choices.end());
        // みんなが散らばっていて近くに無いときは、いちばん近い数件から選ぶ
        constexpr std::size_t kFewest = 8;
        const u32             range   = m_data->rules.torchRange * static_cast<u32>(m_state.players.size());
        while(choices.size() > kFewest && choices.back().first > range) choices.pop_back();
        const u32 next = choices[m_state.random.NextIndex(static_cast<u32>(choices.size()))].second;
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
        return data.projects.empty() ? 0 : static_cast<i32>(invested * 100 / data.TotalCost());
    }

    //----------------------------------------------------------------------------
    //! 人のプレイヤーが「記憶のカード」をもらえる遺産かを返します。
    //----------------------------------------------------------------------------
    bool Match::EarnsCard(u32 heritage) const {
        const auto& owners = m_state.owners[heritage];
        return RestorationPercent(heritage) == 100 && std::any_of(owners.begin(), owners.end(), [this](i32 owner) { return !m_state.players[static_cast<u32>(owner)].isCpu; });
    }

    //----------------------------------------------------------------------------
    //! 盤のすべての遺産を修復し終えたかを返します。
    //----------------------------------------------------------------------------
    bool Match::IsEverythingRestored() const {
        return std::all_of(m_state.owners.begin(), m_state.owners.end(), [](const auto& projects) { return std::none_of(projects.begin(), projects.end(), [](i32 owner) { return owner < 0; }); });
    }

    //----------------------------------------------------------------------------
    //! 遺産の全事業を1人で持っている人を返します。
    //----------------------------------------------------------------------------
    i32 Match::SoleRestorer(u32 heritage) const {
        const auto& owners = m_state.owners[heritage];
        if(owners.empty())
            return -1;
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
        return project < projects.size() && m_state.owners[heritage][project] < 0 && Current().cash >= Price(heritage, project);
    }

    //----------------------------------------------------------------------------
    //! 手番のプレイヤーがその事業を買うときの値段を返します。
    //----------------------------------------------------------------------------
    i64 Match::Price(u32 heritage, u32 project) const {
        return m_data->heritages.Rows()[heritage].projects[project].cost * (100 - Discount()) / 100;
    }

    //----------------------------------------------------------------------------
    //! 事業を手放したときに戻る金額を返します。
    //----------------------------------------------------------------------------
    i64 Match::Refund(u32 heritage, u32 project) const {
        return m_data->heritages.Rows()[heritage].projects[project].cost * m_data->rules.sellPercent / 100;
    }

    //----------------------------------------------------------------------------
    //! プレイヤーが持つ事業を返します。
    //----------------------------------------------------------------------------
    std::vector<SellProject> Match::OwnedProjects(u32 player) const {
        std::vector<SellProject> owned;
        for(u32 h = 0; h < m_state.owners.size(); ++h) {
            for(u32 p = 0; p < m_state.owners[h].size(); ++p) {
                if(m_state.owners[h][p] == static_cast<i32>(player))
                    owned.push_back({h, p});
            }
        }
        const auto& rows = m_data->heritages.Rows();
        std::stable_sort(owned.begin(), owned.end(), [&](const SellProject& a, const SellProject& b) {
            return rows[a.heritage].projects[a.project].cost < rows[b.heritage].projects[b.project].cost;
        });
        return owned;
    }

    //----------------------------------------------------------------------------
    //! 手番のプレイヤーがそのカードを今使えない理由を返します。
    //----------------------------------------------------------------------------
    std::string Match::WhyNotUse(const UseCard& command) const {
        if(m_state.phase != Phase::AwaitAction)
            return "cards cannot be used now";
        if(m_state.cardUsed)
            return "a card has already been used this turn";
        if(command.slot >= Current().cards.size())
            return "the card does not exist";
        const CardData& card = m_data->cards.Rows()[Current().cards[command.slot]];
        if(card.effect == CardEffect::Banish && m_state.shadowPlayer != static_cast<i32>(m_state.currentPlayer))
            return "the shadow is not on the player";
        if(card.TargetsPlayer() && (command.target >= m_state.players.size() || command.target == m_state.currentPlayer))
            return "the target must be another player";
        if(card.effect == CardEffect::Choose && (command.target < 1 || command.target > static_cast<u32>(m_data->rules.diceSides)))
            return "the number is not on the dice";
        return {};
    }

    //----------------------------------------------------------------------------
    //! 手番のプレイヤーが、対象を選べばそのカードを今使えるかを返します。
    //----------------------------------------------------------------------------
    bool Match::CanUse(u32 slot) const {
        // 自分以外の誰か、または出目の 1。どの対象でも、使えるかどうかは同じ
        const bool choose = slot < Current().cards.size() && m_data->cards.Rows()[Current().cards[slot]].effect == CardEffect::Choose;
        return WhyNotUse({slot, choose ? 1u : (m_state.currentPlayer == 0 ? 1u : 0u)}).empty();
    }

    //----------------------------------------------------------------------------
    //! 手札のカードを使います。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const UseCard& command) {
        if(std::string reason = WhyNotUse(command); !reason.empty())
            return reason;
        const u32       index = Player().cards[command.slot];
        const CardData& card  = m_data->cards.Rows()[index];
        Player().cards.erase(Player().cards.begin() + command.slot);
        m_state.cardUsed = true;
        Emit({EventType::CardUsed, m_state.currentPlayer, Player().node, index, command.target});

        switch(card.effect) {
            case CardEffect::Dice: m_state.diceCount = static_cast<i32>(card.amount); break;
            case CardEffect::Choose: m_state.fixedDice = static_cast<i32>(command.target); break;
            case CardEffect::Warp: {
                // 今いる遺産は除く
                const u32 count = static_cast<u32>(m_state.owners.size());
                const u32 here  = Player().node;
                u32       next  = m_state.random.NextIndex(here < count ? count - 1 : count);
                if(next >= here)
                    ++next;
                Player().node = next;
                Emit({EventType::Teleported, m_state.currentPlayer, next});
                Go(Phase::Landing);
                break;
            }
            case CardEffect::Swap: {
                PlayerState& other = m_state.players[command.target];
                std::swap(Player().node, other.node);
                Emit({EventType::Teleported, m_state.currentPlayer, Player().node});
                Emit({EventType::Teleported, command.target, other.node});
                break;
            }
            case CardEffect::Cash: ChangeCash(EventType::CashGiven, m_state.currentPlayer, Scale(card.amount * Growth())); break;
            case CardEffect::Discount: m_state.discount = static_cast<i32>(card.amount); break;
            case CardEffect::Banish:
                m_state.shadowPlayer = static_cast<i32>(command.target);
                Emit({EventType::ShadowMoved, command.target});
                break;
            case CardEffect::Slow: m_state.players[command.target].slowed = true; break;
            case CardEffect::Shield: ++Player().shields; break;
            case CardEffect::Yield:
                if(const i64 amount = Invested(m_state.currentPlayer) * card.amount / 100; amount > 0)
                    ChangeCash(EventType::CashGiven, m_state.currentPlayer, amount);
                break;
            case CardEffect::Toll: {
                // 相手の所持金より多くは取らない
                const i64 amount = std::min(Scale(card.amount * Growth()), std::max<i64>(m_state.players[command.target].cash, 0));
                if(amount > 0) {
                    ChangeCash(EventType::CashGiven, command.target, -amount);
                    ChangeCash(EventType::CashGiven, m_state.currentPlayer, amount);
                }
                break;
            }
        }
        return {};
    }

    //----------------------------------------------------------------------------
    //! 事業を手放します。
    //----------------------------------------------------------------------------
    std::string Match::Handle(const SellProject& command) {
        if(m_state.phase != Phase::AwaitSell)
            return "projects cannot be sold now";
        if(command.heritage >= m_state.owners.size() || command.project >= m_state.owners[command.heritage].size()
           || m_state.owners[command.heritage][command.project] != static_cast<i32>(m_state.currentPlayer))
            return "the player does not own the project";
        m_state.owners[command.heritage][command.project] = -1;
        const i64 refund = Refund(command.heritage, command.project);
        Player().cash += refund;
        Emit({EventType::ProjectSold, m_state.currentPlayer, command.heritage, command.project, refund});
        // 入り直すと、負債が無くなったときに手番が終わる
        Go(Phase::AwaitSell);
        return {};
    }

    //----------------------------------------------------------------------------
    //! 所持金を変え、起きたこととして記録します。
    //----------------------------------------------------------------------------
    void Match::ChangeCash(EventType type, u32 player, i64 amount) {
        m_state.players[player].cash += amount;
        Emit({type, player, m_state.players[player].node, 0, amount});
    }

    //----------------------------------------------------------------------------
    //! カードを1枚引きます。
    //----------------------------------------------------------------------------
    void Match::DrawCard(u32 player) {
        auto& hand = m_state.players[player].cards;
        if(hand.size() >= static_cast<std::size_t>(std::max(m_data->rules.handLimit, 0))) {
            Emit({EventType::HandFull, player});
            return;
        }
        std::vector<i32> weights;
        for(const CardData& card : m_data->cards.Rows()) weights.push_back(card.weight);
        hand.push_back(m_state.random.NextWeighted(weights));
        Emit({EventType::CardDrawn, player, m_state.players[player].node, hand.back()});
    }

    //----------------------------------------------------------------------------
    //! 影が灯から最も遠い人に憑きます。
    //----------------------------------------------------------------------------
    void Match::AttachShadow() {
        // 同じ遠さなら、次に手番が来る人
        const u32 count    = static_cast<u32>(m_state.players.size());
        u32       farthest = m_state.currentPlayer;
        for(u32 i = 1; i < count; ++i) {
            const u32 player = (m_state.currentPlayer + i) % count;
            if(farthest == m_state.currentPlayer
               || m_data->board.Distance(m_state.players[player].node, m_state.torchNode)
                      > m_data->board.Distance(m_state.players[farthest].node, m_state.torchNode))
                farthest = player;
        }
        if(farthest == m_state.currentPlayer || m_state.shadowPlayer == static_cast<i32>(farthest))
            return;
        m_state.shadowPlayer = static_cast<i32>(farthest);
        Emit({EventType::ShadowMoved, farthest});
    }

    //----------------------------------------------------------------------------
    //! 影が通り道の人に移ります。
    //----------------------------------------------------------------------------
    void Match::PassShadow() {
        if(m_state.shadowPlayer != static_cast<i32>(m_state.currentPlayer))
            return;
        for(std::size_t step = m_state.path.size(); step-- > 1;) {
            for(u32 i = 0; i < m_state.players.size(); ++i) {
                if(i == m_state.currentPlayer || m_state.players[i].node != m_state.path[step])
                    continue;
                m_state.shadowPlayer = static_cast<i32>(i);
                Emit({EventType::ShadowMoved, i});
                return;
            }
        }
    }

    //----------------------------------------------------------------------------
    //! 影がいたずらをします。
    //----------------------------------------------------------------------------
    void Match::ShadowMischief() {
        const RuleSettings& rules = m_data->rules;
        const u32           player = m_state.currentPlayer;
        if(m_state.players[player].shields > 0) {
            --m_state.players[player].shields;
            Emit({EventType::ShadowWarded, player});
            return;
        }
        const auto          owned = OwnedProjects(player);
        const u32           kind  = m_state.random.NextWeighted(
            std::vector<i32>{rules.shadowTaxWeight, owned.empty() ? 0 : rules.shadowWeatherWeight, rules.shadowIdleWeight});
        if(kind == 0) {
            const i64 tax = m_state.random.NextInt(static_cast<i32>(rules.shadowTaxMin), static_cast<i32>(rules.shadowTaxMax));
            ChangeCash(EventType::ShadowTook, player, -Scale(tax * Growth()));
        } else if(kind == 1) {
            // 風化するのは、いちばん小さな事業
            m_state.owners[owned.front().heritage][owned.front().project] = -1;
            Emit({EventType::ShadowWeathered, player, owned.front().heritage, owned.front().project});
        } else {
            Emit({EventType::ShadowIdled, player});
        }
    }

    //----------------------------------------------------------------------------
    //! その月の季節の恵みを抽選します。
    //----------------------------------------------------------------------------
    void Match::Bless() {
        const u32 count = static_cast<u32>(m_state.players.size());
        for(u32 b = 0; b < m_data->blessings.Rows().size(); ++b) {
            // 持ち主のいる、当てはまる遺産と、そこへの投資額
            std::vector<u32> places;
            std::vector<i32> weights;
            for(const u32 heritage : m_data->blessed[b]) {
                if(!m_data->BlessesIn(b, heritage, m_state.month))
                    continue;
                i64 invested = 0;
                for(u32 p = 0; p < m_state.owners[heritage].size(); ++p) {
                    if(m_state.owners[heritage][p] >= 0)
                        invested += m_data->heritages.Rows()[heritage].projects[p].cost;
                }
                if(invested > 0) {
                    places.push_back(heritage);
                    weights.push_back(static_cast<i32>(std::min<i64>(invested, 1'000'000)));
                }
            }
            // 持ち主がいなければ乱数を使わない
            if(places.empty() || m_state.random.NextInt(1, 100) > m_data->blessings.Rows()[b].percent)
                continue;
            const u32 heritage = places[m_state.random.NextWeighted(weights)];
            Emit({EventType::Blessing, 0, heritage, b, 0});
            std::vector<i64> invested(count, 0);
            for(u32 p = 0; p < m_state.owners[heritage].size(); ++p) {
                if(const i32 owner = m_state.owners[heritage][p]; owner >= 0)
                    invested[static_cast<u32>(owner)] += m_data->heritages.Rows()[heritage].projects[p].cost;
            }
            for(u32 i = 0; i < count; ++i) {
                if(const i64 amount = invested[i] * m_data->blessings.Rows()[b].amount / 100; amount > 0)
                    ChangeCash(EventType::CashGiven, i, amount);
            }
        }
    }

    //----------------------------------------------------------------------------
    //! 世界の出来事を起こします。
    //----------------------------------------------------------------------------
    bool Match::StartWorldEvent() {
        std::vector<i32> weights;
        for(const WorldEventData& event : m_data->events.Rows()) weights.push_back(event.weight);
        const u32             index = m_state.random.NextWeighted(weights);
        const WorldEventData& event = m_data->events.Rows()[index];
        const u32             count = static_cast<u32>(m_state.players.size());

        // 地域の出来事は、誰かが投資している地域から選ぶ
        std::vector<i64> invested;
        i64              region = -1;
        if(event.effect == WorldEffect::RegionBonus || event.effect == WorldEffect::RegionLoss) {
            std::vector<std::vector<i64>> byRegion(m_data->regions.size(), std::vector<i64>(count, 0));
            std::vector<i32>              chances(m_data->regions.size(), 0);
            for(u32 player = 0; player < count; ++player) {
                for(const SellProject& owned : OwnedProjects(player)) {
                    const HeritageData& heritage = m_data->heritages.Rows()[owned.heritage];
                    const auto          r = std::find(m_data->regions.begin(), m_data->regions.end(), heritage.region) - m_data->regions.begin();
                    byRegion[r][player] += heritage.projects[owned.project].cost;
                    chances[r] = 1;
                }
            }
            if(std::find(chances.begin(), chances.end(), 1) == chances.end())
                return false;
            region   = m_state.random.NextWeighted(chances);
            invested = byRegion[static_cast<std::size_t>(region)];
        }

        Emit({EventType::WorldEvent, 0, 0, index, region});
        switch(event.effect) {
            case WorldEffect::CashAll:
                for(u32 i = 0; i < count; ++i) ChangeCash(EventType::CashGiven, i, Scale(event.amount * Growth()));
                break;
            case WorldEffect::CashLast: {
                u32 last = 0;
                for(u32 i = 1; i < count; ++i) {
                    if(TotalAssets(i) < TotalAssets(last))
                        last = i;
                }
                ChangeCash(EventType::CashGiven, last, Scale(event.amount * Growth()));
                break;
            }
            case WorldEffect::RegionBonus:
            case WorldEffect::RegionLoss:
                for(u32 i = 0; i < count; ++i) {
                    if(const i64 amount = invested[i] * event.amount / 100; amount > 0)
                        ChangeCash(EventType::CashGiven, i, event.effect == WorldEffect::RegionBonus ? amount : -amount);
                }
                break;
            case WorldEffect::TorchMoves: MoveTorch(); break;
            case WorldEffect::CardAll:
                for(u32 i = 0; i < count; ++i) DrawCard(i);
                break;
            case WorldEffect::DiscountAll: m_state.monthDiscount = static_cast<i32>(event.amount); break;
            case WorldEffect::ShadowRest: m_state.shadowResting = true; break;
            case WorldEffect::YieldAll:
                for(u32 i = 0; i < count; ++i) {
                    if(const i64 amount = Invested(i) * event.amount / 100; amount > 0)
                        ChangeCash(EventType::CashGiven, i, amount);
                }
                break;
            case WorldEffect::DiceAll:
                for(PlayerState& player : m_state.players) player.boost += static_cast<i32>(event.amount);
                break;
        }
        return true;
    }

}    // namespace LostHeritage
