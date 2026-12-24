//----------------------------------------------------------------------------
//! @file   Tutorial.cpp
//! @brief  はじめての旅の実装
//----------------------------------------------------------------------------
#include "Rules/Tutorial.hpp"

#include <algorithm>

// 名前空間 : LostHeritage
namespace LostHeritage {

    namespace Tutorial {

        //----------------------------------------------------------------------------
        //! はじめての旅の、始まりの状態を作ります。
        //----------------------------------------------------------------------------
        MatchState Start(const GameData& data, const std::string& player, const std::string& cpu, Tsukino::u64 seed) {
            MatchState state = Match(data, {{player, false}, {cpu, true, CpuStyle::Balanced}}, 1, seed).State();
            const auto index = [&data](const char* id) { return data.heritages.IndexOf(id).value_or(0); };
            // 秋から始め、4つの番で年末の決算まで行く
            state.month = 9;
            // 灯は、2番目の番でカードを使えば届く所。CPU は灯から遠くにいて、灯に着くと影が CPU に憑く
            state.torchNode       = index("angkor");
            state.torchHistory    = {state.torchNode};
            state.players[1].node = index("rapa_nui");
            // サイコロの前に使うカードと、遺産に止まってから使うカード
            for(const char* id : {"tailwind", "craftsman"}) {
                if(const auto card = data.cards.IndexOf(id))
                    state.players[0].cards.push_back(*card);
            }
            state.quizzes = true;
            return state;
        }

        //----------------------------------------------------------------------------
        //! 進む先のマスを返します。
        //----------------------------------------------------------------------------
        i32 Goal(const Match& match, const TutorialLeg& leg) {
            const GameData&   data  = match.Data();
            const MatchState& state = match.State();
            switch(leg.goal) {
                case TutorialGoal::Heritage: {
                    const auto heritage = data.heritages.IndexOf(leg.heritage);
                    return heritage ? static_cast<i32>(*heritage) : -1;
                }
                case TutorialGoal::Torch: return static_cast<i32>(state.torchNode);
                case TutorialGoal::Income: {
                    const u32 from = state.path.empty() ? match.Current().node : state.path.front();
                    for(const auto& link : data.board.GetGraph().Links(from)) {
                        const SpaceType type = data.board.Node(link.to).type;
                        if(type == SpaceType::Income || type == SpaceType::Bonus)
                            return static_cast<i32>(link.to);
                    }
                    return -1;
                }
            }
            return -1;
        }

        //----------------------------------------------------------------------------
        //! 出す目を返します。
        //----------------------------------------------------------------------------
        i32 Dice(const Match& match, const TutorialLeg& leg) {
            if(leg.dice > 0)
                return leg.dice;
            const i32 goal = Goal(match, leg);
            if(goal < 0)
                return 0;
            const MatchState& state = match.State();
            const u32         from  = state.path.empty() ? match.Current().node : state.path.front();
            return static_cast<i32>(match.Data().board.Distance(from, static_cast<u32>(goal)));
        }

        //----------------------------------------------------------------------------
        //! 目の合計を出す、サイコロごとの目を返します。
        //----------------------------------------------------------------------------
        std::vector<i32> Faces(const Match& match, i32 total) {
            const std::vector<Spin> spins = match.DiceSpins();
            std::vector<i32>        faces;
            i32                     rest = total - match.Current().boost;
            // なるべく同じくらいの目に分ける
            for(std::size_t i = 0; i < spins.size(); ++i) {
                const i32 left  = static_cast<i32>(spins.size() - i - 1);    // この後のサイコロの数
                const i32 sides = spins[i].faces;
                const i32 low = std::max(1, rest - left * sides), high = std::min(sides, rest - left);
                if(low > high)
                    return {};
                const i32 face = std::clamp((rest + left) / (left + 1), low, high);
                faces.push_back(face);
                rest -= face;
            }
            if(rest != 0)
                return {};
            return faces;
        }

    }    // namespace Tutorial

}    // namespace LostHeritage
