//----------------------------------------------------------------------------
//! @file   Main.cpp
//! @brief  ゲームのエントリポイント
//! @detail 起動引数: --humans=人数(0〜4) --years=年数 --seed=種 --map=地図の id --frames=N（N フレームで終わる）
//!         --shapes=ファイル（記録帳の切手の元になる形を書き出して終わる。Tools/make_stamps.py が使う）
//!         --tutorial（はじめての旅を始める）
//!         人数・年数・種・地図か --tutorial を書くと、タイトルを飛ばして試合を始めます（記録は残しません）。
//----------------------------------------------------------------------------
#include "App/BoardScene.hpp"
#include "App/Controls.hpp"
#include "App/Landmarks.hpp"
#include "App/SaveFile.hpp"
#include "App/TitleScene.hpp"

#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Log.hpp>
#include <Tsukino/Core/Window.hpp>
#include <Tsukino/EngineIntegration/EngineAPI.hpp>
#include <Tsukino/EngineIntegration/EngineIntegration.hpp>

// main を取り込むファイルで1回だけ取り込む
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

namespace {
    //----------------------------------------------------------------------------
    //! 起動引数から数値を読みます。
    //! @param  [in] argc         引数の数
    //! @param  [in] argv         引数
    //! @param  [in] name         名前（例 "--years="）
    //! @param  [in] defaultValue 書かれていないときの値
    //! @return 値
    //----------------------------------------------------------------------------
    long long ReadOption(int argc, char* argv[], const std::string& name, long long defaultValue) {
        for(int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if(argument.rfind(name, 0) == 0)
                return std::atoll(argument.c_str() + name.size());
        }
        return defaultValue;
    }

    //----------------------------------------------------------------------------
    //! 遺産の形を、三角形の並びとして書き出します。
    //! @param  [in] path ファイルのパス
    //! @return 書けたら true
    //----------------------------------------------------------------------------
    bool WriteShapes(const std::string& path) {
        std::ofstream file(path);
        for(const std::string& id : LostHeritage::Landmarks::Shapes()) {
            const auto landmark = LostHeritage::Landmarks::Build(id);
            file << "shape " << id << ' ' << float(landmark.color.x) << ' ' << float(landmark.color.y) << ' ' << float(landmark.color.z) << '\n';
            for(const Tsukino::u32 index : landmark.mesh.indices) {
                float position[3];
                std::memcpy(position, landmark.mesh.vertexData.data() + static_cast<std::size_t>(index) * landmark.mesh.vertexStride, sizeof(position));
                file << position[0] << ' ' << position[1] << ' ' << position[2] << '\n';
            }
        }
        return file.good();
    }
}    // namespace

//----------------------------------------------------------------------------
//! ゲームを起動します。
//! @param  [in] argc 引数の数
//! @param  [in] argv 引数
//! @return 終了コード
//----------------------------------------------------------------------------
int main(int argc, char* argv[]) {
    Tsukino::Core::Log::SetLogFile("Logs/LostHeritage.log");

    for(int i = 1; i < argc; ++i) {
        if(const std::string text = argv[i]; text.rfind("--shapes=", 0) == 0)
            return WriteShapes(text.substr(9)) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    Tsukino::EngineIntegration::EngineIntegration engine;
    if(!engine.Initialize(1280, 720, "LOST HERITAGE"))
        return EXIT_FAILURE;
    Tsukino::EngineIntegration::EngineAPI api(engine.GetContext());

    const bool skipTitle = std::any_of(argv + 1, argv + argc, [](const char* argument) {
        const std::string text = argument;
        return text.rfind("--humans=", 0) == 0 || text.rfind("--years=", 0) == 0 || text.rfind("--seed=", 0) == 0 || text.rfind("--map=", 0) == 0 || text == "--tutorial";
    });
    LostHeritage::MatchOptions options;
    options.humans = static_cast<int>(std::clamp(ReadOption(argc, argv, "--humans=", 1), 0LL, 4LL));
    options.years  = static_cast<int>(std::clamp(ReadOption(argc, argv, "--years=", 3), 1LL, 100LL));
    // 種を指定しなければ、起動のたびに違う試合にする
    options.seed = static_cast<Tsukino::u64>(ReadOption(argc, argv, "--seed=", std::chrono::system_clock::now().time_since_epoch().count()));
    for(int i = 1; i < argc; ++i) {
        if(const std::string text = argv[i]; text.rfind("--map=", 0) == 0)
            options.map = text.substr(6);
        else if(text == "--tutorial")
            options.tutorial = true;
    }
    if(const std::string controls = LostHeritage::SaveFile::ReadControls(); !LostHeritage::Controls::Get().Read(controls) && !controls.empty())
        Tsukino::Core::Log::Warn("The controls cannot be loaded (using the defaults)");
    if(skipTitle)
        api.ChangeScene(std::make_unique<LostHeritage::BoardScene>(options));
    else
        api.ChangeScene(std::make_unique<LostHeritage::TitleScene>());

    const long long maxFrames = ReadOption(argc, argv, "--frames=", -1);
    bool            fullscreen = false;
    auto            last      = std::chrono::steady_clock::now();
    for(long long frame = 0; api.ProcessMessages() && (maxFrames < 0 || frame < maxFrames); ++frame) {
        const auto  now       = std::chrono::steady_clock::now();
        const float deltaTime = std::min(std::chrono::duration<float>(now - last).count(), 1.0f / 15.0f);
        last                  = now;
        if(engine.GetContext().inputSystem->IsKeyPressed(Tsukino::Input::KeyCode::F11)) {
            fullscreen = !fullscreen;
            engine.GetContext().window->SetFullscreen(fullscreen);
        }
        api.Update(deltaTime);
        api.Render();
    }
    return EXIT_SUCCESS;
}
