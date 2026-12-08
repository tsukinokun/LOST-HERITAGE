//----------------------------------------------------------------------------
//! @file   TitleScene.cpp
//! @brief  タイトルのシーンの実装
//----------------------------------------------------------------------------
#include "App/TitleScene.hpp"

#include "App/BoardScene.hpp"
#include "App/Catalog.hpp"
#include "App/Landmarks.hpp"
#include "App/Paper.hpp"
#include "App/SaveFile.hpp"
#include "App/Style.hpp"
#include "Rules/SaveData.hpp"

#include <Tsukino/Audio/AudioManager.hpp>
#include <Tsukino/BuiltIn/ECS/Component/CameraComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/DirectionalLightComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SkyAtmosphereComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SurfaceGradeComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/TransformComponent.hpp>
#include <Tsukino/Core/Log.hpp>
#include <Tsukino/Core/Window.hpp>
#include <Tsukino/EngineIntegration/ECS/System/SkyAtmosphereSystem.hpp>
#include <Tsukino/EngineIntegration/EngineAPI.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>
#include <Tsukino/GraphicsCommon/Material/MaterialData.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::ECS::Entity;
    using Tsukino::GraphicsCommon::MaterialData;
    using Tsukino::GraphicsCommon::MeshBuilder;

    //----------------------------------------------------------------------------
    //! シーンを作ります。
    //----------------------------------------------------------------------------
    void TitleScene::OnInitialize(EngineAPI&) {
        AddDefaultSystems(m_scene);
        AddDefaultUISystems(m_scene);
        m_scene.AddSystem(std::make_shared<SkyAtmosphereSystem>(), 5);
        AddUICamera(m_scene, hlslpp::float2(1280, 720));
        auto& registry = m_scene.GetRegistry();
        m_turn.Reveal(m_scene);

        const Entity light = AddDirectionalLight(m_scene, hlslpp::float3(0.5f, -1.0f, 0.4f), 6.0f);
        auto&        sun   = registry.GetComponent<DirectionalLightComponent>(light);
        sun.color             = hlslpp::float3(1.0f, 0.93f, 0.82f);
        sun.shadow.distance   = 260.0f;
        sun.shadow.splitStart = 25.0f;
        registry.AddComponent<SkyAtmosphereComponent>(light);
        auto& grade      = registry.AddComponent<SurfaceGradeComponent>(light);
        grade.saturation = 0.06f;
        grade.tint       = hlslpp::float3(0.80f, 0.72f, 0.60f);
        m_camera         = AddCamera(m_scene, hlslpp::float3(0, 12, -20), hlslpp::float3(0, 0, 0));

        const SaveFile::Preparation last = SaveFile::ReadPreparation();
        m_map     = last.map;
        m_mapName = last.mapName;
        m_humans  = last.humans;
        m_years   = last.years;
        m_volume = SaveFile::ReadVolume();
        GetEngineContext(m_scene).audioManager->SetMasterVolume(static_cast<float>(m_volume) / 100.0f);
        m_sound.Load(m_scene);
        m_journal = SaveFile::ReadJournal();

        if(!m_data.Load("Assets", "world")) {
            CreateUIText(m_scene, "データを読み込めませんでした\n" + m_data.error, hlslpp::float2(40, 40), kPaper);
            return;
        }
        std::string error;
        if(const std::string text = SaveFile::ReadMatch(); !text.empty()) {
            GameData          regional;
            const std::string map  = ReadSaveMap(text);
            const GameData*   data = &m_data;
            if(!map.empty() && map != m_data.map.id && regional.Load("Assets", map))
                data = &regional;
            if(const auto state = ReadSave(*data, text, error))
                m_saveNote = data->map.name + "　" + std::to_string(state->year) + "年目 " + std::to_string(state->month) + "月　全" + std::to_string(state->totalYears) + "年";
            else
                m_saveBroken = true;
            if(m_saveBroken)
                Tsukino::Core::Log::Warn("The saved match cannot be loaded: " + error);
        }

        // 背景の世界。遺産の周りだけ、ゆっくり色が戻ったり褪せたりする
        const auto   positions = m_world.Load(m_data);
        MaterialData ground;
        ground.roughness = 0.95f;
        ground.specular  = 0.1f;
        ground.albedoMap = m_data.map.Folder() + "/Map.png";
        CreateModel(m_scene, CreateModelAsset(m_scene, "world", m_world.Pages().front().map.BuildMesh(), ground), hlslpp::float3(0, 0, 0));
        MeshBuilder ocean;
        ocean.AddQuad(hlslpp::float3(-400, 0, -300), hlslpp::float3(-400, 0, 300), hlslpp::float3(400, 0, 300), hlslpp::float3(400, 0, -300));
        ground.albedoMap.clear();
        ground.baseColor = FromSrgb8(28, 66, 104);
        CreateModel(m_scene, CreateModelAsset(m_scene, "ocean", ocean.Build(), ground), hlslpp::float3(0, -0.06f, 0));
        for(u32 i = 0; i < m_data.heritages.Rows().size(); ++i) {
            const Landmarks::Landmark landmark = Landmarks::Build(m_data.heritages.Rows()[i].shape);
            MaterialData              stone;
            stone.baseColor = landmark.color;
            stone.roughness = 1.0f;
            stone.specular  = 0.05f;
            hlslpp::float3 position = positions[i];
            position.y              = m_world.Height(float(position.x), float(position.z));
            CreateModel(m_scene, CreateModelAsset(m_scene, "landmark_" + m_data.heritages.Rows()[i].id, landmark.mesh, stone), position);
            m_lights.push_back(m_scene.CreateEntity());
            registry.AddComponent<TransformComponent>(m_lights.back()).position = position;
            registry.AddComponent<SurfaceGradeVolumeComponent>(m_lights.back());
        }

        m_paper = Paper::Picture(m_scene, "TitlePaper", hlslpp::float2(386, 310), hlslpp::float2(660, 260), 2);
        Paper::Write(m_scene, "LOST HERITAGE", hlslpp::float2(0, -18), kPen, 2.0f, 3, m_paper, true, Paper::Align::Center, 580.0f);
        Paper::Write(m_scene, "忘れられた世界に、もう一度、色を。", hlslpp::float2(0, 58), kPencil, 0.72f, 3, m_paper, false, Paper::Align::Center);
        m_tape = Paper::Picture(m_scene, "Tape1", hlslpp::float2(110, 208), hlslpp::float2(150, 30), 4);
        Paper::Pose(m_scene, m_tape, hlslpp::float2(0, 0), -0.5f);
        const Entity credit = Paper::Write(m_scene, "地図：Natural Earth", hlslpp::float2(40, 694), kPaper, 0.4f, 2, entt::null);
        registry.GetComponent<FontComponent>(credit).outlineWidth = 1.0f;
        ShowMenu();
    }

    //----------------------------------------------------------------------------
    //! メニューを作り直します。
    //----------------------------------------------------------------------------
    void TitleScene::ShowMenu() {
        const auto select = [this](std::function<void()> change) {
            return [this, change = std::move(change)] {
                change();
                m_sound.Play(m_scene, Se::Select);
                ShowMenu();
            };
        };
        std::vector<Choice> choices;
        choices.push_back({"つづきから", m_saveBroken ? "前の旅の記録は、今の盤では読めません" : m_saveNote.empty() ? "旅の記録はありません" : m_saveNote, !m_saveNote.empty(), false, [this] { m_next = Next::Continue; }});
        choices.push_back({"旅先　" + m_mapName, "地図からえらぶ", true, false, [this] {
                               m_menu.Clear(m_scene);
                               m_journeyView.OpenMaps(m_scene, m_sound, m_journal, m_map);
                           }});
        choices.push_back({"旅をする人　" + std::to_string(m_humans) + "人",
                           m_humans == 0 ? "CPU の旅を眺める" : (m_humans == 4 ? "4人で交代して遊ぶ" : "残りは CPU（合わせて4人）"),
                           true,
                           false,
                           select([this] { m_humans = (m_humans + 1) % 5; })});
        choices.push_back({"旅の長さ　" + std::to_string(m_years) + "年", "目安　" + JourneyView::TimeText(m_years, m_humans), true, false, [this] {
                               m_menu.Clear(m_scene);
                               m_journeyView.OpenYears(m_scene, m_sound, m_years, m_humans);
                           }});
        choices.push_back({"記録帳", "訪れた遺産を読み返す", true, false, [this] {
                               m_menu.Clear(m_scene);
                               m_journalView.Open(m_scene, m_sound, m_journal);
                           }});
        choices.push_back({"音量　" + std::to_string(m_volume) + "%", "", true, false, select([this] {
                               m_volume = m_volume >= 100 ? 0 : std::min(100, m_volume + 10);
                               GetEngineContext(m_scene).audioManager->SetMasterVolume(static_cast<float>(m_volume) / 100.0f);
                               SaveFile::WriteVolume(m_volume);
                           })});
        choices.push_back({"終わる", "", true, false, [this] { GetEngineContext(m_scene).window->RequestClose(); }});
        m_menu.Show(m_scene, PanelLook::Tags, "旅のしたく", "", "", std::move(choices), {"新しい旅に出る", "", true, false, [this] {
                        if(m_saveNote.empty() && !m_saveBroken)
                            m_next = Next::NewMatch;
                        else
                            ShowConfirm();
                    }});
    }

    //----------------------------------------------------------------------------
    //! 前の旅の記録を消してよいか確かめます。
    //----------------------------------------------------------------------------
    void TitleScene::ShowConfirm() {
        std::vector<Choice> choices;
        choices.push_back({"新しい旅に出る", m_saveBroken ? "読めない記録は、写しを残しておきます" : "前の旅の記録は消えます", true, false, [this] { m_next = Next::NewMatch; }});
        m_menu.Show(m_scene, PanelLook::Tags, "前の旅の記録があります", m_saveBroken ? "今の盤では読めません" : m_saveNote, "", std::move(choices), {"やめる", "", true, false, [this] { ShowMenu(); }});
    }

    //----------------------------------------------------------------------------
    //! 毎フレームの更新をします。
    //----------------------------------------------------------------------------
    void TitleScene::OnUpdate(EngineAPI& api, float deltaTime) {
        m_time += deltaTime;
        auto& registry = m_scene.GetRegistry();
        if(m_journalView.IsOpen()) {
            m_journalView.Update(m_scene, deltaTime);
            if(!m_journalView.IsOpen())
                ShowMenu();
        } else if(m_journeyView.IsOpen()) {
            const bool chosen = m_journeyView.Update(m_scene, deltaTime);
            if(chosen && m_journeyView.IsChoosingYears()) {
                m_years = m_journeyView.Years();
            } else if(chosen && m_map != m_journeyView.Map()) {
                m_map = m_journeyView.Map();
                for(const Catalog::Map& map : Catalog::Get().maps) {
                    if(map.id == m_map)
                        m_mapName = map.name;
                }
                // 全世界は広いので、長めの旅から始める
                if(m_map == kAtlas || m_map == kEarth)
                    m_years = std::max(m_years, 10);
            }
            if(!m_journeyView.IsOpen())
                ShowMenu();
        } else if(m_next == Next::None) {
            m_menu.Update(m_scene);
        }
        m_menu.Animate(m_scene, deltaTime);
        if(m_paper != entt::null)
            Paper::Pose(m_scene, m_paper, hlslpp::float2(0, 0), -0.035f + std::sin(m_time * 0.7f) * 0.004f);
        m_sound.Update(m_scene, 0.15f, deltaTime);

        // 世界の上をゆっくり行き来する
        const hlslpp::float3 focus(std::sin(m_time * 0.03f - 0.9f) * 62.0f, 0.0f, 8.8f + std::sin(m_time * 0.05f) * 6.0f);
        auto&                eye  = registry.GetComponent<TransformComponent>(m_camera);
        auto&                lens = registry.GetComponent<CameraComponent>(m_camera);
        eye.position      = focus + hlslpp::float3(0, 17, -22);
        eye.dirty         = true;
        lens.lookAtTarget = focus;
        lens.dirty        = true;
        for(std::size_t i = 0; i < m_lights.size(); ++i) {
            const float p    = std::max(0.0f, std::sin(m_time * 0.25f + static_cast<float>(i) * 1.9f));
            auto&       volume = registry.GetComponent<SurfaceGradeVolumeComponent>(m_lights[i]);
            volume.radius   = p > 0.01f ? 4.0f + 8.0f * p : 0.0f;
            volume.softness = volume.radius * 0.7f;
            volume.strength = p;
        }

        if(m_next != Next::None && !m_turn.IsCovering()) {
            m_turn.Cover();
            m_sound.Play(m_scene, Se::Select);
        }
        if(m_turn.Update(m_scene, deltaTime)) {
            if(m_next == Next::NewMatch) {
                SaveFile::WritePreparation({m_map, m_mapName, m_humans, m_years});
                if(m_saveBroken)
                    SaveFile::KeepBrokenMatch();
            }
            MatchOptions options;
            options.humans   = m_humans;
            options.years    = m_years;
            options.seed     = static_cast<Tsukino::u64>(std::chrono::system_clock::now().time_since_epoch().count());
            options.map      = m_map;
            options.autosave = true;
            options.resume   = m_next == Next::Continue;
            m_next           = Next::None;
            api.ChangeScene(std::make_unique<BoardScene>(options));
        }
        m_scene.Update(deltaTime);
    }

}    // namespace LostHeritage
