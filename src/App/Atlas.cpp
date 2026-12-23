//----------------------------------------------------------------------------
//! @file   Atlas.cpp
//! @brief  盤に並べた地図の実装
//----------------------------------------------------------------------------
#include "App/Atlas.hpp"

#include <algorithm>
#include <cmath>
#include <future>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //----------------------------------------------------------------------------
    //! 地図を読み込み、マスを置きます。
    //----------------------------------------------------------------------------
    std::vector<hlslpp::float3> Atlas::Load(const GameData& data) {
        m_pages.clear();
        m_pages.resize(data.pages.size());
        // 地図どうしは関わらないので、手分けして作る
        std::vector<std::future<std::vector<std::pair<u32, hlslpp::float3>>>> jobs;
        for(std::size_t i = 0; i < m_pages.size(); ++i) {
            m_pages[i].folder = data.pages[i].map.Folder();
            m_pages[i].x      = data.pages[i].x;
            m_pages[i].z      = data.pages[i].z;
            jobs.push_back(std::async(std::launch::async, [this, &data, i] {
                m_pages[i].map.Load(data.pages[i].map, m_pages[i].folder);
                return m_pages[i].map.LayOut(data.board, static_cast<i32>(i));
            }));
        }
        std::vector<hlslpp::float3> positions(data.board.NodeCount(), hlslpp::float3(0.0f, 0.02f, 0.0f));
        for(std::size_t i = 0; i < m_pages.size(); ++i) {
            for(const auto& [node, position] : jobs[i].get()) positions[node] = position + hlslpp::float3(m_pages[i].x, 0.0f, m_pages[i].z);
        }

        // 地図と地図の間のマスは、両端の間に等しく並べる（隣の真ん中へ寄せ続けると、そうなる）
        std::vector<u32> between;
        for(u32 node = 0; node < data.board.NodeCount(); ++node) {
            if(data.board.Node(node).page < 0)
                between.push_back(node);
        }
        for(int step = 0; step < 60; ++step) {
            for(const u32 node : between) {
                const auto& links = data.board.GetGraph().Links(node);
                positions[node]   = (positions[links[0].to] + positions[links[1].to]) * hlslpp::float1(0.5f);
                positions[node].y = 0.02f;
            }
        }

        m_width = m_depth = 1.0f;
        for(Page& page : m_pages) {
            m_width     = std::max(m_width, 2.0f * std::abs(page.x) + page.map.Width());
            m_depth     = std::max(m_depth, 2.0f * std::abs(page.z) + page.map.Depth());
            page.height = std::max(page.map.Width() / 259.0f, page.map.Depth() / 155.0f);
        }
        m_tiles.clear();
        for(std::size_t i = 0; i < m_pages.size(); ++i) {
            const auto [columns, rows] = data.pages[i].map.Tiles();
            const float width = m_pages[i].map.Width() / static_cast<float>(columns), depth = m_pages[i].map.Depth() / static_cast<float>(rows);
            for(u32 row = 0; row < rows; ++row) {
                for(u32 column = 0; column < columns; ++column) {
                    const float x = m_pages[i].x - m_pages[i].map.Width() * 0.5f + width * (static_cast<float>(column) + 0.5f);
                    const float z = m_pages[i].z + m_pages[i].map.Depth() * 0.5f - depth * (static_cast<float>(row) + 0.5f);
                    m_tiles.push_back({i, column, row, x, z, width, depth});
                }
            }
        }
        return positions;
    }

    //----------------------------------------------------------------------------
    //! いちばん近い地面を返します。
    //----------------------------------------------------------------------------
    std::size_t Atlas::TileAt(float x, float z) const {
        const auto away = [&](const Tile& tile) { return std::max(0.0f, std::abs(x - tile.x) - tile.width * 0.5f) + std::max(0.0f, std::abs(z - tile.z) - tile.depth * 0.5f); };
        return static_cast<std::size_t>(std::min_element(m_tiles.begin(), m_tiles.end(), [&](const Tile& a, const Tile& b) { return away(a) < away(b); }) - m_tiles.begin());
    }

    //----------------------------------------------------------------------------
    //! いちばん近い地図を返します。
    //----------------------------------------------------------------------------
    std::size_t Atlas::PageAt(float x, float z) const {
        std::size_t best    = 0;
        float       nearest = 1.0e9f;
        for(std::size_t i = 0; i < m_pages.size(); ++i) {
            const float dx = std::max(0.0f, std::abs(x - m_pages[i].x) - m_pages[i].map.Width() * 0.5f);
            const float dz = std::max(0.0f, std::abs(z - m_pages[i].z) - m_pages[i].map.Depth() * 0.5f);
            if(dx + dz < nearest) {
                nearest = dx + dz;
                best    = i;
            }
        }
        return best;
    }

    //----------------------------------------------------------------------------
    //! 地面の高さを返します。
    //----------------------------------------------------------------------------
    float Atlas::Height(float x, float z) const {
        for(const Page& page : m_pages) {
            if(std::abs(x - page.x) <= page.map.Width() * 0.5f && std::abs(z - page.z) <= page.map.Depth() * 0.5f)
                return page.map.Height(x - page.x, z - page.z);
        }
        return 0.0f;
    }

    //----------------------------------------------------------------------------
    //! 範囲の中で、地面がいちばん高い所の高さを返します。
    //----------------------------------------------------------------------------
    float Atlas::Highest(float x, float z, float radius) const {
        for(const Page& page : m_pages) {
            if(std::abs(x - page.x) <= page.map.Width() * 0.5f && std::abs(z - page.z) <= page.map.Depth() * 0.5f)
                return page.map.Highest(x - page.x, z - page.z, radius);
        }
        return 0.0f;
    }

    //----------------------------------------------------------------------------
    //! 山をならします。
    //----------------------------------------------------------------------------
    void Atlas::Flatten(float x, float z, float radius) {
        for(Page& page : m_pages) {
            if(std::abs(x - page.x) <= page.map.Width() * 0.5f && std::abs(z - page.z) <= page.map.Depth() * 0.5f)
                page.map.Flatten(x - page.x, z - page.z, radius);
        }
    }

}    // namespace LostHeritage
