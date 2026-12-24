//----------------------------------------------------------------------------
//! @file   CpuAgent.cpp
//! @brief  操作を決める人（CPU）の実装
//----------------------------------------------------------------------------
#include "Rules/CpuAgent.hpp"

#include <algorithm>
#include <limits>
#include <optional>

// 名前空間 : LostHeritage
namespace LostHeritage {

    namespace {
        //! 性格ごとの、重んじる物です。
        struct Taste {
            i32  torch;           // 灯への1マスの近さ
            i32  heritage;        // 投資できる遺産に止まること
            i32  card;            // カードのマスに止まること
            i64  spendPercent;    // 1件の修復に使ってよい、所持金の割合
            bool mean;            // 進んで人の邪魔をするか
        };

        //----------------------------------------------------------------------------
        //! 性格から、重んじる物を返します。
        //! @param  [in] style 性格
        //! @return 重んじる物
        //----------------------------------------------------------------------------
        Taste TasteOf(CpuStyle style) {
            switch(style) {
                case CpuStyle::Explorer: return {6, 1, 1, 60, false};
                case CpuStyle::Investor: return {3, 8, 1, 75, false};
                case CpuStyle::Trickster: return {4, 2, 6, 50, true};
                default: return {4, 3, 2, 55, false};
            }
        }

        //----------------------------------------------------------------------------
        //! 灯までのマス数を返します。
        //! @param  [in] match  試合
        //! @param  [in] player プレイヤーの番号
        //! @return マス数
        //----------------------------------------------------------------------------
        u32 ToTorch(const Match& match, u32 player) {
            return match.Data().board.Distance(match.State().players[player].node, match.State().torchNode);
        }

        //----------------------------------------------------------------------------
        //! 自分以外から、評価の最も高い人を選びます。
        //! @param  [in] match 試合
        //! @param  [in] score プレイヤーの番号から評価を返す関数
        //! @return プレイヤーの番号（1人きりなら自分）
        //----------------------------------------------------------------------------
        template <class TScore>
        u32 BestRival(const Match& match, TScore score) {
            const u32 self = match.State().currentPlayer;
            u32       best = self;
            for(u32 i = 0; i < match.State().players.size(); ++i) {
                if(i != self && (best == self || score(i) > score(best)))
                    best = i;
            }
            return best;
        }

        //----------------------------------------------------------------------------
        //! 性格に合う、いちばん買いたい事業を選びます。
        //! @param  [in] match    試合
        //! @param  [in] heritage 遺産の番号
        //! @return 事業の番号（無ければ -1）
        //----------------------------------------------------------------------------
        i32 WantedProject(const Match& match, u32 heritage) {
            const auto& projects = match.Data().heritages.Rows()[heritage].projects;
            const i64   budget   = match.Current().cash * TasteOf(match.Current().style).spendPercent / 100;
            i32         best     = -1;
            for(u32 i = 0; i < projects.size(); ++i) {
                const bool affordable = match.CanBuy(heritage, i) && match.Price(heritage, i) <= budget;
                if(affordable && (best < 0 || projects[i].yieldPercent > projects[best].yieldPercent))
                    best = static_cast<i32>(i);
            }
            return best;
        }

