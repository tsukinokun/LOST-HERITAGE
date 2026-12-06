//----------------------------------------------------------------------------
//! @file   RulesTests.cpp
//! @brief  ルールの単体テストと自動対戦
//----------------------------------------------------------------------------
#include "Rules/Match.hpp"

#include <Tsukino/Core/Testing/UnitTest.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace LostHeritage;

namespace {
    // 実データ。テストの間は変わらない
    const GameData& RealData() {
        static const GameData s_Data = [] {
            GameData data;
            CHECK(data.Load("Assets/Data"));
            if(!data.error.empty())
                std::printf("  %s\n", data.error.c_str());
            return data;
        }();
        return s_Data;
    }

    const std::vector<PlayerSetup> kTwoPlayers = {{"A", false}, {"B", false}};

    bool HasEvent(const CommandResult& result, EventType type) {
        return std::any_of(result.events.begin(), result.events.end(), [type](const GameEvent& e) { return e.type == type; });
    }

    // 段階を指定して試合を始める
    Match StartAt(Phase phase, u32 node, i64 cash = 10000) {
        MatchState state      = Match(RealData(), kTwoPlayers, 3, 1).State();
        state.phase           = phase;
        state.players[0].node = node;
        state.players[0].cash = cash;
        return Match(RealData(), state);
    }

    // 手番のプレイヤーを node で止める（1歩前の隣のマスから進ませる）
    CommandResult LandOn(u32 node, MatchState state) {
        const Board& board    = RealData().board;
        const u32    previous = board.GetGraph().Links(node).front().to;
        state.phase                              = Phase::AwaitMove;
        state.dice                               = 1;
        state.path                               = {previous};
        state.players[state.currentPlayer].node  = previous;
        Match match(RealData(), state);
        CHECK(match.Submit(StepTo{node}).accepted);
        return match.Submit(ConfirmMove{});
    }

    u32 FindSpace(SpaceType type) {
        const Board& board = RealData().board;
        for(u32 i = 0; i < board.NodeCount(); ++i) {
            if(board.Node(i).type == type)
                return i;
        }
        CHECK(false);
        return 0;
    }

    // 試合の行方を比べるための文字列
    std::string Summary(const Match& match) {
        std::string text;
        for(u32 i = 0; i < match.State().players.size(); ++i)
            text += std::to_string(match.State().players[i].cash) + "/" + std::to_string(match.TotalAssets(i)) + "@"
                    + std::to_string(match.State().players[i].node) + " ";
        return text;
    }

    std::vector<PlayerSetup> CpuPlayers(u32 count) {
        return std::vector<PlayerSetup>(count, PlayerSetup{"CPU", true});
    }

    // CPU だけで最後まで進める。終わらなければ -1 を返す
    int PlayToEnd(Match& match, int* torches = nullptr) {
        CpuAgent cpu;
        for(int commands = 0; commands < 100000; ++commands) {
            if(match.State().phase == Phase::MatchEnd)
                return commands;
            const CommandResult result = match.Submit(cpu.Decide(match));
            if(!result.accepted) {
                std::printf("  CPU command rejected: %s\n", result.reason.c_str());
                return -1;
            }
            if(torches && HasEvent(result, EventType::TorchReached))
                ++*torches;
        }
        return -1;
    }

    const std::vector<BoardSite> kSites = {{"a", {0, 0}}, {"b", {0, 10}}, {"c", {10, 0}}, {"d", {10, 10}}};

    std::string BuildError(const std::vector<RouteData>& routes, std::vector<BoardSite> sites = {kSites[0], kSites[1], kSites[2]}) {
        Board       board;
        std::string error;
        CHECK(!board.Build(sites, routes, error));
        return error;
    }
    bool Contains(const std::string& text, const char* part) {
        return text.find(part) != std::string::npos;
    }
}    // namespace

TEST(RealDataIsValid) {
    const GameData& data = RealData();
    CHECK(data.heritages.Rows().size() == 24);
    CHECK(data.board.NodeCount() > 100);
    std::set<std::string> ids;
    for(u32 i = 0; i < data.board.NodeCount(); ++i) CHECK(ids.insert(data.board.Node(i).id).second);
    for(u32 i = 0; i < 24; ++i) CHECK(data.board.Node(i).heritage == static_cast<i32>(i));
    u32 farthest = 0;
    for(u32 i = 0; i < data.board.NodeCount(); ++i) farthest = std::max(farthest, data.board.Distance(0, i));
    std::printf("  board: %u spaces, farthest from giza: %u\n", data.board.NodeCount(), farthest);
}

