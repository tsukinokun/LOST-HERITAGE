//----------------------------------------------------------------------------
//! @file   WorldMap.cpp
//! @brief  世界地図の実装
//----------------------------------------------------------------------------
#include "App/WorldMap.hpp"

#include <Tsukino/Core/IO/FileSystem.hpp>
#include <Tsukino/Core/Log.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    namespace {
        // 太平洋を真ん中に置き、地図の切れ目を大西洋（西経30度）にする
        constexpr float kCenterLon = 150.0f;
        constexpr float kLonScale  = WorldMap::kWidth / 360.0f;    // 経度1度の長さ
        constexpr float kLatScale  = 0.6f;                         // 緯度1度の長さ

        // Tools/make_world.py と揃える
        constexpr u32   kColumns     = 720;
        constexpr u32   kRows        = 288;
        constexpr float kSouth       = -60.0f * kLatScale;
        constexpr float kDepth       = 144.0f * kLatScale;
        constexpr float kHeightScale = 0.022f;
        constexpr float kSeaLevel    = 128.0f;

        // 込み合う所で空けるマスの間隔
        constexpr float kHeritageGap = 4.6f;
        constexpr float kMixedGap    = 2.1f;
        constexpr float kSpaceGap    = 1.7f;
    }    // namespace

    //----------------------------------------------------------------------------
    //! 高さを読み込みます。
    //----------------------------------------------------------------------------
    bool WorldMap::Load(const std::string& path) {
        m_heights.clear();
        const auto bytes = Tsukino::IO::FileSystem::ReadBinary(path);
        if(bytes.size() != static_cast<size_t>(kColumns + 1) * (kRows + 1)) {
            Tsukino::Core::Log::Error("WorldMap: " + path + " is missing or has the wrong size. The map is flat.");
            return false;
        }
        m_heights.assign(bytes.begin(), bytes.end());

        // 1バイトの段差が縞に見えるので、隣とならす
        for(int pass = 0; pass < 2; ++pass) {
            const std::vector<float> source = m_heights;
            for(u32 r = 1; r < kRows; ++r) {
                for(u32 c = 1; c < kColumns; ++c) {
                    const size_t i   = static_cast<size_t>(r) * (kColumns + 1) + c;
                    float        sum = 0.0f;
                    for(const size_t line : {i - (kColumns + 1), i, i + (kColumns + 1)}) sum += source[line - 1] + source[line] + source[line + 1];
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
        const float column = std::clamp((x + kHalfWidth) / kWidth * kColumns, 0.0f, static_cast<float>(kColumns));
        const float row    = std::clamp((1.0f - (z - kSouth) / kDepth) * kRows, 0.0f, static_cast<float>(kRows));
        const u32   c      = std::min(static_cast<u32>(column), kColumns - 1);
        const u32   r      = std::min(static_cast<u32>(row), kRows - 1);
        const float fx     = column - static_cast<float>(c);
        const float fy     = row - static_cast<float>(r);
        const auto  at     = [&](u32 col, u32 line) { return m_heights[static_cast<size_t>(line) * (kColumns + 1) + col]; };
        const float north  = at(c, r) + (at(c + 1, r) - at(c, r)) * fx;
        const float south  = at(c, r + 1) + (at(c + 1, r + 1) - at(c, r + 1)) * fx;
        return std::max(0.0f, north + (south - north) * fy - kSeaLevel) * kHeightScale;
    }

    //----------------------------------------------------------------------------
    //! 地形のメッシュを作ります。
    //----------------------------------------------------------------------------
    Tsukino::GraphicsCommon::MeshData WorldMap::BuildMesh() const {
        Tsukino::GraphicsCommon::MeshBuilder builder;
        builder.AddGrid(kColumns, kRows, [this](float u, float v) {
            const float x = -kHalfWidth + kWidth * u;
            const float z = kSouth + kDepth * v;
            return hlslpp::float3(x, Height(x, z), z);
        });
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! マスを盤面に置きます。
    //----------------------------------------------------------------------------
    std::vector<hlslpp::float3> WorldMap::LayOut(const Board& board) {
        struct Point {
            float x, z;
        };
        std::vector<Point> home;
        for(u32 i = 0; i < board.NodeCount(); ++i) {
            const GeoPoint& geo = board.Node(i).position;
            float           lon = static_cast<float>(geo.lon) - kCenterLon;
            if(lon < -180.0f)
                lon += 360.0f;
            home.push_back({lon * kLonScale, static_cast<float>(geo.lat) * kLatScale});
        }

        std::vector<Point> points     = home;
        const auto         isHeritage = [&](u32 i) { return board.Node(i).heritage >= 0; };
        for(int step = 0; step < 150; ++step) {
            // 遺産は本来の場所へ、途中のマスは両隣の真ん中へ、少しずつ寄せる
            for(u32 i = 0; i < points.size(); ++i) {
                const auto& links = board.GetGraph().Links(i);
                if(isHeritage(i) || links.size() != 2) {
                    points[i].x += (home[i].x - points[i].x) * 0.03f;
                    points[i].z += (home[i].z - points[i].z) * 0.03f;
                } else {
                    float dx = 0.0f, dz = 0.0f;
                    for(const auto& link : links) {
                        dx += WrappedDelta(points[i].x, points[link.to].x) * 0.5f;
                        dz += (points[link.to].z - points[i].z) * 0.5f;
                    }
                    points[i].x += dx * 0.3f;
                    points[i].z += dz * 0.3f;
                }
            }
            // 近すぎる2つを押し離す。途中のマスが遺産を動かさないように、遺産は重くする
            for(u32 a = 0; a < points.size(); ++a) {
                for(u32 b = a + 1; b < points.size(); ++b) {
                    const bool  ha = isHeritage(a), hb = isHeritage(b);
                    const float gap = ha && hb ? kHeritageGap : (ha || hb ? kMixedGap : kSpaceGap);
                    const float dx  = points[b].x - points[a].x;
                    const float dz  = points[b].z - points[a].z;
                    const float d   = std::max(std::sqrt(dx * dx + dz * dz), 0.001f);
                    if(d >= gap)
                        continue;
                    const float push    = (gap - d) / d;
                    const float weightA = ha == hb ? 0.5f : (ha ? 0.1f : 0.9f);
                    points[a].x -= dx * push * weightA;
                    points[a].z -= dz * push * weightA;
                    points[b].x += dx * push * (1.0f - weightA);
                    points[b].z += dz * push * (1.0f - weightA);
                }
            }
            for(Point& point : points) point.x = WrappedDelta(0.0f, point.x);
        }

        for(u32 i = 0; i < points.size(); ++i) Flatten(points[i].x, points[i].z + (isHeritage(i) ? 1.0f : 0.0f), isHeritage(i) ? 3.6f : 1.6f);

        std::vector<hlslpp::float3> result;
        for(const Point& point : points) {
            // マスが斜面に埋まらないように、周りのいちばん高い所に合わせる
            float height = Height(point.x, point.z);
            for(int i = 0; i < 8; ++i) {
                const float angle = static_cast<float>(i) * 0.785f;
                height            = std::max(height, Height(point.x + std::cos(angle) * 0.6f, point.z + std::sin(angle) * 0.6f));
            }
            result.push_back(hlslpp::float3(point.x, height + 0.02f, point.z));
        }
        return result;
    }

    //----------------------------------------------------------------------------
    //! 山をならします。
    //----------------------------------------------------------------------------
    void WorldMap::Flatten(float x, float z, float radius) {
        constexpr float kPlain = kSeaLevel + 18.0f;    // 平地の高さ
        for(size_t i = 0; i < m_heights.size(); ++i) {
            const float px       = static_cast<float>(i % (kColumns + 1)) / kColumns * kWidth - kHalfWidth;
            const float pz       = kSouth + kDepth * (1.0f - static_cast<float>(i / (kColumns + 1)) / kRows);
            const float distance = std::sqrt((px - x) * (px - x) + (pz - z) * (pz - z));
            const float height   = m_heights[i];
            if(distance >= radius || height <= kPlain)
                continue;
            // 外側の半分で元の高さへ戻す
            const float t     = std::clamp(distance / radius * 2.0f - 1.0f, 0.0f, 1.0f);
            const float blend = t * t * (3.0f - 2.0f * t);
            m_heights[i]      = kPlain + (height - kPlain) * blend;
        }
    }

    //----------------------------------------------------------------------------
    //! 地図の端をまたぐ近道も考えた、横方向の差を返します。
    //----------------------------------------------------------------------------
    float WorldMap::WrappedDelta(float from, float to) {
        float delta = to - from;
        if(delta > kHalfWidth)
            delta -= kWidth;
        if(delta < -kHalfWidth)
            delta += kWidth;
        return delta;
    }

}    // namespace LostHeritage