        //----------------------------------------------------------------------------
        //! 使いたいカードを選びます。
        //! @param  [in] match 試合
        //! @return 使い方（使わないなら空）
        //----------------------------------------------------------------------------
        std::optional<Command> WantedCard(const Match& match) {
            const MatchState& state    = match.State();
            const u32         self     = state.currentPlayer;
            const u32         distance = ToTorch(match, self);
            const u32         sides    = static_cast<u32>(match.Data().rules.diceSides);
            const Taste       taste    = TasteOf(match.Current().style);
            for(u32 slot = 0; slot < match.Current().cards.size(); ++slot) {
                const CardData& card   = match.Data().cards.Rows()[match.Current().cards[slot]];
                u32             target = 0;
                bool            want   = false;
                switch(card.effect) {
                    case CardEffect::Dice: want = distance >= static_cast<u32>(card.amount) * 4; break;
                    case CardEffect::Choose:
                        want   = distance >= 1 && distance <= sides;
                        target = distance;
                        break;
                    case CardEffect::Warp: want = distance > 14; break;
                    case CardEffect::Swap:
                        target = BestRival(match, [&](u32 i) { return -static_cast<i32>(ToTorch(match, i)); });
                        want   = ToTorch(match, target) + 8 <= distance;
                        break;
                    case CardEffect::Cash: want = true; break;
                    // 修復の割引は、遺産に止まってから、買いたい物があるときに使う
                    case CardEffect::Discount:
                        want = state.phase == Phase::AwaitInvest && WantedProject(match, static_cast<u32>(match.CurrentHeritage())) >= 0;
                        break;
                    case CardEffect::Banish:
                        target = BestRival(match, [&](u32 i) { return match.TotalAssets(i); });
                        want   = true;
                        break;
                    case CardEffect::Slow:
                        target = BestRival(match, [&](u32 i) { return -static_cast<i32>(ToTorch(match, i)); });
                        want   = taste.mean || ToTorch(match, target) <= sides;
                        break;
                    // 影が憑いていて、まだ守りが無ければ
                    case CardEffect::Shield: want = state.shadowPlayer == static_cast<i32>(self) && match.Current().shields == 0; break;
                    // 配当は、投資が育ってから受け取る（手札がいっぱいなら今）
                    case CardEffect::Yield:
                        want = match.Invested(self) * card.amount / 100 >= match.QuizReward() * 2
                               || match.Current().cards.size() >= static_cast<std::size_t>(match.Data().rules.handLimit);
                        break;
                    case CardEffect::Toll:
                        target = BestRival(match, [&](u32 i) { return match.State().players[i].cash; });
                        want   = match.State().players[target].cash > 0;
                        break;
                }
                const UseCard command{slot, target};
                if(want && match.WhyNotUse(command).empty())
                    return command;
            }
            return std::nullopt;
        }

        //----------------------------------------------------------------------------
        //! 次の1歩を選びます。
        //! @param  [in] match 試合
        //! @return 操作
        //----------------------------------------------------------------------------
        Command NextStep(const Match& match) {
            const MatchState& state   = match.State();
            const Board&      board   = match.Data().board;
            const Taste       taste   = TasteOf(match.Current().style);
            const bool        haunted = state.shadowPlayer == static_cast<i32>(state.currentPlayer);
            const bool        hasRoom = match.Current().cards.size() < static_cast<std::size_t>(std::max(match.Data().rules.handLimit, 0));

            std::vector<u32> best;
            i32              bestScore = std::numeric_limits<i32>::min();
            for(auto& path : board.PathsExactly(state.path.front(), static_cast<u32>(state.dice))) {
                const u32 end   = path.back();
                i32       score = -static_cast<i32>(board.Distance(end, state.torchNode)) * taste.torch;
                if(end == state.torchNode)
                    score += 10;
                switch(board.Node(end).type) {
                    case SpaceType::Heritage: {
                        // 季節の恵みのある遺産は、少しだけ好む
                        const u32 heritage = static_cast<u32>(board.Node(end).heritage);
                        if(WantedProject(match, heritage) >= 0)
                            score += taste.heritage + (match.Data().blessingsOf[heritage].empty() ? 0 : 1);
                        break;
                    }
                    case SpaceType::Card: score += hasRoom ? taste.card : 0; break;
                    case SpaceType::Loss: score -= 2; break;
                    case SpaceType::Bonus: score += 1; break;
                    case SpaceType::Event:
                    case SpaceType::Income: break;
                    // 灯の近くへ飛ぶかもしれない。遠くへ飛ぶかもしれない
                    case SpaceType::Leap: score += 1; break;
                }
                // 影に憑かれていたら、人とすれ違える道を選ぶ
                if(haunted) {
                    for(u32 i = 0; i < state.players.size(); ++i) {
                        if(i != state.currentPlayer && std::find(path.begin() + 1, path.end(), state.players[i].node) != path.end())
                            score += 12;
                    }
                }
                if(score > bestScore) {
                    bestScore = score;
                    best      = std::move(path);
                }
            }
            // 同じ計算を毎歩やり直すので、ここまでの道は必ず best の前半と一致する（人から引き継いだ場合だけずれる）
            if(!std::equal(state.path.begin(), state.path.end(), best.begin()))
                return StepBack{};
            return StepTo{best[state.path.size()]};
        }