TEST(InterpolateCrossesDateLine) {
    const GeoPoint middle = Interpolate({0, 170}, {10, -170}, 0.5);
    CHECK(std::abs(middle.lat - 5.0) < 1e-9);
    CHECK(std::abs(std::abs(middle.lon) - 180.0) < 1e-9);
    CHECK(std::abs(Interpolate({0, 170}, {0, -160}, 0.9).lon - (-163.0)) < 1e-9);
    CHECK(std::abs(Interpolate({0, -170}, {0, 160}, 0.9).lon - 163.0) < 1e-9);
}

TEST(BoardRejectsMistakes) {
    const RouteData ab{"ab", "a", "b", "land", {}}, bc{"bc", "b", "c", "sea", {}}, ca{"ca", "c", "a", "air", {}};
    Board           board;
    std::string     error;
    CHECK(board.Build({kSites[0], kSites[1], kSites[2]}, {ab, bc, ca}, error));

    CHECK(Contains(BuildError({ab, bc}), "dead end"));
    CHECK(Contains(BuildError({ab, bc, {"x", "c", "nowhere", "land", {}}}), "nowhere"));
    CHECK(Contains(BuildError({ab, bc, {"x", "c", "a", "rail", {}}}), "rail"));
    CHECK(Contains(BuildError({ab, bc, {"x", "c", "a", "land", {"casino"}}}), "casino"));
    CHECK(Contains(BuildError({ab, bc, ca, {"x", "a", "a", "land", {"card"}}}), "same heritage"));
    CHECK(Contains(BuildError({ab, bc, ca, {"x", "b", "a", "land", {}}}), "already connected"));
    // 2つの島に分かれた盤面
    CHECK(Contains(BuildError({ab, {"ab2", "a", "b", "sea", {"card"}}, {"cd", "c", "d", "sea", {}}, {"cd2", "c", "d", "sea", {"card"}}}, kSites),
                   "cannot be reached"));
}

TEST(PathsExactlyNeverTurnsBack) {
    const Board& board = RealData().board;
    for(u32 start = 0; start < board.NodeCount(); ++start) {
        for(u32 steps = 1; steps <= 6; ++steps) {
            const auto paths = board.PathsExactly(start, steps);
            CHECK(!paths.empty());
            for(const auto& path : paths) {
                bool ok = path.size() == steps + 1 && path.front() == start;
                for(std::size_t i = 1; i < path.size(); ++i) ok = ok && board.IsNeighbor(path[i - 1], path[i]) && (i < 2 || path[i] != path[i - 2]);
                CHECK(ok);
            }
        }
    }
}

TEST(MatchStartsWaitingForDice) {
    const Match match(RealData(), kTwoPlayers, 3, 1);
    CHECK(match.State().phase == Phase::AwaitAction);
    CHECK(match.State().players.size() == 2);
    CHECK(match.State().torchNode != match.Current().node);
    CHECK(match.State().year == 1 && match.State().month == 1);
}

TEST(EconomyFollowsMatchLength) {
    RuleSettings rules;
    CHECK(rules.EconomyPercent(3) == 100);
    rules.economy = {{3, 300}, {5, 200}, {10, 100}};
    CHECK(rules.EconomyPercent(1) == 300 && rules.EconomyPercent(3) == 300 && rules.EconomyPercent(4) == 300);
    CHECK(rules.EconomyPercent(5) == 200 && rules.EconomyPercent(9) == 200 && rules.EconomyPercent(99) == 100);

    for(const i32 years : {3, 10}) {
        const Match match(RealData(), kTwoPlayers, years, 1);
        CHECK(match.Current().cash == RealData().rules.initialCash * RealData().rules.EconomyPercent(years) / 100);
    }
}

TEST(MoveCanBeUndone) {
    Match match(RealData(), kTwoPlayers, 3, 1);
    CHECK(match.Submit(RollDice{}).accepted);
    MatchState state = match.State();
    state.dice       = 2;
    match            = Match(RealData(), state);

    const auto path = RealData().board.PathsExactly(match.Current().node, 2).front();
    CHECK(match.Submit(StepTo{path[1]}).accepted);
    CHECK(!match.Submit(ConfirmMove{}).accepted);    // まだ1歩残っている
    CHECK(match.Submit(StepTo{path[2]}).accepted);
    CHECK(match.State().StepsLeft() == 0);
    CHECK(match.Submit(StepTo{path[1]}).accepted);    // 来た道を指すと、1歩の取り消し
    CHECK(match.State().StepsLeft() == 1);
    CHECK(match.Submit(StepBack{}).accepted);
    CHECK(match.State().StepsLeft() == 2 && match.Current().node == path[0]);
    CHECK(!match.Submit(StepBack{}).accepted);
}

