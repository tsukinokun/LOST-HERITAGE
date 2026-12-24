//----------------------------------------------------------------------------
//! @file   SaveData.cpp
//! @brief  試合の記録の実装
//----------------------------------------------------------------------------
#include "Rules/SaveData.hpp"

#include <cereal/archives/json.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/vector.hpp>

#include <algorithm>
#include <sstream>
#include <stdexcept>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using cereal::make_nvp;

    namespace {
        constexpr i32 kVersion = 7;    // 記録の形式の番号。読めなくなる変更をしたら上げる

        //! 記録するプレイヤー1人です。
        struct SavedPlayer {
            std::string              name;
            bool                     isCpu = false;
            i32                      style = 0;
            i64                      cash  = 0;
            std::string              node;
            std::vector<std::string> cards;
            bool                     slowed = false;

            template <class Archive>
            void serialize(Archive& archive) {
                archive(make_nvp("name", name), make_nvp("isCpu", isCpu), make_nvp("style", style), make_nvp("cash", cash), make_nvp("node", node),
                        make_nvp("cards", cards), make_nvp("slowed", slowed));
            }
        };

        //! 記録する事業1件です。
        struct SavedProject {
            std::string heritage;
            std::string project;
            i32         owner = 0;

            template <class Archive>
            void serialize(Archive& archive) {
                archive(make_nvp("heritage", heritage), make_nvp("project", project), make_nvp("owner", owner));
            }
        };

        //! 記録する試合です。
        //! 遺産ごとに出したクイズの種類（7番の形式から）
        struct SavedQuiz {
            std::string heritage;
            i32         kinds = 0;    // 種類の印（1 << QuizKind）

            template <class Archive>
            void serialize(Archive& archive) {
                archive(make_nvp("heritage", heritage), make_nvp("kinds", kinds));
            }
        };

        struct SavedMatch {
            i32                         version = kVersion;
            std::string                 map     = "world";    // 地図の id（1番の形式には無く、どれも世界だった）
            i32                         year = 1, month = 1, totalYears = 1;
            u32                         currentPlayer = 0;
            i32                         shadowPlayer  = -1;
            bool                        lingering     = false;    // すべて修復した後も、旅を続けると決めたか（3番の形式から）
            std::string                 torch;
            Tsukino::Core::Math::Random random;
            std::vector<SavedPlayer>    players;
            std::vector<SavedProject>   projects;
            std::vector<std::string>    quizzed;    // クイズに答えた遺産（4〜6番の形式。読むと、全種類を出したことにする）
            std::vector<SavedQuiz>      quizKinds;  // 遺産ごとに出したクイズの種類（7番の形式から）
            std::vector<std::string>    torches;    // これまで灯が灯った遺産（7番の形式から）
            i32                         shadowAge = 0;    // 影が今の人に憑いてからの月数（7番の形式から）
            std::vector<i32>            boosts;     // [プレイヤー] 次のサイコロに足す数（5番の形式から）
            std::vector<i32>            shields;    // [プレイヤー] 影を防ぐお守りの数（6番の形式から）
            i32                         monthDiscount = 0;        // この月の全員の割引（6番の形式から）
            bool                        shadowResting = false;    // この月は影が休むか（6番の形式から）

            template <class Archive>
            void serialize(Archive& archive) {
                archive(make_nvp("version", version));
                if(version < 1 || version > kVersion)
                    throw std::runtime_error("the version is not supported");
                if(version >= 2)
                    archive(make_nvp("map", map));
                if(version >= 3)
                    archive(make_nvp("lingering", lingering));
                if(version >= 7)
                    archive(make_nvp("quizKinds", quizKinds), make_nvp("torches", torches), make_nvp("shadowAge", shadowAge));
                else if(version >= 4)
                    archive(make_nvp("quizzed", quizzed));
                if(version >= 5)
                    archive(make_nvp("boosts", boosts));
                if(version >= 6)
                    archive(make_nvp("shields", shields), make_nvp("monthDiscount", monthDiscount), make_nvp("shadowResting", shadowResting));
                archive(make_nvp("year", year), make_nvp("month", month), make_nvp("totalYears", totalYears), make_nvp("currentPlayer", currentPlayer),
                        make_nvp("shadowPlayer", shadowPlayer), make_nvp("torch", torch), make_nvp("random", random), make_nvp("players", players),
                        make_nvp("projects", projects));
            }
        };

        //----------------------------------------------------------------------------
        //! 条件を満たさなければ例外を投げます。
        //! @param  [in] ok     条件
        //! @param  [in] reason 理由
        //----------------------------------------------------------------------------
        void Require(bool ok, const std::string& reason) {
            if(!ok)
                throw std::runtime_error(reason);
        }

        //----------------------------------------------------------------------------
        //! 記録から状態を作ります。おかしな値があれば例外を投げます。
        //! @param  [in] data  マスターデータ
        //! @param  [in] saved 記録
        //! @return 状態
        //----------------------------------------------------------------------------
        MatchState Restore(const GameData& data, const SavedMatch& saved) {
            const auto findNode = [&](const std::string& id) {
                for(u32 i = 0; i < data.board.NodeCount(); ++i) {
                    if(data.board.Node(i).id == id)
                        return i;
                }
                throw std::runtime_error("the space '" + id + "' does not exist");
            };
            const i32 count = static_cast<i32>(saved.players.size());
            Require(count >= 1 && count <= 4, "the number of players is out of range");
            Require(saved.currentPlayer < saved.players.size() && saved.shadowPlayer >= -1 && saved.shadowPlayer < count, "a player number is out of range");
            Require(saved.boosts.empty() || saved.boosts.size() == saved.players.size(), "the dice boosts do not match the players");
            Require(saved.shields.empty() || saved.shields.size() == saved.players.size(), "the shields do not match the players");
            Require(saved.monthDiscount >= 0 && saved.monthDiscount <= 90, "the discount is out of range");
            Require(saved.year >= 1 && saved.year <= saved.totalYears && saved.month >= 1 && saved.month <= 12, "the date is out of range");

            MatchState state;
            state.phase         = Phase::AwaitAction;
            state.random        = saved.random;
            state.currentPlayer = saved.currentPlayer;
            state.shadowPlayer  = saved.shadowPlayer;
            state.lingering     = saved.lingering;
            state.monthDiscount = saved.monthDiscount;
            state.shadowResting = saved.shadowResting;
            state.year          = saved.year;
            state.month         = saved.month;
            state.totalYears    = saved.totalYears;
            state.torchNode     = findNode(saved.torch);
            state.shadowAge     = std::max(saved.shadowAge, 0);
            const i32 torch     = data.board.Node(state.torchNode).heritage;
            Require(torch >= 0 && data.heritages.Rows()[static_cast<u32>(torch)].kind == HeritageKind::Normal, "the torch is not on a heritage");
            for(const SavedPlayer& player : saved.players) {
                Require(player.style >= 0 && player.style <= static_cast<i32>(CpuStyle::Trickster), "a CPU style is out of range");
                PlayerState restored;
                restored.name   = player.name;
                restored.isCpu  = player.isCpu;
                restored.style  = static_cast<CpuStyle>(player.style);
                restored.cash   = player.cash;
                restored.node   = findNode(player.node);
                restored.slowed = player.slowed;
                restored.boost   = saved.boosts.empty() ? 0 : std::max(saved.boosts[state.players.size()], 0);
                restored.shields = saved.shields.empty() ? 0 : std::max(saved.shields[state.players.size()], 0);
                for(const std::string& id : player.cards) {
                    const auto card = data.cards.IndexOf(id);
                    Require(card.has_value(), "the card '" + id + "' does not exist");
                    restored.cards.push_back(*card);
                }
                state.players.push_back(std::move(restored));
            }
            for(const HeritageData& heritage : data.heritages.Rows()) state.owners.emplace_back(heritage.projects.size(), -1);
            for(const SavedProject& project : saved.projects) {
                const auto heritage = data.heritages.IndexOf(project.heritage);
                Require(heritage.has_value(), "the heritage '" + project.heritage + "' does not exist");
                const auto& rows  = data.heritages.Rows()[*heritage].projects;
                const auto  found = std::find_if(rows.begin(), rows.end(), [&](const ProjectData& row) { return row.id == project.project; });
                Require(project.owner >= 0 && project.owner < count, "the project '" + project.project + "' is broken");
                if(found == rows.end()) {
                    // データから消した事業なら、費用を持ち主へ返す
                    const auto& retired = data.heritages.Rows()[*heritage].retired;
                    const auto  gone    = std::find_if(retired.begin(), retired.end(), [&](const RetiredProject& row) { return row.id == project.project; });
                    Require(gone != retired.end(), "the project '" + project.project + "' is broken");
                    state.players[static_cast<std::size_t>(project.owner)].cash += gone->cost;
                    continue;
                }
                state.owners[*heritage][static_cast<std::size_t>(found - rows.begin())] = project.owner;
            }
            state.quizzed.assign(data.heritages.Rows().size(), 0);
            for(const std::string& id : saved.quizzed) {
                const auto heritage = data.heritages.IndexOf(id);
                Require(heritage.has_value(), "the heritage '" + id + "' does not exist");
                state.quizzed[*heritage] = 0xFF;
            }
            for(const std::string& id : saved.torches) {
                const auto heritage = data.heritages.IndexOf(id);
                Require(heritage.has_value(), "the heritage '" + id + "' does not exist");
                state.torchHistory.push_back(*heritage);
            }
            for(const SavedQuiz& quiz : saved.quizKinds) {
                const auto heritage = data.heritages.IndexOf(quiz.heritage);
                Require(heritage.has_value(), "the heritage '" + quiz.heritage + "' does not exist");
                state.quizzed[*heritage] = static_cast<u8>(quiz.kinds);
            }
            return state;
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 試合の状態を、記録する文字列にします。
    //----------------------------------------------------------------------------
    std::string WriteSave(const GameData& data, const MatchState& state) {
        SavedMatch saved;
        saved.map           = data.map.id;
        saved.year          = state.year;
        saved.month         = state.month;
        saved.totalYears    = state.totalYears;
        saved.currentPlayer = state.currentPlayer;
        saved.shadowPlayer  = state.shadowPlayer;
        saved.lingering     = state.lingering;
        saved.monthDiscount = state.monthDiscount;
        saved.shadowResting = state.shadowResting;
        saved.torch         = data.board.Node(state.torchNode).id;
        saved.shadowAge     = state.shadowAge;
        for(const u32 torch : state.torchHistory) saved.torches.push_back(data.heritages.Rows()[torch].id);
        saved.random        = state.random;
        for(const PlayerState& player : state.players) {
            SavedPlayer row{player.name, player.isCpu, static_cast<i32>(player.style), player.cash, data.board.Node(player.node).id, {}, player.slowed};
            for(const u32 card : player.cards) row.cards.push_back(data.cards.Rows()[card].id);
            saved.players.push_back(std::move(row));
            saved.boosts.push_back(player.boost);
            saved.shields.push_back(player.shields);
        }
        for(u32 h = 0; h < state.owners.size(); ++h) {
            const HeritageData& heritage = data.heritages.Rows()[h];
            for(u32 p = 0; p < state.owners[h].size(); ++p) {
                if(state.owners[h][p] >= 0)
                    saved.projects.push_back({heritage.id, heritage.projects[p].id, state.owners[h][p]});
            }
            if(h < state.quizzed.size() && state.quizzed[h] != 0)
                saved.quizKinds.push_back({heritage.id, state.quizzed[h]});
        }

        std::ostringstream stream;
        {
            // アーカイブは壊すときに閉じ括弧を書く
            cereal::JSONOutputArchive archive(stream);
            archive(make_nvp("match", saved));
        }
        return stream.str();
    }

    //----------------------------------------------------------------------------
    //! 記録した試合の見出しだけを読みます。
    //----------------------------------------------------------------------------
    std::optional<SaveSummary> ReadSaveSummary(const std::string& text) {
        try {
            SavedMatch               saved;
            std::istringstream       stream(text);
            cereal::JSONInputArchive archive(stream);
            archive(make_nvp("match", saved));
            const auto humans = std::count_if(saved.players.begin(), saved.players.end(), [](const SavedPlayer& player) { return !player.isCpu; });
            return SaveSummary{saved.map, saved.year, saved.month, saved.totalYears, static_cast<i32>(humans)};
        } catch(const std::exception&) {
            return std::nullopt;
        }
    }

    //----------------------------------------------------------------------------
    //! 記録した文字列から、試合の状態を作ります。
    //----------------------------------------------------------------------------
    std::optional<MatchState> ReadSave(const GameData& data, const std::string& text, std::string& error) {
        try {
            SavedMatch               saved;
            std::istringstream       stream(text);
            cereal::JSONInputArchive archive(stream);
            archive(make_nvp("match", saved));
            Require(saved.map == data.map.id, "it was played on the map '" + saved.map + "'");
            return Restore(data, saved);
        } catch(const std::exception& e) {
            error = e.what();
            return std::nullopt;
        }
    }

}    // namespace LostHeritage
