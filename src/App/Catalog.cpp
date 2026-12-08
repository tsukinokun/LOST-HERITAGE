//----------------------------------------------------------------------------
//! @file   Catalog.cpp
//! @brief  すべての地図と遺産の目録の実装
//----------------------------------------------------------------------------
#include "App/Catalog.hpp"

#include <Tsukino/Core/Log.hpp>

#include <algorithm>
#include <memory>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //----------------------------------------------------------------------------
    //! 集めた数を数えます。
    //----------------------------------------------------------------------------
    Catalog::Progress Catalog::Count(const Map& map, const Journal& journal) {
        Progress progress;
        int      total = 0, normal = 0;
        for(const HeritageData* heritage : map.heritages) {
            const JournalEntry entry = journal.Find(heritage->number);
            progress.visited += entry.visits > 0 ? 1 : 0;
            // 記憶の地と待つ地は、修復する物ではない
            if(heritage->kind != HeritageKind::Normal)
                continue;
            ++normal;
            total += entry.percent;
        }
        // 1件でも進めば 1%、全部そろうまでは 99% にとどめる
        const int full   = normal * 100;
        progress.percent = total == 0 || full == 0 ? 0 : (total >= full ? 100 : std::min(99, total * 100 / full + (total * 100 < full ? 1 : 0)));
        return progress;
    }

    //----------------------------------------------------------------------------
    //! 目録を返します。
    //----------------------------------------------------------------------------
    const Catalog& Catalog::Get() {
        // 地図が遺産を指しているので、一度作ったら動かさない
        static const std::unique_ptr<Catalog> catalog = [] {
            auto made = std::make_unique<Catalog>();
            if(!made->data.Load("Assets", kAtlas) || !made->first.Load("Assets", "world")) {
                Tsukino::Core::Log::Error("The catalog cannot be loaded: " + made->data.error + made->first.error);
                return made;
            }
            for(const MapPage& page : made->data.pages) made->regions.push_back({page.map.id, page.map.name, {}});
            Map atlas{made->data.map.id, made->data.map.name, {}}, world{made->first.map.id, made->first.map.name, {}};
            const auto& rows = made->data.heritages.Rows();
            for(u32 i = 0; i < made->data.board.NodeCount(); ++i) {
                const BoardNode& node = made->data.board.Node(i);
                if(node.heritage < 0)
                    continue;
                made->regions[static_cast<std::size_t>(node.page)].heritages.push_back(&rows[node.heritage]);
                atlas.heritages.push_back(&rows[node.heritage]);
            }
            for(const HeritageData& heritage : made->first.heritages.Rows()) world.heritages.push_back(&heritage);
            Map earth = atlas;    // 載る遺産は、全世界の盤と同じ
            earth.id   = kEarth;
            earth.name = "ひとつの世界";
            made->maps = {atlas, earth, world};
            made->maps.insert(made->maps.end(), made->regions.begin(), made->regions.end());
            return made;
        }();
        return *catalog;
    }

}    // namespace LostHeritage
