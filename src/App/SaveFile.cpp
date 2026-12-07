//----------------------------------------------------------------------------
//! @file   SaveFile.cpp
//! @brief  記録と設定のファイルの実装
//----------------------------------------------------------------------------
#include "App/SaveFile.hpp"

#include <Tsukino/Core/IO/FileSystem.hpp>
#include <Tsukino/Core/Log.hpp>

#include <algorithm>
#include <cstdlib>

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
            if(!FileSystem::WriteText(PathOf(name), text))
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
    //! 旅の記録を消します。
    //----------------------------------------------------------------------------
    void DeleteMatch() {
        // 空のファイルは「記録なし」と同じ扱いになる
        if(!ReadMatch().empty())
            WriteMatch("");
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

}    // namespace LostHeritage::SaveFile