        //----------------------------------------------------------------------------
        //! 遺産の出来事の選択肢を、お金に直した値で比べて選びます。
        //! @param  [in] match 試合
        //! @return 操作
        //----------------------------------------------------------------------------
        Command ChoosePlaceChoice(const Match& match) {
            const MatchState&     state    = match.State();
            const PlaceEventData& event    = match.Data().placeEvents.Rows()[static_cast<u32>(state.placeEvent)];
            const u32             heritage = static_cast<u32>(match.CurrentHeritage());
            const HeritageData&   row      = match.Data().heritages.Rows()[heritage];
            const Taste           taste    = TasteOf(match.Current().style);
            const i64             unit     = match.QuizReward();    // カード1枚や1マスの目安
            // 割引で得をするのは、この後に買いたい事業の分
            i64 wanted = 0;
            for(u32 p = 0; p < row.projects.size(); ++p) {
                if(state.owners[heritage][p] < 0 && match.Value(heritage, p) <= match.Current().cash)
                    wanted = std::max(wanted, match.Value(heritage, p));
            }
            i64 invested = 0;
            for(u32 p = 0; p < row.projects.size(); ++p) {
                if(state.owners[heritage][p] == static_cast<i32>(state.currentPlayer))
                    invested += row.projects[p].cost;
            }
            u32 best      = 0;
            i64 bestValue = std::numeric_limits<i64>::min();
            for(u32 c = 0; c < event.choices.size(); ++c) {
                i64 value = 0;
                for(const PlaceEffectData& effect : event.choices[c].effects) {
                    switch(effect.kind) {
                        case PlaceEffect::Cash: value += match.PlaceCash(effect.amount); break;
                        case PlaceEffect::Card: value += effect.amount * unit * taste.card / 2; break;
                        case PlaceEffect::Discount: value += wanted * effect.amount / 100 * taste.heritage / 3; break;
                        case PlaceEffect::Yield: value += invested * effect.amount / 100; break;
                        case PlaceEffect::Slow: value -= unit * taste.torch / 4; break;
                        case PlaceEffect::Dice: value += effect.amount * unit * taste.torch / 8; break;
                    }
                }
                if(value > bestValue) {
                    best      = c;
                    bestValue = value;
                }
            }
            return ChoosePlace{best};
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 次の操作を決めます。
    //----------------------------------------------------------------------------
    Command CpuAgent::Decide(const Match& match) {
        const MatchState& state = match.State();
        switch(state.phase) {
            case Phase::AwaitMove:
                if(state.StepsLeft() == 0)
                    return ConfirmMove{};
                return NextStep(match);
            case Phase::AwaitInvest: {
                if(const auto card = WantedCard(match))
                    return *card;
                const i32 project = WantedProject(match, static_cast<u32>(match.CurrentHeritage()));
                if(project >= 0)
                    return BuyProject{static_cast<u32>(project)};
                return EndInvest{};
            }
            case Phase::AwaitRoulette: return StopRoulette{};
            case Phase::AwaitFarewell: return Farewell{};
            case Phase::AwaitListen: return Listen{false};    // 聴くのは、人だけ
            case Phase::AwaitQuiz: return AnswerQuiz{0};      // クイズは人だけに出るが、念のため
            case Phase::AwaitPlaceChoice: return ChoosePlaceChoice(match);
            case Phase::AwaitSell: {
                // 1件で負債を返せる中で最も小さい物。無ければ、最も大きい物から手放す
                const auto owned = match.OwnedProjects(state.currentPlayer);
                for(const SellProject& project : owned) {
                    if(match.Current().cash + match.Refund(project.heritage, project.project) >= 0)
                        return project;
                }
                return owned.back();
            }
            default:
                if(const auto card = WantedCard(match))
                    return *card;
                return RollDice{};
        }
    }

}    // namespace LostHeritage
