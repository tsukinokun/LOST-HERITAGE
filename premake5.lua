include "External/TsukinoEngine/Tools/premake/tsukino.lua"

workspace "LostHeritage"
    startproject "LostHeritage"
    location ".build"
    tsukino_workspace_defaults()

include "External/TsukinoEngine"

----------------------------------------
-- 描画を知らない、純粋なルール。エンジンのうち Tsukino/Core だけを include する
----------------------------------------
project "LostHeritage.Rules"
    location ".build/LostHeritage.Rules"
    kind "StaticLib"
    language "C++"
    cppdialect "C++20"
    warnings "Extra"
    targetdir ("bin/%{cfg.buildcfg}")
    objdir ("bin-int/%{cfg.buildcfg}/LostHeritage.Rules")
    files { "src/Rules/**.cpp", "src/Rules/**.hpp" }
    includedirs {
        "src",
        "External/TsukinoEngine/Tsukino.Core/include",
        "External/TsukinoEngine/External/cereal/include",
    }

----------------------------------------
-- ゲーム本体
----------------------------------------
project "LostHeritage"
    location ".build/LostHeritage"
    kind "WindowedApp"
    language "C++"
    cppdialect "C++20"
    targetdir ("bin/%{cfg.buildcfg}")
    objdir ("bin-int/%{cfg.buildcfg}/LostHeritage")
    files { "src/App/**.cpp", "src/App/**.hpp" }
    includedirs { "src" }
    links { "LostHeritage.Rules" }
    tsukino_link()
    tsukino_release_payload()
    tsukino_icon("Assets/Icon/App.ico")    -- 金継ぎを終えた器（Assets/UI/Bowl.png の最後の絵）

    filter "configurations:Release"
        postbuildcommands(tsukino_mirror_commands("Assets", "Assets"))
    filter {}

----------------------------------------
-- ルールのテスト。リポジトリのルートで bin/<構成>/LostHeritage.Tests.exe を実行する
----------------------------------------
project "LostHeritage.Tests"
    location ".build/LostHeritage.Tests"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    targetdir ("bin/%{cfg.buildcfg}")
    objdir ("bin-int/%{cfg.buildcfg}/LostHeritage.Tests")
    files { "tests/**.cpp", "src/App/Controls.cpp" }    -- 操作の割り当ては、描画に触れないのでここでも試す
    includedirs { "src" }
    links { "LostHeritage.Rules" }
    tsukino_link()
    dependson { "LostHeritage" }    -- Release のテストは、本体のビルドが exe の隣へ写した Assets を読む

    filter "configurations:Debug"
        debugdir "%{wks.location}/.."
    filter {}
