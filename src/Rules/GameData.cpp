//----------------------------------------------------------------------------
//! @file   GameData.cpp
//! @brief  JSON のマスターデータの読み込みの実装
//----------------------------------------------------------------------------
#include "Rules/GameData.hpp"

#include <set>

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

    template <class Archive>
    void load(Archive& archive, RuleSettings& r) {
        archive(make_nvp("startHeritage", r.startHeritage),
                make_nvp("initialCash", r.initialCash),
                make_nvp("incomeMin", r.incomeMin),
                make_nvp("incomeMax", r.incomeMax),
                make_nvp("lossMin", r.lossMin),
                make_nvp("lossMax", r.lossMax),
                make_nvp("torchReward", r.torchReward),
                make_nvp("torchRewardPerYear", r.torchRewardPerYear),
                make_nvp("soleRestorerMultiplier", r.soleRestorerMultiplier),
                make_nvp("diceSides", r.diceSides));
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
    //! フォルダの中の JSON をすべて読みます。
    //----------------------------------------------------------------------------
    bool GameData::Load(const std::string& folder) {
        const auto fail = [this](const std::string& reason) {
            error = reason;
            Tsukino::Core::Log::Error("Failed to load game data: " + reason);
            return false;
        };

        if(!heritages.Load(folder + "/Heritage.json", "heritages"))
            return fail(heritages.Error());
        for(const HeritageData& heritage : heritages.Rows()) {
            if(const std::string reason = ValidateHeritage(heritage); !reason.empty())
                return fail(reason);
        }

        Tsukino::IO::DataTable<RouteData> routes;
        if(!routes.Load(folder + "/Board.json", "routes"))
            return fail(routes.Error());
        std::vector<BoardSite> sites;
        for(const HeritageData& heritage : heritages.Rows()) sites.push_back({heritage.id, heritage.position});
        if(!board.Build(sites, routes.Rows(), error))
            return fail("Board.json: " + error);

        const std::string rulesPath = folder + "/Rules.json";
        try {
            std::istringstream       stream(Tsukino::IO::FileSystem::ReadText(Tsukino::Core::Path(rulesPath)));
            cereal::JSONInputArchive archive(stream);
            archive(make_nvp("rules", rules));
        } catch(const std::exception& e) {
            return fail(rulesPath + ": " + e.what());
        }
        if(!heritages.Find(rules.startHeritage))
            return fail("Rules.json: startHeritage '" + rules.startHeritage + "' does not exist");
        if(rules.diceSides < 1 || rules.incomeMax < rules.incomeMin || rules.lossMax < rules.lossMin)
            return fail("Rules.json: diceSides must be 1 or more, and each max must not be below its min");

        error.clear();
        return true;
    }

}    // namespace LostHeritage
