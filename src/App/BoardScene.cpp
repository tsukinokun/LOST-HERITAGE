//----------------------------------------------------------------------------
//! @file   BoardScene.cpp
//! @brief  盤面のシーンの実装
//----------------------------------------------------------------------------
#include "App/BoardScene.hpp"

#include "App/Landmarks.hpp"

#include <Tsukino/BuiltIn/ECS/Camera/CameraUtility.hpp>
#include <Tsukino/BuiltIn/ECS/Component/BloomComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/CameraComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/DirectionalLightComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/MaterialPropertyBlockComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/ModelComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointLightComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SkyAtmosphereComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/SurfaceGradeComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/TransformComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/UIRectComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Particle/BurstEmitter.hpp>
#include <Tsukino/BuiltIn/ECS/UI/UICanvas.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Log.hpp>
#include <Tsukino/Core/Math/Color.hpp>
#include <Tsukino/Core/Math/Easing.hpp>
#include <Tsukino/Core/Window.hpp>
#include <Tsukino/EngineIntegration/ECS/System/BloomSystem.hpp>
#include <Tsukino/EngineIntegration/ECS/System/BurstParticleSystem.hpp>
#include <Tsukino/EngineIntegration/ECS/System/SkyAtmosphereSystem.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>
#include <Tsukino/GraphicsCommon/Material/MaterialData.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>
#include <Tsukino/Renderer/Renderer.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::GraphicsCommon::MaterialData;
    using Tsukino::GraphicsCommon::MeshBuilder;
    using Tsukino::GraphicsCommon::ShadingModel;
    using Tsukino::Input::KeyCode;

    namespace {
        constexpr float kTileHeight    = 0.14f;     // マスの上面の高さ
        constexpr float kWorldBarWidth = 232.0f;    // 世界の修復度の棒の長さ

        // 建物はマスの奥に立てる（手前のコマと重ならない）
        const hlslpp::float3 kBuildingOffset(0.0f, 0.0f, 1.9f);

        //----------------------------------------------------------------------------
        //! 金額を読みやすい文字にします。
        //! @param  [in] value 金額（万）
        //! @return 文字（例 "1億2000万"）
        //----------------------------------------------------------------------------
        std::string Money(i64 value) {
            const std::string sign = value < 0 ? "-" : "";
            const i64         size = value < 0 ? -value : value;
            if(size < 10000)
                return sign + std::to_string(size) + "万";
            const std::string rest = size % 10000 == 0 ? "" : std::to_string(size % 10000) + "万";
            return sign + std::to_string(size / 10000) + "億" + rest;
        }

        //----------------------------------------------------------------------------
        //! プレイヤーの色を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 色（linear）
        //----------------------------------------------------------------------------
        hlslpp::float4 PlayerColor(u32 player) {
            switch(player % 4) {
                case 0: return FromSrgb8(196, 84, 70);
                case 1: return FromSrgb8(70, 122, 176);
                case 2: return FromSrgb8(92, 148, 96);
                default: return FromSrgb8(150, 104, 168);
            }
        }

        const hlslpp::float4 kGold  = FromSrgb8(226, 182, 92);      // 金は「灯と修復」だけに使う
        const hlslpp::float4 kInk   = FromSrgb8(24, 24, 28, 0.82f);
        const hlslpp::float4 kPaper = FromSrgb8(226, 220, 206);
        const hlslpp::float4 kDim   = FromSrgb8(130, 126, 118);
    }    // namespace

    //----------------------------------------------------------------------------
    //! シーンを作ります。
    //----------------------------------------------------------------------------
    void BoardScene::OnInitialize(EngineAPI&) {
        AddDefaultSystems(m_scene);
        AddDefaultUISystems(m_scene);
        m_scene.AddSystem(std::make_shared<BurstParticleSystem>(), 0);
        m_scene.AddSystem(std::make_shared<SkyAtmosphereSystem>(), 5);
        m_scene.AddSystem(std::make_shared<BloomSystem>(), 5);
        AddUICamera(m_scene, hlslpp::float2(1280, 720));
        m_camera = AddCamera(m_scene, hlslpp::float3(0, 30, -30), hlslpp::float3(0, 0, 0));
        GetEngineContext(m_scene).renderer->SetClearColor(0.10f, 0.095f, 0.085f, 1.0f);

        const Entity light = AddDirectionalLight(m_scene, hlslpp::float3(0.5f, -1.0f, 0.4f), 6.0f);
        auto&        sun   = m_scene.GetRegistry().GetComponent<DirectionalLightComponent>(light);
        sun.color             = hlslpp::float3(1.0f, 0.93f, 0.82f);
        sun.shadow.distance   = 260.0f;
        sun.shadow.splitStart = 25.0f;
        m_scene.GetRegistry().AddComponent<SkyAtmosphereComponent>(light);

        // 忘れられた世界は、色の抜けたセピアにする。修復した所だけ元の色が戻る
        auto& grade      = m_scene.GetRegistry().AddComponent<SurfaceGradeComponent>(light);
        grade.saturation = 0.06f;
        grade.tint       = hlslpp::float3(0.80f, 0.72f, 0.60f);

        auto& bloom     = m_scene.GetRegistry().AddComponent<BloomComponent>(m_camera);
        bloom.threshold = 2.2f;
        bloom.intensity = 0.35f;

        if(!m_data.Load("Assets/Data")) {
            CreateUIText(m_scene, "データを読み込めませんでした\n" + m_data.error, hlslpp::float2(40, 40), kPaper);
            return;
        }

        std::vector<PlayerSetup> players;
        for(int i = 0; i < 4; ++i) {
            const bool cpu = i >= m_options.humans;
            players.push_back({cpu ? "CPU " + std::to_string(i + 1) : "プレイヤー " + std::to_string(i + 1), cpu});
        }
        m_match       = std::make_unique<Match>(m_data, players, m_options.years, m_options.seed);
        m_shownTorch  = m_match->State().torchNode;

        CreateBoard();
        CreateHud();
        Play(m_match->OpeningEvents());
    }

    //----------------------------------------------------------------------------
    //! 地図・マス・コマを置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateBoard() {
        const Board& board = m_data.board;
        m_world.Load("Assets/World/Height.raw");
        m_glow          = LoadAsset(m_scene, "Assets/World/Glow.png");
        m_nodePositions = m_world.LayOut(board);

        MaterialData ground;
        ground.roughness = 0.95f;
        ground.specular  = 0.1f;
        ground.albedoMap = "Assets/World/WorldMap.png";
        CreateModel(m_scene, CreateModelAsset(m_scene, "world", m_world.BuildMesh(), ground), hlslpp::float3(0, 0, 0));
        // 地図の外まで続く海
        MeshBuilder ocean;
        ocean.AddQuad(hlslpp::float3(-400, 0, -300), hlslpp::float3(-400, 0, 300), hlslpp::float3(400, 0, 300), hlslpp::float3(400, 0, -300));
        ground.albedoMap.clear();
        ground.baseColor = FromSrgb8(28, 66, 104);
        CreateModel(m_scene, CreateModelAsset(m_scene, "ocean", ocean.Build(), ground), hlslpp::float3(0, -0.06f, 0));

        // マスとコマは、色の抜けた世界でも見分けられるようにトゥーンで描く
        MaterialData toon;
        toon.shadingModel    = ShadingModel::Toon;
        toon.toonShadeColor  = hlslpp::float3(0.55f, 0.55f, 0.6f);
        const auto smallTile = CreateModelAsset(m_scene, "tile", Landmarks::BuildTile(0.55f), toon);
        const auto largeTile = CreateModelAsset(m_scene, "heritage_tile", Landmarks::BuildTile(0.95f), toon);
        const auto pawn      = CreateModelAsset(m_scene, "pawn", Landmarks::BuildPawn(), toon);
        for(u32 i = 0; i < board.NodeCount(); ++i)
            m_nodes.push_back(CreateModel(m_scene, board.Node(i).heritage >= 0 ? largeTile : smallTile, m_nodePositions[i]));
        CreateRoutes();
        CreateLandmarks();

        for(u32 i = 0; i < m_match->State().players.size(); ++i) {
            const u32 node = m_match->State().players[i].node;
            m_shownNodes.push_back(node);
            m_pawns.push_back(CreateModel(m_scene, pawn, m_nodePositions[node]));
            // 旅人の周りにも、わずかに色が戻る
            auto& volume    = m_scene.GetRegistry().AddComponent<SurfaceGradeVolumeComponent>(m_pawns.back());
            volume.radius   = 4.0f;
            volume.softness = 3.5f;
            volume.strength = 0.3f;
            SetColor(m_pawns.back(), PlayerColor(i) * hlslpp::float4(0.6f, 0.6f, 0.6f, 1.0f));
        }
        m_focus = m_nodePositions[m_shownNodes.front()];
    }

    //----------------------------------------------------------------------------
    //! 航路の線を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateRoutes() {
        for(const RouteKind kind : {RouteKind::Land, RouteKind::Sea, RouteKind::Air}) {
            MeshBuilder builder;
            const auto  line = [&](float ax, float az, float bx, float bz) {
                const float                 length = std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
                const int                   count  = std::max(4, static_cast<int>(length / 0.22f));
                std::vector<hlslpp::float3> points;
                for(int i = 0; i <= count; ++i) {
                    const float t    = static_cast<float>(i) / static_cast<float>(count);
                    const float x    = ax + (bx - ax) * t;
                    const float z    = az + (bz - az) * t;
                    const float lift = kind == RouteKind::Air ? std::sin(t * 3.14159f) * 0.7f : 0.0f;
                    // 幅のぶんだけ周りも見て、斜面に埋まらないようにする
                    const float y = std::max({m_world.Height(x, z),
                                              m_world.Height(x + 0.15f, z),
                                              m_world.Height(x - 0.15f, z),
                                              m_world.Height(x, z + 0.15f),
                                              m_world.Height(x, z - 0.15f)});
                    points.push_back(hlslpp::float3(x, y + 0.06f + lift, z));
                }
                if(kind == RouteKind::Land) {
                    builder.AddRibbon(points, 0.22f);
                    return;
                }
                // 海と空の航路は点線
                for(size_t i = 0; i + 2 < points.size(); i += 4) builder.AddRibbon({points[i], points[i + 1], points[i + 2]}, 0.16f);
            };

            const auto& graph = m_data.board.GetGraph();
            for(u32 i = 0; i < graph.EdgeCount(); ++i) {
                const BoardEdge& edge = graph.Edge(i);
                if(edge.kind != kind)
                    continue;
                const float ax = float(m_nodePositions[edge.a].x), az = float(m_nodePositions[edge.a].z);
                const float bx = float(m_nodePositions[edge.b].x), bz = float(m_nodePositions[edge.b].z);
                const float dx = WorldMap::WrappedDelta(ax, bx);
                if(std::abs(dx - (bx - ax)) < 1.0f) {
                    line(ax, az, bx, bz);
                    continue;
                }
                // 端をまたぐ線は、a から端までと、反対の端から b までの2本に分ける
                const float side = dx > 0.0f ? WorldMap::kHalfWidth : -WorldMap::kHalfWidth;
                const float z    = az + (bz - az) * (side - ax) / dx;
                line(ax, az, side, z);
                line(-side, z, bx, bz);
            }

            const auto mesh = builder.Build();
            if(mesh.vertexCount == 0)
                continue;
            MaterialData material;
            material.shadingModel = ShadingModel::Unlit;
            material.baseColor    = kind == RouteKind::Land  ? FromSrgb8(206, 188, 152)
                                    : kind == RouteKind::Sea ? FromSrgb8(178, 198, 208)
                                                             : FromSrgb8(236, 232, 224);
            CreateModel(m_scene, CreateModelAsset(m_scene, "route" + std::to_string(static_cast<int>(kind)), mesh, material), hlslpp::float3(0, 0, 0));
        }
    }

    //----------------------------------------------------------------------------
    //! 遺産の建物・木立・明かりを置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateLandmarks() {
        auto&        registry = m_scene.GetRegistry();
        MaterialData leaf;
        leaf.baseColor   = FromSrgb8(64, 118, 58);
        leaf.roughness   = 0.95f;
        const auto grove = CreateModelAsset(m_scene, "grove", Landmarks::BuildGrove(), leaf);

        for(u32 i = 0; i < m_data.heritages.Rows().size(); ++i) {
            const HeritageData&       heritage = m_data.heritages.Rows()[i];
            const Landmarks::Landmark landmark = Landmarks::Build(heritage.id);
            MaterialData              stone;
            stone.baseColor = landmark.color;
            stone.roughness = 1.0f;
            stone.specular  = 0.05f;

            hlslpp::float3 position = m_nodePositions[i] + kBuildingOffset;
            position.y              = m_world.Height(float(position.x), float(position.z)) - 0.02f;
            LandmarkView view;
            view.building = CreateModel(m_scene, CreateModelAsset(m_scene, "landmark_" + heritage.id, landmark.mesh, stone), position);
            view.grove    = CreateModel(m_scene, grove, position);
            view.light    = m_scene.CreateEntity();
            registry.GetComponent<ModelComponent>(view.building).doubleSided = true;

            registry.AddComponent<TransformComponent>(view.light).position = position + hlslpp::float3(0, 1.6f, -1.0f);
            auto& light     = registry.AddComponent<PointLightComponent>(view.light);
            light.color     = hlslpp::float3(1.0f, 0.72f, 0.34f);
            light.range     = 7.0f;
            light.intensity = 0.0f;
            registry.AddComponent<SurfaceGradeVolumeComponent>(view.light);
            view.target = view.shown = static_cast<float>(m_match->RestorationPercent(i)) / 100.0f;
            m_landmarks.push_back(view);
        }

        MaterialData glow;
        glow.shadingModel = ShadingModel::Unlit;
        m_beam            = CreateModel(m_scene, CreateModelAsset(m_scene, "beam", Landmarks::BuildBeam(), glow), m_nodePositions[m_shownTorch]);
        registry.GetComponent<ModelComponent>(m_beam).opacity = 0.35f;
        SetColor(m_beam, kGold, 1.0f);
        auto& light     = registry.AddComponent<PointLightComponent>(m_beam);
        light.color     = hlslpp::float3(1.0f, 0.75f, 0.38f);
        light.range     = 9.0f;
        light.intensity = 10.0f;
        AnimateRestoration(0.0f);
    }

    //----------------------------------------------------------------------------
    //! 画面の UI を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateHud() {
        const Entity status = m_statusPanel = CreateUIPanel(m_scene, hlslpp::float2(16, 16), hlslpp::float2(420, 190), kInk, entt::null, 0);
        m_calendarText      = CreateUIText(m_scene, "", hlslpp::float2(16, 10), kPaper, status, 2, hlslpp::float2(0, 0), 0.7f);
        for(u32 i = 0; i < m_match->State().players.size(); ++i) {
            const float y = 48.0f + 34.0f * static_cast<float>(i);
            CreateUIPanel(m_scene, hlslpp::float2(16, y + 2), hlslpp::float2(6, 22), PlayerColor(i), status, 1);
            m_playerTexts.push_back(CreateUIText(m_scene, "", hlslpp::float2(32, y), kPaper, status, 2, hlslpp::float2(0, 0), 0.5f));
        }

        const Entity bottom = CreateUIPanel(m_scene, hlslpp::float2(16, 620), hlslpp::float2(1248, 84), kInk, entt::null, 0);
        m_messageText       = CreateUIText(m_scene, "", hlslpp::float2(20, 10), kPaper, bottom, 2, hlslpp::float2(0, 0), 0.75f);
        m_guideText         = CreateUIText(m_scene, "", hlslpp::float2(20, 50), kDim, bottom, 2, hlslpp::float2(0, 0), 0.5f);

        const Entity world = CreateUIPanel(m_scene, hlslpp::float2(1000, 16), hlslpp::float2(264, 60), kInk, entt::null, 0);
        m_worldText        = CreateUIText(m_scene, "", hlslpp::float2(16, 8), kPaper, world, 2, hlslpp::float2(0, 0), 0.5f);
        CreateUIPanel(m_scene, hlslpp::float2(16, 42), hlslpp::float2(kWorldBarWidth, 5), FromSrgb8(70, 68, 64), world, 1);
        m_worldBar = CreateUIPanel(m_scene, hlslpp::float2(16, 42), hlslpp::float2(0, 5), kGold, world, 2);
        for(const auto& [panel, width] : {std::pair{status, 420.0f}, std::pair{bottom, 1248.0f}, std::pair{world, 264.0f}})
            CreateUIPanel(m_scene, hlslpp::float2(0, 0), hlslpp::float2(width, 1), kGold, panel, 1);

        m_diceText           = CreateUIText(m_scene, "", hlslpp::float2(640, 90), kPaper, entt::null, 5, hlslpp::float2(0, 0), 2.6f);
        auto& dice           = m_scene.GetRegistry().GetComponent<FontComponent>(m_diceText);
        dice.horizontalAlign = HorizontalAlign::Center;
        dice.outlineWidth    = 2.0f;

        for(const HeritageData& heritage : m_data.heritages.Rows()) {
            const Entity label = CreateUIText(m_scene, heritage.name, hlslpp::float2(-1000, -1000), kPaper, entt::null, -1, hlslpp::float2(0, 0), 0.45f);
            auto&        font  = m_scene.GetRegistry().GetComponent<FontComponent>(label);
            font.horizontalAlign = HorizontalAlign::Center;
            font.outlineWidth    = 1.0f;
            m_labels.push_back(label);
        }
    }

    //----------------------------------------------------------------------------
    //! 毎フレームの更新をします。
    //----------------------------------------------------------------------------
    void BoardScene::OnUpdate(EngineAPI&, float deltaTime) {
        m_time += deltaTime;
        if(m_match) {
            m_sequencer.Update(deltaTime);
            // 演出が終わってから、次の操作を受け付ける
            if(!m_sequencer.IsBusy()) {
                if(m_viewDirty)
                    RefreshView();
                if(m_match->State().phase != Phase::MatchEnd) {
                    if(m_match->Current().isCpu)
                        Submit(m_cpu.Decide(*m_match));
                    else
                        HandleInput();
                }
            }
            Animate(deltaTime);
        }
        m_scene.Update(deltaTime);
    }

    //----------------------------------------------------------------------------
    //! 操作を試合に渡し、起きたことの演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::Submit(const Command& command) {
        const CommandResult result = m_match->Submit(command);
        if(!result.accepted) {
            Tsukino::Core::Log::Info("Command rejected: " + result.reason);
            return;
        }
        Play(result.events);
        m_viewDirty = true;
    }

    //----------------------------------------------------------------------------
    //! 起きたことの演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::Play(const std::vector<GameEvent>& events) {
        float      delay = 0.0f;
        const auto say   = [&](const std::string& text, float wait) {
            m_sequencer.Schedule(delay, [this, text] { SetText(m_messageText, text); });
            delay += wait;
        };
        const auto& players = m_match->State().players;
        for(const GameEvent& event : events) {
            const std::string name = players[event.player].name;
            switch(event.type) {
                case EventType::TurnStarted:
                    m_sequencer.Schedule(delay, [this, event] { m_shownPlayer = event.player; });
                    say(name + " の番です", 0.5f);
                    break;
                case EventType::DiceRolled:
                    m_sequencer.Schedule(delay, [this, event] {
                        m_diceTime  = 0.5f;
                        m_diceValue = event.amount;
                    });
                    say(name + " はサイコロを振った", 0.6f);
                    say(name + " は " + std::to_string(event.amount) + " を出した", 0.5f);
                    break;
                case EventType::Stepped:
                    m_sequencer.Schedule(delay, [this, event] { m_shownNodes[event.player] = event.node; });
                    delay += 0.18f;
                    break;
                case EventType::CashChanged:
                    say(event.amount >= 0 ? "支援が届いた　+" + Money(event.amount) : "嵐で資材を失った　" + Money(event.amount), 1.0f);
                    break;
                case EventType::TorchReached:
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_nodePositions[event.node], 60); });
                    say(name + " が灯にたどり着いた！　援助金 +" + Money(event.amount), 1.8f);
                    break;
                case EventType::TorchMoved:
                    m_sequencer.Schedule(delay, [this, event] {
                        const u32 previous = m_shownTorch;
                        m_shownTorch       = event.node;
                        m_lookNode         = static_cast<i32>(event.node);
                        UpdateNodeColor(previous);
                    });
                    say("次の灯は " + NodeName(event.node) + " にともった", 2.2f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ProjectBought:
                    m_sequencer.Schedule(delay, [this, event] {
                        const u32 heritage           = static_cast<u32>(m_data.board.Node(event.node).heritage);
                        m_landmarks[heritage].target = static_cast<float>(m_match->RestorationPercent(heritage)) / 100.0f;
                        Sparkle(m_nodePositions[event.node] + kBuildingOffset, 28);
                    });
                    say(name + " は「" + m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].projects[event.index].name + "」を修復した", 1.0f);
                    break;
                case EventType::SoleRestored:
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_nodePositions[event.node] + kBuildingOffset, 90); });
                    say("単独復興！　" + m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].restoredText, 2.2f);
                    break;
                case EventType::MonthStarted:
                    break;
                case EventType::YearSettled:
                    say("年末決算　" + name + "　収益 +" + Money(event.amount), 1.0f);
                    break;
                case EventType::MatchEnded: {
                    u32 best = 0;
                    for(u32 i = 0; i < players.size(); ++i) {
                        if(m_match->TotalAssets(i) > m_match->TotalAssets(best))
                            best = i;
                        Tsukino::Core::Log::Info("Result: player " + std::to_string(i + 1) + " total " + std::to_string(m_match->TotalAssets(i)));
                    }
                    say("復興の旅は終わった。世界をもっとも照らしたのは " + players[best].name, 1.0f);
                    break;
                }
            }
        }
        // 最後の演出を見せ終えるまで、次の操作を待たせる
        m_sequencer.Schedule(delay, [] {});
    }

    //----------------------------------------------------------------------------
    //! 人の操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleInput() {
        auto&       registry = m_scene.GetRegistry();
        const auto& input    = *GetEngineContext(m_scene).inputSystem;
        const bool  decide   = input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter);

        switch(m_match->State().phase) {
            case Phase::AwaitAction:
                if(decide)
                    Submit(RollDice{});
                break;
            case Phase::AwaitMove:
                if(input.IsKeyPressed(KeyCode::Backspace)) {
                    Submit(StepBack{});
                } else if(decide && m_match->State().StepsLeft() == 0) {
                    Submit(ConfirmMove{});
                } else {
                    i32 node = NeighborFromArrowKeys();
                    if(node < 0 && input.IsKeyPressed(KeyCode::LButton))
                        node = PickNeighbor();
                    if(node >= 0)
                        Submit(StepTo{static_cast<u32>(node)});
                }
                break;
            case Phase::AwaitInvest: {
                const auto clicked = [&](Entity button) {
                    return registry.IsValid(button) && registry.HasComponent<PointerTargetComponent>(button)
                           && registry.GetComponent<PointerTargetComponent>(button).clicked;
                };
                for(u32 i = 0; i < m_investButtons.size(); ++i) {
                    const KeyCode key = static_cast<KeyCode>(static_cast<u32>(KeyCode::D1) + i);
                    if(clicked(m_investButtons[i]) || input.IsKeyPressed(key)) {
                        Submit(BuyProject{i});
                        return;
                    }
                }
                if(decide || clicked(m_investEnd))
                    Submit(EndInvest{});
                break;
            }
            default:
                break;
        }
    }

    //----------------------------------------------------------------------------
    //! マウスの下にある、隣のマスを探します。
    //----------------------------------------------------------------------------
    i32 BoardScene::PickNeighbor() {
        EngineContext& context = GetEngineContext(m_scene);
        i32            mouseX = 0, mouseY = 0;
        context.inputSystem->GetMousePosition(&mouseX, &mouseY);
        const hlslpp::float2 mouse(static_cast<float>(mouseX), static_cast<float>(mouseY));
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));

        const auto ray      = CameraUtility::ScreenPointToRay(m_scene.GetRegistry().GetComponent<CameraComponent>(m_camera), mouse, screen);
        float      distance = 0.0f;
        if(!CameraUtility::IntersectPlane(ray, hlslpp::float3(0, 0.4f, 0), hlslpp::float3(0, 1, 0), distance))
            return -1;
        const hlslpp::float3 point = ray.GetPoint(distance);

        // マスは小さいので、少し外れたクリックも近いマスとして受け取る
        float nearest = 2.0f;
        i32   picked  = -1;
        for(const auto& link : m_data.board.GetGraph().Links(m_match->Current().node)) {
            const float length = hlslpp::length(point - m_nodePositions[link.to]);
            if(length < nearest) {
                nearest = length;
                picked  = static_cast<i32>(link.to);
            }
        }
        return picked;
    }

    //----------------------------------------------------------------------------
    //! 矢印キーの向きにある、隣のマスを探します。
    //----------------------------------------------------------------------------
    i32 BoardScene::NeighborFromArrowKeys() {
        const auto& input = *GetEngineContext(m_scene).inputSystem;
        const float x     = (input.IsKeyPressed(KeyCode::Right) ? 1.0f : 0.0f) - (input.IsKeyPressed(KeyCode::Left) ? 1.0f : 0.0f);
        const float z     = (input.IsKeyPressed(KeyCode::Up) ? 1.0f : 0.0f) - (input.IsKeyPressed(KeyCode::Down) ? 1.0f : 0.0f);
        if(x == 0.0f && z == 0.0f)
            return -1;

        const u32 current = m_match->Current().node;
        float     best    = 0.0f;
        i32       picked  = -1;
        for(const auto& link : m_data.board.GetGraph().Links(current)) {
            const float dx    = WorldMap::WrappedDelta(float(m_nodePositions[current].x), float(m_nodePositions[link.to].x));
            const float dz    = float(m_nodePositions[link.to].z) - float(m_nodePositions[current].z);
            const float score = (dx * x + dz * z) / std::sqrt(dx * dx + dz * dz + 0.0001f);
            if(score > best) {
                best   = score;
                picked = static_cast<i32>(link.to);
            }
        }
        return picked;
    }

    //----------------------------------------------------------------------------
    //! 表示を試合の状態に合わせます。
    //----------------------------------------------------------------------------
    void BoardScene::RefreshView() {
        m_viewDirty             = false;
        const MatchState& state = m_match->State();

        SetText(m_calendarText, std::to_string(state.year) + "年目 " + std::to_string(state.month) + "月　全" + std::to_string(state.totalYears) + "年");
        for(u32 i = 0; i < m_playerTexts.size(); ++i) {
            SetText(m_playerTexts[i],
                    std::string(i == state.currentPlayer ? "▶ " : "　 ") + state.players[i].name + "　" + Money(state.players[i].cash) + "　総資産 "
                        + Money(m_match->TotalAssets(i)));
        }
        for(u32 i = 0; i < m_nodes.size(); ++i) UpdateNodeColor(i);
        for(u32 i = 0; i < m_landmarks.size(); ++i) m_landmarks[i].target = static_cast<float>(m_match->RestorationPercent(i)) / 100.0f;
        SetText(m_worldText, "世界の修復　" + std::to_string(WorldRestoration()) + "%");
        // 進んでいる間は、残りの歩数を大きく見せる
        SetText(m_diceText, state.phase == Phase::AwaitMove && state.StepsLeft() > 0 ? std::to_string(state.StepsLeft()) : "");

        std::string guide;
        if(state.phase != Phase::MatchEnd && m_match->Current().isCpu) {
            guide = "CPU が考えています";
        } else if(state.phase == Phase::AwaitAction) {
            guide = "Space：サイコロを振る　Tab：世界を見渡す　｜　灯（" + NodeName(state.torchNode) + "）まで "
                    + std::to_string(m_data.board.Distance(m_match->Current().node, state.torchNode)) + " マス";
        } else if(state.phase == Phase::AwaitMove) {
            guide = state.StepsLeft() > 0 ? "あと " + std::to_string(state.StepsLeft()) + " 歩　明るいマスをクリック／矢印：進む　Backspace：戻る"
                                          : "Enter：ここに止まる　Backspace：戻る";
        } else if(state.phase == Phase::AwaitInvest) {
            guide = "数字キー／クリック：修復に投資する　Enter：終わる";
        }
        SetText(m_guideText, guide);
        RebuildInvestPanel();
    }

    //----------------------------------------------------------------------------
    //! 投資の画面を作り直します。
    //----------------------------------------------------------------------------
    void BoardScene::RebuildInvestPanel() {
        for(const Entity entity : m_investPanel) m_scene.DestroyEntity(entity);
        m_investPanel.clear();
        m_investButtons.clear();
        if(m_match->State().phase != Phase::AwaitInvest || m_match->Current().isCpu)
            return;

        const u32           index    = static_cast<u32>(m_match->CurrentHeritage());
        const HeritageData& heritage = m_data.heritages.Rows()[index];
        const float         height   = 180.0f + 64.0f * static_cast<float>(heritage.projects.size());
        const Entity        panel    = CreateUIPanel(m_scene, hlslpp::float2(800, 88), hlslpp::float2(464, height), kInk, entt::null, 10);
        m_investPanel.push_back(panel);
        const auto text = [&](const std::string& value, float x, float y, const hlslpp::float4& color, float scale) {
            m_investPanel.push_back(CreateUIText(m_scene, value, hlslpp::float2(x, y), color, panel, 12, hlslpp::float2(0, 0), scale));
        };

        const i32 percent = m_match->RestorationPercent(index);
        text(heritage.name, 24, 16, kPaper, 0.8f);
        text("修復度 " + std::to_string(percent) + "%", 24, 52, kGold, 0.55f);
        text(percent == 100 ? heritage.restoredText : heritage.ruinText, 24, 82, kDim, 0.5f);
        for(u32 i = 0; i < heritage.projects.size(); ++i) {
            const ProjectData& project = heritage.projects[i];
            const i32          owner   = m_match->State().owners[index][i];
            const bool         canBuy  = m_match->CanBuy(index, i);
            const float        y       = 116.0f + 64.0f * static_cast<float>(i);
            m_investButtons.push_back(CreateUIPanel(m_scene,
                                                    hlslpp::float2(16, y),
                                                    hlslpp::float2(432, 56),
                                                    canBuy ? FromSrgb8(64, 62, 58, 0.95f) : FromSrgb8(38, 38, 40, 0.95f),
                                                    panel,
                                                    11,
                                                    canBuy));
            m_investPanel.push_back(m_investButtons.back());
            text(std::to_string(i + 1) + ". " + project.name, 28, y + 5, canBuy ? kPaper : kDim, 0.55f);
            const std::string detail = owner >= 0 ? m_match->State().players[owner].name + " が修復済み"
                                                  : Money(project.cost) + "　年 " + std::to_string(project.yieldPercent) + "%";
            text(detail, 44, y + 31, owner >= 0 ? kGold : kDim, 0.45f);
        }
        m_investEnd = CreateUIPanel(m_scene, hlslpp::float2(16, height - 52), hlslpp::float2(432, 40), FromSrgb8(64, 62, 58, 0.95f), panel, 11, true);
        m_investPanel.push_back(m_investEnd);
        text("旅を続ける", 178, height - 46, kPaper, 0.55f);
    }

    //----------------------------------------------------------------------------
    //! コマ・カメラ・遺産の名前を動かします。
    //----------------------------------------------------------------------------
    void BoardScene::Animate(float deltaTime) {
        using Tsukino::Core::Math::Easing::Damp;
        auto& registry = m_scene.GetRegistry();

        for(u32 i = 0; i < m_pawns.size(); ++i) {
            // 同じマスのコマが重ならないように、人ごとに置く位置をずらす
            const auto     sharing = std::count(m_shownNodes.begin(), m_shownNodes.end(), m_shownNodes[i]);
            const float    spread  = sharing > 1 ? 0.42f : 0.0f;
            hlslpp::float3 target  = m_nodePositions[m_shownNodes[i]] + hlslpp::float3((i & 1) ? spread : -spread, kTileHeight, (i & 2) ? spread : -spread);

            // 動いている間は跳ねる。手番のコマは、止まっている間も小さく弾む
            auto&       transform = registry.GetComponent<TransformComponent>(m_pawns[i]);
            const float dx        = float(target.x) - float(transform.position.x);
            const float dz        = float(target.z) - float(transform.position.z);
            float       lift      = std::min(1.0f, std::sqrt(dx * dx + dz * dz) * 0.7f);
            if(i == m_shownPlayer)
                lift += std::abs(std::sin(m_time * 4.0f)) * 0.15f;
            target += hlslpp::float3(0.0f, lift, 0.0f);
            // 地図の端をまたぐときは、世界を横切らせずに反対の端へ移す
            transform.position = std::abs(dx) > WorldMap::kHalfWidth
                                     ? target
                                     : hlslpp::float3(Damp(float(transform.position.x), float(target.x), 11.0f, deltaTime),
                                                      Damp(float(transform.position.y), float(target.y), 18.0f, deltaTime),
                                                      Damp(float(transform.position.z), float(target.z), 11.0f, deltaTime));
            transform.dirty    = true;
        }

        // サイコロ。止まるまで目を変え続ける
        if(m_diceTime >= 0.0f) {
            m_diceTime -= deltaTime;
            SetText(m_diceText, std::to_string(m_diceTime < 0.0f ? m_diceValue : static_cast<i64>(m_time * 18.0f) % 6 + 1));
        }

        // 灯は明滅させる
        const float flicker = std::sin(m_time * 3.0f);
        SetColor(m_nodes[m_shownTorch], kGold, 1.6f + flicker * 0.6f);
        auto& beam    = registry.GetComponent<TransformComponent>(m_beam);
        beam.position = m_nodePositions[m_shownTorch];
        beam.scale    = hlslpp::float3(1.0f + flicker * 0.08f, 1.0f, 1.0f + flicker * 0.08f);
        beam.dirty    = true;

        AnimateRestoration(deltaTime);
        AnimateCamera(deltaTime);
        PlaceLabels();
    }

    //----------------------------------------------------------------------------
    //! 遺産の見た目を、修復度に近づけます。
    //----------------------------------------------------------------------------
    void BoardScene::AnimateRestoration(float deltaTime) {
        using Tsukino::Core::Math::Easing::Damp;
        auto& registry = m_scene.GetRegistry();
        float sum      = 0.0f;
        for(LandmarkView& view : m_landmarks) {
            view.shown = Damp(view.shown, view.target, 1.6f, deltaTime);
            const float p = view.shown;
            sum += p;

            // 崩れた建物が立ち上がりながら、色 → 緑 → 明かり の順に戻る
            auto& building = registry.GetComponent<TransformComponent>(view.building);
            building.scale = hlslpp::float3(1.0f, 0.4f + 0.6f * p, 1.0f);
            building.dirty = true;

            auto& volume    = registry.GetComponent<SurfaceGradeVolumeComponent>(view.light);
            volume.radius   = p > 0.001f ? 4.0f + 12.0f * std::sqrt(p) : 0.0f;
            volume.softness = volume.radius * 0.6f;
            volume.strength = std::min(1.0f, p * 40.0f) * std::min(1.0f, 0.5f + p * 2.0f);    // 最初の1件でも、はっきり変わる

            const float green = std::clamp((p - 0.25f) / 0.5f, 0.0f, 1.0f);
            auto&       grove = registry.GetComponent<TransformComponent>(view.grove);
            grove.scale       = hlslpp::float3(1.0f, std::max(green, 0.01f), 1.0f);
            grove.dirty       = true;
            registry.GetComponent<ModelComponent>(view.grove).visible = green > 0.02f;

            registry.GetComponent<PointLightComponent>(view.light).intensity = std::clamp((p - 0.6f) / 0.4f, 0.0f, 1.0f) * 8.0f;
        }
        if(registry.IsValid(m_worldBar) && registry.HasComponent<UIRectComponent>(m_worldBar))
            registry.GetComponent<UIRectComponent>(m_worldBar).size = hlslpp::float2(kWorldBarWidth * sum / static_cast<float>(m_landmarks.size()), 5.0f);
    }

    //----------------------------------------------------------------------------
    //! カメラを動かします。
    //----------------------------------------------------------------------------
    void BoardScene::AnimateCamera(float deltaTime) {
        using Tsukino::Core::Math::Easing::Damp;
        auto&          registry = m_scene.GetRegistry();
        EngineContext& context  = GetEngineContext(m_scene);

        // Tab の間と試合の終わりは世界全体を見渡す。投資するときは遺産に寄る
        const bool ended    = !m_sequencer.IsBusy() && m_match->State().phase == Phase::MatchEnd;
        const bool overview = ended || context.inputSystem->IsKeyDown(KeyCode::Tab);
        m_zoom              = Damp(m_zoom, overview ? 1.0f : 0.0f, ended ? 1.2f : 6.0f, deltaTime);
        m_close             = Damp(m_close, m_investPanel.empty() ? 0.0f : 1.0f, 4.0f, deltaTime);

        // コマが端をまたいだときは、世界を横切らずに移す
        const hlslpp::float3 target = m_nodePositions[m_lookNode >= 0 ? static_cast<u32>(m_lookNode) : m_shownNodes[m_shownPlayer]];
        if(std::abs(float(target.x) - float(m_focus.x)) > WorldMap::kHalfWidth)
            m_focus = target;
        m_focus = hlslpp::float3(Damp(float(m_focus.x), float(target.x), 4.0f, deltaTime), 0.3f, Damp(float(m_focus.z), float(target.z), 4.0f, deltaTime));

        // 投資の画面が右に出るので、寄るときは遺産を左へ寄せる
        const hlslpp::float3 subject = m_focus + hlslpp::float3(2.4f, 0.0f, 0.6f) * m_close;
        const hlslpp::float3 focus   = hlslpp::lerp(subject, hlslpp::float3(0, 0, 3), hlslpp::float1(m_zoom));
        const hlslpp::float3 back    = hlslpp::lerp(hlslpp::float3(0, 17, -15), hlslpp::float3(0, 8, -9.5f), hlslpp::float1(m_close));
        auto&                eye     = registry.GetComponent<TransformComponent>(m_camera);
        auto&                lens    = registry.GetComponent<CameraComponent>(m_camera);
        eye.position      = focus + hlslpp::lerp(back, hlslpp::float3(0, 116, -38), hlslpp::float1(m_zoom));
        eye.dirty         = true;
        lens.lookAtTarget = focus;
        lens.dirty        = true;

        // 見渡す間は、地図に重なる一覧を画面の外へ逃がす
        auto& panel    = registry.GetComponent<TransformComponent>(m_statusPanel);
        panel.position = hlslpp::float3(16.0f - 460.0f * m_zoom, 16.0f, 0.0f);
        panel.dirty    = true;
    }

    //----------------------------------------------------------------------------
    //! 遺産の名前を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::PlaceLabels() {
        auto&                registry = m_scene.GetRegistry();
        EngineContext&       context  = GetEngineContext(m_scene);
        const auto&          lens     = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));

        // 灯を先頭に、あとは番号順に場所を取る
        std::vector<u32> order;
        for(u32 i = 0; i < m_labels.size(); ++i) order.push_back(i);
        std::stable_partition(order.begin(), order.end(), [this](u32 i) { return i == m_shownTorch; });

        struct Box {
            float x, y, halfWidth;
        };
        std::vector<Box> placed;
        for(const u32 i : order) {
            hlslpp::float2 pixel(0, 0);
            auto&          font     = registry.GetComponent<FontComponent>(m_labels[i]);
            bool           visible  = CameraUtility::WorldToScreenPoint(lens, m_nodePositions[i] + hlslpp::float3(0, 0, -1.2f), screen, pixel);
            const auto     position = GetUICanvas(registry).ToUI(pixel);
            if(visible) {
                // UTF-8 の続きのバイトを除いた数が文字数
                const auto letters = std::count_if(font.text.begin(), font.text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; });
                const Box  box{float(position.x), float(position.y), static_cast<float>(letters) * 7.5f};
                visible = std::none_of(placed.begin(), placed.end(), [&](const Box& other) {
                    return std::abs(box.x - other.x) < box.halfWidth + other.halfWidth && std::abs(box.y - other.y) < 18.0f;
                });
                if(visible)
                    placed.push_back(box);
            }
            auto& label    = registry.GetComponent<TransformComponent>(m_labels[i]);
            label.position = visible ? hlslpp::float3(float(position.x), float(position.y), 0.0f) : hlslpp::float3(-1000, -1000, 0);
            label.dirty    = true;
            font.color     = i == m_shownTorch ? kGold : kPaper;
        }
    }

    //----------------------------------------------------------------------------
    //! 光の粒を撒きます。
    //----------------------------------------------------------------------------
    void BoardScene::Sparkle(const hlslpp::float3& position, int count) {
        BurstParams params;
        params.count      = count;
        params.speedMin   = 0.6f;
        params.speedMax   = 2.6f;
        params.upwardBias = 1.6f;
        params.lifeMin    = 0.9f;
        params.lifeMax    = 2.2f;
        params.sizeMin    = 0.12f;
        params.sizeMax    = 0.34f;
        params.gravity    = -0.6f;
        params.drag       = 0.8f;
        params.radius     = 1.2f;
        params.delayMax   = 0.5f;
        params.colorA     = hlslpp::float4(2.4f, 1.6f, 0.6f, 1.0f);
        params.colorB     = hlslpp::float4(2.0f, 1.1f, 0.3f, 1.0f);
        BurstEmitter::Emit(m_scene, m_glow, params, position + hlslpp::float3(0, 0.4f, 0), m_sparkleRandom);
    }

    //----------------------------------------------------------------------------
    //! 世界全体の修復度を返します。
    //----------------------------------------------------------------------------
    i32 BoardScene::WorldRestoration() const {
        const i32 count = static_cast<i32>(m_data.heritages.Rows().size());
        i32       sum   = 0;
        for(i32 i = 0; i < count; ++i) sum += m_match->RestorationPercent(static_cast<u32>(i));
        return count > 0 ? sum / count : 0;
    }

    //----------------------------------------------------------------------------
    //! 文字を書き換えます。
    //----------------------------------------------------------------------------
    void BoardScene::SetText(Entity entity, const std::string& text) {
        m_scene.GetRegistry().GetComponent<FontComponent>(entity).text = text;
    }

    //----------------------------------------------------------------------------
    //! 色を変えます。
    //----------------------------------------------------------------------------
    void BoardScene::SetColor(Entity entity, const hlslpp::float4& color, float emission) {
        auto& registry = m_scene.GetRegistry();
        auto& block    = registry.HasComponent<MaterialPropertyBlockComponent>(entity) ? registry.GetComponent<MaterialPropertyBlockComponent>(entity)
                                                                                      : registry.AddComponent<MaterialPropertyBlockComponent>(entity);
        block.baseColor = color;
        block.emissive  = hlslpp::float3(float(color.x) * emission, float(color.y) * emission, float(color.z) * emission);
        block.roughness = 0.9f;
        block.metallic  = 0.0f;
    }

    //----------------------------------------------------------------------------
    //! マスの色を決めます。
    //----------------------------------------------------------------------------
    void BoardScene::UpdateNodeColor(u32 node) {
        hlslpp::float4 color;
        switch(m_data.board.Node(node).type) {
            case SpaceType::Income: color = FromSrgb8(58, 96, 132); break;
            case SpaceType::Loss: color = FromSrgb8(138, 58, 46); break;
            case SpaceType::Card: color = FromSrgb8(88, 110, 60); break;
            case SpaceType::Heritage:
                // 修復が進むほど、灰から金へ
                color = hlslpp::lerp(
                    FromSrgb8(128, 124, 118), kGold, hlslpp::float1(static_cast<float>(m_match->RestorationPercent(m_data.board.Node(node).heritage)) / 100.0f));
                break;
        }
        const MatchState& state     = m_match->State();
        const bool        reachable = state.phase == Phase::AwaitMove && !m_match->Current().isCpu && state.StepsLeft() > 0
                               && m_data.board.IsNeighbor(m_match->Current().node, node);
        SetColor(m_nodes[node], color, reachable ? 1.5f : 0.0f);
    }

    //----------------------------------------------------------------------------
    //! マスの名前を返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::NodeName(u32 node) const {
        const i32 heritage = m_data.board.Node(node).heritage;
        return heritage >= 0 ? m_data.heritages.Rows()[heritage].name : m_data.board.Node(node).id;
    }

}    // namespace LostHeritage