TEST(InvalidCommandsChangeNothing) {
    Match      match(RealData(), kTwoPlayers, 3, 1);
    const auto rejected = [&](const Command& command) {
        const std::string before = Summary(match);
        const auto        random = match.State().random;
        const Phase       phase  = match.State().phase;
        const auto        result = match.Submit(command);
        CHECK(!result.accepted && !result.reason.empty() && result.events.empty());
        CHECK(Summary(match) == before && match.State().random == random && match.State().phase == phase);
    };
    rejected(StepTo{0});
    rejected(StepBack{});
    rejected(ConfirmMove{});
    rejected(BuyProject{0});
    rejected(EndInvest{});

    CHECK(match.Submit(RollDice{}).accepted);
    rejected(RollDice{});
    rejected(StepTo{0});         // 京都の隣ではない
    rejected(StepTo{999999});    // 無いマス

    match = StartAt(Phase::AwaitInvest, 0, 100);
    rejected(BuyProject{0});     // 資金が足りない
    rejected(BuyProject{99});    // 無い事業
}

TEST(SpacesChangeCash) {
    const MatchState state = Match(RealData(), kTwoPlayers, 3, 1).State();
    for(const SpaceType type : {SpaceType::Income, SpaceType::Loss, SpaceType::Card}) {
        const CommandResult result = LandOn(FindSpace(type), state);
        CHECK(result.accepted);
        CHECK(HasEvent(result, EventType::CashChanged) == (type != SpaceType::Card));
        for(const GameEvent& event : result.events) {
            if(event.type == EventType::CashChanged)
                CHECK((event.amount > 0) == (type == SpaceType::Income));
        }
        CHECK(HasEvent(result, EventType::TurnStarted));    // 次の人の手番まで進む
    }
}

TEST(TorchGivesRewardAndMoves) {
    MatchState state = Match(RealData(), kTwoPlayers, 3, 1).State();
    state.year       = 2;
    const CommandResult result = LandOn(state.torchNode, state);
    i64                 reward = 0;
    u32                 next   = state.torchNode;
    for(const GameEvent& event : result.events) {
        if(event.type == EventType::TorchReached)
            reward = event.amount;
        if(event.type == EventType::TorchMoved)
            next = event.node;
    }
    const RuleSettings& rules = RealData().rules;
    CHECK(reward == (rules.torchReward + rules.torchRewardPerYear) * rules.EconomyPercent(3) / 100);
    CHECK(next != state.torchNode);
}

TEST(PassingTorchDoesNothing) {
    MatchState state      = Match(RealData(), kTwoPlayers, 3, 1).State();
    state.phase           = Phase::AwaitMove;
    state.dice            = 2;
    const u32 previous    = RealData().board.GetGraph().Links(state.torchNode)[0].to;
    const u32 after       = RealData().board.GetGraph().Links(state.torchNode)[1].to;
    state.path            = {previous};
    state.players[0].node = previous;
    Match match(RealData(), state);
    CHECK(match.Submit(StepTo{state.torchNode}).accepted);
    CHECK(match.Submit(StepTo{after}).accepted);
    CHECK(!HasEvent(match.Submit(ConfirmMove{}), EventType::TorchReached));
    CHECK(match.State().torchNode == state.torchNode);
}

TEST(SoleRestorerDoublesIncome) {
    const auto& projects = RealData().heritages.Rows()[0].projects;
    i64         cost = 0, income = 0;
    for(const ProjectData& project : projects) {
        cost += project.cost;
        income += project.cost * project.yieldPercent / 100;
    }

    Match match = StartAt(Phase::AwaitInvest, 0, cost + 5000);
    CHECK(match.RestorationPercent(0) == 0);
    const i64 assets = match.TotalAssets(0);
    for(u32 i = 0; i + 1 < projects.size(); ++i) CHECK(match.Submit(BuyProject{i}).accepted);
    const u32 last = static_cast<u32>(projects.size() - 1);
    CHECK(match.SoleRestorer(0) == -1);
    CHECK(match.YearlyIncome(0) == income - projects[last].cost * projects[last].yieldPercent / 100);
    CHECK(!match.Submit(BuyProject{0}).accepted);    // もう売れている

    const CommandResult result = match.Submit(BuyProject{last});
    CHECK(HasEvent(result, EventType::SoleRestored));
    CHECK(match.State().currentPlayer == 1);    // 買う物が無くなったら手番が終わる
    CHECK(match.SoleRestorer(0) == 0);
    CHECK(match.RestorationPercent(0) == 100);
    CHECK(match.YearlyIncome(0) == income * 2);
    CHECK(match.YearlyIncome(1) == 0);
    CHECK(match.TotalAssets(0) == assets);    // 投資しても総資産は減らない
}

