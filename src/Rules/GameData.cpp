//----------------------------------------------------------------------------
//! @file   GameData.cpp
//! @brief  JSON のマスターデータの読み込みの実装
//----------------------------------------------------------------------------
#include "Rules/GameData.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using cereal::make_nvp;

    // JSON の読み方。どの項目も省略できない（書き忘れに気付けるように）
    template <class Archive>
    void load(Archive& archive, ProjectData& p) {
        archive(make_nvp("id", p.id), make_nvp("name", p.name), make_nvp("cost", p.cost), make_nvp("yieldPercent", p.yieldPercent));
    }

    template <class Archive>
    void load(Archive& archive, HeritageData& h) {
        archive(make_nvp("name", h.name),
                make_nvp("region", h.region),
                make_nvp("category", h.category),
                make_nvp("shape", h.shape),
                make_nvp("lat", h.position.lat),
                make_nvp("lon", h.position.lon),
                make_nvp("ruinText", h.ruinText),
                make_nvp("restoredText", h.restoredText),
                make_nvp("projects", h.projects));
    }

    template <class Archive>
    void load(Archive& archive, RouteData& r) {
        archive(make_nvp("from", r.from), make_nvp("to", r.to), make_nvp("kind", r.kind), make_nvp("spaces", r.spaces));
    }

    namespace {
        //----------------------------------------------------------------------------
        //! JSON の文字列を効果にします。知らない文字列なら例外を投げます（表が行の id を添えて誤りにする）。
        //! @param  [in] text  文字列
        //! @param  [in] names 文字列と効果の対応
        //! @return 効果
        //----------------------------------------------------------------------------
        template <class TEffect>
        TEffect ParseEffect(const std::string& text, const std::vector<std::pair<std::string, TEffect>>& names) {
            for(const auto& [name, effect] : names) {
                if(name == text)
                    return effect;
            }
            throw std::runtime_error("unknown effect '" + text + "'");
        }
    }    // namespace

    template <class Archive>
    void load(Archive& archive, CardData& c) {
        std::string effect;
        archive(make_nvp("name", c.name), make_nvp("text", c.text), make_nvp("effect", effect), make_nvp("amount", c.amount), make_nvp("weight", c.weight));
        c.effect = ParseEffect<CardEffect>(effect,
                                           {{"dice", CardEffect::Dice},
                                            {"choose", CardEffect::Choose},
                                            {"warp", CardEffect::Warp},
                                            {"swap", CardEffect::Swap},
                                            {"cash", CardEffect::Cash},
                                            {"discount", CardEffect::Discount},
                                            {"banish", CardEffect::Banish},
                                            {"slow", CardEffect::Slow}});
    }

    template <class Archive>
    void load(Archive& archive, WorldEventData& e) {
        std::string effect;
        archive(make_nvp("text", e.text), make_nvp("effect", effect), make_nvp("amount", e.amount), make_nvp("weight", e.weight));
        e.effect = ParseEffect<WorldEffect>(effect,
                                            {{"cash_all", WorldEffect::CashAll},
                                             {"cash_last", WorldEffect::CashLast},
                                             {"region_bonus", WorldEffect::RegionBonus},
                                             {"region_loss", WorldEffect::RegionLoss},
                                             {"torch_moves", WorldEffect::TorchMoves},
                                             {"card_all", WorldEffect::CardAll}});
    }

    template <class Archive>
    void load(Archive& archive, MapData& m) {
        archive(make_nvp("name", m.name),
                make_nvp("startHeritage", m.startHeritage),
                make_nvp("west", m.west),
                make_nvp("east", m.east),
                make_nvp("south", m.south),
                make_nvp("north", m.north),
                make_nvp("lonScale", m.lonScale),
                make_nvp("latScale", m.latScale),
                make_nvp("columns", m.columns),
                make_nvp("rows", m.rows));
    }

    template <class Archive>
    void load(Archive& archive, EconomyScale& e) {
        archive(make_nvp("years", e.years), make_nvp("percent", e.percent));
    }

    template <class Archive>
    void load(Archive& archive, RuleSettings& r) {
        archive(make_nvp("torchRange", r.torchRange),
                make_nvp("initialCash", r.initialCash),
                make_nvp("incomeMin", r.incomeMin),
                make_nvp("incomeMax", r.incomeMax),
                make_nvp("lossMin", r.lossMin),
                make_nvp("lossMax", r.lossMax),
                make_nvp("torchReward", r.torchReward),
                make_nvp("torchRewardPerYear", r.torchRewardPerYear),
                make_nvp("soleRestorerMultiplier", r.soleRestorerMultiplier),
                make_nvp("diceSides", r.diceSides),
                make_nvp("handLimit", r.handLimit),
                make_nvp("eventPercent", r.eventPercent),
                make_nvp("sellPercent", r.sellPercent),
                make_nvp("shadowTaxMin", r.shadowTaxMin),
                make_nvp("shadowTaxMax", r.shadowTaxMax),
                make_nvp("shadowTaxWeight", r.shadowTaxWeight),
                make_nvp("shadowWeatherWeight", r.shadowWeatherWeight),
                make_nvp("shadowIdleWeight", r.shadowIdleWeight),
                make_nvp("rouletteIncome", r.rouletteIncome),
                make_nvp("rouletteLoss", r.rouletteLoss),
                make_nvp("rouletteTorch", r.rouletteTorch),
                make_nvp("economy", r.economy));
    }

    namespace {
        //----------------------------------------------------------------------------
        //! 遺産の内容の誤りを調べます。
        //! @param  [in] heritage 遺産
        //! @return 誤りの説明（無ければ空）
        //----------------------------------------------------------------------------
        std::string ValidateHeritage(const HeritageData& heritage) {
            const std::string where = "heritage '" + heritage.id + "': ";
            if(heritage.position.lat < -90.0 || heritage.position.lat > 90.0 || heritage.position.lon < -180.0 || heritage.position.lon > 180.0)
                return where + "lat/lon is out of range";
            if(heritage.projects.empty())
                return where + "it has no projects";
            std::set<std::string> ids;
            for(const ProjectData& project : heritage.projects) {
                if(!ids.insert(project.id).second)
                    return where + "project id '" + project.id + "' is used twice";
                if(project.cost <= 0 || project.yieldPercent <= 0)
                    return where + "project '" + project.id + "' must have a positive cost and yieldPercent";
            }
            return {};
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 全事業の費用の合計を返します。
    //----------------------------------------------------------------------------
    Tsukino::i64 HeritageData::TotalCost() const {
        Tsukino::i64 total = 0;
        for(const ProjectData& project : projects) total += project.cost;
        return total;
    }

    //----------------------------------------------------------------------------
    //! お金の動きに掛ける百分率を返します。
    //----------------------------------------------------------------------------
    i32 RuleSettings::EconomyPercent(i32 years) const {
        i32 percent = economy.empty() ? 100 : economy.front().percent;
        for(const EconomyScale& scale : economy) {
            if(years >= scale.years)
                percent = scale.percent;
        }
        return percent;
    }

    //----------------------------------------------------------------------------
    //! 共通の JSON と、地図1枚ぶんの JSON をすべて読みます。
    //----------------------------------------------------------------------------
    bool GameData::Load(const std::string& assets, const std::string& mapId) {
        const std::string folder    = assets + "/Data";
        const std::string mapFolder = assets + "/Maps/" + mapId;
        const auto fail = [this](const std::string& reason) {
            error = reason;
            Tsukino::Core::Log::Error("Failed to load game data: " + reason);
            return false;
        };

        if(!heritages.Load(mapFolder + "/Heritage.json", "heritages"))
            return fail(heritages.Error());
        for(const HeritageData& heritage : heritages.Rows()) {
            if(const std::string reason = ValidateHeritage(heritage); !reason.empty())
                return fail(reason);
        }

        regions.clear();
        for(const HeritageData& heritage : heritages.Rows()) {
            if(std::find(regions.begin(), regions.end(), heritage.region) == regions.end())
                regions.push_back(heritage.region);
        }

        if(!cards.Load(folder + "/Cards.json", "cards"))
            return fail(cards.Error());
        if(!events.Load(folder + "/Events.json", "events"))
            return fail(events.Error());
        if(cards.Rows().empty() || events.Rows().empty())
            return fail("Cards.json and Events.json need at least one row");
        for(const CardData& card : cards.Rows()) {
            if(card.weight < 0 || (card.effect == CardEffect::Dice && card.amount < 1)
               || (card.effect == CardEffect::Discount && (card.amount < 1 || card.amount > 99)))
                return fail("card '" + card.id + "': the amount or weight is out of range");
        }

        Tsukino::IO::DataTable<RouteData> routes;
        if(!routes.Load(mapFolder + "/Board.json", "routes"))
            return fail(routes.Error());
        std::vector<BoardSite> sites;
        for(const HeritageData& heritage : heritages.Rows()) sites.push_back({heritage.id, heritage.position});
        if(!board.Build(sites, routes.Rows(), error))
            return fail("Board.json: " + error);

        const std::string rulesPath = folder + "/Rules.json";
        const std::string mapPath   = mapFolder + "/Map.json";
        const auto        read      = [](const std::string& path, const char* name, auto& value) {
            std::istringstream       stream(Tsukino::IO::FileSystem::ReadText(Tsukino::Core::Path(path)));
            cereal::JSONInputArchive archive(stream);
            archive(make_nvp(name, value));
        };
        try {
            read(rulesPath, "rules", rules);
        } catch(const std::exception& e) {
            return fail(rulesPath + ": " + e.what());
        }
        try {
            read(mapPath, "map", map);
        } catch(const std::exception& e) {
            return fail(mapPath + ": " + e.what());
        }
        map.id = mapId;
        if(!heritages.Find(map.startHeritage))
            return fail("Map.json: startHeritage '" + map.startHeritage + "' does not exist");
        if(map.east <= map.west || map.north <= map.south || map.lonScale <= 0.0 || map.latScale <= 0.0 || map.columns == 0 || map.rows == 0)
            return fail("Map.json: the range, the scales and the grid must be positive");
        if(rules.diceSides < 1 || rules.incomeMax < rules.incomeMin || rules.lossMax < rules.lossMin || rules.shadowTaxMax < rules.shadowTaxMin)
            return fail("Rules.json: diceSides must be 1 or more, and each max must not be below its min");

        for(const auto* roulette : {&rules.rouletteIncome, &rules.rouletteLoss, &rules.rouletteTorch}) {
            if(roulette->size() < 2)
                return fail("Rules.json: each roulette needs two or more faces");
        }
        if(rules.sellPercent < 1 || rules.sellPercent > 100)
            return fail("Rules.json: sellPercent must be between 1 and 100");

        for(std::size_t i = 0; i < rules.economy.size(); ++i) {
            if(rules.economy[i].percent <= 0 || (i > 0 && rules.economy[i].years <= rules.economy[i - 1].years))
                return fail("Rules.json: economy must be sorted by years, and each percent must be positive");
        }

        error.clear();
        return true;
    }

}    // namespace LostHeritage
