//----------------------------------------------------------------------------
//! @file   WorldMap.cpp
//! @brief  地図の実装
//----------------------------------------------------------------------------
#include "App/WorldMap.hpp"

#include <Tsukino/Core/IO/FileSystem.hpp>
#include <Tsukino/Core/Log.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_map>

// 名前空間 : LostHeritage
namespace LostHeritage {
    namespace {
        constexpr float kHeightScale = 0.022f;
        constexpr float kSeaLevel    = 128.0f;

        // 込み合う所で空けるマスの間隔
        constexpr float kHeritageGap = 4.6f;
        constexpr float kNarrowGap   = 3.7f;    // 込み合う地域の地図での、遺産どうしの間隔
        constexpr float kMixedGap    = 2.1f;
        constexpr float kSpaceGap    = 1.7f;
        constexpr float kMargin      = 5.0f;    // 地図の縁から空ける幅

        // 区画の絵の、画素数とのりしろ（Tools/make_world.py と揃える）
        constexpr float kTilePixelsX = 1200.0f, kTilePixelsY = 1152.0f, kTileBorder = 4.0f;
    }    // namespace

    //----------------------------------------------------------------------------
    //! 高さを読み込みます。
    //----------------------------------------------------------------------------
    bool WorldMap::Load(const MapData& map, const std::string& folder) {
        m_map   = map;
        m_width = static_cast<float>((map.east - map.west) * map.lonScale);
        m_depth = static_cast<float>((map.north - map.south) * map.latScale);
        m_heights.clear();
        const u32         columns = map.columns, rows = map.rows;
        const std::string path     = folder + "/Height.raw";
        const auto bytes = Tsukino::IO::FileSystem::ReadBinary(path);
        if(bytes.size() != static_cast<size_t>(columns + 1) * (rows + 1)) {
            Tsukino::Core::Log::Error("WorldMap: " + path + " is missing or has the wrong size. The map is flat.");
            return false;
        }
        m_heights.assign(bytes.begin(), bytes.end());

        // 1バイトの段差が縞に見えるので、隣とならす
        for(int pass = 0; pass < 2; ++pass) {
            const std::vector<float> source = m_heights;
            for(u32 r = 1; r < rows; ++r) {
                for(u32 c = 1; c < columns; ++c) {
                    const size_t i   = static_cast<size_t>(r) * (columns + 1) + c;
                    float        sum = 0.0f;
                    for(const size_t line : {i - (columns + 1), i, i + (columns + 1)}) sum += source[line - 1] + source[line] + source[line + 1];
                    m_heights[i] = sum / 9.0f;
                }
            }
        }
        return true;
    }

    //----------------------------------------------------------------------------
    //! 地面の高さを返します。
    //----------------------------------------------------------------------------
    float WorldMap::Height(float x, float z) const {
        if(m_heights.empty())
            return 0.0f;
        const u32   columns = m_map.columns, rows = m_map.rows;
        const float column = std::clamp((x / m_width + 0.5f) * columns, 0.0f, static_cast<float>(columns));
        const float row    = std::clamp((0.5f - z / m_depth) * rows, 0.0f, static_cast<float>(rows));
        const u32   c      = std::min(static_cast<u32>(column), columns - 1);
        const u32   r      = std::min(static_cast<u32>(row), rows - 1);
        const float fx     = column - static_cast<float>(c);
        const float fy     = row - static_cast<float>(r);
        const auto  at     = [&](u32 col, u32 line) { return m_heights[static_cast<size_t>(line) * (columns + 1) + col]; };
        const float north  = at(c, r) + (at(c + 1, r) - at(c, r)) * fx;
        const float south  = at(c, r + 1) + (at(c + 1, r + 1) - at(c, r + 1)) * fx;
        return std::max(0.0f, north + (south - north) * fy - kSeaLevel) * kHeightScale;
    }

