//----------------------------------------------------------------------------
//! @file   SaveFile.cpp
//! @brief  記録と設定のファイルの実装
//----------------------------------------------------------------------------
#include "App/SaveFile.hpp"

#include <Tsukino/Core/IO/FileSystem.hpp>
#include <Tsukino/Core/Log.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>

// 名前空間 : LostHeritage::SaveFile
namespace LostHeritage::SaveFile {
    using Tsukino::Core::Path;
    using Tsukino::IO::FileSystem;

    namespace {
        //----------------------------------------------------------------------------
        //! ファイルのパスを返します。
        //! @param  [in] name ファイル名
        //! @return パス
        //----------------------------------------------------------------------------
        Path PathOf(const char* name) {
            return FileSystem::GetUserDataPath("LostHeritage", "LostHeritage") / name;
        }

        //----------------------------------------------------------------------------
        //! ファイルに書きます。
        //! @param  [in] name ファイル名
        //! @param  [in] text 内容
        //----------------------------------------------------------------------------
        void Write(const char* name, const std::string& text) {
            // 書いている途中で止まっても前の内容が残るように、書き終えてから置き換える
            const Path      path = PathOf(name), written = PathOf((std::string(name) + ".tmp").c_str());
            std::error_code error;
            if(FileSystem::WriteText(written, text))
                std::filesystem::rename(written.ToStdPath(), path.ToStdPath(), error);
            else
                error = std::make_error_code(std::errc::io_error);
            if(error)
                Tsukino::Core::Log::Warn(std::string("SaveFile: failed to write ") + name);
        }

        //----------------------------------------------------------------------------
        //! ファイルを読みます。
        //! @param  [in] name ファイル名
        //! @return 内容（無ければ空）
        //----------------------------------------------------------------------------
        std::string Read(const char* name) {
            return FileSystem::Exists(PathOf(name)) ? FileSystem::ReadText(PathOf(name)) : std::string();
        }

