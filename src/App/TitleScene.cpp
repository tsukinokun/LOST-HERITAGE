//----------------------------------------------------------------------------
//! @file   TitleScene.cpp
//! @brief  タイトルのシーンの実装
//----------------------------------------------------------------------------
#include "App/TitleScene.hpp"

#include "App/BoardScene.hpp"
#include "App/Catalog.hpp"
#include "App/Controls.hpp"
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
#include <ctime>
#include <memory>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::ECS::Entity;
    using Tsukino::GraphicsCommon::MaterialData;
    using Tsukino::GraphicsCommon::MeshBuilder;

    namespace {
        //----------------------------------------------------------------------------
        //! 旅の記録の見出しを返します。
        //! @param  [in] summary 記録の見出し
        //! @return 地図の名前と年月
        //----------------------------------------------------------------------------
        std::string SaveTitle(const std::optional<SaveSummary>& summary) {
            if(!summary)
                return "読めない記録";
            std::string name = summary->map;
            for(const Catalog::Map& map : Catalog::Get().maps) {
                if(map.id == summary->map)
                    name = map.name;
            }
            return name + "　" + std::to_string(summary->year) + "年目 " + std::to_string(summary->month) + "月";
        }

        //----------------------------------------------------------------------------
        //! 旅の記録の説明を返します。
        //! @param  [in] summary 記録の見出し
        //! @param  [in] time    最後に遊んだ時刻
        //! @return 年数・人の数・日時
        //----------------------------------------------------------------------------
        std::string SaveDetail(const std::optional<SaveSummary>& summary, std::chrono::system_clock::time_point time) {
            const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
            std::tm           local{};
            localtime_s(&local, &seconds);
            char date[32];
            std::strftime(date, sizeof(date), "%Y/%m/%d %H:%M", &local);
            if(!summary)
                return date;
            return "全" + std::to_string(summary->totalYears) + "年　" + (summary->humans == 0 ? "CPU だけ" : std::to_string(summary->humans) + "人") + "　" + date;
        }
    }    // namespace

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
        ReadSaves();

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
        choices.push_back({"つづきから", m_saves.empty() ? "旅の記録はありません" : "旅の記録　" + std::to_string(m_saves.size()) + "/" + std::to_string(SaveFile::kMatchSlots) + "こ", !m_saves.empty(), false, [this] {
                               m_sound.Play(m_scene, Se::Select);
                               ShowSaves(SaveUse::Continue, 0);
                           }});
        choices.push_back({"はじめての旅", "遊び方を学ぶ短い旅（記録は残りません）", true, false, [this] { m_next = Next::Tutorial; }});
        choices.push_back({"旅先　" + m_mapName, "地図からえらぶ", true, false, [this] {
                               m_menu.Clear(m_scene);
                               m_journeyView.OpenMaps(m_scene, m_sound, m_journal, m_map);
                           }});
        choices.push_back({"旅をする人　" + std::to_string(m_humans) + "人",
                           m_humans == 0 ? "CPU の旅を眺める" : (m_humans == 4 ? "4人で交代して遊ぶ" : "残りは CPU（合わせて4人）"),
                           true,
                           false,
                           select([this] { m_humans = (m_humans + 1) % 5; })});
        if(m_humans > 0) {
            const auto  names = SaveFile::ReadNames(m_humans);
            std::string list;
            for(const std::string& name : names) list += (list.empty() ? "" : "・") + name;
            choices.push_back({"名前", list, true, false, [this] {
                                   m_menu.Clear(m_scene);
                                   m_nameView.Open(m_scene, m_sound);
                               }});
        }
        choices.push_back({"旅の長さ　" + std::to_string(m_years) + "年", "目安　" + JourneyView::TimeText(m_years, m_humans), true, false, [this] {
                               m_menu.Clear(m_scene);
                               m_journeyView.OpenYears(m_scene, m_sound, m_years, m_humans);
                           }});
        choices.push_back({"記録帳", "訪れた遺産を読み返す", true, false, [this] {
                               m_menu.Clear(m_scene);
                               m_journalView.Open(m_scene, m_sound, m_journal);
                           }});
        choices.push_back({"設定", "操作の準備、音量", true, false, [this] {
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettings();
                           }});
        choices.push_back({"終わる", "", true, false, [this] { GetEngineContext(m_scene).window->RequestClose(); }});
        m_menu.Show(m_scene, PanelLook::Tags, "旅のしたく", "", "", std::move(choices), {"新しい旅に出る", "", true, false, [this] { StartNewMatch(); }});
    }

    //----------------------------------------------------------------------------
    //! 設定の画面を出します。
    //----------------------------------------------------------------------------
    void TitleScene::ShowSettings() {
        std::vector<Choice> choices;
        choices.push_back({"操作の準備", "だれが、どのコントローラーやキーで操作するか", true, false, [this] {
                               m_departure = Next::None;
                               m_menu.Clear(m_scene);
                               m_controlsView.Open(m_scene, m_sound, Controls::kPlayers, false);
                           }});
        choices.push_back({"音量　" + std::to_string(m_volume) + "%", "", true, false, [this] {
                               m_volume = m_volume >= 100 ? 0 : std::min(100, m_volume + 10);
                               GetEngineContext(m_scene).audioManager->SetMasterVolume(static_cast<float>(m_volume) / 100.0f);
                               SaveFile::WriteVolume(m_volume);
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettings();
                           }});
        m_menu.Show(m_scene, PanelLook::Tags, "設定", "", "", std::move(choices), {"もどる", "", true, false, [this] { ShowMenu(); }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 旅に出ます。
    //----------------------------------------------------------------------------
    void TitleScene::Depart(Next next, int humans) {
        if(humans < 2) {
            m_next = next;
            return;
        }
        m_departure = next;
        m_menu.Clear(m_scene);
        m_controlsView.Open(m_scene, m_sound, humans, true);
    }

    //----------------------------------------------------------------------------
    //! 旅の記録を読み直し、最後に遊んだ順に並べます。
    //----------------------------------------------------------------------------
    void TitleScene::ReadSaves() {
        m_saves.clear();
        for(int slot = 0; slot < SaveFile::kMatchSlots; ++slot) {
            if(const std::string text = SaveFile::ReadMatch(slot); !text.empty())
                m_saves.push_back({slot, ReadSaveSummary(text), SaveFile::MatchTime(slot)});
        }
        std::stable_sort(m_saves.begin(), m_saves.end(), [](const Save& a, const Save& b) { return a.time > b.time; });
    }

    //----------------------------------------------------------------------------
    //! 記録の一覧を出します。
    //----------------------------------------------------------------------------
    void TitleScene::ShowSaves(SaveUse use, std::size_t page) {
        constexpr std::size_t kPerPage = 5;
        if(m_saves.empty()) {
            ShowMenu();
            return;
        }
        const std::size_t pages = (m_saves.size() + kPerPage - 1) / kPerPage;
        page                    = std::min(page, pages - 1);
        std::vector<Choice> choices;
        for(std::size_t i = page * kPerPage; i < std::min(m_saves.size(), (page + 1) * kPerPage); ++i) {
            const Save& save = m_saves[i];
            choices.push_back({SaveTitle(save.summary), SaveDetail(save.summary, save.time), use != SaveUse::Continue || save.summary, false, [this, use, page, slot = save.slot] {
                                   if(use == SaveUse::Continue)
                                       Continue(page, slot);
                                   else
                                       ShowConfirm(use, page, slot);
                               }});
        }
        if(pages > 1)
            choices.push_back({"ほかの記録を見る（" + std::to_string(page + 1) + "/" + std::to_string(pages) + "）", "", true, false, [this, use, page, pages] {
                                   m_sound.Play(m_scene, Se::Select);
                                   ShowSaves(use, (page + 1) % pages);
                               }});
        if(use == SaveUse::Continue)
            choices.push_back({"記録を消す", "消す記録をえらぶ", true, false, [this, page] {
                                   m_sound.Play(m_scene, Se::Select);
                                   ShowSaves(SaveUse::Delete, page);
                               }});
        const std::string count = std::to_string(m_saves.size()) + "/" + std::to_string(SaveFile::kMatchSlots) + "こ";
        const char*       title = use == SaveUse::Continue ? "どの旅を続ける？" : use == SaveUse::Delete ? "どの記録を消す？" : "どの旅と入れ替える？";
        m_menu.Show(m_scene, PanelLook::Tags, title, use == SaveUse::Replace ? "旅の記録がいっぱいです" : "旅の記録　" + count, "", std::move(choices), {"もどる", "", true, false, [this, use, page] {
                        if(use == SaveUse::Delete)
                            ShowSaves(SaveUse::Continue, page);
                        else
                            ShowMenu();
                    }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 記録を消してよいか確かめます。
    //----------------------------------------------------------------------------
    void TitleScene::ShowConfirm(SaveUse use, std::size_t page, int slot) {
        const auto save = std::find_if(m_saves.begin(), m_saves.end(), [slot](const Save& s) { return s.slot == slot; });
        std::vector<Choice> choices;
        if(use == SaveUse::Replace)
            choices.push_back({"新しい旅に出る", save->summary ? "この旅の記録は消えます" : "読めない記録は、写しを残しておきます", true, false, [this, slot] {
                                   m_slot = slot;
                                   Depart(Next::NewMatch, m_humans);
                               }});
        else
            choices.push_back({"この記録を消す", "消すと、元に戻せません", true, false, [this, page, slot] {
                                   SaveFile::DeleteMatch(slot);
                                   m_sound.Play(m_scene, Se::Select);
                                   ReadSaves();
                                   ShowSaves(SaveUse::Continue, page);
                               }});
        m_menu.Show(m_scene, PanelLook::Tags, SaveTitle(save->summary), SaveDetail(save->summary, save->time), "", std::move(choices), {"やめる", "", true, false, [this, use, page] { ShowSaves(use, page); }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 記録の続きから始めます。
    //----------------------------------------------------------------------------
    void TitleScene::Continue(std::size_t page, int slot) {
        const auto  save = std::find_if(m_saves.begin(), m_saves.end(), [slot](const Save& s) { return s.slot == slot; });
        GameData    data;
        std::string error;
        if(!data.Load("Assets", save->summary->map))
            error = data.error;
        else if(ReadSave(data, SaveFile::ReadMatch(slot), error)) {
            m_slot = slot;
            Depart(Next::Continue, save->summary->humans);
            return;
        }
        Tsukino::Core::Log::Warn("The saved match cannot be loaded: " + error);
        save->summary.reset();
        std::vector<Choice> choices;
        choices.push_back({"この記録を消す", "", true, false, [this, page, slot] { ShowConfirm(SaveUse::Delete, page, slot); }});
        m_menu.Show(m_scene, PanelLook::Tags, "続けられません", "今の盤では読めない記録です", "", std::move(choices), {"もどる", "", true, false, [this, page] { ShowSaves(SaveUse::Continue, page); }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 新しい旅に出ます。
    //----------------------------------------------------------------------------
    void TitleScene::StartNewMatch() {
        for(int slot = 0; slot < SaveFile::kMatchSlots; ++slot) {
            if(std::none_of(m_saves.begin(), m_saves.end(), [slot](const Save& save) { return save.slot == slot; })) {
                m_slot = slot;
                Depart(Next::NewMatch, m_humans);
                return;
            }
        }
        ShowSaves(SaveUse::Replace, 0);
    }

    //----------------------------------------------------------------------------
    //! 毎フレームの更新をします。
    //----------------------------------------------------------------------------
    void TitleScene::OnUpdate(EngineAPI& api, float deltaTime) {
        m_time += deltaTime;
        auto& registry = m_scene.GetRegistry();
        // タイトルでは、だれの機器でも、最初の割り当てで動く
        Controls::Get().SetOwner(Controls::kDefault, true);
        Controls::Get().Refresh(*GetEngineContext(m_scene).inputSystem);
        if(m_controlsView.IsOpen()) {
            const bool decided = m_controlsView.Update(m_scene, deltaTime);
            if(!m_controlsView.IsOpen()) {
                if(m_departure == Next::None)
                    ShowSettings();
                else if(decided)
                    m_next = m_departure;
                else
                    ShowMenu();
            }
        } else if(m_nameView.IsOpen()) {
            m_nameView.Update(m_scene, deltaTime);
            if(!m_nameView.IsOpen())
                ShowMenu();
        } else if(m_journalView.IsOpen()) {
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
                if(std::any_of(m_saves.begin(), m_saves.end(), [this](const Save& save) { return save.slot == m_slot && !save.summary; }))
                    SaveFile::KeepBrokenMatch(m_slot);
            }
            MatchOptions options;
            options.humans   = m_humans;
            options.years    = m_years;
            options.seed     = static_cast<Tsukino::u64>(std::chrono::system_clock::now().time_since_epoch().count());
            options.map      = m_map;
            options.autosave = true;
            options.resume   = m_next == Next::Continue;
            options.slot     = m_slot;
            options.tutorial = m_next == Next::Tutorial;
            m_next           = Next::None;
            api.ChangeScene(std::make_unique<BoardScene>(options));
        }
        m_scene.Update(deltaTime);
    }

}    // namespace LostHeritage
