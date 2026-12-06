//----------------------------------------------------------------------------
//! @file   BoardScene.cpp
//! @brief  盤面のシーンの実装
//----------------------------------------------------------------------------
#include "App/BoardScene.hpp"

#include <Tsukino/BuiltIn/ECS/Camera/CameraUtility.hpp>
#include <Tsukino/BuiltIn/ECS/Component/CameraComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/DirectionalLightComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/MaterialPropertyBlockComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointerTargetComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/TransformComponent.hpp>
#include <Tsukino/BuiltIn/ECS/UI/UICanvas.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Log.hpp>
#include <Tsukino/Core/Math/Color.hpp>
#include <Tsukino/Core/Math/Easing.hpp>
#include <Tsukino/Core/Window.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>
#include <Tsukino/Renderer/Renderer.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::Input::KeyCode;

    namespace {
        // 太平洋を真ん中に置き、地図の切れ目を大西洋（西経30度）にする
        constexpr float kCenterLon  = 150.0f;
        constexpr float kLonScale   = 0.5f;                  // 経度1度の長さ
        constexpr float kLatScale   = 0.6f;                  // 緯度1度の長さ
        constexpr float kMapWidth   = 360.0f * kLonScale;    // 地図の横幅
        constexpr float kHalfWidth  = kMapWidth * 0.5f;
        constexpr float kPawnHeight = 1.2f;

        //----------------------------------------------------------------------------
        //! 緯度経度を盤面の位置にします。
        //! @param  [in] point 緯度経度
        //! @return 位置
        //----------------------------------------------------------------------------
        hlslpp::float3 Project(const GeoPoint& point) {
            float lon = static_cast<float>(point.lon) - kCenterLon;
            if(lon < -180.0f)
                lon += 360.0f;
            return hlslpp::float3(lon * kLonScale, 0.0f, static_cast<float>(point.lat) * kLatScale);
        }

        //----------------------------------------------------------------------------
        //! 地図の端をまたぐ近道も考えた、横方向の差を返します。
        //! @param  [in] from 始点の X
        //! @param  [in] to   終点の X
        //! @return 差
        //----------------------------------------------------------------------------
        float WrappedDelta(float from, float to) {
            float delta = to - from;
            if(delta > kHalfWidth)
                delta -= kMapWidth;
            if(delta < -kHalfWidth)
                delta += kMapWidth;
            return delta;
        }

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
        AddUICamera(m_scene, hlslpp::float2(1280, 720));
        m_camera = AddCamera(m_scene, hlslpp::float3(0, 30, -30), hlslpp::float3(0, 0, 0));
        GetEngineContext(m_scene).renderer->SetClearColor(0.10f, 0.095f, 0.085f, 1.0f);

        const Entity light = AddDirectionalLight(m_scene, hlslpp::float3(0.5f, -1.0f, 0.4f), 6.0f);
        auto&        sun   = m_scene.GetRegistry().GetComponent<DirectionalLightComponent>(light);
        sun.color             = hlslpp::float3(1.0f, 0.93f, 0.82f);
        sun.shadow.distance   = 260.0f;
        sun.shadow.splitStart = 25.0f;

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
        const Board& board  = m_data.board;
        const Entity ground = CreatePrimitive(
            m_scene, PrimitiveShape::Plane, hlslpp::float3(0, -0.2f, 0), hlslpp::float3(kMapWidth + 24.0f, 1, 110.0f));
        SetColor(ground, FromSrgb8(104, 98, 88));

        for(u32 i = 0; i < board.NodeCount(); ++i) {
            const bool           heritage = board.Node(i).heritage >= 0;
            const hlslpp::float3 position = Project(board.Node(i).position);
            m_nodePositions.push_back(position);
            m_nodes.push_back(
                CreatePrimitive(m_scene, PrimitiveShape::Cube, position, heritage ? hlslpp::float3(2.2f, 0.9f, 2.2f) : hlslpp::float3(1.1f, 0.3f, 1.1f)));
        }
        for(u32 i = 0; i < board.GetGraph().EdgeCount(); ++i) {
            const BoardEdge& edge = board.GetGraph().Edge(i);
            CreateRouteLine(m_nodePositions[edge.a], m_nodePositions[edge.b], edge.kind);
        }
        for(u32 i = 0; i < m_match->State().players.size(); ++i) {
            const u32 node = m_match->State().players[i].node;
            m_shownNodes.push_back(node);
            m_pawns.push_back(CreatePrimitive(m_scene, PrimitiveShape::Sphere, m_nodePositions[node], hlslpp::float3(1.2f, 1.2f, 1.2f)));
            SetColor(m_pawns.back(), PlayerColor(i));
        }
        m_focus = m_nodePositions[m_shownNodes.front()];
    }

    //----------------------------------------------------------------------------
    //! 2点を結ぶ航路の線を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateRouteLine(const hlslpp::float3& a, const hlslpp::float3& b, RouteKind kind) {
        const float ax = float(a.x), az = float(a.z), bx = float(b.x), bz = float(b.z);
        const float dx = WrappedDelta(ax, bx);
        // 端をまたぐ線は、a から端までと、b から反対の端までの2本に分ける
        if(std::abs(dx - (bx - ax)) > 1.0f) {
            const float edge = dx > 0.0f ? kHalfWidth : -kHalfWidth;
            const float t    = (edge - ax) / dx;
            const float z    = az + (bz - az) * t;
            CreateRouteLine(a, hlslpp::float3(edge, 0, z), kind);
            CreateRouteLine(hlslpp::float3(-edge, 0, z), b, kind);
            return;
        }

        const float dz     = bz - az;
        const float length = std::sqrt(dx * dx + dz * dz);
        const float half   = std::atan2(dx, dz) * 0.5f;
        const Entity line  = CreatePrimitive(
            m_scene, PrimitiveShape::Cube, hlslpp::float3(ax + dx * 0.5f, -0.12f, az + dz * 0.5f), hlslpp::float3(0.22f, 0.08f, length));
        m_scene.GetRegistry().GetComponent<TransformComponent>(line).rotation = hlslpp::quaternion(0.0f, std::sin(half), 0.0f, std::cos(half));
        SetColor(line,
                 kind == RouteKind::Land  ? FromSrgb8(148, 134, 112)
                 : kind == RouteKind::Sea ? FromSrgb8(88, 102, 112)
                                          : FromSrgb8(168, 164, 158));
    }

    //----------------------------------------------------------------------------
    //! 画面の UI を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateHud() {
        const Entity status = CreateUIPanel(m_scene, hlslpp::float2(16, 16), hlslpp::float2(420, 190), kInk, entt::null, 0);
        m_calendarText      = CreateUIText(m_scene, "", hlslpp::float2(16, 10), kPaper, status, 2, hlslpp::float2(0, 0), 0.7f);
        for(u32 i = 0; i < m_match->State().players.size(); ++i) {
            const float y = 48.0f + 34.0f * static_cast<float>(i);
            CreateUIPanel(m_scene, hlslpp::float2(16, y + 2), hlslpp::float2(6, 22), PlayerColor(i), status, 1);
            m_playerTexts.push_back(CreateUIText(m_scene, "", hlslpp::float2(32, y), kPaper, status, 2, hlslpp::float2(0, 0), 0.5f));
        }

        const Entity bottom = CreateUIPanel(m_scene, hlslpp::float2(16, 620), hlslpp::float2(1248, 84), kInk, entt::null, 0);
        m_messageText       = CreateUIText(m_scene, "", hlslpp::float2(20, 10), kPaper, bottom, 2, hlslpp::float2(0, 0), 0.75f);
        m_guideText         = CreateUIText(m_scene, "", hlslpp::float2(20, 50), kDim, bottom, 2, hlslpp::float2(0, 0), 0.5f);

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
                    say(name + " は " + std::to_string(event.amount) + " を出した", 0.6f);
                    break;
                case EventType::Stepped:
                    m_sequencer.Schedule(delay, [this, event] { m_shownNodes[event.player] = event.node; });
                    delay += 0.18f;
                    break;
                case EventType::CashChanged:
                    say(event.amount >= 0 ? "支援が届いた　+" + Money(event.amount) : "嵐で資材を失った　" + Money(event.amount), 1.0f);
                    break;
                case EventType::TorchReached:
                    say(name + " が灯にたどり着いた！　援助金 +" + Money(event.amount), 1.8f);
                    break;
                case EventType::TorchMoved:
                    m_sequencer.Schedule(delay, [this, event] {
                        const u32 previous = m_shownTorch;
                        m_shownTorch       = event.node;
                        UpdateNodeColor(previous);
                    });
                    say("次の灯は " + NodeName(event.node) + " にともった", 1.4f);
                    break;
                case EventType::ProjectBought:
                    say(name + " は「" + m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].projects[event.index].name + "」を修復した", 1.0f);
                    break;
                case EventType::SoleRestored:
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
        if(!CameraUtility::IntersectPlane(ray, hlslpp::float3(0, 0, 0), hlslpp::float3(0, 1, 0), distance))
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
            const float dx    = WrappedDelta(float(m_nodePositions[current].x), float(m_nodePositions[link.to].x));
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
        const Entity        panel    = CreateUIPanel(m_scene, hlslpp::float2(800, 60), hlslpp::float2(464, height), kInk, entt::null, 10);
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
        auto&          registry = m_scene.GetRegistry();
        EngineContext& context  = GetEngineContext(m_scene);

        // 同じマスのコマが重ならないように、人ごとに置く位置をずらす
        for(u32 i = 0; i < m_pawns.size(); ++i) {
            auto&                transform = registry.GetComponent<TransformComponent>(m_pawns[i]);
            const hlslpp::float3 target    = m_nodePositions[m_shownNodes[i]]
                                          + hlslpp::float3((i & 1) ? 0.6f : -0.6f, kPawnHeight, (i & 2) ? 0.6f : -0.6f);
            // 地図の端をまたぐときは、世界を横切らせずに反対の端へ移す
            const bool wraps   = std::abs(float(target.x) - float(transform.position.x)) > kHalfWidth;
            transform.position = wraps ? target
                                       : hlslpp::float3(Damp(float(transform.position.x), float(target.x), 12.0f, deltaTime),
                                                        Damp(float(transform.position.y), float(target.y), 12.0f, deltaTime),
                                                        Damp(float(transform.position.z), float(target.z), 12.0f, deltaTime));
            transform.dirty    = true;
        }

        // カメラ。Tab の間は世界全体を見渡す
        m_zoom = Damp(m_zoom, context.inputSystem->IsKeyDown(KeyCode::Tab) ? 1.0f : 0.0f, 6.0f, deltaTime);
        const hlslpp::float3 pawn = m_nodePositions[m_shownNodes[m_shownPlayer]];
        m_focus = hlslpp::float3(Damp(float(m_focus.x), float(pawn.x), 4.0f, deltaTime), 0.0f, Damp(float(m_focus.z), float(pawn.z), 4.0f, deltaTime));
        const hlslpp::float3 focus = hlslpp::lerp(m_focus, hlslpp::float3(0, 0, 2), hlslpp::float1(m_zoom));
        auto&                eye   = registry.GetComponent<TransformComponent>(m_camera);
        auto&                lens  = registry.GetComponent<CameraComponent>(m_camera);
        eye.position      = focus + hlslpp::lerp(hlslpp::float3(0, 32, -24), hlslpp::float3(0, 125, -50), hlslpp::float1(m_zoom));
        eye.dirty         = true;
        lens.lookAtTarget = focus;
        lens.dirty        = true;

        // 灯は明滅させる
        SetColor(m_nodes[m_shownTorch], kGold, 1.6f + std::sin(m_time * 4.0f) * 0.8f);

        // 遺産の名前を、マスの手前に重ねる
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));
        for(u32 i = 0; i < m_labels.size(); ++i) {
            hlslpp::float2 pixel(0, 0);
            const bool     visible  = CameraUtility::WorldToScreenPoint(lens, m_nodePositions[i] + hlslpp::float3(0, 0, -1.8f), screen, pixel);
            const auto     position = visible ? GetUICanvas(registry).ToUI(pixel) : hlslpp::float2(-1000, -1000);
            auto&          label    = registry.GetComponent<TransformComponent>(m_labels[i]);
            label.position = hlslpp::float3(float(position.x), float(position.y), 0.0f);
            label.dirty    = true;
            registry.GetComponent<FontComponent>(m_labels[i]).color = i == m_shownTorch ? kGold : kPaper;
        }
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
            case SpaceType::Income: color = FromSrgb8(92, 122, 148); break;
            case SpaceType::Loss: color = FromSrgb8(150, 84, 68); break;
            case SpaceType::Card: color = FromSrgb8(112, 130, 92); break;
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