        //----------------------------------------------------------------------------
        //! 旅の記録のファイル名を返します。最初の枠は、記録が1つだけだった頃の名前のままにします。
        //! @param  [in] slot 枠
        //! @return ファイル名
        //----------------------------------------------------------------------------
        std::string MatchName(int slot) {
            return slot == 0 ? "match.json" : "match_" + std::to_string(slot + 1) + ".json";
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 旅の記録を書きます。
    //----------------------------------------------------------------------------
    void WriteMatch(int slot, const std::string& text) {
        Write(MatchName(slot).c_str(), text);
    }

    //----------------------------------------------------------------------------
    //! 旅の記録を読みます。
    //----------------------------------------------------------------------------
    std::string ReadMatch(int slot) {
        return Read(MatchName(slot).c_str());
    }

    //----------------------------------------------------------------------------
    //! 旅の記録を最後に書いた時刻を返します。
    //----------------------------------------------------------------------------
    std::chrono::system_clock::time_point MatchTime(int slot) {
        std::error_code error;
        const auto      time = std::filesystem::last_write_time(PathOf(MatchName(slot).c_str()).ToStdPath(), error);
        if(error)
            return {};
        return std::chrono::time_point_cast<std::chrono::system_clock::duration>(std::chrono::clock_cast<std::chrono::system_clock>(time));
    }

    //----------------------------------------------------------------------------
    //! 読めない旅の記録の写しを残します。
    //----------------------------------------------------------------------------
    void KeepBrokenMatch(int slot) {
        Write("match_broken.json", ReadMatch(slot));
    }

    //----------------------------------------------------------------------------
    //! 旅の記録を消します。
    //----------------------------------------------------------------------------
    void DeleteMatch(int slot) {
        // 空のファイルは「記録なし」と同じ扱いになる
        if(!ReadMatch(slot).empty())
            WriteMatch(slot, "");
    }

    //----------------------------------------------------------------------------
    //! 旅の記録帳を書きます。
    //----------------------------------------------------------------------------
    void WriteJournal(const Journal& journal) {
        Write("journal.json", journal.Write());
    }

    //----------------------------------------------------------------------------
    //! 旅の記録帳を読みます。
    //----------------------------------------------------------------------------
    Journal ReadJournal() {
        Journal           journal;
        const std::string text = Read("journal.json");
        if(!journal.Read(text)) {
            Tsukino::Core::Log::Warn("SaveFile: journal.json is broken (kept as journal_broken.json)");
            Write("journal_broken.json", text);
        }
        return journal;
    }

    //----------------------------------------------------------------------------
    //! 旅のしたくを書きます。
    //----------------------------------------------------------------------------
    void WritePreparation(const Preparation& preparation) {
        Write("preparation.txt", preparation.map + "\n" + preparation.mapName + "\n" + std::to_string(preparation.humans) + "\n" + std::to_string(preparation.years) + "\n");
    }

    //----------------------------------------------------------------------------
    //! 旅のしたくを読みます。
    //----------------------------------------------------------------------------
    Preparation ReadPreparation() {
        Preparation        read;
        std::istringstream stream(Read("preparation.txt"));
        if(!std::getline(stream, read.map) || !std::getline(stream, read.mapName) || !(stream >> read.humans >> read.years))
            return {};
        const bool ok = read.map.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == std::string::npos && FileSystem::Exists(Path("Assets/Maps/" + read.map + "/Map.json"))
                        && read.humans >= 0 && read.humans <= 4 && read.years >= 1 && read.years <= 100;
        return ok ? read : Preparation{};
    }

    //----------------------------------------------------------------------------
    //! 音量を書きます。
    //----------------------------------------------------------------------------
    void WriteVolume(int percent) {
        Write("volume.txt", std::to_string(percent));
    }

    //----------------------------------------------------------------------------
    //! 音量を読みます。
    //----------------------------------------------------------------------------
    int ReadVolume() {
        const std::string text = Read("volume.txt");
        return text.empty() ? 80 : std::clamp(std::atoi(text.c_str()), 0, 100);
    }

    //----------------------------------------------------------------------------
    //! プレイヤーの名前を書きます。
    //----------------------------------------------------------------------------
    void WriteNames(const std::vector<std::string>& names) {
        std::string text;
        for(const std::string& name : names) text += name + "\n";
        Write("names.txt", text);
    }

    //----------------------------------------------------------------------------
    //! プレイヤーの名前を読みます。
    //----------------------------------------------------------------------------
    std::vector<std::string> ReadNames(int count) {
        std::vector<std::string> names;
        std::istringstream       lines(Read("names.txt"));
        std::string              line;
        while(static_cast<int>(names.size()) < count && std::getline(lines, line)) {
            if(!line.empty() && line.back() == '\r')
                line.pop_back();
            names.push_back(line);
        }
        names.resize(static_cast<std::size_t>(count));
        for(int i = 0; i < count; ++i) {
            if(names[static_cast<std::size_t>(i)].empty())
                names[static_cast<std::size_t>(i)] = "プレイヤー " + std::to_string(i + 1);
        }
        return names;
    }

    //----------------------------------------------------------------------------
    //! クイズを出すかを書きます。
    //----------------------------------------------------------------------------
    void WriteQuizzes(bool on) {
        Write("quiz.txt", on ? "on" : "off");
    }

    //----------------------------------------------------------------------------
    //! クイズを出すかを読みます。
    //----------------------------------------------------------------------------
    bool ReadQuizzes() {
        return Read("quiz.txt").rfind("off", 0) != 0;
    }

    //----------------------------------------------------------------------------
    //! CPU の番の速さを書きます。
    //----------------------------------------------------------------------------
    void WriteCpuSpeed(int level) {
        Write("cpu_speed.txt", std::to_string(level));
    }

    //----------------------------------------------------------------------------
    //! CPU の番の速さを読みます。
    //----------------------------------------------------------------------------
    int ReadCpuSpeed() {
        const std::string text = Read("cpu_speed.txt");
        return text.empty() ? 0 : std::clamp(std::atoi(text.c_str()), 0, 2);
    }

    //----------------------------------------------------------------------------
    //! 歩き終えたら自動で止まるかを書きます。
    //----------------------------------------------------------------------------
    void WriteAutoStop(bool on) {
        Write("auto_stop.txt", on ? "on" : "off");
    }

    //----------------------------------------------------------------------------
    //! 歩き終えたら自動で止まるかを読みます。
    //----------------------------------------------------------------------------
    bool ReadAutoStop() {
        return Read("auto_stop.txt").rfind("on", 0) == 0;
    }

    //----------------------------------------------------------------------------
    //! はじめての案内の設定を書きます（1行目が on / off、続く行が見た案内の id）。
    //----------------------------------------------------------------------------
    void WriteHints(const HintSettings& hints) {
        std::string text = hints.on ? "on\n" : "off\n";
        for(const std::string& id : hints.seen) text += id + "\n";
        Write("hints.txt", text);
    }

    //----------------------------------------------------------------------------
    //! はじめての案内の設定を読みます。
    //----------------------------------------------------------------------------
    HintSettings ReadHints() {
        HintSettings       hints;
        std::istringstream stream(Read("hints.txt"));
        std::string        line;
        bool               first = true;
        while(std::getline(stream, line)) {
            if(!line.empty() && line.back() == '\r')
                line.pop_back();
            if(first)
                hints.on = line.rfind("off", 0) != 0;
            else if(!line.empty())
                hints.seen.push_back(line);
            first = false;
        }
        return hints;
    }

    //----------------------------------------------------------------------------
    //! 操作の割り当てを書きます。
    //----------------------------------------------------------------------------
    void WriteControls(const std::string& text) {
        Write("controls.txt", text);
    }

    //----------------------------------------------------------------------------
    //! 操作の割り当てを読みます。
    //----------------------------------------------------------------------------
    std::string ReadControls() {
        return Read("controls.txt");
    }

}    // namespace LostHeritage::SaveFile