    //----------------------------------------------------------------------------
    //! 範囲の中で、地面がいちばん高い所の高さを返します。
    //----------------------------------------------------------------------------
    float WorldMap::Highest(float x, float z, float radius) const {
        float highest = Height(x, z);
        for(int i = 0; i < 8; ++i) {
            const float angle = static_cast<float>(i) * 0.7853982f;
            highest           = std::max(highest, Height(x + std::cos(angle) * radius, z + std::sin(angle) * radius));
        }
        // 縁より内側では、升目の角がいちばん高い
        const float cellX = m_width / static_cast<float>(std::max(m_map.columns, 1u)), cellZ = m_depth / static_cast<float>(std::max(m_map.rows, 1u));
        for(float px = std::ceil((x - radius + m_width * 0.5f) / cellX) * cellX - m_width * 0.5f; px <= x + radius; px += cellX) {
            for(float pz = std::ceil((z - radius + m_depth * 0.5f) / cellZ) * cellZ - m_depth * 0.5f; pz <= z + radius; pz += cellZ) {
                if((px - x) * (px - x) + (pz - z) * (pz - z) <= radius * radius)
                    highest = std::max(highest, Height(px, pz));
            }
        }
        return highest;
    }

    //----------------------------------------------------------------------------
    //! 地形のメッシュを作ります。
    //----------------------------------------------------------------------------
    Tsukino::GraphicsCommon::MeshData WorldMap::BuildMesh(u32 step) const {
        Tsukino::GraphicsCommon::MeshBuilder builder;
        builder.AddGrid(m_map.columns / step, m_map.rows / step, [this](float u, float v) {
            const float x = m_width * (u - 0.5f);
            const float z = m_depth * (v - 0.5f);
            return hlslpp::float3(x, Height(x, z), z);
        });
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! 地形を区画に分けた、1区画のメッシュを作ります。
    //----------------------------------------------------------------------------
    Tsukino::GraphicsCommon::MeshData WorldMap::BuildTile(u32 column, u32 row) const {
        Tsukino::GraphicsCommon::MeshBuilder builder;
        const auto [tilesX, tilesZ] = m_map.Tiles();
        const u32   columns = m_map.columns / tilesX, rows = m_map.rows / tilesZ;
        const float width = m_width / static_cast<float>(tilesX), depth = m_depth / static_cast<float>(tilesZ);
        const float stepX = width / static_cast<float>(columns), stepZ = depth / static_cast<float>(rows);
        const float west = width * static_cast<float>(column) - m_width * 0.5f, north = m_depth * 0.5f - depth * static_cast<float>(row);
        for(u32 r = 0; r <= rows; ++r) {
            for(u32 c = 0; c <= columns; ++c) {
                const float x = west + stepX * static_cast<float>(c), z = north - stepZ * static_cast<float>(r);
                // 法線は区画の外の高さも見て作る。つなぎ目で光り方が変わらない
                const hlslpp::float3 normal(Height(x - stepX, z) - Height(x + stepX, z), stepX + stepZ, Height(x, z - stepZ) - Height(x, z + stepZ));
                const hlslpp::float2 uv((kTileBorder + kTilePixelsX * static_cast<float>(c) / static_cast<float>(columns)) / (kTilePixelsX + kTileBorder * 2.0f),
                                        (kTileBorder + kTilePixelsY * static_cast<float>(r) / static_cast<float>(rows)) / (kTilePixelsY + kTileBorder * 2.0f));
                builder.AddVertex(hlslpp::float3(x - west - width * 0.5f, Height(x, z), z - north + depth * 0.5f), hlslpp::normalize(normal), uv);
            }
        }
        for(u32 r = 0; r < rows; ++r) {
            for(u32 c = 0; c < columns; ++c) {
                // AddGrid と同じ向きに回る（北の行が先なので、上下が逆になる）
                const u32 north0 = r * (columns + 1) + c, south0 = north0 + columns + 1;
                builder.AddTriangle(south0, north0, north0 + 1);
                builder.AddTriangle(south0, north0 + 1, south0 + 1);
            }
        }
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! マスを盤面に置きます。
    //----------------------------------------------------------------------------
    std::vector<std::pair<u32, hlslpp::float3>> WorldMap::LayOut(const Board& board, i32 page) {
        struct Point {
            float x, z;
        };
        std::vector<Point> home;
        std::vector<u32>   nodes;                             // この地図のマス
        std::vector<u32>   local(board.NodeCount(), 0);       // マスの番号から、nodes の何番目か
        for(u32 i = 0; i < board.NodeCount(); ++i) {
            if(board.Node(i).page != page)
                continue;
            local[i] = static_cast<u32>(nodes.size());
            nodes.push_back(i);
            const GeoPoint& geo = board.Node(i).position;
            const double    lon = geo.lon < m_map.west ? geo.lon + 360.0 : geo.lon;
            home.push_back({static_cast<float>((lon - (m_map.west + m_map.east) * 0.5) * m_map.lonScale),
                            static_cast<float>((geo.lat - (m_map.south + m_map.north) * 0.5) * m_map.latScale)});
        }

        // 地域の地図は遺産が海へはみ出しやすいので、本来の場所へ強めに引く
        const bool         whole      = m_map.Wraps() && m_map.id != kEarth;    // 間隔に余裕のある、28件の世界地図
        const float        pull       = whole ? 0.03f : 0.06f;
        std::vector<Point> points     = home;
        const auto         isHeritage = [&](u32 i) { return board.Node(nodes[i]).heritage >= 0; };
        for(int step = 0; step < 150; ++step) {
            // 遺産は本来の場所へ、途中のマスは両隣の真ん中へ、少しずつ寄せる
            for(u32 i = 0; i < points.size(); ++i) {
                const auto& links = board.GetGraph().Links(nodes[i]);
                if(isHeritage(i)) {
                    points[i].x += (home[i].x - points[i].x) * pull;
                    points[i].z += (home[i].z - points[i].z) * pull;
                } else {
                    float dx = 0.0f, dz = 0.0f;
                    for(const auto& link : links) {
                        dx += WrappedDelta(points[i].x, points[local[link.to]].x) * 0.5f;
                        dz += (points[local[link.to]].z - points[i].z) * 0.5f;
                    }
                    points[i].x += dx * 0.3f;
                    points[i].z += dz * 0.3f;
                }
            }
            // 近すぎる2つを押し離す。途中のマスが遺産を動かさないように、遺産は重くする
            const auto part = [&](u32 a, u32 b) {
                const bool  ha = isHeritage(a), hb = isHeritage(b);
                const float gap = ha && hb ? (whole ? kHeritageGap : kNarrowGap) : (ha || hb ? kMixedGap : kSpaceGap);
                const float dx  = points[b].x - points[a].x;
                const float dz  = points[b].z - points[a].z;
                const float d   = std::max(std::sqrt(dx * dx + dz * dz), 0.001f);
                if(d >= gap)
                    return;
                const float push    = (gap - d) / d;
                const float weightA = ha == hb ? 0.5f : (ha ? 0.1f : 0.9f);
                points[a].x -= dx * push * weightA;
                points[a].z -= dz * push * weightA;
                points[b].x += dx * push * (1.0f - weightA);
                points[b].z += dz * push * (1.0f - weightA);
            };
            if(points.size() < 1500) {
                for(u32 a = 0; a < points.size(); ++a) {
                    for(u32 b = a + 1; b < points.size(); ++b) part(a, b);
                }
            } else {
                // マスが多い盤では、同じ升目と隣の升目にいる物だけを比べる
                const auto key = [](i32 x, i32 z) { return (static_cast<Tsukino::u64>(static_cast<u32>(x)) << 32) | static_cast<u32>(z); };
                std::unordered_map<Tsukino::u64, std::vector<u32>> cells;
                std::vector<std::pair<i32, i32>>                   cellOf(points.size());
                for(u32 i = 0; i < points.size(); ++i) {
                    cellOf[i] = {static_cast<i32>(std::floor(points[i].x / kHeritageGap)), static_cast<i32>(std::floor(points[i].z / kHeritageGap))};
                    cells[key(cellOf[i].first, cellOf[i].second)].push_back(i);
                }
                for(u32 a = 0; a < points.size(); ++a) {
                    for(i32 x = -1; x <= 1; ++x) {
                        for(i32 z = -1; z <= 1; ++z) {
                            const auto found = cells.find(key(cellOf[a].first + x, cellOf[a].second + z));
                            if(found == cells.end())
                                continue;
                            for(const u32 b : found->second) {
                                if(a < b)
                                    part(a, b);
                            }
                        }
                    }
                }
            }
            for(Point& point : points) {
                point.x = WrappedDelta(0.0f, point.x);
                if(!m_map.Wraps())
                    point.x = std::clamp(point.x, -m_width * 0.5f + kMargin, m_width * 0.5f - kMargin);
                point.z = std::clamp(point.z, -m_depth * 0.5f + kMargin, m_depth * 0.5f - kMargin);
            }
        }

        for(u32 i = 0; i < points.size(); ++i) Flatten(points[i].x, points[i].z + (isHeritage(i) ? 1.0f : 0.0f), isHeritage(i) ? 3.6f : 1.6f);

        std::vector<std::pair<u32, hlslpp::float3>> result;
        for(u32 index = 0; index < points.size(); ++index) {
            const Point& point = points[index];
            // マスが斜面に埋まらないように、周りのいちばん高い所に合わせる
            result.push_back({nodes[index], hlslpp::float3(point.x, Highest(point.x, point.z, kTileFoot) + 0.02f, point.z)});
        }
        return result;
    }

    //----------------------------------------------------------------------------
    //! 山をならします。
    //----------------------------------------------------------------------------
    void WorldMap::Flatten(float x, float z, float radius) {
        constexpr float kPlain = kSeaLevel + 18.0f;    // 平地の高さ
        if(m_heights.empty())
            return;
        const float cellX = m_width / static_cast<float>(m_map.columns), cellZ = m_depth / static_cast<float>(m_map.rows);
        const int   left   = std::max(0, static_cast<int>((x - radius + m_width * 0.5f) / cellX));
        const int   right  = std::min(static_cast<int>(m_map.columns), static_cast<int>((x + radius + m_width * 0.5f) / cellX) + 1);
        const int   top    = std::max(0, static_cast<int>((m_depth * 0.5f - z - radius) / cellZ));
        const int   bottom = std::min(static_cast<int>(m_map.rows), static_cast<int>((m_depth * 0.5f - z + radius) / cellZ) + 1);
        for(int r = top; r <= bottom; ++r) {
            for(int c = left; c <= right; ++c) {
                const float px       = static_cast<float>(c) * cellX - m_width * 0.5f;
                const float pz       = m_depth * 0.5f - static_cast<float>(r) * cellZ;
                const float distance = std::sqrt((px - x) * (px - x) + (pz - z) * (pz - z));
                float&      height   = m_heights[static_cast<size_t>(r) * (m_map.columns + 1) + static_cast<size_t>(c)];
                if(distance >= radius || height <= kPlain)
                    continue;
                // 外側の半分で元の高さへ戻す
                const float t     = std::clamp(distance / radius * 2.0f - 1.0f, 0.0f, 1.0f);
                const float blend = t * t * (3.0f - 2.0f * t);
                height            = kPlain + (height - kPlain) * blend;
            }
        }
    }

    //----------------------------------------------------------------------------
    //! 地図の端をまたぐ近道も考えた、横方向の差を返します。
    //----------------------------------------------------------------------------
    float WorldMap::WrappedDelta(float from, float to) const {
        float delta = to - from;
        if(!m_map.Wraps())
            return delta;
        if(delta > m_width * 0.5f)
            delta -= m_width;
        if(delta < -m_width * 0.5f)
            delta += m_width;
        return delta;
    }

}    // namespace LostHeritage
