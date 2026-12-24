//----------------------------------------------------------------------------
//! @file   RulesTests.cpp
//! @brief  ルールの単体テストと自動対戦
//----------------------------------------------------------------------------
#include "Rules/CpuAgent.hpp"
#include "Rules/Journal.hpp"
#include "Rules/SaveData.hpp"
#include "Rules/Tutorial.hpp"

#include <Tsukino/Core/Testing/UnitTest.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace LostHeritage;

namespace {
    // 実データ。テストの間は変わらない
    GameData LoadMap(const char* map) {
        GameData data;
        CHECK(data.Load("Assets", map));
        return data;
    }
    const GameData& RealData() {
        static const GameData s_Data = LoadMap("world");
        return s_Data;
    }
    const GameData& EastAsia() {
        static const GameData s_Data = LoadMap("east_asia");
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
        CommandResult result = match.Submit(ConfirmMove{});
        if(match.State().phase == Phase::AwaitRoulette) {
            const CommandResult stopped = match.Submit(StopRoulette{});
            CHECK(stopped.accepted);
            result.events.insert(result.events.end(), stopped.events.begin(), stopped.events.end());
        }
        return result;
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

    std::vector<PlayerSetup> CpuPlayers(u32 count, u32 shift = 0) {
        std::vector<PlayerSetup> players;
        for(u32 i = 0; i < count; ++i) players.push_back({"CPU", true, static_cast<CpuStyle>((i + shift) % 4)});
        return players;
    }

    // CPU だけで最後まで進める。終わらなければ -1 を返す
    int PlayToEnd(Match& match, int* counts = nullptr) {
        CpuAgent cpu;
        for(int commands = 0; commands < 1000000; ++commands) {
            if(match.State().phase == Phase::MatchEnd)
                return commands;
            const CommandResult result = match.Submit(cpu.Decide(match));
            if(!result.accepted) {
                std::printf("  CPU command rejected: %s\n", result.reason.c_str());
                return -1;
            }
            for(const GameEvent& event : result.events) {
                if(counts)
                    ++counts[static_cast<int>(event.type)];
            }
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
    CHECK(data.heritages.Rows().size() == 28);
    CHECK(data.board.NodeCount() > 100);
    std::set<std::string> ids;
    for(u32 i = 0; i < data.board.NodeCount(); ++i) CHECK(ids.insert(data.board.Node(i).id).second);
    for(u32 i = 0; i < 28; ++i) CHECK(data.board.Node(i).heritage == static_cast<i32>(i));
    u32 farthest = 0;
    for(u32 i = 0; i < data.board.NodeCount(); ++i) farthest = std::max(farthest, data.board.Distance(0, i));
    std::printf("  board: %u spaces, farthest from giza: %u\n", data.board.NodeCount(), farthest);
}

TEST(EastAsiaIsValid) {
    const GameData& data = EastAsia();
    CHECK(data.heritages.Rows().size() == 114);
    std::set<std::string> ids, names;
    for(u32 i = 0; i < data.board.NodeCount(); ++i) CHECK(ids.insert(data.board.Node(i).id).second);
    for(const HeritageData& heritage : data.heritages.Rows()) {
        CHECK(names.insert(heritage.name).second && !heritage.shape.empty());
        const GeoPoint& p = heritage.position;
        CHECK(p.lon > data.map.west && p.lon < data.map.east && p.lat > data.map.south && p.lat < data.map.north);
    }
    std::printf("  board: %u spaces\n", data.board.NodeCount());
}

// 地域の地図は、どれも同じ決まりを守る
TEST(EveryMapIsValid) {
    GameData atlas;
    CHECK(atlas.Load("Assets", kAtlas));
    CHECK(atlas.pages.size() == 15 && atlas.IsAtlas());
    CHECK(atlas.heritages.Rows().size() == 1273);
    const auto count = [&](HeritageKind kind) { return std::count_if(atlas.heritages.Rows().begin(), atlas.heritages.Rows().end(), [kind](const HeritageData& row) { return row.kind == kind; }); };
    CHECK(count(HeritageKind::Memory) == 20 && count(HeritageKind::Waiting) == 47);
    std::set<i32> numbers;
    for(const MapPage& page : atlas.pages) {
        const GameData        data = LoadMap(page.map.id.c_str());
        std::set<std::string> names;
        for(const HeritageData& heritage : data.heritages.Rows()) {
            if(!names.insert(heritage.name).second)
                std::printf("  %s: the name of %d is used twice\n", page.map.id.c_str(), heritage.number);
            CHECK(!heritage.name.empty() && !heritage.shape.empty() && heritage.year >= 1978 && numbers.insert(heritage.number).second);
            const GeoPoint& p   = heritage.position;
            const double    lon = p.lon < data.map.west ? p.lon + 360.0 : p.lon;
            CHECK(lon > data.map.west && lon < data.map.east && p.lat > data.map.south && p.lat < data.map.north);
        }
        Match match(data, CpuPlayers(4), 1, 5);
        CHECK(PlayToEnd(match) > 0);
    }
    Match match(atlas, CpuPlayers(4), 3, 5);
    CHECK(PlayToEnd(match) > 0);
    std::printf("  atlas: %zu heritages, %u spaces\n", atlas.heritages.Rows().size(), atlas.board.NodeCount());
}

// 1枚の世界地図に、全部の遺産がある
TEST(EarthHasEveryHeritage) {
    GameData atlas, earth;
    CHECK(atlas.Load("Assets", kAtlas) && earth.Load("Assets", kEarth));
    CHECK(earth.IsEarth() && earth.IsLarge() && !earth.IsAtlas() && earth.map.Wraps());
    std::set<std::string> one, two;
    for(const HeritageData& heritage : atlas.heritages.Rows()) one.insert(heritage.id);
    for(const HeritageData& heritage : earth.heritages.Rows()) two.insert(heritage.id);
    CHECK(one.size() == 1273 && one == two);
    for(const SpaceType type : {SpaceType::Bonus, SpaceType::Event}) {
        u32 count = 0;
        for(u32 i = 0; i < earth.board.NodeCount(); ++i) count += earth.board.Node(i).type == type ? 1 : 0;
        CHECK(count > 100);
    }
    std::printf("  earth: %u spaces\n", earth.board.NodeCount());
    // 地域の地図に収めるためにずらした遺産も、本来の位置にある（ハワイ火山国立公園）
    bool hawaii = false;
    for(u32 i = 0; i < earth.board.NodeCount(); ++i) {
        const GeoPoint& geo = earth.board.Node(i).position;
        hawaii |= earth.board.Node(i).id == "w409" && std::abs(geo.lat - 19.4) < 0.5 && std::abs(geo.lon + 155.1) < 0.5;
    }
    CHECK(hawaii);
    std::string error;
    CHECK(ReadSave(earth, WriteSave(earth, Match(earth, kTwoPlayers, 10, 1).State()), error).has_value());
    for(const Tsukino::u64 seed : {1, 2, 3}) {
        Match match(earth, CpuPlayers(4), 5, seed);
        CHECK(PlayToEnd(match) > 0);
    }
}

// ボーナスは収入の2倍のルーレット、イベントは世界の出来事（起こせなければカード）
TEST(BonusAndEventSpaces) {
    GameData earth;
    CHECK(earth.Load("Assets", kEarth));
    const auto land = [&](SpaceType type) {
        for(u32 i = 0; i < earth.board.NodeCount(); ++i) {
            if(earth.board.Node(i).type != type)
                continue;
            MatchState state      = Match(earth, kTwoPlayers, 3, 1).State();
            state.players[0].node = earth.board.GetGraph().Links(i).front().to;
            state.phase           = Phase::AwaitMove;
            state.dice            = 1;
            state.path            = {state.players[0].node};
            Match match(earth, state);
            CHECK(match.Submit(StepTo{i}).accepted);
            const CommandResult result = match.Submit(ConfirmMove{});
            CHECK(result.accepted);
            return std::make_pair(match.State().phase == Phase::AwaitRoulette ? match.RouletteAmounts() : std::vector<i64>{}, result);
        }
        CHECK(false);
        return std::make_pair(std::vector<i64>{}, CommandResult{});
    };
    const auto income = land(SpaceType::Income).first, bonus = land(SpaceType::Bonus).first;
    CHECK(!income.empty() && income.size() == bonus.size());
    for(std::size_t i = 0; i < income.size(); ++i) CHECK(std::abs(bonus[i] - income[i] * 2) <= 2);
    const CommandResult event = land(SpaceType::Event).second;
    CHECK(HasEvent(event, EventType::WorldEvent) || HasEvent(event, EventType::CardDrawn));
}

TEST(JournalRemembersAcrossMatches) {
    Journal journal;
    CHECK(journal.Visit(688, "2026.1.2") && !journal.Visit(688, "2026.3.4"));
    CHECK(journal.Restore(688, 40) && !journal.Restore(688, 10) && journal.Restore(1, 100));
    Journal loaded;
    CHECK(loaded.Read(journal.Write()));
    CHECK(loaded.Find(688).visits == 2 && loaded.Find(688).day == "2026.1.2" && loaded.Find(688).percent == 40);
    CHECK(loaded.Find(1).visits == 0 && loaded.Find(1).percent == 100 && loaded.Find(2).visits == 0);
    CHECK(loaded.Read("") && loaded.Find(688).visits == 0);
    for(const char* broken : {"{", "[]", "{\"version\": 99, \"entries\": []}", "{\"version\": 1, \"entries\": [{\"number\": \"x\"}]}"}) CHECK(!loaded.Read(broken) && loaded.Find(1).percent == 0);
}

TEST(JournalKeepsCardsAndReadsTheOldFormat) {
    Journal journal;
    CHECK(journal.GiveCard(775) && !journal.GiveCard(775));
    journal.Hear(26);
    Journal loaded;
    CHECK(loaded.Read(journal.Write()));
    CHECK(loaded.Find(775).card && !loaded.Find(775).heard && loaded.Find(26).heard && !loaded.Find(26).card);
    CHECK(loaded.Read("{\"version\": 1, \"entries\": [{\"number\": 688, \"visits\": 3, \"percent\": 100, \"day\": \"2026.1.2\"}]}"));
    CHECK(loaded.Find(688).visits == 3 && loaded.Find(688).percent == 100 && !loaded.Find(688).card && !loaded.Find(775).card);
}

// 記憶の地と待つ地では、聴いても進んでも、お金も順番も変わらない
TEST(QuietPlacesNeverTouchMoney) {
    const GameData& data = EastAsia();
    const u32       dome = *data.heritages.IndexOf("w775");
    MatchState      state = Match(data, kTwoPlayers, 3, 1).State();
    const auto      land  = [&](const GameData& on, MatchState from, u32 node) {
        from.phase           = Phase::AwaitMove;
        from.dice            = 1;
        from.path            = {on.board.GetGraph().Links(node).front().to};
        from.players[0].node = from.path.front();
        Match match(on, from);
        CHECK(match.Submit(StepTo{node}).accepted && match.Submit(ConfirmMove{}).accepted);
        return match;
    };
    for(const bool listen : {true, false}) {
        for(const i32 shadow : {-1, 0, 1}) {
            state.shadowPlayer = shadow;
            Match match        = land(data, state, dome);
            CHECK(match.State().phase == Phase::AwaitListen && !match.Submit(RollDice{}).accepted && !match.Submit(EndInvest{}).accepted);
            const CommandResult result = match.Submit(Listen{listen});
            CHECK(result.accepted && match.State().currentPlayer == 1 && !match.Submit(Listen{listen}).accepted);
            CHECK(HasEvent(result, EventType::MemoryHeard) == listen && HasEvent(result, EventType::ShadowLeft) == (listen && shadow == 0));
            CHECK(match.State().shadowPlayer == (listen && shadow == 0 ? -1 : shadow));
            // 聴かずに進んだときの影のいたずらは、どのマスでも同じ
            if(listen || shadow != 0)
                CHECK(match.State().players[0].cash == state.players[0].cash && match.TotalAssets(0) == state.players[0].cash);
        }
    }
    CHECK(Match(data, state).RestorationPercent(dome) == 0 && Match(data, state).SoleRestorer(dome) == -1);

    MatchState  world    = Match(RealData(), kTwoPlayers, 3, 1).State();
    const u32   timbuktu = *RealData().heritages.IndexOf("timbuktu");
    const Match passed   = land(RealData(), world, timbuktu);
    CHECK(passed.State().currentPlayer == 1 && passed.State().players[0].cash == world.players[0].cash);
    // 灯は、修復できる遺産にだけともる
    for(Tsukino::u64 seed = 0; seed < 200; ++seed) CHECK(RealData().heritages.Rows()[Match(RealData(), kTwoPlayers, 3, seed).State().torchNode].kind == HeritageKind::Normal);
}

// 記憶のカードは、すべて修復され、人が1つでも持っているときだけ
TEST(CardsGoToPeopleWhoRestored) {
    MatchState state = Match(RealData(), {{"A", false}, {"B", true}}, 3, 1).State();
    CHECK(!Match(RealData(), state).EarnsCard(0) && !Match(RealData(), state).EarnsCard(*RealData().heritages.IndexOf("timbuktu")));
    std::fill(state.owners[0].begin(), state.owners[0].end(), 1);
    CHECK(!Match(RealData(), state).EarnsCard(0));
    state.owners[0][0] = 0;
    CHECK(Match(RealData(), state).EarnsCard(0));
    state.owners[0][1] = -1;
    CHECK(!Match(RealData(), state).EarnsCard(0));
}

TEST(RestoredWorldCanEndTheJourney) {
    MatchState state = Match(RealData(), kTwoPlayers, 5, 1).State();
    for(auto& projects : state.owners) std::fill(projects.begin(), projects.end(), 0);
    state.phase         = Phase::AwaitInvest;
    state.month         = 12;
    state.currentPlayer = 1;
    Match match(RealData(), state);
    CHECK(match.Submit(EndInvest{}).accepted);
    CHECK(match.State().phase == Phase::AwaitFarewell && match.State().year == 1 && match.Current().name == "A");
    Match other = match;
    CHECK(match.Submit(Farewell{true}).accepted && match.State().phase == Phase::MatchEnd);
    CHECK(other.Submit(Farewell{false}).accepted && other.State().phase == Phase::AwaitAction && other.State().year == 2);
    CHECK(!other.Submit(Farewell{true}).accepted);
}

TEST(TorchStaysNearThePlayers) {
    const GameData& data = EastAsia();
    for(Tsukino::u64 seed = 0; seed < 50; ++seed) {
        const Match match(data, kTwoPlayers, 3, seed);
        CHECK(data.board.Distance(match.Current().node, match.State().torchNode) <= data.rules.torchRange);
    }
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

TEST(PathsFromTheMiddleOfAMoveCanBeWalked) {
    const Board& board = RealData().board;
    for(const auto& first : board.PathsExactly(Match(RealData(), kTwoPlayers, 3, 1).Current().node, 2)) {
        // 2歩進んだ所から、残りの4歩を1本ずつ歩いてみる
        Match match(RealData(), kTwoPlayers, 3, 1);
        CHECK(match.Submit(RollDice{}).accepted);
        MatchState state = match.State();
        state.dice       = 6;
        match            = Match(RealData(), state);
        CHECK(match.Submit(StepTo{first[1]}).accepted && match.Submit(StepTo{first[2]}).accepted);
        const auto paths = board.PathsExactly(first[2], 4, static_cast<i32>(first[1]));
        CHECK(!paths.empty());
        for(const auto& path : paths) {
            Match walker(RealData(), match.State());
            CHECK(path[1] != first[1]);
            for(std::size_t i = 1; i < path.size(); ++i) CHECK(walker.Submit(StepTo{path[i]}).accepted);
            CHECK(walker.State().StepsLeft() == 0 && walker.Current().node == path.back());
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
    rejected(UseCard{0});
    rejected(SellProject{0, 0});
    rejected(StopRoulette{});
    rejected(RollDice{{-1}});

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
                CHECK(type == SpaceType::Income ? event.amount > 0 : event.amount <= 0);
        }
        CHECK(HasEvent(result, EventType::TurnStarted));    // 次の人の手番まで進む
    }
}

TEST(TheMomentOfStoppingDecidesTheResult) {
    // 押すコマをずらすと、すべての目が1回ずつ出る。先に見せた面とも一致する
    std::vector<int> counts(6, 0);
    for(Tsukino::u64 seed = 0; seed < 600; ++seed) {
        const Match start(RealData(), kTwoPlayers, 3, seed);
        const auto  spins = start.DiceSpins();
        CHECK(spins.size() == 1);
        std::vector<bool> seen(6, false);
        for(i32 stop = 0; stop < 6; ++stop) {
            Match match = start;
            CHECK(match.Submit(RollDice{{stop}}).accepted);
            CHECK(match.State().dice == spins[0].Result(stop) + 1 && match.State().diceFaces == std::vector<i32>{match.State().dice});
            seen[static_cast<std::size_t>(match.State().dice - 1)] = true;
            if(stop == 3)
                ++counts[static_cast<std::size_t>(match.State().dice - 1)];
        }
        CHECK(std::all_of(seen.begin(), seen.end(), [](bool b) { return b; }));
    }
    for(const int count : counts) CHECK(count > 60 && count < 140);
    CHECK((Spin{6, 5, 4}.Result(2147483647) < 6));    // 大きなコマ数でも、あふれない
}

TEST(RoulettesPayTheSameOnAverage) {
    const RuleSettings& rules = RealData().rules;
    for(const auto* faces : {&rules.rouletteIncome, &rules.rouletteLoss, &rules.rouletteTorch}) {
        i64 sum = 0;
        for(const i64 percent : *faces) sum += percent;
        CHECK(sum == 100 * static_cast<i64>(faces->size()));
    }
    MatchState state = Match(RealData(), kTwoPlayers, 3, 1).State();
    state.phase      = Phase::AwaitRoulette;
    state.roulette   = RouletteKind::Income;
    const Match start(RealData(), state);
    for(i32 stop = 0; stop < 24; ++stop) {
        Match     match = start;
        const i64 cash  = match.Current().cash;
        CHECK(match.Submit(StopRoulette{stop}).accepted);
        CHECK(match.State().players[0].cash - cash == start.RouletteAmounts()[static_cast<std::size_t>(start.RouletteSpin().Result(stop))]);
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
    const i64           base  = (rules.torchReward + rules.torchRewardPerYear) * rules.EconomyPercent(3) / 100;
    CHECK(std::any_of(rules.rouletteTorch.begin(), rules.rouletteTorch.end(), [&](i64 percent) { return reward == base * percent / 100; }));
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
    // 人は、買う物が無くなっても遺産のメニューに残り、自分で旅を続ける
    CHECK(match.State().phase == Phase::AwaitInvest && match.State().currentPlayer == 0);
    CHECK(match.Submit(EndInvest{}).accepted && match.State().currentPlayer == 1);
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

TEST(SaveAndLoadContinuesTheSameMatch) {
    CpuAgent cpu;
    Match    original(RealData(), CpuPlayers(4), 3, 8);
    for(int i = 0; i < 400 || original.State().phase != Phase::AwaitAction || original.State().cardUsed; ++i) original.Submit(cpu.Decide(original));
    std::string error;
    const auto  state = ReadSave(RealData(), WriteSave(RealData(), original.State()), error);
    CHECK(state.has_value());
    if(!state) {
        std::printf("  %s\n", error.c_str());
        return;
    }
    Match loaded(RealData(), *state);
    CHECK(Summary(original) == Summary(loaded));
    CHECK(PlayToEnd(original) > 0 && PlayToEnd(loaded) > 0);
    CHECK(Summary(original) == Summary(loaded));
}

TEST(SaveKeepsTheChoiceToLinger) {
    MatchState state = Match(RealData(), kTwoPlayers, 3, 1).State();
    state.lingering  = true;
    state.players[1].boost = 2;
    state.players[0].shields = 1;
    state.monthDiscount      = 20;
    state.shadowResting      = true;
    std::string text = WriteSave(RealData(), state), error;
    const auto  kept = ReadSave(RealData(), text, error);
    CHECK(kept && kept->lingering && kept->players[0].boost == 0 && kept->players[1].boost == 2);
    CHECK(kept && kept->players[0].shields == 1 && kept->players[1].shields == 0 && kept->monthDiscount == 20 && kept->shadowResting);

    // 前の形式の記録も読める
    const auto version = text.find("\"version\": 7");
    const auto line    = text.find("\"lingering\": true,");
    CHECK(version != std::string::npos && line != std::string::npos);
    text.erase(line, std::string("\"lingering\": true,").size());
    text.replace(version, std::string("\"version\": 7").size(), "\"version\": 2");
    const auto old = ReadSave(RealData(), text, error);
    CHECK(old && !old->lingering && old->players[1].boost == 0 && old->players[0].shields == 0 && old->monthDiscount == 0 && !old->shadowResting);
}

TEST(SaveSummaryIsReadWithoutTheBoard) {
    MatchState state   = Match(RealData(), kTwoPlayers, 3, 1).State();
    state.year         = 2;
    state.month        = 5;
    std::string text   = WriteSave(RealData(), state);
    const auto  humans = std::count_if(state.players.begin(), state.players.end(), [](const PlayerState& player) { return !player.isCpu; });
    const auto  now    = ReadSaveSummary(text);
    CHECK(now && now->map == "world" && now->year == 2 && now->month == 5 && now->totalYears == 3 && now->humans == humans);

    // 前の形式の記録も読める
    const auto version = text.find("\"version\": 7");
    CHECK(version != std::string::npos);
    text.replace(version, std::string("\"version\": 7").size(), "\"version\": 1");
    const auto old = ReadSaveSummary(text);
    CHECK(old && old->map == "world" && old->year == 2);

    CHECK(!ReadSaveSummary("") && !ReadSaveSummary("broken") && !ReadSaveSummary(text.substr(0, text.size() / 2)));
}

TEST(BrokenSaveIsRejected) {
    const std::string text   = WriteSave(RealData(), Match(RealData(), kTwoPlayers, 3, 1).State());
    const auto        broken = [&](const std::string& from, const std::string& to) {
        std::string copy = text;
        const auto  at   = copy.find(from);
        CHECK(at != std::string::npos);
        copy.replace(at, from.size(), to);
        std::string error;
        CHECK(!ReadSave(RealData(), copy, error) && !error.empty());
    };
    broken("\"kyoto\"", "\"atlantis\"");
    broken("\"month\": 1", "\"month\": 13");
    broken("\"currentPlayer\": 0", "\"currentPlayer\": 2");
    broken("\"world\"", "\"east_asia\"");
    broken("\"version\": 7", "\"version\": 99");
    broken("{", "");
    std::string error;
    CHECK(!ReadSave(RealData(), "", error));
}

// 長い道の真ん中は、ぶっ飛びのマス。止まると、ルーレットで決まった遺産へ飛ぶ
TEST(LeapSpaceSendsFar) {
    u32 leaps = 0;
    for(u32 i = 0; i < RealData().board.NodeCount(); ++i) leaps += RealData().board.Node(i).type == SpaceType::Leap ? 1 : 0;
    CHECK(leaps >= 2);

    const u32  node   = FindSpace(SpaceType::Leap);
    MatchState landed = Match(RealData(), kTwoPlayers, 3, 4).State();
    landed.phase           = Phase::AwaitMove;
    landed.dice            = 1;
    landed.players[0].node = RealData().board.GetGraph().Links(node).front().to;
    landed.path            = {landed.players[0].node};
    Match match(RealData(), landed);
    CHECK(match.Submit(StepTo{node}).accepted && match.Submit(ConfirmMove{}).accepted);
    CHECK(match.State().phase == Phase::AwaitRoulette && match.State().roulette == RouletteKind::Leap && match.RouletteFaces() == 12);
    for(const u32 face : match.State().rouletteFaces) {
        CHECK(face != match.State().torchNode && RealData().heritages.Rows()[face].kind == HeritageKind::Normal);
    }
    const u32           want = match.State().rouletteFaces[static_cast<std::size_t>(match.RouletteSpin().Result(5))];
    const CommandResult stop = match.Submit(StopRoulette{5});
    CHECK(stop.accepted && HasEvent(stop, EventType::Teleported) && HasEvent(stop, EventType::HeritageVisited));
    CHECK(match.State().players[0].node == want && match.State().rouletteFaces.empty());
}

// 灯は、始まりの場所の近くに偏らず、いろいろな地域を巡る
TEST(TorchToursTheWorld) {
    for(const char* id : {"world", "earth"}) {
        const GameData        data = LoadMap(id);
        Match                 match(data, CpuPlayers(4), 5, 7);
        CHECK(PlayToEnd(match) > 0);
        const auto&           history = match.State().torchHistory;
        std::set<std::string> visited;
        for(const u32 torch : history) visited.insert(data.heritages.Rows()[torch].region);
        std::printf("  %s: the torch lit %zu times in %zu of %zu regions\n", id, history.size(), visited.size(), data.regions.size());
        CHECK(history.size() >= 5 && visited.size() >= std::min<std::size_t>(data.regions.size(), 4));
        // 記録しても、灯の行き先は残る
        std::string error;
        const auto  saved = ReadSave(data, WriteSave(data, match.State()), error);
        CHECK(saved && saved->torchHistory == history);
    }
}

TEST(OnePlayerCanFinish) {
    Match match(RealData(), CpuPlayers(1), 1, 3);
    CHECK(PlayToEnd(match) > 0);
}

namespace {
    // 手番の人にカードを1枚だけ持たせて、サイコロの前から始める
    Match WithCard(const char* id, i32 shadow = -1) {
        MatchState state       = Match(RealData(), kTwoPlayers, 3, 1).State();
        state.players[0].cards = {*RealData().cards.IndexOf(id)};
        state.players[1].node  = 0;
        state.shadowPlayer     = shadow;
        return Match(RealData(), state);
    }
}    // namespace

TEST(CardSpaceGivesCard) {
    const u32         node   = FindSpace(SpaceType::Card);
    MatchState        state  = Match(RealData(), kTwoPlayers, 3, 1).State();
    // カードのマスでは、カードのルーレットが回り、止めた面のカードをもらう
    CHECK(HasEvent(LandOn(node, state), EventType::CardDrawn));
    {
        MatchState landed = state;
        landed.phase      = Phase::AwaitMove;
        landed.dice       = 1;
        landed.players[0].node = RealData().board.GetGraph().Links(node).front().to;
        landed.path       = {landed.players[0].node};
        Match match(RealData(), landed);
        CHECK(match.Submit(StepTo{node}).accepted);
        CHECK(!HasEvent(match.Submit(ConfirmMove{}), EventType::CardDrawn));
        CHECK(match.State().phase == Phase::AwaitRoulette && match.State().roulette == RouletteKind::Card);
        CHECK(match.RouletteFaces() == 12 && match.RouletteAmounts().size() == 12);
        const std::vector<u32> faces = match.State().rouletteFaces;
        const u32              want  = faces[static_cast<std::size_t>(match.RouletteSpin().Result(3))];
        const CommandResult    stop  = match.Submit(StopRoulette{3});
        CHECK(stop.accepted && HasEvent(stop, EventType::CardDrawn) && match.State().players[0].cards.back() == want);
        CHECK(match.State().rouletteFaces.empty() && match.State().phase != Phase::AwaitRoulette);
    }
    state.players[0].cards.assign(static_cast<std::size_t>(RealData().rules.handLimit), 0);
    const CommandResult full = LandOn(node, state);
    CHECK(HasEvent(full, EventType::HandFull) && !HasEvent(full, EventType::CardDrawn));
}

TEST(CardsWork) {
    Match match = WithCard("compass");
    CHECK(!match.Submit(UseCard{0, 0}).accepted && !match.Submit(UseCard{0, 7}).accepted && !match.Submit(UseCard{1, 3}).accepted);
    CHECK(match.Current().cards.size() == 1);
    CHECK(match.CanUse(0));
    CHECK(match.Submit(UseCard{0, 4}).accepted);
    CHECK(match.Current().cards.empty() && match.State().cardUsed);
    CHECK(match.Submit(RollDice{}).accepted && match.State().dice == 4);

    match = WithCard("great_tailwind");
    CHECK(match.Submit(UseCard{0}).accepted && match.Submit(RollDice{}).accepted);
    CHECK(match.State().dice >= 3 && match.State().dice <= 18);

    match          = WithCard("letter");
    const u32 from = match.Current().node;
    CHECK(match.Submit(UseCard{0}).accepted);
    CHECK(match.State().players[0].node != from && RealData().board.Node(match.State().players[0].node).heritage >= 0);

    match = WithCard("mirror");
    CHECK(!match.Submit(UseCard{0, 0}).accepted && !match.Submit(UseCard{0, 2}).accepted);    // 自分、いない人
    CHECK(match.Submit(UseCard{0, 1}).accepted);
    CHECK(match.State().players[0].node == 0 && match.State().players[1].node == from);

    match          = WithCard("donation");
    const i64 cash = match.Current().cash;
    CHECK(match.Submit(UseCard{0}).accepted && match.Current().cash > cash);

    // 修復の割引は、サイコロの前には使えず、遺産に止まって投資するときに使う
    match = WithCard("craftsman");
    CHECK(!match.CanUse(0) && !match.Submit(UseCard{0}).accepted);
    {
        MatchState state      = match.State();
        state.phase           = Phase::AwaitInvest;
        state.players[0].node = 0;
        Match invest(RealData(), state);
        CHECK(invest.CanUse(0) && invest.Submit(UseCard{0}).accepted);
        CHECK(invest.State().phase == Phase::AwaitInvest);
        CHECK(invest.Price(0, 0) == RealData().heritages.Rows()[0].projects[0].cost * 70 / 100);
    }
    // ほかのカードは、投資するときには使えない
    {
        MatchState state      = WithCard("donation").State();
        state.phase           = Phase::AwaitInvest;
        state.players[0].node = 0;
        CHECK(!Match(RealData(), state).CanUse(0));
    }

    match = WithCard("bell");
    CHECK(!match.CanUse(0));    // 影が憑いていない
    match = WithCard("bell", 0);
    CHECK(match.Submit(UseCard{0, 1}).accepted && match.State().shadowPlayer == 1);

    // お守りは、影のいたずらを1回だけ防ぐ
    match = WithCard("amulet", 0);
    CHECK(match.Submit(UseCard{0}).accepted && match.Current().shields == 1);
    {
        MatchState state = match.State();
        const CommandResult warded = LandOn(FindSpace(SpaceType::Income), state);
        CHECK(HasEvent(warded, EventType::ShadowWarded) && !HasEvent(warded, EventType::ShadowTook) && !HasEvent(warded, EventType::ShadowIdled));
        CHECK(!HasEvent(warded, EventType::ShadowWeathered));
    }

    // 配当は投資額の割合
    {
        MatchState state       = WithCard("dividend").State();
        const u32  angkor      = *RealData().heritages.IndexOf("angkor");
        state.owners[0][0]      = 0;
        state.owners[angkor][0] = 0;
        Match dividend(RealData(), state);
        const i64 cash     = dividend.Current().cash;
        const i64 invested = dividend.Invested(0);
        CHECK(invested == RealData().heritages.Rows()[0].projects[0].cost + RealData().heritages.Rows()[angkor].projects[0].cost);
        CHECK(dividend.Submit(UseCard{0}).accepted && dividend.Current().cash == cash + invested * 10 / 100);
    }

    // 手形は相手から受け取る。相手の所持金より多くは取らない
    match           = WithCard("toll");
    const i64 mine  = match.State().players[0].cash;
    const i64 yours = match.State().players[1].cash;
    CHECK(!match.Submit(UseCard{0, 0}).accepted);
    CHECK(match.Submit(UseCard{0, 1}).accepted);
    const i64 taken = match.State().players[0].cash - mine;
    CHECK(taken > 0 && match.State().players[1].cash == yours - taken);
    {
        MatchState state      = WithCard("toll").State();
        state.players[1].cash = 100;
        Match poor(RealData(), state);
        CHECK(poor.Submit(UseCard{0, 1}).accepted && poor.State().players[1].cash == 0);
    }

    match = WithCard("fog");
    CHECK(match.Submit(UseCard{0, 1}).accepted && match.State().players[1].slowed);
    for(Tsukino::u64 seed = 0; seed < 30; ++seed) {
        MatchState state    = match.State();
        state.random        = Tsukino::Core::Math::Random(seed);
        state.currentPlayer = 1;
        Match slow(RealData(), state);
        CHECK(slow.Submit(RollDice{}).accepted && slow.State().dice <= 3 && !slow.Current().slowed);
    }
}

TEST(OnlyOneCardPerTurn) {
    MatchState state       = Match(RealData(), kTwoPlayers, 3, 1).State();
    state.players[0].cards = {*RealData().cards.IndexOf("donation"), *RealData().cards.IndexOf("donation")};
    Match match(RealData(), state);
    CHECK(match.Submit(UseCard{0}).accepted && !match.Submit(UseCard{0}).accepted);
}

TEST(ShadowFollowsTheFarthest) {
    const std::vector<PlayerSetup> three = {{"A"}, {"B"}, {"C"}};
    MatchState                     state = Match(RealData(), three, 3, 1).State();
    const Board&                   board = RealData().board;
    u32                            far   = 0;
    for(u32 i = 0; i < board.NodeCount(); ++i) {
        if(board.Distance(i, state.torchNode) > board.Distance(far, state.torchNode))
            far = i;
    }
    state.players[1].node       = state.torchNode;
    state.players[2].node       = far;
    const CommandResult result  = LandOn(state.torchNode, state);
    const auto          moved   = std::find_if(result.events.begin(), result.events.end(), [](const GameEvent& e) { return e.type == EventType::ShadowMoved; });
    CHECK(moved != result.events.end() && moved->player == 2);
}

TEST(ShadowPassesToPeopleOnTheWay) {
    MatchState   state    = Match(RealData(), kTwoPlayers, 3, 1).State();
    const u32    node     = FindSpace(SpaceType::Income);
    state.shadowPlayer    = 0;
    state.players[1].node = node;
    const CommandResult result = LandOn(node, state);
    CHECK(HasEvent(result, EventType::ShadowMoved));
    CHECK(!HasEvent(result, EventType::ShadowTook) && !HasEvent(result, EventType::ShadowWeathered) && !HasEvent(result, EventType::ShadowIdled));
}

TEST(ShadowMakesMischief) {
    MatchState state      = Match(RealData(), kTwoPlayers, 3, 1).State();
    const u32  node       = FindSpace(SpaceType::Income);
    state.shadowPlayer    = 0;
    state.players[1].node = 0;
    state.owners[0][0]    = 0;
    int took = 0, weathered = 0, idled = 0;
    for(Tsukino::u64 seed = 0; seed < 100; ++seed) {
        state.random               = Tsukino::Core::Math::Random(seed);
        const CommandResult result = LandOn(node, state);
        took += HasEvent(result, EventType::ShadowTook);
        weathered += HasEvent(result, EventType::ShadowWeathered);
        idled += HasEvent(result, EventType::ShadowIdled);
    }
    CHECK(took > 0 && weathered > 0 && idled > 0);
    CHECK(took + weathered + idled == 100);
}

TEST(DebtForcesSale) {
    Match      start = StartAt(Phase::AwaitInvest, 0, 0);
    MatchState state = start.State();
    state.players[0].cash = -1;
    state.owners[0][0]    = 0;
    state.owners[0][1]    = 1;
    Match match(RealData(), state);
    CHECK(match.Submit(EndInvest{}).accepted);
    CHECK(match.State().phase == Phase::AwaitSell);
    CHECK(!match.Submit(SellProject{0, 1}).accepted);    // 人の物
    CHECK(!match.Submit(SellProject{0, 2}).accepted && !match.Submit(SellProject{99, 0}).accepted && !match.Submit(RollDice{}).accepted);
    CHECK(match.Submit(SellProject{0, 0}).accepted);
    CHECK(match.State().currentPlayer == 1);
    CHECK(match.State().players[0].cash == RealData().heritages.Rows()[0].projects[0].cost * RealData().rules.sellPercent / 100 - 1);
    CHECK(match.State().owners[0][0] == -1);

    // 手放す物が無ければ、負債のまま次へ進む
    state.owners[0][0] = -1;
    Match poor(RealData(), state);
    CHECK(poor.Submit(EndInvest{}).accepted && poor.State().currentPlayer == 1);
}

// 新しい世界の出来事が表どおりに効くこと。月が替わると、月の分は消える
TEST(WorldEventEffects) {
    // 毎月出来事が起きる盤で、その出来事が起きるまで CPU に進めさせる
    static GameData data = [] {
        GameData copy           = RealData();
        copy.rules.eventPercent = 100;
        return copy;
    }();
    const auto happen = [](const char* id, MatchState* start = nullptr) -> std::optional<std::pair<Match, CommandResult>> {
        const u32 index = *data.events.IndexOf(id);
        for(Tsukino::u64 seed = 1; seed <= 200; ++seed) {
            MatchState state = start ? *start : Match(data, CpuPlayers(2), 3, seed).State();
            state.random     = Tsukino::Core::Math::Random(seed);
            Match    match(data, state);
            CpuAgent cpu;
            for(int i = 0; i < 400 && match.State().month < 4; ++i) {
                const CommandResult result = match.Submit(cpu.Decide(match));
                if(std::any_of(result.events.begin(), result.events.end(), [&](const GameEvent& e) { return e.type == EventType::WorldEvent && e.index == index; }))
                    return std::make_pair(std::move(match), result);
            }
        }
        return std::nullopt;
    };

    auto cheap = happen("lantern_festival");
    CHECK(cheap.has_value());
    if(cheap) {
        CHECK(cheap->first.State().monthDiscount == 20 && cheap->first.Discount() == 20);
        CHECK(cheap->first.Price(0, 0) == RealData().heritages.Rows()[0].projects[0].cost * 80 / 100);
    }

    auto quiet = happen("quiet_month");
    CHECK(quiet.has_value());
    if(quiet) {
        CHECK(quiet->first.State().shadowResting);
        // 影は休んでいる間、いたずらをしない
        MatchState state   = quiet->first.State();
        state.shadowPlayer = static_cast<i32>(state.currentPlayer);
        state.players[1 - state.currentPlayer].node = 0;
        const CommandResult result = LandOn(FindSpace(SpaceType::Income), state);
        CHECK(!HasEvent(result, EventType::ShadowTook) && !HasEvent(result, EventType::ShadowIdled) && !HasEvent(result, EventType::ShadowWeathered));
    }

    auto windy = happen("monsoon_wind");
    CHECK(windy.has_value());
    if(windy) {
        // 月の初めなので、まだ誰も振っていない
        for(const PlayerState& player : windy->first.State().players) CHECK(player.boost >= 2);
    }

    MatchState owned   = Match(data, CpuPlayers(2), 3, 4).State();
    owned.owners[0][0] = 0;
    owned.owners[*RealData().heritages.IndexOf("angkor")][0] = 1;
    auto grateful = happen("visitors_thanks", &owned);
    CHECK(grateful.has_value());
    if(grateful) {
        for(u32 i = 0; i < 2; ++i) {
            const i64 expected = grateful->first.Invested(i) * 4 / 100;
            CHECK(std::any_of(grateful->second.events.begin(), grateful->second.events.end(), [&](const GameEvent& event) {
                return event.type == EventType::CashGiven && event.player == i && event.amount == expected;
            }));
        }
    }

    // 月が替われば、月の割引と影の休みは消える
    if(cheap) {
        CpuAgent  cpu;
        Match&    match = cheap->first;
        const i32 month = match.State().month;
        for(int i = 0; i < 400 && match.State().month == month; ++i) match.Submit(cpu.Decide(match));
        const auto& rows = data.events.Rows();
        CHECK(match.State().month != month);
        // 新しい月にまた割引の出来事が起きたのでなければ、0 に戻っている
        CHECK(match.State().monthDiscount == 0 || rows[*data.events.IndexOf("lantern_festival")].amount == match.State().monthDiscount
              || rows[*data.events.IndexOf("craft_school")].amount == match.State().monthDiscount);
    }
}

TEST(WorldEventsHappen) {
    std::set<u32> seen;
    for(Tsukino::u64 seed = 0; seed < 60; ++seed) {
        Match    match(RealData(), CpuPlayers(4), 1, seed);
        CpuAgent cpu;
        while(match.State().phase != Phase::MatchEnd) {
            const CommandResult result = match.Submit(cpu.Decide(match));
            if(!result.accepted)
                break;
            for(const GameEvent& event : result.events) {
                if(event.type == EventType::WorldEvent)
                    seen.insert(event.index);
            }
        }
    }
    CHECK(seen.size() == RealData().events.Rows().size());
}

// 人が初めての遺産に止まると、表から作ったクイズが出る。正解なら賞金、答えた遺産は記録に残る
TEST(QuizzesComeFromTheTables) {
    const GameData& data    = RealData();
    const u32       kyoto   = static_cast<u32>(data.heritages.Find("kyoto") - data.heritages.Rows().data());
    const auto      landOn  = [&](u32 heritage, Tsukino::u64 seed, bool quizzes = true, Tsukino::u8 asked = 0) {
        MatchState state      = Match(data, kTwoPlayers, 3, seed).State();
        state.quizzes         = quizzes;
        state.quizzed[heritage] = asked;
        state.players[0].node = data.board.GetGraph().Links(heritage).front().to;
        state.phase           = Phase::AwaitMove;
        state.dice            = 1;
        state.path            = {state.players[0].node};
        Match match(data, state);
        CHECK(match.Submit(StepTo{heritage}).accepted && match.Submit(ConfirmMove{}).accepted);
        return match;
    };
    std::set<int> kinds;
    for(u32 h = 0; h < data.heritages.Rows().size(); ++h) {
        const HeritageData& heritage = data.heritages.Rows()[h];
        // 遺産のマスの番号は、遺産の番号と同じ。灯の遺産では、灯の演出が先になるので除く
        if(heritage.kind != HeritageKind::Normal || h == Match(data, kTwoPlayers, 3, 1).State().torchNode)
            continue;
        for(Tsukino::u64 seed = h * 16 + 1; seed <= h * 16 + 6; ++seed) {
            Match match = landOn(h, seed);
            CHECK(match.State().phase == Phase::AwaitQuiz);
            const Quiz& quiz = match.State().quiz;
            kinds.insert(static_cast<int>(quiz.kind));
            // 選択肢は重ならず、正解は表と合う
            const std::set<std::string> unique(quiz.choices.begin(), quiz.choices.end());
            CHECK(unique.size() == quiz.choices.size() && quiz.choices.size() >= 3 && quiz.answer < quiz.choices.size());
            const std::string& right = quiz.choices[quiz.answer];
            CHECK(quiz.criterion.empty() == (quiz.kind != QuizKind::Criterion));
            switch(quiz.kind) {
                case QuizKind::Place: CHECK(right == heritage.place); break;
                case QuizKind::Criterion: {
                    const std::string mark = right.substr(1, right.find(')') - 1);
                    CHECK(std::find(heritage.criteria.begin(), heritage.criteria.end(), mark) != heritage.criteria.end());
                    // 答えの後に見せる、意味の文がある
                    CHECK(quiz.criterion == mark && !match.Data().criteria.Find(mark)->text.empty());
                    for(u32 i = 0; i < quiz.choices.size(); ++i) {
                        const std::string other = quiz.choices[i].substr(1, quiz.choices[i].find(')') - 1);
                        CHECK(i == quiz.answer || std::find(heritage.criteria.begin(), heritage.criteria.end(), other) == heritage.criteria.end());
                    }
                    break;
                }
                case QuizKind::Category: CHECK(right == (heritage.category == "natural" ? "自然遺産" : heritage.category == "mixed" ? "複合遺産" : "文化遺産")); break;
            }
            // 同じ種なら同じ問い
            CHECK(landOn(h, seed).State().quiz.choices == quiz.choices);
        }
    }
    CHECK(kinds.size() == 3);

    // 正解すると賞金が入り、出した種類は記録にも残る
    Match      match  = landOn(kyoto, 3);
    const i64  before = match.State().players[0].cash;
    const auto result = match.Submit(AnswerQuiz{match.State().quiz.answer});
    CHECK(result.accepted && match.State().players[0].cash == before + match.QuizReward() && match.State().quizzed[kyoto]);
    CHECK(match.State().phase != Phase::AwaitQuiz);
    std::string error;
    const auto  saved = ReadSave(data, WriteSave(data, match.State()), error);
    CHECK(saved && saved->quizzed[kyoto] == match.State().quizzed[kyoto] && saved->quizzed[kyoto] != 0);
    // 6番までの形式で答えた遺産は、全種類を出したことになる
    {
        std::string old  = WriteSave(data, match.State());
        const auto  from = old.find("\"quizKinds\"");
        const auto  to   = old.find(']', from);
        CHECK(from != std::string::npos && to != std::string::npos);
        old.replace(from, to + 1 - from, "\"quizzed\": [\"kyoto\"]");
        old.replace(old.find("\"version\": 7"), std::string("\"version\": 7").size(), "\"version\": 6");
        const auto read = ReadSave(data, old, error);
        CHECK(read && read->quizzed[kyoto] == 0xFF);
    }
    // 止まるたびに、まだ出していない種類が出て、全種類を出したら、もう出ない
    {
        Tsukino::u8           asked = 0;
        std::set<QuizKind>    seenKinds;
        for(int visit = 0; visit < 3; ++visit) {
            Match again = landOn(kyoto, 10 + static_cast<Tsukino::u64>(visit), true, asked);
            CHECK(again.State().phase == Phase::AwaitQuiz);
            CHECK(seenKinds.insert(again.State().quiz.kind).second);
            CHECK(again.Submit(AnswerQuiz{0}).accepted);
            asked = again.State().quizzed[kyoto];
        }
        CHECK(landOn(kyoto, 20, true, asked).State().phase != Phase::AwaitQuiz);
    }
    // 間違えても損はしない
    Match wrong = landOn(kyoto, 3);
    CHECK(wrong.Submit(AnswerQuiz{(wrong.State().quiz.answer + 1) % 3}).accepted && wrong.State().players[0].cash == before);
    // クイズを出さない設定なら出ない
    CHECK(landOn(kyoto, 3, false).State().phase == Phase::AwaitInvest);
}

// 季節の恵みは、決まった月に、当てはまる遺産に事業を持つ人だけが受け取る
TEST(BlessingsRewardOwners) {
    const GameData& data  = RealData();
    const auto      index = [&](const char* id) { return static_cast<u32>(data.heritages.Find(id) - data.heritages.Rows().data()); };
    const auto      row   = [&](const char* id) { return static_cast<u32>(data.blessings.Find(id) - data.blessings.Rows().data()); };
    // 南半球では季節がずれる
    CHECK(data.BlessesIn(row("blossom"), index("kyoto"), 4) && !data.BlessesIn(row("blossom"), index("kyoto"), 10));
    CHECK(data.BlessesIn(row("summer_sea"), index("great_barrier_reef"), 1) && !data.BlessesIn(row("summer_sea"), index("great_barrier_reef"), 7));
    CHECK(data.BlessesIn(row("fireworks"), index("sydney_opera"), 12));
    // 記憶の地と待つ地は対象にしない
    for(const auto& places : data.blessed) {
        for(const u32 h : places) CHECK(data.heritages.Rows()[h].kind == HeritageKind::Normal);
    }

    u32    seen = 0;
    double gifts = 0, settled = 0;
    for(Tsukino::u64 seed = 0; seed < 40; ++seed) {
        Match    match(RealData(), CpuPlayers(4), 3, seed);
        CpuAgent cpu;
        while(match.State().phase != Phase::MatchEnd) {
            const CommandResult result = match.Submit(cpu.Decide(match));
            if(!result.accepted)
                break;
            for(std::size_t e = 0; e < result.events.size(); ++e) {
                const GameEvent& event = result.events[e];
                if(event.type != EventType::Blessing)
                    continue;
                ++seen;
                CHECK(data.BlessesIn(event.index, event.node, match.State().month));
                // 続く CashGiven は、その遺産に事業を持つ人だけで、額は正
                for(std::size_t g = e + 1; g < result.events.size() && result.events[g].type == EventType::CashGiven; ++g) {
                    const auto& owners = match.State().owners[event.node];
                    CHECK(result.events[g].amount > 0 && std::count(owners.begin(), owners.end(), static_cast<i32>(result.events[g].player)) > 0);
                    gifts += static_cast<double>(result.events[g].amount);
                }
            }
            for(const GameEvent& event : result.events) settled += event.type == EventType::YearSettled ? static_cast<double>(event.amount) : 0.0;
        }
    }
    std::printf("  blessings: %u in 40 matches, %.1f%% of the yearly income\n", seen, settled > 0 ? gifts * 100 / settled : 0.0);
    CHECK(seen > 0);
}

// 遺産の出来事の表は、ひとつの世界の盤（全部の遺産）で読め、書いた遺産と形はどれもどこかにある
TEST(PlaceEventsLoad) {
    const GameData earth = LoadMap("earth");
    CHECK(earth.error.empty() && !earth.placeEvents.Rows().empty());
    for(u32 e = 0; e < earth.placeEvents.Rows().size(); ++e) {
        const PlaceEventData& event = earth.placeEvents.Rows()[e];
        for(const std::string& id : event.heritages) CHECK(earth.heritages.Find(id) != nullptr);
        for(const std::string& shape : event.shapes) {
            CHECK(std::any_of(earth.heritages.Rows().begin(), earth.heritages.Rows().end(), [&](const HeritageData& h) { return h.shape == shape && h.kind == HeritageKind::Normal; }));
        }
    }
    // 記憶の地と待つ地には起きない
    for(u32 h = 0; h < earth.heritages.Rows().size(); ++h) CHECK(earth.heritages.Rows()[h].kind == HeritageKind::Normal || earth.placeEventsOf[h].empty());
}

// 遺産に止まると出来事が起きることがあり、選んだ効果が表どおりに効く
TEST(PlaceEventsHappen) {
    const auto landOn = [](const GameData& data, const char* id, Tsukino::u64 seed, MatchState* base = nullptr) -> std::optional<std::pair<Match, CommandResult>> {
        const u32  heritage   = *data.heritages.IndexOf(id);
        MatchState state      = base ? *base : Match(data, kTwoPlayers, 3, seed).State();
        state.random          = Tsukino::Core::Math::Random(seed);
        state.players[0].node = data.board.GetGraph().Links(heritage).front().to;
        state.phase           = Phase::AwaitMove;
        state.dice            = 1;
        state.path            = {state.players[0].node};
        if(state.torchNode == heritage)
            return std::nullopt;
        Match match(data, state);
        CHECK(match.Submit(StepTo{heritage}).accepted);
        CommandResult result = match.Submit(ConfirmMove{});
        CHECK(result.accepted);
        return std::pair{std::move(match), std::move(result)};
    };
    const GameData& data = EastAsia();

    // 選択肢のある出来事（白川郷の屋根替え：茅を運ぶ＝25% 引きと次のサイコロ半分、見守る＝カード1枚）
    int chosen = 0, quiet = 0;
    for(Tsukino::u64 seed = 1; seed <= 60; ++seed) {
        auto landed = landOn(data, "w734", seed);
        if(!landed)
            continue;
        auto& [match, result] = *landed;
        if(!HasEvent(result, EventType::PlaceEvent)) {
            ++quiet;
            CHECK(match.State().phase != Phase::AwaitPlaceChoice);
            continue;
        }
        ++chosen;
        CHECK(match.State().phase == Phase::AwaitPlaceChoice && match.State().placeEvent >= 0);
        CHECK(!match.Submit(EndInvest{}).accepted && !match.Submit(RollDice{}).accepted && !match.Submit(ChoosePlace{5}).accepted);
        Match other = match;
        const CommandResult carry = match.Submit(ChoosePlace{0});
        CHECK(carry.accepted && HasEvent(carry, EventType::PlaceChosen) && match.State().placeEvent == -1);
        CHECK(match.State().players[0].slowed && (match.State().discount == 25 || match.State().phase != Phase::AwaitInvest));
        const CommandResult watch = other.Submit(ChoosePlace{1});
        CHECK(watch.accepted && (HasEvent(watch, EventType::CardDrawn) || HasEvent(watch, EventType::HandFull)) && !other.State().players[0].slowed);
        // CPU も選べる
        CpuAgent cpu;
        Match    third = landOn(data, "w734", seed)->first;
        CHECK(third.Submit(cpu.Decide(third)).accepted && third.State().phase != Phase::AwaitPlaceChoice);
    }
    CHECK(chosen > 5 && quiet > 5);

    // 選択肢の無い出来事は、その場で効く（厳島の潮の道：次のサイコロ +2）
    bool boosted = false;
    for(Tsukino::u64 seed = 1; seed <= 60 && !boosted; ++seed) {
        auto landed = landOn(data, "w776", seed);
        if(landed && HasEvent(landed->second, EventType::PlaceEvent)) {
            boosted = true;
            CHECK(landed->first.State().players[0].boost == 2 && HasEvent(landed->second, EventType::PlaceEffected));
            CHECK(landed->first.State().phase != Phase::AwaitPlaceChoice);
        }
    }
    CHECK(boosted);

    // 足した目はサイコロに乗り、1回で消える
    MatchState rolling     = Match(data, kTwoPlayers, 3, 1).State();
    rolling.players[0].boost = 3;
    Match roll(data, rolling);
    const CommandResult rolled = roll.Submit(RollDice{});
    i32 faces = 0;
    for(const i32 face : roll.State().diceFaces) faces += face;
    CHECK(rolled.accepted && roll.State().dice == faces + 3 && roll.State().players[0].boost == 0);

    // 季節の外では起きない（富士山の山開きは 7・8 月。試合は 1 月に始まる）
    for(Tsukino::u64 seed = 1; seed <= 40; ++seed) {
        if(auto landed = landOn(data, "w1418", seed)) {
            for(const GameEvent& event : landed->second.events) CHECK(event.type != EventType::PlaceEvent || data.placeEvents.Rows()[event.index].id != "fuji_summit");
        }
    }

    // 持ち主への支払い（アンコールの朝日の人波：持ち主が投資額の 8% を受け取る）
    const GameData& world  = RealData();
    const u32       angkor = *world.heritages.IndexOf("angkor");
    MatchState      owned  = Match(world, kTwoPlayers, 3, 1).State();
    owned.owners[angkor][0] = 1;
    bool paid = false;
    for(Tsukino::u64 seed = 1; seed <= 60 && !paid; ++seed) {
        auto landed = landOn(world, "angkor", seed, &owned);
        if(landed && HasEvent(landed->second, EventType::PlaceEvent)) {
            paid = true;
            CHECK(landed->first.State().players[1].cash == owned.players[1].cash + world.heritages.Rows()[angkor].projects[0].cost * 8 / 100);
        }
    }
    CHECK(paid);
}

// 全試合が最後まで進むこと。あわせてバランス調整の材料を出す
TEST(CpuMatchesAlwaysFinish) {
#ifdef NDEBUG
    constexpr int kMatches = 1000;
#else
    constexpr int kMatches = 20;
#endif
    for(const GameData* data : {&RealData(), &EastAsia()}) {
        for(const i32 years : {1, 3, 5, 10, 30, 100}) {
            const int matches = std::max(1, years > 10 ? kMatches / 20 : kMatches);
            double winner = 0, loser = 0, restored = 0, commands = 0, sole = 0;
            int    wins[4] = {}, styles[4] = {}, debts = 0, counts[static_cast<int>(EventType::MatchEnded) + 1] = {};
            for(int seed = 0; seed < matches; ++seed) {
                // 性格と席の有利不利が混ざらないように、試合ごとにずらす
                Match    match(*data, CpuPlayers(4, static_cast<u32>(seed)), years, static_cast<Tsukino::u64>(seed) * 7919);
                const int count = PlayToEnd(match, counts);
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
                ++styles[static_cast<int>(match.State().players[best].style)];
                winner += static_cast<double>(match.TotalAssets(best));
                loser += static_cast<double>(match.TotalAssets(worst));
                const u32 heritages = static_cast<u32>(data->heritages.Rows().size());
                for(u32 h = 0; h < heritages; ++h) {
                    restored += match.RestorationPercent(h) / static_cast<double>(heritages);
                    sole += match.SoleRestorer(h) >= 0 ? 1 : 0;
                }
            }
            const auto each = [&](EventType type) { return static_cast<double>(counts[static_cast<int>(type)]) / matches; };
            std::printf("  %s %3d years x %d: 1st %.0f, 4th %.0f, restored %.1f%% (sole %.1f), commands %.0f, in debt %d, wins by seat %d/%d/%d/%d\n", data->map.id.c_str(), years, matches,
                        winner / matches, loser / matches, restored / matches, sole / matches, commands / matches, debts, wins[0], wins[1], wins[2], wins[3]);
            std::printf("     per match: torches %.1f, cards %.1f, sold %.1f, shadow moved %.1f took %.1f weathered %.1f, events %.1f, blessings %.1f, place events %.1f\n", each(EventType::TorchReached),
                        each(EventType::CardUsed), each(EventType::ProjectSold), each(EventType::ShadowMoved), each(EventType::ShadowTook),
                        each(EventType::ShadowWeathered), each(EventType::WorldEvent), each(EventType::Blessing), each(EventType::PlaceEvent));
            std::printf("     wins: balanced %d, explorer %d, investor %d, trickster %d\n", styles[0], styles[1], styles[2], styles[3]);
        }
    }
}

int main(int argc, char* argv[]) {
    return Tsukino::Core::Testing::RunAll(argc, argv);
}

// 同じ人に憑いたままの影は、月がたつと濃い影、大いなる影へ育つ。移れば元に戻る
TEST(ShadowGrowsWhileItStays) {
    MatchState state   = Match(RealData(), kTwoPlayers, 3, 2).State();
    state.shadowPlayer = 0;
    Match match(RealData(), state);
    CHECK(match.ShadowLevel() == 0);
    std::vector<i32> levels;
    for(int month = 0; month < 5; ++month) {
        MatchState next = match.State();
        next.shadowAge  = month;
        CHECK(Match(RealData(), next).ShadowLevel() == (month >= 4 ? 2 : month >= 2 ? 1 : 0));
    }
    // 大いなる影は、奪う額が忘却の影の2倍
    {
        MatchState calm = state, great = state;
        great.shadowAge = 4;
        calm.players[0].cash = great.players[0].cash = 100000;
        const u32 node = FindSpace(SpaceType::Income);
        i64       took[2] = {0, 0};
        for(int k = 0; k < 2; ++k) {
            MatchState s2 = k == 0 ? calm : great;
            for(const GameEvent& event : LandOn(node, s2).events) {
                if(event.type == EventType::ShadowTook)
                    took[k] = event.amount;
            }
        }
        CHECK(took[0] == 0 || took[1] == 0 || took[1] == took[0] * 2);
    }
    // 月が終わるごとに育ち、育つと知らせる
    {
        Match  played(RealData(), CpuPlayers(2), 3, 9);
        i32    grew = 0, levelSeen = 0;
        CpuAgent cpu;
        for(int i = 0; i < 20000 && played.State().phase != Phase::MatchEnd; ++i) {
            const i32 before = played.State().shadowPlayer;
            const CommandResult result = played.Submit(cpu.Decide(played));
            for(const GameEvent& event : result.events) {
                if(event.type == EventType::ShadowGrew) {
                    ++grew;
                    levelSeen = std::max(levelSeen, static_cast<i32>(event.amount));
                    CHECK(static_cast<i32>(event.player) == played.State().shadowPlayer || before >= 0);
                }
                if(event.type == EventType::ShadowMoved || event.type == EventType::ShadowLeft)
                    CHECK(played.State().shadowAge == 0 || played.State().shadowPlayer >= 0);
            }
        }
        std::printf("  the shadow grew %d times (up to level %d)\n", grew, levelSeen);
        CHECK(grew > 0);
    }
    // 影が移ると、育ち具合は元に戻る。記録にも残る
    {
        MatchState aged = Match(RealData(), kTwoPlayers, 3, 2).State();
        aged.shadowPlayer = 0;
        aged.shadowAge    = 5;
        std::string error;
        const auto  saved = ReadSave(RealData(), WriteSave(RealData(), aged), error);
        CHECK(saved && saved->shadowAge == 5);
        Match bell = WithCard("bell", 0);
        MatchState withAge = bell.State();
        withAge.shadowAge  = 5;
        Match moved(RealData(), withAge);
        CHECK(moved.ShadowLevel() == 2 && moved.Submit(UseCard{0, 1}).accepted && moved.State().shadowAge == 0 && moved.ShadowLevel() == 0);
    }
}

// 事業の値打ちは年ごとに上がり（収入の伸びの半分）、名高い遺産は費用が高く事業が多い
TEST(PricesGrowAndFameCosts) {
    const GameData& data  = RealData();
    MatchState      state = Match(data, kTwoPlayers, 3, 1).State();
    const i64       cost  = data.heritages.Rows()[0].projects[0].cost;
    CHECK(Match(data, state).Price(0, 0) == cost);
    state.year = 3;
    const Match later(data, state);
    CHECK(later.Value(0, 0) == cost * (100 + 2 * data.rules.priceGrowthPercent) / 100 && later.Price(0, 0) == later.Value(0, 0));
    CHECK(later.Refund(0, 0) == later.Value(0, 0) * data.rules.sellPercent / 100);

    // 全世界では約3割が名高い遺産。事業は1〜5件
    GameData atlas;
    CHECK(atlas.Load("Assets", "atlas"));
    std::size_t normal = 0, famous = 0, fewest = 9, most = 0;
    for(const HeritageData& heritage : atlas.heritages.Rows()) {
        if(heritage.kind != HeritageKind::Normal)
            continue;
        ++normal;
        famous += heritage.fame >= 2 ? 1 : 0;
        fewest = std::min(fewest, heritage.projects.size());
        most   = std::max(most, heritage.projects.size());
    }
    std::printf("  atlas: %zu of %zu heritages are famous, %zu to %zu projects\n", famous, normal, fewest, most);
    CHECK(famous * 100 / normal >= 25 && famous * 100 / normal <= 35 && fewest == 1 && most == 5);

    // データから消した事業を持つ古いセーブは、その費用を返して読む
    for(u32 h = 0; h < atlas.heritages.Rows().size(); ++h) {
        const HeritageData& heritage = atlas.heritages.Rows()[h];
        if(heritage.retired.empty())
            continue;
        MatchState  saved = Match(atlas, kTwoPlayers, 3, 1).State();
        const i64   cash  = saved.players[1].cash;
        std::string text  = WriteSave(atlas, saved);
        const auto  at    = text.find("\"projects\": []");
        CHECK(at != std::string::npos);
        text.replace(at, std::string("\"projects\": []").size(),
                     "\"projects\": [{\"heritage\": \"" + heritage.id + "\", \"project\": \"" + heritage.retired.front().id + "\", \"owner\": 1}]");
        std::string error;
        const auto  read = ReadSave(atlas, text, error);
        CHECK(read && read->players[1].cash == cash + heritage.retired.front().cost);
        break;
    }
}

TEST(EveryWorldHeritageHasAnIntroduction) {
    // ひとつの世界の28件には、自分たちの言葉の紹介がある
    const GameData& data = RealData();
    for(const HeritageData& heritage : data.heritages.Rows()) {
        const AboutData* about = data.AboutOf(heritage);
        CHECK(about && !about->text.empty());
    }
    // 記事名がわかれば記事へ、わからなければ名前で探すページへ。日本語は %XX にする
    const HeritageData& kyoto = *data.heritages.Find("kyoto");
    CHECK(data.WikipediaUrl(kyoto).rfind("https://ja.wikipedia.org/wiki/%E5%8F%A4", 0) == 0);
    HeritageData unknown = kyoto;
    unknown.number       = 999999;
    unknown.name         = "A b";
    CHECK(data.WikipediaUrl(unknown) == "https://ja.wikipedia.org/w/index.php?search=A%20b");
}

namespace {
    // 人の番で、待っている物に答えて番を終える（クイズと出来事は1番目、売却は最初の事業、ルーレットはそのまま止める）
    void FinishHumanTurn(Match& match) {
        for(int guard = 0; guard < 100 && !match.Current().isCpu; ++guard) {
            const Phase phase = match.State().phase;
            if(phase == Phase::AwaitQuiz)
                match.Submit(AnswerQuiz{0});
            else if(phase == Phase::AwaitPlaceChoice)
                match.Submit(ChoosePlace{0});
            else if(phase == Phase::AwaitSell)
                match.Submit(match.OwnedProjects(match.State().currentPlayer).front());
            else if(phase == Phase::AwaitInvest)
                match.Submit(EndInvest{});
            else if(phase == Phase::AwaitRoulette)
                match.Submit(StopRoulette{0});
            else if(phase == Phase::AwaitListen)
                match.Submit(Listen{false});
            else
                return;
        }
    }

    // CPU の番を、人の番が来るか試合が終わるまで進める
    void PlayCpuTurns(Match& match) {
        CpuAgent cpu;
        for(int guard = 0; guard < 1000 && match.State().phase != Phase::MatchEnd && match.Current().isCpu; ++guard) match.Submit(cpu.Decide(match));
    }

    // はじめての旅の出目で振る
    bool RollTutorialDice(Match& match, i32 total) {
        const std::vector<i32> faces = Tutorial::Faces(match, total);
        const auto             spins = match.DiceSpins();
        if(faces.size() != spins.size())
            return false;
        RollDice roll;
        for(std::size_t i = 0; i < spins.size(); ++i) roll.stops.push_back(spins[i].StopFor(faces[i] - 1, static_cast<i32>(i) * 5));
        match.Submit(roll);
        return match.State().phase == Phase::AwaitMove && match.State().dice == total;
    }

    // ちょうどの歩数で goal へ進んで止まる
    bool WalkTo(Match& match, i32 goal) {
        const MatchState& state = match.State();
        for(const auto& way : match.Data().board.PathsExactly(match.Current().node, static_cast<u32>(state.StepsLeft()))) {
            if(static_cast<i32>(way.back()) != goal)
                continue;
            for(std::size_t i = 1; i < way.size(); ++i) match.Submit(StepTo{way[i]});
            return match.Submit(ConfirmMove{}).accepted;
        }
        return false;
    }

    bool BuyCheapest(Match& match) {
        const u32 heritage = static_cast<u32>(match.CurrentHeritage());
        for(u32 i = 0; i < match.State().owners[heritage].size(); ++i) {
            if(match.CanBuy(heritage, i))
                return match.Submit(BuyProject{i}).accepted;
        }
        return false;
    }

    i32 CardSlot(const Match& match, const char* id) {
        const auto& cards = match.Current().cards;
        const auto  card  = match.Data().cards.IndexOf(id);
        const auto  found = std::find(cards.begin(), cards.end(), card.value_or(~0u));
        return found == cards.end() ? -1 : static_cast<i32>(found - cards.begin());
    }

    // はじめての旅を、付箋の通りに遊ぶ。学ぶ場面がすべて来たかを返す
    bool PlayTutorial(Tsukino::u64 seed) {
        const GameData& data  = RealData();
        Match           match(data, Tutorial::Start(data, "A", "B", seed));
        const auto&     state = match.State();
        const auto      leg   = [&](std::size_t i) { return Tutorial::kLegs[i]; };
        bool            ok    = state.phase == Phase::AwaitAction && state.month == 9 && match.Current().cards.size() == 2;

        // 1番目の番：万里の長城でクイズに答え、職人の約束で安く事業を買う
        const auto answer = [&] {
            while(state.phase == Phase::AwaitQuiz || state.phase == Phase::AwaitPlaceChoice) match.Submit(state.phase == Phase::AwaitQuiz ? Command(AnswerQuiz{0}) : Command(ChoosePlace{0}));
        };
        ok = ok && RollTutorialDice(match, Tutorial::Dice(match, leg(0))) && WalkTo(match, Tutorial::Goal(match, leg(0))) && state.phase == Phase::AwaitQuiz;
        answer();
        const i32 craftsman = CardSlot(match, "craftsman");
        ok = ok && state.phase == Phase::AwaitInvest && craftsman >= 0 && match.Submit(UseCard{static_cast<u32>(craftsman)}).accepted && match.Discount() == 30 && BuyCheapest(match);
        FinishHumanTurn(match);
        PlayCpuTurns(match);
        ok = ok && state.phase == Phase::AwaitAction && state.currentPlayer == 0 && state.month == 10 && state.torchNode == *data.heritages.IndexOf("angkor");

        // 2番目の番：追い風の帆でサイコロを2個にして灯へ。影は CPU に憑く
        ok = ok && match.Submit(UseCard{static_cast<u32>(CardSlot(match, "tailwind"))}).accepted && state.diceCount == 2;
        ok = ok && Tutorial::Dice(match, leg(1)) == 4;
        ok = ok && RollTutorialDice(match, 4);
        ok = ok && WalkTo(match, Tutorial::Goal(match, leg(1)));
        answer();
        ok = ok && state.phase == Phase::AwaitRoulette && state.roulette == RouletteKind::Torch;
        ok = ok && match.Submit(StopRoulette{0}).accepted;
        answer();
        ok = ok && state.phase == Phase::AwaitInvest && state.shadowPlayer == 1;
        ok = ok && BuyCheapest(match);
        FinishHumanTurn(match);
        PlayCpuTurns(match);
        ok = ok && state.phase == Phase::AwaitAction && state.currentPlayer == 0 && state.month == 11;

        // 3番目の番：隣の収入のマスで、ルーレットを止める
        ok = ok && RollTutorialDice(match, Tutorial::Dice(match, leg(2))) && WalkTo(match, Tutorial::Goal(match, leg(2)));
        ok = ok && state.phase == Phase::AwaitRoulette && state.roulette == RouletteKind::Income;
        FinishHumanTurn(match);
        PlayCpuTurns(match);
        ok = ok && state.phase == Phase::AwaitAction && state.currentPlayer == 0 && state.month == 12;

        // 4番目の番：好きに進むと、決算で旅が終わる
        if(ok) {
            match.Submit(RollDice{{0}});
            const auto ways = data.board.PathsExactly(match.Current().node, static_cast<u32>(state.StepsLeft()));
            for(std::size_t i = 1; i < ways.front().size(); ++i) match.Submit(StepTo{ways.front()[i]});
            match.Submit(ConfirmMove{});
            FinishHumanTurn(match);
            PlayCpuTurns(match);
        }
        return ok && state.phase == Phase::MatchEnd;
    }
}    // namespace

TEST(TutorialReachesEveryLesson) {
    // 決めた種なら、灯は動かず、出目に足す数も付かないので、付箋の通りに遊ぶと学ぶ場面がすべて来る
    CHECK(PlayTutorial(Tutorial::kSeed));
    // 狙った目で止めるコマ数は、押したコマ数より後で、その面に止まる
    const Spin spin{6, 2, 3};
    for(i32 face = 0; face < 6; ++face) {
        const i32 stop = spin.StopFor(face, 10);
        CHECK(stop >= 10 && stop < 16 && spin.Result(stop) == face);
    }
}