TEST(YearEndsWithSettlement) {
    MatchState state    = Match(RealData(), kTwoPlayers, 2, 1).State();
    state.month         = 12;
    state.currentPlayer = 1;
    state.phase         = Phase::AwaitInvest;
    state.owners[0][0]  = 0;
    state.players[1].node = 0;
    Match     match(RealData(), state);
    const i64 cash   = match.State().players[0].cash;
    const i64 income = match.YearlyIncome(0);
    CHECK(income > 0);
    CHECK(match.Submit(EndInvest{}).accepted);
    CHECK(match.State().players[0].cash == cash + income);
    CHECK(match.State().year == 2 && match.State().month == 1 && match.State().currentPlayer == 0);

    state.year = 2;
    Match         lastYear(RealData(), state);
    CommandResult result = lastYear.Submit(EndInvest{});
    CHECK(HasEvent(result, EventType::YearSettled) && HasEvent(result, EventType::MatchEnded));
    CHECK(lastYear.State().phase == Phase::MatchEnd);
    CHECK(!lastYear.Submit(RollDice{}).accepted);
}

TEST(SameSeedGivesSameMatch) {
    Match a(RealData(), CpuPlayers(4), 3, 99), b(RealData(), CpuPlayers(4), 3, 99), c(RealData(), CpuPlayers(4), 3, 100);
    CHECK(PlayToEnd(a) > 0 && PlayToEnd(b) > 0 && PlayToEnd(c) > 0);
    CHECK(Summary(a) == Summary(b));
    CHECK(Summary(a) != Summary(c));
}

TEST(StateCanBeResumed) {
    CpuAgent cpu;
    Match    original(RealData(), CpuPlayers(3), 1, 5);
    for(int i = 0; i < 40; ++i) original.Submit(cpu.Decide(original));
    Match resumed(RealData(), original.State());
    CHECK(PlayToEnd(original) > 0 && PlayToEnd(resumed) > 0);
    CHECK(Summary(original) == Summary(resumed));
}

TEST(OnePlayerCanFinish) {
    Match match(RealData(), CpuPlayers(1), 1, 3);
    CHECK(PlayToEnd(match) > 0);
}

// 全試合が最後まで進むこと。あわせてバランス調整の材料を出す
TEST(CpuMatchesAlwaysFinish) {
#ifdef NDEBUG
    constexpr int kMatches = 1000;
#else
    constexpr int kMatches = 20;
#endif
    for(const i32 years : {3, 5, 10}) {
        double winner = 0, loser = 0, restored = 0, commands = 0;
        int    torches = 0, wins[4] = {}, debts = 0;
        for(int seed = 0; seed < kMatches; ++seed) {
            Match     match(RealData(), CpuPlayers(4), years, static_cast<Tsukino::u64>(seed));
            const int count = PlayToEnd(match, &torches);
            CHECK(count > 0);
            commands += count;
            u32 best = 0, worst = 0;
            for(u32 i = 0; i < 4; ++i) {
                if(match.TotalAssets(i) > match.TotalAssets(best))
                    best = i;
                if(match.TotalAssets(i) < match.TotalAssets(worst))
                    worst = i;
                debts += match.State().players[i].cash < 0 ? 1 : 0;
            }
            ++wins[best];
            winner += static_cast<double>(match.TotalAssets(best));
            loser += static_cast<double>(match.TotalAssets(worst));
            for(u32 h = 0; h < 24; ++h) restored += match.RestorationPercent(h) / 24.0;
        }
        std::printf("  %2d years x %d: 1st %.0f, 4th %.0f, restored %.1f%%, torches %.1f, commands %.0f, in debt %d, wins by seat %d/%d/%d/%d\n",
                    years, kMatches, winner / kMatches, loser / kMatches, restored / kMatches, static_cast<double>(torches) / kMatches,
                    commands / kMatches, debts, wins[0], wins[1], wins[2], wins[3]);
    }
}

int main(int argc, char* argv[]) {
    return Tsukino::Core::Testing::RunAll(argc, argv);
}
