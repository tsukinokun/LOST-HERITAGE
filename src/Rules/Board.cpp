//----------------------------------------------------------------------------
//! @file   Board.cpp
//! @brief  盤面の実装
//----------------------------------------------------------------------------
#include "Rules/Board.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {

    namespace {
        //----------------------------------------------------------------------------
        //! JSON の文字列をマスの種類にします。
        //! @param  [in] text 文字列
        //! @return 種類（航路の途中に置けない物なら空）
        //----------------------------------------------------------------------------
        std::optional<SpaceType> ParseSpace(const std::string& text) {
            if(text == "income")
                return SpaceType::Income;
            if(text == "loss")
                return SpaceType::Loss;
            if(text == "card")
                return SpaceType::Card;
            if(text == "bonus")
                return SpaceType::Bonus;
            if(text == "event")
                return SpaceType::Event;
            if(text == "leap")
                return SpaceType::Leap;
            return std::nullopt;
        }

        //----------------------------------------------------------------------------
        //! JSON の文字列を航路の種類にします。
        //! @param  [in] text 文字列
        //! @return 種類（知らない文字列なら空）
        //----------------------------------------------------------------------------
        std::optional<RouteKind> ParseKind(const std::string& text) {
            if(text == "land")
                return RouteKind::Land;
            if(text == "sea")
                return RouteKind::Sea;
            if(text == "air")
                return RouteKind::Air;
            return std::nullopt;
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 2点の間を補間します。
    //----------------------------------------------------------------------------
    GeoPoint Interpolate(const GeoPoint& a, const GeoPoint& b, double t) {
        double delta = b.lon - a.lon;
        if(delta > 180.0)
            delta -= 360.0;
        if(delta < -180.0)
            delta += 360.0;
        double lon = a.lon + delta * t;
        if(lon > 180.0)
            lon -= 360.0;
        if(lon < -180.0)
            lon += 360.0;
        return {a.lat + (b.lat - a.lat) * t, lon};
    }

    //----------------------------------------------------------------------------
    //! 遺産と航路から盤面を作ります。
    //----------------------------------------------------------------------------
    bool Board::Build(const std::vector<BoardSite>& sites, const std::vector<RouteData>& routes, std::string& error) {
        GraphType                  graph;
        std::map<std::string, u32> siteNodes;
        for(const BoardSite& site : sites) {
            const i32 heritage = static_cast<i32>(graph.NodeCount());
            siteNodes[site.id] = graph.AddNode({site.id, SpaceType::Heritage, site.position, heritage, site.page});
        }
        if(sites.size() < 2) {
            // 灯を次の遺産へ移せなくなる
            error = "at least two heritages are needed";
            return false;
        }

        // 同じ2マスを2本で直接つなぐと、直前のマスへ引き返したのか別の線を通ったのか区別できない
        std::set<std::pair<u32, u32>> directPairs;

        // 盤のうち長い道（マスの多い順に、道の12分の1。4マス以上）の真ん中は、ぶっ飛びのマスにする
        constexpr std::size_t kLeapShortest = 4;
        std::vector<bool>     leaps(routes.size(), false);
        {
            std::vector<std::size_t> order(routes.size());
            for(std::size_t i = 0; i < order.size(); ++i) order[i] = i;
            std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return routes[a].spaces.size() > routes[b].spaces.size(); });
            const std::size_t count = std::max<std::size_t>(2, routes.size() / 12);
            for(std::size_t k = 0; k < std::min(count, order.size()) && routes[order[k]].spaces.size() >= kLeapShortest; ++k) leaps[order[k]] = true;
        }

        for(std::size_t r = 0; r < routes.size(); ++r) {
            const RouteData& route = routes[r];
            const std::string where = "route '" + route.id + "': ";
            const auto        from  = siteNodes.find(route.from);
            const auto        to    = siteNodes.find(route.to);
            if(from == siteNodes.end() || to == siteNodes.end()) {
                error = where + "heritage '" + (from == siteNodes.end() ? route.from : route.to) + "' does not exist";
                return false;
            }
            if(from == to) {
                error = where + "from and to are the same heritage";
                return false;
            }
            const auto kind = ParseKind(route.kind);
            if(!kind) {
                error = where + "unknown kind '" + route.kind + "'";
                return false;
            }
            if(route.spaces.empty() && !directPairs.insert(std::minmax(from->second, to->second)).second) {
                error = where + "the two heritages are already connected directly";
                return false;
            }

            const GeoPoint a        = graph.Node(from->second).position;
            const GeoPoint b        = graph.Node(to->second).position;
            const i32      page     = graph.Node(from->second).page == graph.Node(to->second).page ? graph.Node(from->second).page : -1;
            u32            previous = from->second;
            for(std::size_t i = 0; i < route.spaces.size(); ++i) {
                auto type = ParseSpace(route.spaces[i]);
                if(!type) {
                    error = where + "unknown space '" + route.spaces[i] + "'";
                    return false;
                }
                if(leaps[r] && i == route.spaces.size() / 2)
                    type = SpaceType::Leap;
                const double t    = static_cast<double>(i + 1) / static_cast<double>(route.spaces.size() + 1);
                const u32    node = graph.AddNode({route.id + "." + std::to_string(i + 1), *type, Interpolate(a, b, t), -1, page});
                graph.AddEdge(previous, node, {previous, node, *kind});
                previous = node;
            }
            graph.AddEdge(previous, to->second, {previous, to->second, *kind});
        }

        // 途中のマスは必ず両側がつながるので、行き止まりになりうるのは遺産だけ
        const std::vector<u32> reach = graph.Distances(0);
        for(u32 node = 0; node < graph.NodeCount(); ++node) {
            if(graph.Links(node).size() < 2) {
                error = "'" + graph.Node(node).id + "' is a dead end (it needs at least two routes)";
                return false;
            }
            if(reach[node] == GraphType::kUnreachable) {
                error = "'" + graph.Node(node).id + "' cannot be reached from '" + graph.Node(0).id + "'";
                return false;
            }
        }

        m_graph = std::move(graph);
        m_distances.assign(m_graph.NodeCount(), {});
        return true;
    }

    //----------------------------------------------------------------------------
    //! 2つのマスの間の、最短のマス数を返します。
    //----------------------------------------------------------------------------
    u32 Board::Distance(u32 from, u32 to) const {
        if(m_distances[to].empty())
            m_distances[to] = m_graph.Distances(to);
        return m_distances[to][from];
    }

    //----------------------------------------------------------------------------
    //! 隣り合っているかを返します。
    //----------------------------------------------------------------------------
    bool Board::IsNeighbor(u32 a, u32 b) const {
        const auto& links = m_graph.Links(a);
        return std::any_of(links.begin(), links.end(), [b](const auto& link) { return link.to == b; });
    }

    //----------------------------------------------------------------------------
    //! ちょうど steps 歩で止まれるマスへの道を、止まれるマスごとに1本ずつ返します。
    //----------------------------------------------------------------------------
    std::vector<std::vector<u32>> Board::PathsExactly(u32 start, u32 steps, i32 came) const {
        //! 探索の途中の1歩です。
        struct Visit {
            u32 node;      // 今のマス
            u32 parent;    // 1つ前の段の何番目から来たか
        };
        // 同じ歩数で同じマスに同じ向きから入った道は、その先が同じになるので1本にまとめる
        std::vector<std::vector<Visit>> layers = {{{start, 0}}};
        for(u32 step = 0; step < steps; ++step) {
            const auto&                   current = layers.back();
            std::vector<Visit>            next;
            std::set<std::pair<u32, u32>> seen;
            for(u32 i = 0; i < current.size(); ++i) {
                const u32 node = current[i].node;
                for(const auto& link : m_graph.Links(node)) {
                    if(step > 0 ? link.to == layers[step - 1][current[i].parent].node : static_cast<i32>(link.to) == came)
                        continue;
                    if(seen.insert({node, link.to}).second)
                        next.push_back({link.to, i});
                }
            }
            layers.push_back(std::move(next));
        }

        std::vector<std::vector<u32>> paths;
        std::set<u32>                 ends;
        for(u32 i = 0; i < layers.back().size(); ++i) {
            if(!ends.insert(layers.back()[i].node).second)
                continue;
            std::vector<u32> path(steps + 1);
            u32              index = i;
            for(u32 step = steps + 1; step-- > 0;) {
                path[step] = layers[step][index].node;
                index      = layers[step][index].parent;
            }
            paths.push_back(std::move(path));
        }
        return paths;
    }

}    // namespace LostHeritage
