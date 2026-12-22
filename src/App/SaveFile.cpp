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
    }    // namespace

    //----------------------------------------------------------------------------
    //! 旅の記録を書きます。
    //----------------------------------------------------------------------------
    void WriteMatch(const std::string& text) {
        Write("match.json", text);
    }

    //----------------------------------------------------------------------------
    //! 旅の記録を読みます。
    //----------------------------------------------------------------------------
    std::string ReadMatch() {
        return Read("match.json");
    }

    //----------------------------------------------------------------------------
    //! 読めない旅の記録の写しを残します。
    //----------------------------------------------------------------------------
    void KeepBrokenMatch() {
        Write("match_broken.json", ReadMatch());
    }

    //----------------------------------------------------------------------------
    //! 旅の記録を消します。
    //----------------------------------------------------------------------------
    void DeleteMatch() {
        // 空のファイルは「記録なし」と同じ扱いになる
        if(!ReadMatch().empty())
            WriteMatch("");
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

}    // namespace LostHeritage::SaveFile
