//----------------------------------------------------------------------------
//! @file   GameData.cpp
//! @brief  JSON のマスターデータの読み込みの実装
//----------------------------------------------------------------------------
#include "Rules/GameData.hpp"

#include <algorithm>
#include <cctype>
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
    void load(Archive& archive, MemoryData& m) {
        archive(make_nvp("text", m.text), make_nvp("question", m.question), make_nvp("source", m.source));
    }

    template <class Archive>
    void load(Archive& archive, AboutData& a) {
        archive(make_nvp("text", a.text), make_nvp("wiki", a.wiki));
    }

    template <class Archive>
    void load(Archive& archive, HeritageData& h) {
        std::string kind;
        archive(make_nvp("name", h.name),
                make_nvp("region", h.region),
                make_nvp("category", h.category),
                make_nvp("shape", h.shape),
                make_nvp("lat", h.position.lat),
                make_nvp("lon", h.position.lon),
                make_nvp("ruinText", h.ruinText),
                make_nvp("restoredText", h.restoredText),
                make_nvp("projects", h.projects),
                make_nvp("number", h.number),
                make_nvp("year", h.year),
                make_nvp("place", h.place),
                make_nvp("criteria", h.criteria),
                make_nvp("note", h.note),
                make_nvp("kind", kind),
                make_nvp("fame", h.fame),
                make_nvp("retired", h.retired));
        if(kind != "normal" && kind != "memory" && kind != "waiting")
            throw std::runtime_error("unknown kind '" + kind + "'");
        h.kind = kind == "memory" ? HeritageKind::Memory : kind == "waiting" ? HeritageKind::Waiting : HeritageKind::Normal;
    }

    template <class Archive>
    void load(Archive& archive, RetiredProject& p) {
        archive(make_nvp("id", p.id), make_nvp("cost", p.cost));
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
                                            {"slow", CardEffect::Slow},
                                            {"shield", CardEffect::Shield},
                                            {"yield", CardEffect::Yield},
                                            {"toll", CardEffect::Toll}});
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
                                             {"card_all", WorldEffect::CardAll},
                                             {"discount_all", WorldEffect::DiscountAll},
                                             {"shadow_rest", WorldEffect::ShadowRest},
                                             {"yield_all", WorldEffect::YieldAll},
                                             {"dice_all", WorldEffect::DiceAll}});
    }

    template <class Archive>
    void load(Archive& archive, CriterionData& c) {
        archive(make_nvp("short", c.label), make_nvp("text", c.text));
    }

    template <class Archive>
    void load(Archive& archive, BlessingData& b) {
        archive(make_nvp("name", b.name),
                make_nvp("text", b.text),
                make_nvp("months", b.months),
                make_nvp("percent", b.percent),
                make_nvp("amount", b.amount),
                make_nvp("hemisphere", b.hemisphere),
                make_nvp("shapes", b.shapes),
                make_nvp("heritages", b.heritages));
    }

    template <class Archive>
    void load(Archive& archive, PlaceEffectData& e) {
        std::string kind;
        archive(make_nvp("kind", kind), make_nvp("amount", e.amount));
        e.kind = ParseEffect<PlaceEffect>(kind,
                                          {{"cash", PlaceEffect::Cash},
                                           {"card", PlaceEffect::Card},
                                           {"discount", PlaceEffect::Discount},
                                           {"yield", PlaceEffect::Yield},
                                           {"slow", PlaceEffect::Slow},
                                           {"dice", PlaceEffect::Dice}});
    }

    template <class Archive>
    void load(Archive& archive, PlaceChoiceData& c) {
        archive(make_nvp("label", c.label), make_nvp("text", c.text), make_nvp("effects", c.effects));
    }

    template <class Archive>
    void load(Archive& archive, PlaceEventData& e) {
        archive(make_nvp("name", e.name),
                make_nvp("text", e.text),
                make_nvp("months", e.months),
                make_nvp("percent", e.percent),
                make_nvp("hemisphere", e.hemisphere),
                make_nvp("shapes", e.shapes),
                make_nvp("heritages", e.heritages),
                make_nvp("effects", e.effects),
                make_nvp("choices", e.choices));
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

    //! JSON に書かれた、地図の置き場所です。
    struct PageData {
        std::string id;                  // 地図の id
        float       x = 0.0f, z = 0.0f;    // 置く場所
    };

    template <class Archive>
    void load(Archive& archive, PageData& p) {
        archive(make_nvp("x", p.x), make_nvp("z", p.z));
    }

    // 地域の地図に収めるためにずらした遺産の、本来の位置
    struct PlaceData {
        std::string id;                 // 遺産の id
        GeoPoint    position;
    };

    template <class Archive>
    void load(Archive& archive, PlaceData& p) {
        archive(make_nvp("lat", p.position.lat), make_nvp("lon", p.position.lon));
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
                make_nvp("priceGrowthPercent", r.priceGrowthPercent),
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
            if(heritage.kind == HeritageKind::Normal && heritage.projects.empty())
                return where + "it has no projects";
            if(heritage.fame < 1 || heritage.fame > 4)
                return where + "fame must be 1 to 4";
            if(heritage.kind != HeritageKind::Normal && !heritage.projects.empty())
                return where + "a place of memory or waiting must not have projects";
            std::set<std::string> ids;
            for(const ProjectData& project : heritage.projects) {
                if(!ids.insert(project.id).second)
                    return where + "project id '" + project.id + "' is used twice";
                if(project.cost <= 0 || project.yieldPercent <= 0)
                    return where + "project '" + project.id + "' must have a positive cost and yieldPercent";
            }
            return {};
        }

        //----------------------------------------------------------------------------
        //! 遺産の出来事の効果の誤りを調べます。
        //! @param  [in] effects 効果
        //! @return 誤りが無ければ true
        //----------------------------------------------------------------------------
        bool ValidPlaceEffects(const std::vector<PlaceEffectData>& effects) {
            return std::all_of(effects.begin(), effects.end(), [](const PlaceEffectData& e) {
                switch(e.kind) {
                    case PlaceEffect::Cash: return e.amount != 0;
                    case PlaceEffect::Card: return e.amount >= 1 && e.amount <= 3;
                    case PlaceEffect::Discount: return e.amount >= 1 && e.amount <= 90;
                    case PlaceEffect::Yield: return e.amount != 0 && e.amount >= -50 && e.amount <= 50;
                    case PlaceEffect::Slow: return true;
                    case PlaceEffect::Dice: return e.amount >= 1 && e.amount <= 6;
                }
                return false;
            });
        }

        //----------------------------------------------------------------------------
        //! 決まった月にだけ起きることが、その遺産でその月に起きるかを返します。
        //! @param  [in] months     月（北半球の暦）
        //! @param  [in] hemisphere 南半球で6か月ずらすか
        //! @param  [in] lat        遺産の緯度
        //! @param  [in] month      月（1〜12）
        //! @return 起きるなら true
        //----------------------------------------------------------------------------
        bool InSeason(const std::vector<i32>& months, bool hemisphere, double lat, i32 month) {
            const i32 shift = hemisphere && lat < 0.0 ? 6 : 0;
            return std::any_of(months.begin(), months.end(), [&](i32 m) { return (m + shift - 1) % 12 + 1 == month; });
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 登録基準を「(ii)(iv)」の形で返します。
    //----------------------------------------------------------------------------
    std::string GameData::CriteriaMarks(const HeritageData& heritage) {
        std::string marks;
        for(const std::string& mark : heritage.criteria) marks += "(" + mark + ")";
        return marks;
    }

    //----------------------------------------------------------------------------
    //! 何が評価されたかを返します。
    //----------------------------------------------------------------------------
    std::string GameData::WikipediaUrl(const HeritageData& heritage) const {
        // アドレスに使えない文字は %XX にする（UTF-8 のバイトごと）
        const auto encode = [](const std::string& text) {
            static constexpr char kHex[] = "0123456789ABCDEF";
            std::string           out;
            for(const char c : text) {
                const auto byte = static_cast<unsigned char>(c);
                if((byte < 0x80 && std::isalnum(byte)) || c == '-' || c == '_' || c == '.' || c == '~') {
                    out += c;
                    continue;
                }
                out += '%';
                out += kHex[byte >> 4];
                out += kHex[byte & 15];
            }
            return out;
        };
        const AboutData* about = AboutOf(heritage);
        if(about && !about->wiki.empty()) {
            std::string title = about->wiki;
            std::replace(title.begin(), title.end(), ' ', '_');
            return "https://ja.wikipedia.org/wiki/" + encode(title);
        }
        return "https://ja.wikipedia.org/w/index.php?search=" + encode(heritage.name);
    }

    std::string GameData::Appraisal(const HeritageData& heritage) const {
        if(!heritage.note.empty())
            return heritage.note;
        std::string text;
        for(const std::string& mark : heritage.criteria) {
            if(const CriterionData* criterion = criteria.Find(mark))
                text += (text.empty() ? "" : "・") + criterion->label;
        }
        return text.empty() ? text : text + "が評価された";
    }

    //----------------------------------------------------------------------------
    //! 季節の恵みが、その遺産でその月に起き得るかを返します。
    //----------------------------------------------------------------------------
    bool GameData::BlessesIn(u32 blessing, u32 heritage, i32 month) const {
        const BlessingData& row = blessings.Rows()[blessing];
        // 遺産のマスの番号は、遺産の番号と同じ
        return InSeason(row.months, row.hemisphere, board.Node(heritage).position.lat, month);
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事が、その遺産でその月に起き得るかを返します。
    //----------------------------------------------------------------------------
    bool GameData::PlaceEventIn(u32 event, u32 heritage, i32 month) const {
        const PlaceEventData& row = placeEvents.Rows()[event];
        return row.months.empty() || InSeason(row.months, row.hemisphere, board.Node(heritage).position.lat, month);
    }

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

        // 全世界の盤は、全部の地図を並べて空路でつないだ物
        const auto read = [](const std::string& path, const char* name, auto& value) {
            std::istringstream       stream(Tsukino::IO::FileSystem::ReadText(Tsukino::Core::Path(path)));
            cereal::JSONInputArchive archive(stream);
            archive(make_nvp(name, value));
        };
        pages.clear();
        // ひとつの世界の盤は、地域の地図の遺産をすべて置いた物
        Tsukino::IO::DataTable<PageData> places;
        if((mapId == kAtlas || mapId == kEarth) && !places.Load(assets + "/Maps/" + kAtlas + "/Map.json", "pages"))
            return fail(places.Error());
        if(mapId == kAtlas) {
            for(const PageData& place : places.Rows()) {
                pages.push_back({{}, place.x, place.z});
                pages.back().map.id = place.id;
            }
        } else {
            pages.push_back({});
            pages.back().map.id = mapId;
        }

        heritages = {};
        Tsukino::IO::DataTable<RouteData> routes;
        std::vector<BoardSite>            sites;
        for(std::size_t i = 0; i < pages.size(); ++i) {
            MapData&          page       = pages[i].map;
            const std::string pageFolder = assets + "/Maps/" + page.id;
            try {
                const std::string id = page.id;
                read(pageFolder + "/Map.json", "map", page);
                page.id = id;
            } catch(const std::exception& e) {
                return fail(pageFolder + "/Map.json: " + e.what());
            }
            if(page.east <= page.west || page.north <= page.south || page.lonScale <= 0.0 || page.latScale <= 0.0 || page.columns == 0 || page.rows == 0)
                return fail(pageFolder + "/Map.json: the range, the scales and the grid must be positive");
            std::vector<std::string> folders = {pageFolder};
            if(mapId == kEarth) {
                folders.clear();
                for(const PageData& place : places.Rows()) folders.push_back(assets + "/Maps/" + place.id);
            }
            for(const std::string& source : folders) {
                if(!heritages.Append(source + "/Heritage.json", "heritages"))
                    return fail(heritages.Error());
            }
            Tsukino::IO::DataTable<PlaceData> moved;
            if(mapId == kEarth && !moved.Load(pageFolder + "/Positions.json", "positions"))
                return fail(moved.Error());
            for(std::size_t h = sites.size(); h < heritages.Rows().size(); ++h) {
                const HeritageData& heritage = heritages.Rows()[h];
                const PlaceData*    place    = moved.Find(heritage.id);
                sites.push_back({heritage.id, place ? place->position : heritage.position, static_cast<i32>(i)});
            }
            const HeritageData* start = heritages.Find(page.startHeritage);
            if(!start || start->kind != HeritageKind::Normal)
                return fail(pageFolder + "/Map.json: startHeritage '" + page.startHeritage + "' does not exist or cannot be restored");
            if(!routes.Append(pageFolder + "/Board.json", "routes"))
                return fail(routes.Error());
        }
        map = pages.front().map;
        if(mapId == kAtlas) {
            if(!routes.Append(mapFolder + "/Board.json", "routes"))
                return fail(routes.Error());
            for(const MapPage& page : pages) {
                if(page.map.startHeritage == "kyoto")
                    map = page.map;
            }
            map.id   = kAtlas;
            map.name = "全世界";
        }
        for(const HeritageData& heritage : heritages.Rows()) {
            if(const std::string reason = ValidateHeritage(heritage); !reason.empty())
                return fail(reason);
        }

        if(!abouts.Load(folder + "/HeritageAbout.json", "abouts"))
            return fail(abouts.Error());

        if(!memories.Load(folder + "/Memories.json", "memories"))
            return fail(memories.Error());
        for(const HeritageData& heritage : heritages.Rows()) {
            if(heritage.kind == HeritageKind::Memory && !MemoryOf(heritage))
                return fail("heritage '" + heritage.id + "': Memories.json has no row for it");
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
               || (card.effect == CardEffect::Discount && (card.amount < 1 || card.amount > 99))
               || (card.effect == CardEffect::Yield && (card.amount < 1 || card.amount > 100)) || (card.effect == CardEffect::Toll && card.amount < 1))
                return fail("card '" + card.id + "': the amount or weight is out of range");
        }
        for(const WorldEventData& event : events.Rows()) {
            if(event.weight < 0 || (event.effect == WorldEffect::DiscountAll && (event.amount < 1 || event.amount > 90))
               || (event.effect == WorldEffect::YieldAll && (event.amount < 1 || event.amount > 100))
               || (event.effect == WorldEffect::DiceAll && (event.amount < 1 || event.amount > 6)))
                return fail("event '" + event.id + "': the amount or weight is out of range");
        }

        if(!criteria.Load(folder + "/Criteria.json", "criteria"))
            return fail(criteria.Error());
        for(const HeritageData& heritage : heritages.Rows()) {
            for(const std::string& mark : heritage.criteria) {
                if(!criteria.Find(mark))
                    return fail("heritage '" + heritage.id + "': unknown criterion '" + mark + "'");
            }
        }

        if(!blessings.Load(folder + "/Blessings.json", "blessings"))
            return fail(blessings.Error());
        blessed.assign(blessings.Rows().size(), {});
        blessingsOf.assign(heritages.Rows().size(), {});
        for(std::size_t b = 0; b < blessings.Rows().size(); ++b) {
            const BlessingData& blessing = blessings.Rows()[b];
            if(blessing.months.empty() || blessing.percent < 1 || blessing.percent > 100 || blessing.amount < 1
               || std::any_of(blessing.months.begin(), blessing.months.end(), [](i32 month) { return month < 1 || month > 12; }))
                return fail("blessing '" + blessing.id + "': months must be 1 to 12, percent 1 to 100, and amount positive");
            for(u32 h = 0; h < heritages.Rows().size(); ++h) {
                const HeritageData& heritage = heritages.Rows()[h];
                const auto has = [](const std::vector<std::string>& list, const std::string& key) { return std::find(list.begin(), list.end(), key) != list.end(); };
                if(heritage.kind == HeritageKind::Normal && (has(blessing.shapes, heritage.shape) || has(blessing.heritages, heritage.id))) {
                    blessed[b].push_back(h);
                    blessingsOf[h].push_back(static_cast<u32>(b));
                }
            }
        }

        if(!placeEvents.Load(folder + "/PlaceEvents.json", "placeEvents"))
            return fail(placeEvents.Error());
        placeEventsOf.assign(heritages.Rows().size(), {});
        for(std::size_t e = 0; e < placeEvents.Rows().size(); ++e) {
            const PlaceEventData& event = placeEvents.Rows()[e];
            const std::string     where = "place event '" + event.id + "': ";
            if(event.percent < 1 || event.percent > 100 || std::any_of(event.months.begin(), event.months.end(), [](i32 month) { return month < 1 || month > 12; }))
                return fail(where + "months must be 1 to 12, and percent 1 to 100");
            if(event.shapes.empty() && event.heritages.empty())
                return fail(where + "it needs shapes or heritages");
            if(event.choices.empty() ? event.effects.empty() : (!event.effects.empty() || event.choices.size() < 2 || event.choices.size() > 3))
                return fail(where + "write either effects, or two or three choices");
            bool valid = ValidPlaceEffects(event.effects);
            for(const PlaceChoiceData& choice : event.choices) valid = valid && !choice.label.empty() && ValidPlaceEffects(choice.effects);
            if(!valid)
                return fail(where + "a choice has no label, or an effect amount is out of range");
            // 置き換えは {heritage} だけ
            std::string rest = event.text;
            for(std::size_t at; (at = rest.find("{heritage}")) != std::string::npos;) rest.erase(at, 10);
            if(rest.find('{') != std::string::npos || rest.find('}') != std::string::npos)
                return fail(where + "only {heritage} can be written in braces");
            for(u32 h = 0; h < heritages.Rows().size(); ++h) {
                const HeritageData& heritage = heritages.Rows()[h];
                const auto has = [](const std::vector<std::string>& list, const std::string& key) { return std::find(list.begin(), list.end(), key) != list.end(); };
                if(heritage.kind == HeritageKind::Normal && (has(event.shapes, heritage.shape) || has(event.heritages, heritage.id)))
                    placeEventsOf[h].push_back(static_cast<u32>(e));
            }
        }

        if(!board.Build(sites, routes.Rows(), error))
            return fail("Board.json: " + error);

        const std::string rulesPath = folder + "/Rules.json";
        try {
            read(rulesPath, "rules", rules);
        } catch(const std::exception& e) {
            return fail(rulesPath + ": " + e.what());
        }
        if(rules.diceSides < 1 || rules.incomeMax < rules.incomeMin || rules.lossMax < rules.lossMin || rules.shadowTaxMax < rules.shadowTaxMin)
            return fail("Rules.json: diceSides must be 1 or more, and each max must not be below its min");

        for(const auto* roulette : {&rules.rouletteIncome, &rules.rouletteLoss, &rules.rouletteTorch}) {
            if(roulette->size() < 2)
                return fail("Rules.json: each roulette needs two or more faces");
        }
        if(rules.sellPercent < 1 || rules.sellPercent > 100)
            return fail("Rules.json: sellPercent must be between 1 and 100");
        if(rules.priceGrowthPercent < 0 || rules.priceGrowthPercent > 100)
            return fail("Rules.json: priceGrowthPercent must be between 0 and 100");

        for(std::size_t i = 0; i < rules.economy.size(); ++i) {
            if(rules.economy[i].percent <= 0 || (i > 0 && rules.economy[i].years <= rules.economy[i - 1].years))
                return fail("Rules.json: economy must be sorted by years, and each percent must be positive");
        }

        error.clear();
        return true;
    }

}    // namespace LostHeritage
