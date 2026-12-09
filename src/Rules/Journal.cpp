//----------------------------------------------------------------------------
//! @file   Journal.cpp
//! @brief  旅の記録帳の実装
//----------------------------------------------------------------------------
#include "Rules/Journal.hpp"

#include <cereal/archives/json.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/vector.hpp>

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using cereal::make_nvp;

    namespace {
        constexpr i32 kVersion = 3;    // 記録の形式の番号

        //! 保存する1件です（1番の形式。カードの記録が無い）。
        struct OldEntry {
            i32          number = 0;
            JournalEntry entry;

            template <class Archive>
            void serialize(Archive& archive) {
                archive(make_nvp("number", number), make_nvp("visits", entry.visits), make_nvp("percent", entry.percent), make_nvp("day", entry.day));
            }
        };

        //! 保存する1件です。
        struct SavedEntry : OldEntry {
            template <class Archive>
            void serialize(Archive& archive) {
                OldEntry::serialize(archive);
                archive(make_nvp("heard", entry.heard), make_nvp("card", entry.card));
            }
        };

        //! 保存する1件です（3番の形式から、クイズの正解を書く）。
        struct SolvedEntry : SavedEntry {
            template <class Archive>
            void serialize(Archive& archive) {
                SavedEntry::serialize(archive);
                archive(make_nvp("solved", entry.solved));
            }
        };
    }    // namespace

    //----------------------------------------------------------------------------
    //! 人のプレイヤーが遺産に止まったことを書きます。
    //----------------------------------------------------------------------------
    bool Journal::Visit(i32 number, const std::string& day) {
        JournalEntry& entry = m_entries[number];
        if(++entry.visits > 1)
            return false;
        entry.day = day;
        return true;
    }

    //----------------------------------------------------------------------------
    //! 遺産の修復度を書きます。
    //----------------------------------------------------------------------------
    bool Journal::Restore(i32 number, i32 percent) {
        if(percent <= Find(number).percent)
            return false;
        m_entries[number].percent = std::min(percent, 100);
        return true;
    }

    //----------------------------------------------------------------------------
    //! クイズに正解した遺産の数を返します。
    //----------------------------------------------------------------------------
    i32 Journal::SolvedCount() const {
        return static_cast<i32>(std::count_if(m_entries.begin(), m_entries.end(), [](const auto& pair) { return pair.second.solved; }));
    }

    //----------------------------------------------------------------------------
    //! 遺産の記録を返します。
    //----------------------------------------------------------------------------
    JournalEntry Journal::Find(i32 number) const {
        const auto found = m_entries.find(number);
        return found == m_entries.end() ? JournalEntry{} : found->second;
    }

    //----------------------------------------------------------------------------
    //! 保存する文字列にします。
    //----------------------------------------------------------------------------
    std::string Journal::Write() const {
        std::vector<SolvedEntry> entries;
        for(const auto& [number, entry] : m_entries) entries.push_back({{{number, entry}}});
        std::ostringstream stream;
        {
            // アーカイブは壊すときに閉じ括弧を書く
            cereal::JSONOutputArchive archive(stream);
            archive(make_nvp("version", kVersion), make_nvp("entries", entries));
        }
        return stream.str();
    }

    //----------------------------------------------------------------------------
    //! 保存した文字列を読みます。
    //----------------------------------------------------------------------------
    bool Journal::Read(const std::string& text) {
        m_entries.clear();
        if(text.empty())
            return true;
        try {
            i32                      version = 0;
            std::istringstream       stream(text);
            cereal::JSONInputArchive archive(stream);
            archive(make_nvp("version", version));
            const auto read = [&](auto entries) {
                archive(make_nvp("entries", entries));
                for(const OldEntry& saved : entries) {
                    JournalEntry& entry = m_entries[saved.number] = saved.entry;
                    entry.visits        = std::max(entry.visits, 0);
                    entry.percent       = std::clamp(entry.percent, 0, 100);
                }
            };
            if(version == 1)
                read(std::vector<OldEntry>{});
            else if(version == 2)
                read(std::vector<SavedEntry>{});
            else if(version == kVersion)
                read(std::vector<SolvedEntry>{});
            else
                throw std::runtime_error("the version is not supported");
            return true;
        } catch(const std::exception&) {
            m_entries.clear();
            return false;
        }
    }

}    // namespace LostHeritage
