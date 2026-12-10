//----------------------------------------------------------------------------
//! @file   BoardScene.cpp
//! @brief  盤面のシーンの実装
//----------------------------------------------------------------------------
#include "App/BoardScene.hpp"

#include "App/Keys.hpp"
#include "App/Landmarks.hpp"
#include "App/Paper.hpp"
#include "App/SaveFile.hpp"
#include "App/Style.hpp"
#include "App/TitleScene.hpp"
#include "Rules/SaveData.hpp"

#include <Tsukino/Audio/AudioManager.hpp>
#include <Tsukino/BuiltIn/ECS/Camera/CameraUtility.hpp>
#include <Tsukino/BuiltIn/ECS/Component/BloomComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/CameraComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/DirectionalLightComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/FontComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/MaterialPropertyBlockComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/ModelComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/PointLightComponent.hpp>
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
#include <Tsukino/EngineIntegration/EngineAPI.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>
#include <Tsukino/GraphicsCommon/Material/MaterialData.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>
#include <Tsukino/Renderer/RenderResources.hpp>
#include <Tsukino/Renderer/Renderer.hpp>

#include <algorithm>
#include <chrono>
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
        //----------------------------------------------------------------------------
        //! 季節の恵みの光の粒の色を返します（金は灯と修復だけに使うので避ける）。
        //! @param  [in] id 恵みの id
        //! @return 2つの色（HDR）
        //----------------------------------------------------------------------------
        std::pair<hlslpp::float4, hlslpp::float4> BlessingColors(const std::string& id) {
            if(id == "blossom")
                return {hlslpp::float4(2.6f, 1.3f, 1.7f, 1.0f), hlslpp::float4(2.2f, 1.6f, 1.9f, 1.0f)};
            if(id == "autumn_leaves")
                return {hlslpp::float4(2.6f, 0.8f, 0.4f, 1.0f), hlslpp::float4(2.2f, 0.5f, 0.3f, 1.0f)};
            if(id == "summer_sea" || id == "full_falls")
                return {hlslpp::float4(0.7f, 1.9f, 2.4f, 1.0f), hlslpp::float4(1.4f, 2.2f, 2.4f, 1.0f)};
            if(id == "aurora")
                return {hlslpp::float4(0.6f, 2.4f, 1.4f, 1.0f), hlslpp::float4(1.4f, 0.9f, 2.4f, 1.0f)};
            if(id == "harvest" || id == "migration")
                return {hlslpp::float4(1.7f, 2.0f, 0.7f, 1.0f), hlslpp::float4(1.2f, 1.8f, 0.6f, 1.0f)};
            if(id == "fireworks" || id == "new_year")
                return {hlslpp::float4(2.6f, 0.7f, 0.7f, 1.0f), hlslpp::float4(1.0f, 1.4f, 2.6f, 1.0f)};
            return {hlslpp::float4(2.2f, 2.1f, 2.4f, 1.0f), hlslpp::float4(1.5f, 1.7f, 2.4f, 1.0f)};    // 月明かりの白
        }

        constexpr float kTileHeight    = 0.14f;     // マスの上面の高さ
        constexpr float kPickRadius    = 64.0f;     // クリックを受け取る、マスからの距離（高さ720の画面での画素）
        constexpr float kPullStep      = 0.14f;     // ホイール1目盛りで引く量
        constexpr float kAutoPull      = 0.30f;     // 進む先を見せるために、ひとりでに引く量の上限
        constexpr float kFastForward   = 3.0f;      // 人の番に F を押している間の速さ

        constexpr float       kCpuSpeeds[]     = {1.0f, 3.0f, 8.0f};                  // CPU の番の速さの段
        constexpr const char* kCpuSpeedNames[] = {"ふつう", "速い", "とても速い"};    // 速さの段の名前

        // 建物はマスの奥に立てる（手前のコマと重ならない）
        const hlslpp::float3 kBuildingOffset(0.0f, 0.0f, 1.9f);    // 遺産の建物のいつもの位置（マスの奥）。込み合う所では PlaceBuildings が向きを変える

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

        //----------------------------------------------------------------------------
        //! CPU の性格の名前を返します。
        //! @param  [in] style 性格
        //! @return 名前
        //----------------------------------------------------------------------------
        const char* StyleName(CpuStyle style) {
            switch(style) {
                case CpuStyle::Explorer: return "探検家";
                case CpuStyle::Investor: return "篤志家";
                case CpuStyle::Trickster: return "策士";
                default: return "旅人";
            }
        }

        //----------------------------------------------------------------------------
        //! 地域の名前を返します。
        //! @param  [in] region 地域の id
        //! @return 名前（知らない id なら、そのまま）
        //----------------------------------------------------------------------------
        std::string RegionName(const std::string& region) {
            if(region == "africa")
                return "アフリカ";
            if(region == "americas")
                return "アメリカ";
            if(region == "asia")
                return "アジア";
            if(region == "europe")
                return "ヨーロッパ";
            if(region == "oceania")
                return "オセアニア";
            return region;
        }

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
        m_turn.Reveal(m_scene);
        GetEngineContext(m_scene).renderer->SetClearColor(0.10f, 0.095f, 0.085f, 1.0f);

        const Entity light = AddDirectionalLight(m_scene, hlslpp::float3(0.5f, -1.0f, 0.4f), 6.0f);
        auto&        sun   = m_scene.GetRegistry().GetComponent<DirectionalLightComponent>(light);
        sun.color             = hlslpp::float3(1.0f, 0.93f, 0.82f);
        sun.shadow.distance   = 320.0f;
        sun.shadow.splitStart = 25.0f;
        m_scene.GetRegistry().AddComponent<SkyAtmosphereComponent>(light);

        // 忘れられた世界は、色の抜けたセピアにする。修復した所だけ元の色が戻る
        auto& grade      = m_scene.GetRegistry().AddComponent<SurfaceGradeComponent>(light);
        grade.saturation = 0.06f;
        grade.tint       = hlslpp::float3(0.80f, 0.72f, 0.60f);

        auto& bloom     = m_scene.GetRegistry().AddComponent<BloomComponent>(m_camera);
        bloom.threshold = 2.2f;
        bloom.intensity = 0.35f;

        if(m_options.resume) {
            if(const std::string map = ReadSaveMap(SaveFile::ReadMatch()); !map.empty())
                m_options.map = map;
        }
        if(!m_data.Load("Assets", m_options.map)) {
            CreateUIText(m_scene, "データを読み込めませんでした（Esc：タイトルへ）\n" + m_data.error, hlslpp::float2(40, 40), kPaper);
            return;
        }

        std::vector<PlayerSetup> players;
        for(int i = 0; i < 4; ++i) {
            const bool cpu = i >= m_options.humans;
            const CpuStyle style = static_cast<CpuStyle>(i);    // 4人とも違う性格にする
            players.push_back({cpu ? std::string("CPU ") + StyleName(style) : "プレイヤー " + std::to_string(i + 1), cpu, style});
        }
        if(m_options.resume) {
            std::string error;
            if(auto state = ReadSave(m_data, SaveFile::ReadMatch(), error))
                m_match = std::make_unique<Match>(m_data, std::move(*state));
            else {
                Tsukino::Core::Log::Warn("The saved match cannot be loaded: " + error + " (starting a new match)");
                SaveFile::KeepBrokenMatch();
            }
        }
        if(!m_match) {
            Tsukino::Core::Log::Info("Match seed: " + std::to_string(m_options.seed));
            m_match = std::make_unique<Match>(m_data, players, m_options.years, m_options.seed);
        }
        m_match->EnableQuizzes(SaveFile::ReadQuizzes());
        m_cpuSpeed = SaveFile::ReadCpuSpeed();
        m_autoStop = SaveFile::ReadAutoStop();
        m_shownTorch  = m_match->State().torchNode;
        m_shownPlayer = m_match->State().currentPlayer;
        m_shownShadow = m_match->State().shadowPlayer;
        m_journal = SaveFile::ReadJournal();
        m_visited.assign(m_data.heritages.Rows().size(), false);
        // 全世界の盤と、記憶の地・待つ地では、前の旅で訪れた所にも色が残っている
        for(std::size_t i = 0; i < m_visited.size(); ++i) {
            const HeritageData& heritage = m_data.heritages.Rows()[i];
            if(m_data.IsLarge() || heritage.kind != HeritageKind::Normal)
                m_visited[i] = m_journal.Find(heritage.number).visits > 0;
        }
        m_sound.Load(m_scene);

        // 盤面を作る途中で修復度を書くので、手帳を先に広げる
        CreateHud();
        CreateBoard();
        RefreshView();
        m_hud.Say(m_match->Current().name + " の番です");
        Play(m_match->OpeningEvents());
        m_viewDirty = true;
        Autosave();
    }

    //----------------------------------------------------------------------------
    //! 地図・マス・コマを置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateBoard() {
        const Board& board = m_data.board;
        m_glow          = LoadAsset(m_scene, "Assets/World/Glow.png");
        m_nodePositions = m_world.Load(m_data);
        m_ground.assign(m_world.Tiles().size(), entt::null);
        if(!m_data.IsLarge())
            CreateGround(0);
        if(m_data.IsEarth()) {
            // 細かな地面の下に敷く、粗い世界地図。遠くを見るときと、細かな地面ができるまでの間に見せる
            MaterialData rough;
            rough.roughness = 0.95f;
            rough.specular  = 0.1f;
            rough.albedoMap = m_world.Pages().front().folder + "/Map.png";
            CreateModel(m_scene, CreateModelAsset(m_scene, "earth", m_world.Pages().front().map.BuildMesh(16), rough), hlslpp::float3(0, -1.5f, 0));
            auto& lens = m_scene.GetRegistry().GetComponent<CameraComponent>(m_camera);
            lens.nearZ = 0.5f;
            lens.farZ  = 4000.0f;
            lens.dirty = true;
        }

        MaterialData ground;
        ground.roughness = 0.95f;
        ground.specular  = 0.1f;
        // 地図の外まで続く面。世界なら海、地域なら地図の余白の紙
        MeshBuilder ocean;
        const float spare = m_data.IsEarth() ? 2500.0f : 0.0f;
        const float sideX = m_world.Width() * 0.5f + 300.0f + spare, sideZ = m_world.Depth() * 0.5f + 250.0f + spare;
        ocean.AddQuad(hlslpp::float3(-sideX, 0, -sideZ), hlslpp::float3(-sideX, 0, sideZ), hlslpp::float3(sideX, 0, sideZ), hlslpp::float3(sideX, 0, -sideZ));
        ground.baseColor = m_data.map.Wraps() ? FromSrgb8(28, 66, 104) : FromSrgb8(206, 190, 156);
        CreateModel(m_scene, CreateModelAsset(m_scene, "ocean", ocean.Build(), ground), hlslpp::float3(0, m_data.IsEarth() ? -3.0f : -0.06f, 0));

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
        PlaceBuildings();
        CreateLandmarks();

        m_dice.Create(m_scene);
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
        m_flagModel = CreateModelAsset(m_scene, "flag", Landmarks::BuildFlag(), toon);
        m_shadow = CreateModel(m_scene, CreateModelAsset(m_scene, "shadow", Landmarks::BuildShadow(), toon), hlslpp::float3(0, 0, 0));
        m_scene.GetRegistry().GetComponent<ModelComponent>(m_shadow).visible = false;
        SetColor(m_shadow, FromSrgb8(20, 17, 30));
        m_focus = m_nodePositions[m_shownNodes[m_shownPlayer]];
    }

    //----------------------------------------------------------------------------
    //! 地図1枚の地面を作ります。
    //----------------------------------------------------------------------------
    void BoardScene::CreateGround(std::size_t index) {
        const Atlas::Tile& tile   = m_world.Tiles()[index];
        const Atlas::Page& source = m_world.Pages()[tile.page];
        const std::string  name   = m_data.IsEarth() ? "/Tile_" + std::to_string(tile.column) + "_" + std::to_string(tile.row) : "/Map";
        MaterialData       ground;
        ground.roughness = 0.95f;
        ground.specular  = 0.1f;
        ground.albedoMap = source.folder + name + ".png";
        // 何枚も並べるときは、升目を粗くして軽くする
        const auto model = CreateModelAsset(m_scene, "ground_" + source.folder + name, m_data.IsEarth() ? source.map.BuildTile(tile.column, tile.row) : source.map.BuildMesh(m_data.IsAtlas() ? 2 : 1), ground);
        m_ground[index]  = CreateModel(m_scene, model, hlslpp::float3(tile.x, 0, tile.z));
    }

    //----------------------------------------------------------------------------
    //! 全世界の盤で、カメラの近くの物だけを見せます。
    //----------------------------------------------------------------------------
    void BoardScene::ShowNearby() {
        if(m_data.IsEarth()) {
            ShowNearbyOnEarth();
            return;
        }
        if(!m_data.IsAtlas())
            return;
        // 見渡している間は、今の地図1枚ぶんを見せる
        const bool  wide  = m_zoom > 0.03f;
        const float reach = wide ? 150.0f : 52.0f;
        const float moved = std::abs(float(m_focus.x - m_shownFocus.x)) + std::abs(float(m_focus.z - m_shownFocus.z));
        // 進む先は、遠くても必ず見せる
        const auto showReachable = [&] {
            if(!IsChoosingWay())
                return;
            for(const u32 node : Targets()) {
                auto&             models = m_scene.GetRegistry();
                const std::size_t page   = m_world.TileAt(float(m_nodePositions[node].x), float(m_nodePositions[node].z));
                if(m_ground[page] == entt::null)
                    CreateGround(page);
                models.GetComponent<ModelComponent>(m_ground[page]).visible = true;
                models.GetComponent<ModelComponent>(m_nodes[node]).visible    = true;
            }
        };
        if(moved < 6.0f && reach == m_shownReach) {
            showReachable();
            return;
        }
        m_shownFocus          = m_focus;
        m_shownReach          = reach;
        auto&             registry = m_scene.GetRegistry();
        const std::size_t current  = m_world.PageAt(float(m_focus.x), float(m_focus.z));
        const float       centerX  = wide ? m_world.Pages()[current].x : float(m_focus.x);
        const float       centerZ  = wide ? m_world.Pages()[current].z : float(m_focus.z);
        const auto        isNear   = [&](const hlslpp::float3& p) { return std::abs(float(p.x) - centerX) < reach && std::abs(float(p.z) - centerZ) < reach; };
        for(std::size_t i = 0; i < m_ground.size(); ++i) {
            const Atlas::Page& page = m_world.Pages()[i];
            const bool         show = std::abs(page.x - centerX) < page.map.Width() * 0.5f + reach * 0.6f && std::abs(page.z - centerZ) < page.map.Depth() * 0.5f + reach * 0.6f;
            if(show && m_ground[i] == entt::null)
                CreateGround(i);
            if(m_ground[i] != entt::null)
                registry.GetComponent<ModelComponent>(m_ground[i]).visible = show;
        }
        for(std::size_t i = 0; i < m_nodes.size(); ++i) registry.GetComponent<ModelComponent>(m_nodes[i]).visible = isNear(m_nodePositions[i]);
        for(std::size_t i = 0; i < m_landmarks.size(); ++i) {
            const bool show = isNear(m_nodePositions[i]);
            registry.GetComponent<ModelComponent>(m_landmarks[i].building).visible = show;
            registry.GetComponent<ModelComponent>(m_landmarks[i].grove).visible    = show && m_landmarks[i].shown > 0.26f;
        }
        showReachable();
    }

    //----------------------------------------------------------------------------
    //! ひとつの世界の盤で、カメラの近くの物だけを見せます。
    //----------------------------------------------------------------------------
    void BoardScene::ShowNearbyOnEarth() {
        constexpr float      kHigh    = 330.0f;    // これより高ければ、粗い世界地図だけを見せる
        auto&                registry = m_scene.GetRegistry();
        const hlslpp::float3 at       = registry.GetComponent<CameraComponent>(m_camera).lookAtTarget;
        const float          height   = float(registry.GetComponent<TransformComponent>(m_camera).position.y);
        const bool           high     = height > kHigh;
        const float          reach    = high ? 1.0e5f : height < 40.0f ? 52.0f : 40.0f * std::ceil((60.0f + height * 1.1f) / 40.0f);
        const float          moved    = std::abs(float(at.x - m_shownFocus.x)) + std::abs(float(at.z - m_shownFocus.z));

        // 地面を作ると一瞬止まるので、カメラが飛んでいる間は粗い世界地図で済ませ、着いてから1つずつ作る
        const bool flying = std::abs(float(at.x - m_lastLook.x)) + std::abs(float(at.z - m_lastLook.z)) > 1.5f;
        m_lastLook        = at;
        bool made         = flying;
        for(std::size_t i = 0; i < m_ground.size(); ++i) {
            const Atlas::Tile& tile = m_world.Tiles()[i];
            const bool         show = !high && std::abs(tile.x - float(at.x)) < tile.width * 0.5f + reach * 0.9f && std::abs(tile.z - float(at.z)) < tile.depth * 0.5f + reach * 0.7f;
            if(show && !made && m_ground[i] == entt::null) {
                CreateGround(i);
                made = true;
            }
            if(m_ground[i] != entt::null)
                registry.GetComponent<ModelComponent>(m_ground[i]).visible = show;
        }

        if(moved >= 6.0f || reach != m_shownReach) {
            m_shownFocus      = at;
            m_shownReach      = reach;
            const auto isNear = [&](u32 node) { return std::abs(float(m_nodePositions[node].x - at.x)) < reach && std::abs(float(m_nodePositions[node].z - at.z)) < reach; };
            for(u32 i = 0; i < m_nodes.size(); ++i) {
                // 高くからは、遺産だけを点で見せる
                const bool heritage = m_data.board.Node(i).heritage >= 0;
                registry.GetComponent<ModelComponent>(m_nodes[i]).visible = high ? heritage : isNear(i);
                if(heritage) {
                    auto&       tile  = registry.GetComponent<TransformComponent>(m_nodes[i]);
                    const float scale = high ? std::max(1.0f, height / 420.0f) : 1.0f;
                    tile.scale        = hlslpp::float3(scale, scale, scale);
                    tile.dirty        = true;
                }
            }
            for(u32 i = 0; i < m_landmarks.size(); ++i) {
                const bool show = !high && isNear(i);
                registry.GetComponent<ModelComponent>(m_landmarks[i].building).visible = show;
                registry.GetComponent<ModelComponent>(m_landmarks[i].grove).visible    = show && m_landmarks[i].shown > 0.26f;
            }
        }
        // 進む先は、遠くても必ず見せる
        if(IsChoosingWay()) {
            for(const u32 node : Targets()) registry.GetComponent<ModelComponent>(m_nodes[node]).visible = true;
        }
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
                    const float lift = kind == RouteKind::Air ? std::sin(t * 3.14159f) * (length > 30.0f ? length * 0.05f : 0.7f) : 0.0f;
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
                const float dx = m_world.WrappedDelta(ax, bx);
                if(std::abs(dx - (bx - ax)) < 1.0f) {
                    line(ax, az, bx, bz);
                    continue;
                }
                // 端をまたぐ線は、a から端までと、反対の端から b までの2本に分ける
                const float side = m_world.Width() * (dx > 0.0f ? 0.5f : -0.5f);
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
    //! 遺産の建物を置く場所を決めます。
    //! カメラは手前（-z）から見下ろすので、建物はその奥にある物も隠す。奥へ伸ばした影の分まで、ほかのマスに掛からない場所を探す。
    //----------------------------------------------------------------------------
    void BoardScene::PlaceBuildings() {
        constexpr float kRadius = 1.0f;     // 建物の広がり
        constexpr float kShadow = 1.5f;     // 建物が奥へ隠す長さ
        constexpr float kRoom   = 0.5f;     // これだけ空いていれば、それ以上は比べない（いつもの向きを選ぶ）
        constexpr float kNear   = 3.5f;     // 建物からこれより遠い物は比べない
        constexpr int   kTurns  = 16;       // 試す向きの数

        const Board& board = m_data.board;
        const auto&  graph = board.GetGraph();
        m_buildingSpots    = m_nodePositions;
        std::vector<u32> placed;    // 置き終えた建物のマス

        for(u32 node = 0; node < board.NodeCount(); ++node) {
            if(board.Node(node).heritage < 0)
                continue;
            const float ox = float(m_nodePositions[node].x), oz = float(m_nodePositions[node].z);
            // 近くのマス・航路・建物だけを先に拾っておく
            const float      span = kNear + float(kBuildingOffset.z) + 1.0f;
            const auto       near = [&](const hlslpp::float3& p) { return std::abs(m_world.WrappedDelta(ox, float(p.x))) < span && std::abs(float(p.z) - oz) < span; };
            std::vector<u32> nodes, edges, buildings;
            for(u32 other = 0; other < board.NodeCount(); ++other) {
                if(near(m_nodePositions[other]))
                    nodes.push_back(other);
            }
            for(u32 e = 0; e < graph.EdgeCount(); ++e) {
                const BoardEdge& edge = graph.Edge(e);
                const float      ax = m_world.WrappedDelta(ox, float(m_nodePositions[edge.a].x)), az = float(m_nodePositions[edge.a].z) - oz;
                const float      bx = ax + m_world.WrappedDelta(float(m_nodePositions[edge.a].x), float(m_nodePositions[edge.b].x)), bz = float(m_nodePositions[edge.b].z) - oz;
                if(std::max(ax, bx) > -span && std::min(ax, bx) < span && std::max(az, bz) > -span && std::min(az, bz) < span)
                    edges.push_back(e);
            }
            for(const u32 other : placed) {
                if(near(m_buildingSpots[other]))
                    buildings.push_back(other);
            }
            float bestScore = -1.0e9f, bestX = ox, bestZ = oz + kBuildingOffset.z;
            for(const float reach : {float(kBuildingOffset.z), float(kBuildingOffset.z) + 0.5f, float(kBuildingOffset.z) + 1.0f}) {
                for(int turn = 0; turn < kTurns; ++turn) {
                    const float angle = static_cast<float>(turn) * 6.2831853f / static_cast<float>(kTurns);
                    const float cx = ox + std::sin(angle) * reach, cz = oz + std::cos(angle) * reach;
                    float       clear = kRoom;
                    // マス。建物の足もとと、その奥の影に入らないか
                    for(const u32 other : nodes) {
                        const float dx = m_world.WrappedDelta(cx, float(m_nodePositions[other].x)), dz = float(m_nodePositions[other].z) - cz;
                        const float behind = dz - std::clamp(dz, 0.0f, kShadow);
                        // 自分のマスには、少しなら掛かってよい
                        const float tile = other == node ? 0.75f : board.Node(other).heritage >= 0 ? 0.95f : 0.55f;
                        clear            = std::min(clear, std::sqrt(dx * dx + behind * behind) - tile - kRadius);
                    }
                    // 航路。線には少しなら掛かってよい
                    for(const u32 e : edges) {
                        const BoardEdge& edge = graph.Edge(e);
                        const float      ax = m_world.WrappedDelta(cx, float(m_nodePositions[edge.a].x)), az = float(m_nodePositions[edge.a].z) - cz;
                        const float bx = ax + m_world.WrappedDelta(float(m_nodePositions[edge.a].x), float(m_nodePositions[edge.b].x)), bz = float(m_nodePositions[edge.b].z) - cz;
                        const float lx = bx - ax, lz = bz - az, length2 = lx * lx + lz * lz;
                        const float t  = length2 > 0.0f ? std::clamp(-(ax * lx + az * lz) / length2, 0.0f, 1.0f) : 0.0f;
                        const float px = ax + lx * t, pz = az + lz * t;
                        clear          = std::min(clear, std::sqrt(px * px + pz * pz) - kRadius * 0.7f);
                    }
                    // ほかの建物
                    for(const u32 other : buildings) {
                        const float dx = m_world.WrappedDelta(cx, float(m_buildingSpots[other].x)), dz = float(m_buildingSpots[other].z) - cz;
                        clear          = std::min(clear, std::sqrt(dx * dx + dz * dz) - kRadius * 1.8f);
                    }
                    // 奥に置くのがいつもの形。手前や遠くは、少しだけ嫌う
                    const float score = clear - 0.1f * (1.0f - std::cos(angle)) - 0.15f * (reach - float(kBuildingOffset.z));
                    if(score > bestScore) {
                        bestScore = score;
                        bestX     = cx;
                        bestZ     = cz;
                    }
                }
            }
            m_buildingSpots[node] = hlslpp::float3(bestX, float(m_nodePositions[node].y), bestZ);
            placed.push_back(node);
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
            const Landmarks::Landmark landmark = Landmarks::Build(heritage.shape);
            MaterialData              stone;
            stone.baseColor = landmark.color;
            stone.roughness = 1.0f;
            stone.specular  = 0.05f;

            hlslpp::float3 position = m_buildingSpots[i];
            position.y              = m_world.Height(float(position.x), float(position.z)) - 0.02f;
            LandmarkView view;
            view.building = CreateModel(m_scene, CreateModelAsset(m_scene, "landmark_" + Landmarks::ShapeOf(heritage.shape), landmark.mesh, stone), position);
            view.grove    = CreateModel(m_scene, grove, position);
            view.light    = m_scene.CreateEntity();
            registry.GetComponent<ModelComponent>(view.building).doubleSided = true;

            registry.AddComponent<TransformComponent>(view.light).position = position + hlslpp::float3(0, 1.6f, -1.0f);
            auto& light     = registry.AddComponent<PointLightComponent>(view.light);
            light.color     = hlslpp::float3(1.0f, 0.72f, 0.34f);
            light.range     = 7.0f;
            light.intensity = 0.0f;
            view.target = view.shown = static_cast<float>(m_match->RestorationPercent(i)) / 100.0f;
            view.kind = heritage.kind;
            m_landmarks.push_back(view);
        }

        // 色を戻す絵。1画素がおよそ 0.35 の長さになる（広い全世界の盤では粗くする）
        const float cell = m_data.IsEarth() ? 1.6f : m_data.IsAtlas() ? 1.2f : 0.35f;
        m_maskWidth  = static_cast<u32>(m_world.Width() / cell);
        m_maskHeight = static_cast<u32>(m_world.Depth() / cell);
        m_colorMask  = GetEngineContext(m_scene).renderer->GetResources().CreateTexture(m_maskWidth, m_maskHeight, Tsukino::GraphicsCommon::TextureFormat::R8, nullptr, 0);
        auto& mask   = registry.AddComponent<SurfaceGradeMaskComponent>(m_scene.CreateEntity());
        mask.texture = m_colorMask;
        mask.size    = hlslpp::float2(m_world.Width(), m_world.Depth());
        mask.origin  = mask.size * -0.5f;
        PaintColor();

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
        m_hud.Create(m_scene, static_cast<u32>(m_match->State().players.size()));

        for(const HeritageData& heritage : m_data.heritages.Rows()) {
            // UTF-8 の続きのバイトを除いた数が文字数
            const auto letters = std::count_if(heritage.name.begin(), heritage.name.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; });
            m_labelWidths.push_back(static_cast<float>(letters) * 8.2f);
        }
        constexpr std::size_t kLabels = 72;
        for(std::size_t i = 0; i < std::min(kLabels, m_labelWidths.size()); ++i) {
            const Entity label = Paper::Write(m_scene, "", hlslpp::float2(-1000, -1000), kPaper, 0.5f, -1, entt::null, true, Paper::Align::Center);
            m_scene.GetRegistry().GetComponent<FontComponent>(label).outlineWidth = 1.0f;
            m_labels.push_back(label);
        }
    }

    //----------------------------------------------------------------------------
    //! 毎フレームの更新をします。
    //----------------------------------------------------------------------------
    void BoardScene::OnUpdate(EngineAPI& api, float deltaTime) {
        m_time += deltaTime;
        const auto& input = *GetEngineContext(m_scene).inputSystem;
        if(!m_match && input.IsKeyPressed(KeyCode::Escape))
            m_toTitle = true;
        if(m_match && !m_turn.IsCovering()) {
            // 一休みから戻る操作が、そのまま次の操作にならないようにする
            const bool resting = m_paused, reading = m_journalView.IsOpen() || m_help.IsOpen();
            const bool ended = m_match->State().phase == Phase::MatchEnd;
            m_sound.SetQuiet(m_memoryView.IsOpen());
            m_sound.Update(m_scene, m_worldRatio, deltaTime);
            if(m_journalView.IsOpen()) {
                m_journalView.Update(m_scene, deltaTime);
                if(!m_journalView.IsOpen())
                    ShowPausePanel();
            } else if(m_help.IsOpen()) {
                m_help.Update(m_scene, deltaTime);
                if(m_closeHelp || input.IsKeyPressed(KeyCode::Escape) || input.IsKeyPressed(KeyCode::Space) || Keys::IsBackPressed(input)) {
                    m_help.Close(m_scene);
                    m_sound.Play(m_scene, Se::Select);
                    ShowPausePanel();
                }
            } else if(input.IsKeyPressed(KeyCode::Escape) && !ended && !m_memoryView.IsOpen() && !m_cardView.IsOpen()) {
                m_paused    = !m_paused;
                m_viewDirty = true;
                m_panel.Clear(m_scene);
                if(m_paused)
                    ShowPausePanel();
            }
            if(m_paused) {
                if(resting && !reading && !m_journalView.IsOpen() && !m_help.IsOpen())
                    m_panel.Update(m_scene);
            } else if(m_cardView.IsOpen()) {
                m_cardView.Update(m_scene, deltaTime);
            } else {
                // 一気に進んでいる途中でも、戻る操作を受け取る
                if(!m_walk.empty() && Keys::IsBackPressed(input))
                    m_turnBack = true;
                // CPU の番に F を押すと、CPU の番の速さが1段変わる
                if(input.IsKeyPressed(KeyCode::F) && !ended && m_match->State().players[m_shownPlayer].isCpu) {
                    ChangeCpuSpeed();
                    m_hud.SetGuide(m_scene, CpuGuide());
                    m_sound.Play(m_scene, Se::Select);
                }
                m_sequencer.Update(deltaTime * PlaySpeed(m_shownPlayer));
                if(ended && !m_sequencer.IsBusy() && (input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter) || input.IsKeyPressed(KeyCode::LButton)))
                    m_toTitle = true;
            }
            // 演出が終わってから、次の操作を受け付ける
            if(!m_paused && !resting && !m_sequencer.IsBusy() && !m_cardView.IsOpen()) {
                if(m_viewDirty)
                    RefreshView();
                if(m_match->State().phase == Phase::AwaitRoulette) {
                    HandleRoulette(deltaTime * PlaySpeed(m_match->State().currentPlayer));
                } else if(m_match->State().phase == Phase::AwaitListen && IsHumanDeciding()) {
                    HandleMemory(deltaTime);
                } else if(m_match->State().phase != Phase::MatchEnd) {
                    if(IsHumanDeciding())
                        HandleInput();
                    else
                        Submit(m_cpu.Decide(*m_match));
                }
            }
        }
        if(m_match)
            Animate(deltaTime);
        if(m_toTitle)
            m_turn.Cover();
        if(m_turn.Update(m_scene, deltaTime)) {
            m_toTitle = false;
            api.ChangeScene(std::make_unique<TitleScene>());
        }
        m_scene.Update(deltaTime);
    }

    //----------------------------------------------------------------------------
    //! 演出の速さを返します。
    //----------------------------------------------------------------------------
    float BoardScene::PlaySpeed(u32 player) {
        const bool held = GetEngineContext(m_scene).inputSystem->IsKeyDown(KeyCode::F);
        const bool cpu  = m_match->State().players[player].isCpu;
        if(cpu)
            return kCpuSpeeds[m_cpuSpeed];
        return held ? kFastForward : 1.0f;
    }

    //----------------------------------------------------------------------------
    //! CPU の番の速さを1段変えて、記録します。いちばん速い次は、ふつうに戻ります。
    //----------------------------------------------------------------------------
    void BoardScene::ChangeCpuSpeed() {
        m_cpuSpeed = (m_cpuSpeed + 1) % static_cast<int>(std::size(kCpuSpeeds));
        SaveFile::WriteCpuSpeed(m_cpuSpeed);
    }

    //----------------------------------------------------------------------------
    //! CPU の番の案内を返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::CpuGuide() const {
        return std::string("CPU が考えています（速さ：") + kCpuSpeedNames[m_cpuSpeed] + "）　F：速さを変える　Esc：一休み";
    }

    //----------------------------------------------------------------------------
    //! 操作を試合に渡し、起きたことの演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::Submit(const Command& command) {
        const bool          cpu    = m_match->Current().isCpu;    // CPU の動きの演出の間は、CPU の番の案内（今の速さ）を出したままにする
        const CommandResult result = m_match->Submit(command);
        if(!result.accepted) {
            Tsukino::Core::Log::Info("Command rejected: " + result.reason);
            return;
        }
        KeepJournal(result.events);
        Play(result.events);
        m_hud.SetTag(m_scene, "", "");
        m_hud.SetGuide(m_scene, cpu && m_match->State().phase != Phase::MatchEnd ? CpuGuide() : "");
        m_viewDirty = true;
        Autosave();
    }

    //----------------------------------------------------------------------------
    //! 手番の初めなら記録し、試合が終わっていれば記録を消します。
    //----------------------------------------------------------------------------
    void BoardScene::Autosave() {
        if(!m_options.autosave)
            return;
        const MatchState& state = m_match->State();
        if(state.phase == Phase::MatchEnd)
            SaveFile::DeleteMatch();
        else if(state.phase == Phase::AwaitAction && !state.cardUsed)
            SaveFile::WriteMatch(WriteSave(m_data, state));
    }

    //----------------------------------------------------------------------------
    //! 今の操作を、人が決めるかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsHumanDeciding() const {
        // 旅を終えるかどうかは、人が1人でもいれば人が決める
        const auto& players = m_match->State().players;
        if(m_match->State().phase == Phase::AwaitFarewell)
            return std::any_of(players.begin(), players.end(), [](const PlayerState& player) { return !player.isCpu; });
        return !m_match->Current().isCpu;
    }

    //----------------------------------------------------------------------------
    //! 起きたことを、旅の記録帳に書きます。
    //----------------------------------------------------------------------------
    void BoardScene::KeepJournal(const std::vector<GameEvent>& events) {
        bool changed = false;
        m_newCards.clear();
        for(const GameEvent& event : events) {
            if(event.type != EventType::HeritageVisited && event.type != EventType::ProjectBought && event.type != EventType::MemoryHeard
               && event.type != EventType::QuizAnswered)
                continue;
            const u32 heritage = static_cast<u32>(m_data.board.Node(event.node).heritage);
            const i32 number   = m_data.heritages.Rows()[heritage].number;
            bool      card     = false;    // カードをもらえるか
            if(event.type == EventType::QuizAnswered) {
                changed |= event.amount > 0 && m_journal.Solve(number);
                continue;
            }
            if(event.type == EventType::ProjectBought) {
                changed |= m_journal.Restore(number, m_match->RestorationPercent(heritage));
                card = m_match->EarnsCard(heritage);
            } else if(event.type == EventType::MemoryHeard) {
                m_journal.Hear(number);
                changed = card = true;
            } else if(!m_match->State().players[event.player].isCpu) {
                const std::chrono::zoned_time now(std::chrono::current_zone(), std::chrono::system_clock::now());
                const std::chrono::year_month_day today(std::chrono::floor<std::chrono::days>(now.get_local_time()));
                m_journal.Visit(number, std::to_string(static_cast<int>(today.year())) + "." + std::to_string(static_cast<unsigned>(today.month())) + "." + std::to_string(static_cast<unsigned>(today.day())));
                changed = true;
                card    = m_data.heritages.Rows()[heritage].kind == HeritageKind::Waiting;
            }
            if(card && m_journal.GiveCard(number)) {
                m_newCards.push_back(heritage);
                changed = true;
            }
        }
        if(changed && m_options.autosave)
            SaveFile::WriteJournal(m_journal);
    }

    //----------------------------------------------------------------------------
    //! 起きたことの演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::Play(const std::vector<GameEvent>& events) {
        float      delay = 0.0f;
        const auto say   = [&](const std::string& text, float wait) {
            m_sequencer.Schedule(delay, [this, text] { m_hud.Say(text); });
            delay += wait;
        };
        const auto se          = [&](Se sound) { m_sequencer.Schedule(delay, [this, sound] { m_sound.Play(m_scene, sound); }); };
        const auto projectName = [this](const GameEvent& event) {
            return m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].projects[event.index].name;
        };
        // 修復度が下がった遺産を見に行く
        const auto lookAtHeritage = [&](const GameEvent& event) {
            m_sequencer.Schedule(delay, [this, event] {
                const u32 heritage           = static_cast<u32>(m_data.board.Node(event.node).heritage);
                m_landmarks[heritage].target = static_cast<float>(m_match->RestorationPercent(heritage)) / 100.0f;
                m_lookNode                   = static_cast<i32>(event.node);
            });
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
                    // 人のサイコロは、もう自分で止めてある
                    if(!m_rolling) {
                        se(Se::Dice);
                        m_sequencer.Schedule(delay, [this, faces = m_match->State().diceFaces] { m_dice.Show(faces); });
                        say(name + " はサイコロを振った", 1.25f);
                    }
                    m_rolling = false;
                    say(name + " は " + std::to_string(event.amount) + " を出した", 0.5f);
                    break;
                case EventType::Stepped:
                    se(Se::Step);
                    m_sequencer.Schedule(delay, [this, event] { m_shownNodes[event.player] = event.node; });
                    delay += 0.18f;
                    break;
                case EventType::CashChanged:
                    se(event.amount >= 0 ? Se::Gain : Se::Loss);
                    say(event.amount > 0    ? "支援が届いた　+" + Money(event.amount)
                        : event.amount == 0 ? "嵐をやりすごした"
                                            : "嵐で資材を失った　" + Money(event.amount),
                        1.0f);
                    break;
                case EventType::TorchReached:
                    se(Se::Torch);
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
                    se(Se::Restore);
                    m_sequencer.Schedule(delay, [this, event] {
                        const u32 heritage           = static_cast<u32>(m_data.board.Node(event.node).heritage);
                        m_landmarks[heritage].target = static_cast<float>(m_match->RestorationPercent(heritage)) / 100.0f;
                        Sparkle(m_buildingSpots[event.node], 28);
                    });
                    say(name + " は「" + projectName(event) + "」を修復した", 1.0f);
                    PlayCard(static_cast<u32>(m_data.board.Node(event.node).heritage), delay);
                    break;
                case EventType::SoleRestored:
                    se(Se::Torch);
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_buildingSpots[event.node], 90); });
                    say("単独復興！　" + m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].restoredText, 2.2f);
                    break;
                case EventType::CardDrawn:
                    se(Se::Card);
                    say(name + " は「" + m_data.cards.Rows()[event.index].name + "」を手に入れた", 1.0f);
                    break;
                case EventType::HandFull:
                    say(name + " は、もうカードを持てない", 0.8f);
                    break;
                case EventType::CardUsed: {
                    se(Se::Card);
                    const CardData& card = m_data.cards.Rows()[event.index];
                    say(name + " は「" + card.name + "」を使った" + (card.TargetsPlayer() ? "　→ " + players[event.amount].name : ""), 1.2f);
                    break;
                }
                case EventType::CashGiven:
                    se(event.amount >= 0 ? Se::Gain : Se::Loss);
                    say(name + "　" + (event.amount >= 0 ? "+" : "") + Money(event.amount), 0.8f);
                    break;
                case EventType::Teleported:
                    m_sequencer.Schedule(delay, [this, event] { m_shownNodes[event.player] = event.node; });
                    delay += 0.7f;
                    break;
                case EventType::ShadowMoved:
                    se(Se::Shadow);
                    m_sequencer.Schedule(delay, [this, event] {
                        m_shownShadow = static_cast<i32>(event.player);
                        m_lookNode    = static_cast<i32>(m_shownNodes[event.player]);
                    });
                    say("忘却の影が " + name + " に憑いた", 1.6f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ShadowTook:
                    se(Se::Loss);
                    say("影が " + name + " の資金を呑みこんだ　" + Money(event.amount), 1.2f);
                    break;
                case EventType::ShadowWeathered:
                    se(Se::Shadow);
                    lookAtHeritage(event);
                    say("影が触れ、「" + projectName(event) + "」は忘れられてしまった", 1.8f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ShadowIdled:
                    say("影は " + name + " を静かに見つめている", 0.8f);
                    break;
                case EventType::ShadowLeft:
                    m_sequencer.Schedule(delay, [this] { m_shownShadow = -1; });
                    say("影が、" + name + " からそっと離れていった", 2.0f);
                    break;
                case EventType::MemoryHeard:
                    say("聴いたことを、手帳に残した", 1.2f);
                    PlayCard(static_cast<u32>(m_data.board.Node(event.node).heritage), delay);
                    break;
                case EventType::ProjectSold:
                    se(Se::Loss);
                    lookAtHeritage(event);
                    say(name + " は「" + projectName(event) + "」を手放した　+" + Money(event.amount), 1.4f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::Blessing: {
                    // 恵みのあった遺産へ寄り、色が広がって光が舞う。受け取った額は続く CashGiven で出す
                    const BlessingData& blessing = m_data.blessings.Rows()[event.index];
                    std::string         text     = blessing.text;
                    const std::string   mark     = "{heritage}";
                    if(const auto at = text.find(mark); at != std::string::npos)
                        text.replace(at, mark.size(), NodeName(event.node));
                    m_sequencer.Schedule(delay, [this, event] { m_lookNode = static_cast<i32>(event.node); });
                    delay += 0.6f;
                    se(Se::Blessing);
                    const auto [colorA, colorB] = BlessingColors(blessing.id);
                    for(int wave = 0; wave < 4; ++wave) {
                        m_sequencer.Schedule(delay + 0.45f * static_cast<float>(wave), [this, event, wave, colorA, colorB] {
                            if(wave == 0)
                                m_landmarks[static_cast<u32>(m_data.board.Node(event.node).heritage)].bloom = 1.0f;
                            Sparkle(m_buildingSpots[event.node], 70, colorA, colorB);
                        });
                    }
                    say("季節の恵み　" + text, 2.6f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                }
                case EventType::PlaceEvent: {
                    // 出来事の起きた遺産へ寄る。選択肢があれば、選ぶまで見たまま
                    const PlaceEventData& place = m_data.placeEvents.Rows()[event.index];
                    m_sequencer.Schedule(delay, [this, event] { m_lookNode = static_cast<i32>(event.node); });
                    delay += 0.6f;
                    se(Se::Event);
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_buildingSpots[event.node], 30, hlslpp::float4(2.2f, 1.8f, 1.2f, 1.0f), hlslpp::float4(2.4f, 2.2f, 1.8f, 1.0f)); });
                    say("この地の出来事　" + PlaceEventText(event.index, event.node), place.choices.empty() ? 2.4f : 1.2f);
                    if(place.choices.empty())
                        m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                }
                case EventType::PlaceChosen: {
                    se(Se::Select);
                    say(m_data.placeEvents.Rows()[event.index].choices[static_cast<std::size_t>(event.amount)].text, 2.2f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                }
                case EventType::PlaceEffected: {
                    const auto        kind   = static_cast<PlaceEffect>(event.index);
                    const std::string amount = std::to_string(event.amount);
                    if(kind == PlaceEffect::Discount) {
                        se(Se::Gain);
                        say("この番の修復が " + amount + "% 引きになった", 1.0f);
                    } else if(kind == PlaceEffect::Slow) {
                        se(Se::Loss);
                        say(name + " の次のサイコロは、半分までになる", 1.0f);
                    } else if(kind == PlaceEffect::Dice) {
                        se(Se::Gain);
                        say(name + " の次のサイコロに +" + amount, 1.0f);
                    } else if(kind == PlaceEffect::Yield) {
                        say(std::string("この遺産の持ち主は、投資額の ") + (event.amount >= 0 ? "" : "マイナス ") + std::to_string(std::abs(event.amount)) + "% を受け取る", 1.0f);
                    }
                    break;
                }
                case EventType::WorldEvent: {
                    se(Se::Event);
                    std::string       text = m_data.events.Rows()[event.index].text;
                    const std::string mark = "{region}";
                    if(const auto at = text.find(mark); at != std::string::npos && event.amount >= 0)
                        text.replace(at, mark.size(), RegionName(m_data.regions[static_cast<std::size_t>(event.amount)]));
                    say(text, 2.0f);
                    break;
                }
                case EventType::QuizAnswered: {
                    const Quiz& quiz = m_match->State().quiz;
                    if(event.amount > 0) {
                        se(Se::Gain);
                        m_sequencer.Schedule(delay, [this, event] { Sparkle(m_buildingSpots[event.node], 30, hlslpp::float4(1.6f, 2.0f, 2.4f, 1.0f), hlslpp::float4(2.2f, 2.2f, 2.4f, 1.0f)); });
                        say("正解！　" + quiz.choices[quiz.answer], 1.2f);
                    } else {
                        se(Se::Select);
                        say("答えは「" + quiz.choices[quiz.answer] + "」", 1.8f);
                    }
                    // 何が評価されたかは、続く投資の画面の下に出る
                    break;
                }
                case EventType::HeritageVisited: {
                    const HeritageKind kind = m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].kind;
                    if(kind == HeritageKind::Waiting)
                        say("ここは、いま静けさを待っている。灯をひとつ、置いていく。", 2.4f);
                    else if(kind == HeritageKind::Normal && m_options.autosave && !players[event.player].isCpu && m_journal.Find(m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].number).visits == 1) {
                        se(Se::Card);
                        say("記録帳に、新しい切手が増えた", 1.0f);
                        // 初めて訪れた遺産は、何が評価されたかを知らせる（クイズに答えたときに見せるなら、ここでは出さない）
                        if(const HeritageData& heritage = m_data.heritages.Rows()[m_data.board.Node(event.node).heritage]; !heritage.note.empty() && !m_match->State().quizzes)
                            say(heritage.note, 2.6f);
                    }
                    if(m_data.IsLarge() || kind != HeritageKind::Normal)
                        m_sequencer.Schedule(delay, [this, event] {
                            m_visited[event.node] = true;
                            PaintColor();
                        });
                    if(kind == HeritageKind::Waiting)
                        PlayCard(static_cast<u32>(m_data.board.Node(event.node).heritage), delay);
                    break;
                }
                case EventType::MonthStarted:
                    break;
                case EventType::YearSettled:
                    // プレイヤーの分だけ続くので、最初の1つでまとめて見せる
                    if(event.player == 0)
                        PlaySettlement(events, delay);
                    break;
                case EventType::MatchEnded:
                    PlayResult(delay);
                    break;
            }
        }
        // 最後の演出を見せ終えるまで、次の操作を待たせる
        m_sequencer.Schedule(delay, [] {});
    }

    //----------------------------------------------------------------------------
    //! その遺産のカードを今もらったなら、もらう演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::PlayCard(u32 heritage, float& delay) {
        if(std::find(m_newCards.begin(), m_newCards.end(), heritage) == m_newCards.end())
            return;
        m_sequencer.Schedule(delay, [this, heritage] {
            m_panel.Clear(m_scene);
            m_cardView.Open(m_scene, m_sound, m_data.heritages.Rows()[heritage]);
        });
        delay += 0.4f;
    }

    //----------------------------------------------------------------------------
    //! 記憶の地の画面を進めます。
    //----------------------------------------------------------------------------
    void BoardScene::HandleMemory(float deltaTime) {
        if(!m_memoryView.IsOpen()) {
            const HeritageData& heritage = m_data.heritages.Rows()[static_cast<u32>(m_match->CurrentHeritage())];
            m_memoryView.Open(m_scene, heritage, *m_data.MemoryOf(heritage));
        }
        if(const auto heard = m_memoryView.Update(m_scene, deltaTime))
            Submit(Listen{*heard});
    }

    //----------------------------------------------------------------------------
    //! 人の操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleInput() {
        if(m_panel.Update(m_scene)) {
            m_sound.Play(m_scene, Se::Select);
            return;
        }
        if(m_rolling) {
            HandleDice();
            return;
        }
        const auto& input  = *GetEngineContext(m_scene).inputSystem;
        const bool  tag    = m_hud.IsTagClicked(m_scene);
        const bool  decide = tag || input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter);

        switch(m_match->State().phase) {
            case Phase::AwaitAction:
                if(decide && (tag || !m_panel.IsOpen()))
                    StartDice();
                break;
            case Phase::AwaitMove:
                HandleMove(decide);
                break;
            default:
                break;
        }
    }

    //----------------------------------------------------------------------------
    //! 進む操作と戻る操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleMove(bool confirm) {
        const auto&       input = *GetEngineContext(m_scene).inputSystem;
        const MatchState& state = m_match->State();
        if((Keys::IsBackPressed(input) || m_turnBack) && state.path.size() > 1) {
            // 一気に進んだ分は、まとめて戻る
            m_undo = m_jump > 0 && m_jump < state.path.size() ? m_jump : state.path.size() - 1;
            m_jump = 0;
            m_walk.clear();
        }
        m_turnBack = false;
        if(m_undo > 0) {
            if(state.path.size() > m_undo)
                Submit(StepBack{});
            if(state.path.size() <= m_undo)
                m_undo = 0;
            return;
        }
        if(!m_walk.empty()) {
            const u32 next = m_walk.back();
            m_walk.pop_back();
            Submit(StepTo{next});
            if(state.path.back() != next)
                m_walk.clear();
            return;
        }
        // 自動で止まる設定なら、最後の1歩の演出が終わったところで止まる（演出の間に戻る操作をすれば戻れる）
        if((confirm || m_autoStop) && state.StepsLeft() == 0) {
            m_jump = 0;
            Submit(ConfirmMove{});
            return;
        }
        i32 node = NeighborFromArrowKeys();
        if(node < 0 && input.IsKeyPressed(KeyCode::LButton) && !m_hud.IsPointed(m_scene))
            node = PickTarget();
        if(node < 0)
            return;
        const auto* way = WayTo(static_cast<u32>(node));
        if(way && !m_data.board.IsNeighbor(m_match->Current().node, static_cast<u32>(node))) {
            m_jump = state.path.size();
            m_walk.assign(way->rbegin(), way->rend() - 1);
        } else {
            m_jump = 0;
            Submit(StepTo{static_cast<u32>(node)});
        }
    }

    //----------------------------------------------------------------------------
    //! 1クリックで行けるマスを返します。
    //----------------------------------------------------------------------------
    std::vector<u32> BoardScene::Targets() const {
        std::vector<u32> targets;
        const auto&      path = m_match->State().path;
        for(const auto& link : m_data.board.GetGraph().Links(m_match->Current().node)) {
            // 歩き終えたら、来た道へ戻るだけ
            if(m_match->State().StepsLeft() > 0 || (path.size() > 1 && link.to == path[path.size() - 2]))
                targets.push_back(link.to);
        }
        for(const auto& way : m_ways) targets.push_back(way.back());
        return targets;
    }

    //----------------------------------------------------------------------------
    //! 残りの歩数でちょうど止まれる、そのマスへの道を返します。
    //----------------------------------------------------------------------------
    const std::vector<u32>* BoardScene::WayTo(u32 node) const {
        const auto found = std::find_if(m_ways.begin(), m_ways.end(), [node](const auto& way) { return way.back() == node; });
        return found == m_ways.end() ? nullptr : &*found;
    }

    //----------------------------------------------------------------------------
    //! サイコロを手に取って振り始めます。
    //----------------------------------------------------------------------------
    void BoardScene::StartDice() {
        m_rolling = true;
        m_rattle  = 0.0f;
        m_panel.Clear(m_scene);
        m_dice.Shake(m_match->State().fixedDice > 0 ? 1 : static_cast<std::size_t>(m_match->State().diceCount));
        m_hud.SetTag(m_scene, "", "");
        m_hud.SetGuide(m_scene, "離すと放る");
        m_hud.Say("手の中で、サイコロが鳴っている");
    }

    //----------------------------------------------------------------------------
    //! 振っている・転がっているサイコロの操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleDice() {
        constexpr float kMinShake = 0.3f;    // 短く押しても、これだけは振る
        constexpr float kMaxRoll  = 5.0f;    // 押さなければ、この時間で止まる
        const auto&     input     = *GetEngineContext(m_scene).inputSystem;
        if(m_dice.IsShaking()) {
            if(m_dice.Time() >= m_rattle) {
                m_rattle += 0.4f;
                m_sound.Play(m_scene, Se::Dice);
            }
            const bool held = input.IsKeyDown(KeyCode::Space) || input.IsKeyDown(KeyCode::Enter) || input.IsKeyDown(KeyCode::LButton);
            if(held || m_dice.Time() < kMinShake)
                return;
            m_sound.Play(m_scene, Se::Dice);
            if(m_match->State().fixedDice > 0)
                m_dice.Show({m_match->State().fixedDice});
            else
                m_dice.Throw(m_match->DiceSpins());
            m_hud.SetTag(m_scene, "止める！", "Space");
            m_hud.SetGuide(m_scene, "Space／クリック：サイコロを止める");
            m_hud.Say("どこで止めようか");
            return;
        }
        const bool press = input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter) || input.IsKeyPressed(KeyCode::LButton);
        if(m_dice.IsRolling() && m_match->State().fixedDice == 0 && (press || m_dice.Time() > kMaxRoll) && m_dice.Stop())
            m_sound.Play(m_scene, Se::Step);
        if(!m_dice.IsBusy())
            Submit(RollDice{m_dice.Stops()});
    }

    //----------------------------------------------------------------------------
    //! 回っているルーレットを進め、止める操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleRoulette(float deltaTime) {
        constexpr float kMaxSpin = 8.0f;    // 押さなければ、この時間で止まる
        const auto&     input    = *GetEngineContext(m_scene).inputSystem;
        const bool      cpu      = m_match->Current().isCpu;
        if(!m_roulette.IsOpen()) {
            m_roulette.Open(m_scene, m_match->State().roulette, m_match->RouletteSpin(), m_match->RouletteAmounts());
            if(cpu) {
                const Command command = m_cpu.Decide(*m_match);
                if(const auto* stop = std::get_if<StopRoulette>(&command))
                    m_roulette.StopAt(stop->stop);
            } else {
                m_hud.SetTag(m_scene, "止める！", "Space");
                m_hud.SetGuide(m_scene, "Space／クリック：ルーレットを止める");
            }
            m_hud.Say(m_match->State().roulette == RouletteKind::Loss ? "風が強くなってきた……" : "いくら届くだろう");
        }
        if(!cpu && m_roulette.IsSpinning()) {
            const bool press = input.IsKeyPressed(KeyCode::Space) || input.IsKeyPressed(KeyCode::Enter) || input.IsKeyPressed(KeyCode::LButton);
            if((press || m_roulette.Time() > kMaxSpin) && m_roulette.Stop())
                m_hud.SetTag(m_scene, "", "");
        }
        const auto signals = m_roulette.Update(m_scene, deltaTime);
        if(signals.tick)
            m_sound.Play(m_scene, Se::Step);
        if(signals.settled && m_roulette.IsBest())
            m_sound.Play(m_scene, Se::Result);
        if(signals.finished) {
            const i32 stop = m_roulette.StopCount();
            m_roulette.Close(m_scene);
            Submit(StopRoulette{stop});
        }
    }

    //----------------------------------------------------------------------------
    //! マウスの下にある、1クリックで行けるマスを探します。
    //----------------------------------------------------------------------------
    i32 BoardScene::PickTarget() {
        EngineContext& context = GetEngineContext(m_scene);
        i32            mouseX = 0, mouseY = 0;
        context.inputSystem->GetMousePosition(&mouseX, &mouseY);
        const hlslpp::float2 mouse(static_cast<float>(mouseX), static_cast<float>(mouseY));
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));

        // マスは小さいので、少し外れたクリックも近いマスとして受け取る。引いて見ても狙いやすさが変わらないように、画面の上で測る
        const auto& lens    = m_scene.GetRegistry().GetComponent<CameraComponent>(m_camera);
        float       nearest = kPickRadius * float(screen.y) / 720.0f;
        i32         picked  = -1;
        for(const u32 node : Targets()) {
            hlslpp::float2 pixel(0, 0);
            if(!CameraUtility::WorldToScreenPoint(lens, m_nodePositions[node], screen, pixel))
                continue;
            const float length = hlslpp::length(pixel - mouse);
            if(length < nearest) {
                nearest = length;
                picked  = static_cast<i32>(node);
            }
        }
        return picked;
    }

    //----------------------------------------------------------------------------
    //! 人が進む先を選ぶ段階かを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsChoosingWay() const {
        return m_match->State().phase == Phase::AwaitMove && !m_match->Current().isCpu;
    }

    //----------------------------------------------------------------------------
    //! 今クリックで選べるマスかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsReachable(u32 node) const {
        return IsChoosingWay() && m_match->State().StepsLeft() > 0 && m_data.board.IsNeighbor(m_match->Current().node, node);
    }

    //----------------------------------------------------------------------------
    //! 矢印キーか WASD の向きにある、隣のマスを探します。
    //----------------------------------------------------------------------------
    i32 BoardScene::NeighborFromArrowKeys() {
        const auto& input = *GetEngineContext(m_scene).inputSystem;
        const float x     = (Keys::IsPressed(input, Keys::Way::Right) ? 1.0f : 0.0f) - (Keys::IsPressed(input, Keys::Way::Left) ? 1.0f : 0.0f);
        const float z     = (Keys::IsPressed(input, Keys::Way::Up) ? 1.0f : 0.0f) - (Keys::IsPressed(input, Keys::Way::Down) ? 1.0f : 0.0f);
        if(x == 0.0f && z == 0.0f)
            return -1;

        const u32 current = m_match->Current().node;
        float     best    = 0.0f;
        i32       picked  = -1;
        for(const auto& link : m_data.board.GetGraph().Links(current)) {
            const float dx    = m_world.WrappedDelta(float(m_nodePositions[current].x), float(m_nodePositions[link.to].x));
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

        m_hud.SetCalendar(m_scene, state.year, state.month, state.totalYears);
        for(u32 i = 0; i < state.players.size(); ++i) {
            const PlayerState& player = state.players[i];
            m_hud.SetPlayer(m_scene,
                            i,
                            {player.name,
                             Money(player.cash),
                             "計 " + Money(m_match->TotalAssets(i)),
                             std::string(player.cards.empty() ? "" : "札" + std::to_string(player.cards.size()))
                                 + (state.shadowPlayer == static_cast<i32>(i) ? " 影" : ""),
                             PlayerColor(i)});
        }
        for(u32 i = 0; i < m_nodes.size(); ++i) UpdateNodeColor(i);
        for(u32 i = 0; i < m_landmarks.size(); ++i) m_landmarks[i].target = static_cast<float>(m_match->RestorationPercent(i)) / 100.0f;
        // 進んでいる間は、残りの歩数を大きく見せる
        m_hud.SetStamp(m_scene, state.phase == Phase::AwaitMove && state.StepsLeft() > 0 ? std::to_string(state.StepsLeft()) : "");

        // 歩いている途中からは、来た道へ引き返さずに止まれるマスを探す
        m_ways.clear();
        if(!IsChoosingWay()) {
            m_walk.clear();
            m_jump = m_undo = 0;
            m_turnBack = false;
        } else if(state.StepsLeft() > 0 && m_walk.empty() && m_undo == 0) {
            m_ways = m_data.board.PathsExactly(state.path.back(), static_cast<u32>(state.StepsLeft()), state.path.size() > 1 ? static_cast<i32>(state.path[state.path.size() - 2]) : -1);
        }

        RebuildPanel();
        std::string guide;
        if(state.phase == Phase::AwaitFarewell) {
            guide = "世界のすべてに、色が戻った";
        } else if(state.phase != Phase::MatchEnd && m_match->Current().isCpu) {
            guide = CpuGuide();
        } else if(state.phase == Phase::MatchEnd) {
            guide = "Tab：世界を見渡す　Enter／クリック：タイトルへ";
        } else if(m_pendingCard >= 0) {
            guide = "数字キー／クリック：選ぶ　Space：やめる";
        } else if(state.phase == Phase::AwaitAction) {
            guide = std::string(m_panel.IsOpen() ? "数字キー：カードを使う　" : "") + "Tab：世界を見渡す　Esc：一休み";
        } else if(state.phase == Phase::AwaitMove) {
            guide = state.StepsLeft() > 0 ? "あと " + std::to_string(state.StepsLeft()) + " 歩　旗をクリック：一気に進む　明るいマス／WASD：1歩　ホイール：見渡す　右クリック：戻る"
                                          : m_autoStop ? "" : "右クリック／Backspace：戻る";
        } else if(state.phase == Phase::AwaitQuiz) {
            guide = "数字キー／クリック：答える";
        } else if(state.phase == Phase::AwaitPlaceChoice) {
            guide = "数字キー／クリック：選ぶ";
        } else if(state.phase == Phase::AwaitInvest) {
            guide = "数字キー／クリック：修復に投資する　Enter：終わる";
        } else if(state.phase == Phase::AwaitSell) {
            guide = "数字キー／クリック：事業を手放す　Enter：ほかの事業を見る";
        }
        m_hud.SetGuide(m_scene, guide);

        const bool mine = state.phase != Phase::MatchEnd && !m_match->Current().isCpu;
        m_hud.SetTorch(m_scene,
                       state.phase == Phase::MatchEnd ? ""
                                                      : "灯　" + NodeName(state.torchNode) + "まで "
                                                            + std::to_string(m_data.board.Distance(m_match->Current().node, state.torchNode)) + " マス");
        if(m_rolling) {
            // 振っている途中で一休みしたときは、その続きに戻す
            m_hud.SetTag(m_scene, m_dice.IsShaking() ? "" : "止める！", "Space");
            m_hud.SetGuide(m_scene, m_dice.IsShaking() ? "離すと放る" : "Space／クリック：サイコロを止める");
        } else if(mine && state.phase == Phase::AwaitRoulette && m_roulette.IsOpen()) {
            m_hud.SetTag(m_scene, m_roulette.IsSpinning() ? "止める！" : "", "Space");
            m_hud.SetGuide(m_scene, "Space／クリック：ルーレットを止める");
        } else if(mine && state.phase == Phase::AwaitAction && m_pendingCard < 0)
            m_hud.SetTag(m_scene, "サイコロを振る", "Space");
        else if(mine && state.phase == Phase::AwaitMove && state.StepsLeft() == 0 && !m_autoStop)
            m_hud.SetTag(m_scene, "ここに止まる", "Enter");
        else
            m_hud.SetTag(m_scene, "", "");
    }

    //----------------------------------------------------------------------------
    //! 段階に合わせて、選ぶ画面を作り直します。
    //----------------------------------------------------------------------------
    void BoardScene::RebuildPanel() {
        m_panel.Clear(m_scene);
        if(m_rolling)
            return;

        const MatchState& state = m_match->State();
        if(state.phase != Phase::AwaitAction)
            m_pendingCard = -1;
        if(state.phase != Phase::AwaitSell)
            m_sellPage = 0;
        if(!IsHumanDeciding())
            return;
        if(state.phase == Phase::AwaitFarewell)
            ShowFarewellPanel();
        else if(state.phase == Phase::AwaitQuiz)
            ShowQuizPanel();
        else if(state.phase == Phase::AwaitPlaceChoice)
            ShowPlaceChoicePanel();
        else if(state.phase == Phase::AwaitInvest)
            ShowInvestPanel();
        else if(state.phase == Phase::AwaitSell)
            ShowSellPanel();
        else if(state.phase == Phase::AwaitAction && m_pendingCard >= 0)
            ShowTargetPanel();
        else if(state.phase == Phase::AwaitAction && !state.cardUsed && !m_match->Current().cards.empty())
            ShowCardPanel();
    }

    //----------------------------------------------------------------------------
    //! クイズの画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowQuizPanel() {
        const Quiz&         quiz     = m_match->State().quiz;
        const HeritageData& heritage = m_data.heritages.Rows()[quiz.heritage];
        std::string         question;
        switch(quiz.kind) {
            case QuizKind::Place: question = "この遺産がある国は？"; break;
            case QuizKind::Criterion: question = "この遺産の登録基準に含まれるのは？"; break;
            case QuizKind::Category: question = "文化遺産・自然遺産・複合遺産のどれ？"; break;
        }
        std::vector<Choice> choices;
        for(u32 i = 0; i < quiz.choices.size(); ++i) choices.push_back({quiz.choices[i], "", true, false, [this, i] { Submit(AnswerQuiz{i}); }});
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name, "旅のクイズ　正解で +" + Money(m_match->QuizReward()), question, std::move(choices), {"", "", false, false, [] {}});
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事で、どうするかを選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowPlaceChoicePanel() {
        const u32             index = static_cast<u32>(m_match->State().placeEvent);
        const PlaceEventData& event = m_data.placeEvents.Rows()[index];
        const u32             node  = m_match->Current().node;
        std::vector<Choice>   choices;
        for(u32 i = 0; i < event.choices.size(); ++i) {
            std::string detail;
            for(const PlaceEffectData& effect : event.choices[i].effects) detail += (detail.empty() ? "" : "　") + PlaceEffectText(effect);
            choices.push_back({event.choices[i].label, detail.empty() ? "何も起きない" : detail, true, false, [this, i] { Submit(ChoosePlace{i}); }});
        }
        m_panel.Show(m_scene, PanelLook::Tickets, NodeName(node), "この地の出来事　" + event.name, PlaceEventText(index, node), std::move(choices), {"", "", false, false, [] {}});
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事の効果を、短い文にします。
    //----------------------------------------------------------------------------
    std::string BoardScene::PlaceEffectText(const PlaceEffectData& effect) const {
        const std::string amount = std::to_string(std::abs(effect.amount));
        switch(effect.kind) {
            case PlaceEffect::Cash: {
                const i64 cash = m_match->PlaceCash(effect.amount);
                return (cash >= 0 ? "+" : "") + Money(cash);
            }
            case PlaceEffect::Card: return "カード " + amount + " 枚";
            case PlaceEffect::Discount: return "修復 " + amount + "% 引き";
            case PlaceEffect::Yield: return "持ち主に投資額の " + std::string(effect.amount < 0 ? "-" : "+") + amount + "%";
            case PlaceEffect::Slow: return "次のサイコロは半分まで";
            case PlaceEffect::Dice: return "次のサイコロ +" + amount;
        }
        return {};
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事の文を、遺産の名前を入れて返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::PlaceEventText(u32 event, u32 node) const {
        std::string       text = m_data.placeEvents.Rows()[event].text;
        const std::string mark = "{heritage}";
        for(std::size_t at; (at = text.find(mark)) != std::string::npos;) text.replace(at, mark.size(), NodeName(node));
        return text;
    }

    //----------------------------------------------------------------------------
    //! 投資の画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowInvestPanel() {
        const u32           index    = static_cast<u32>(m_match->CurrentHeritage());
        const HeritageData& heritage = m_data.heritages.Rows()[index];
        const i32           percent  = m_match->RestorationPercent(index);
        std::vector<Choice> choices;
        for(u32 i = 0; i < heritage.projects.size(); ++i) {
            const ProjectData& project = heritage.projects[i];
            const i32          owner   = m_match->State().owners[index][i];
            const i64          price   = m_match->Price(index, i);
            const i64          short_  = price - m_match->Current().cash;
            std::string        detail  = owner >= 0 ? m_match->State().players[owner].name + " が修復済み" : "年 " + std::to_string(project.yieldPercent) + "% の収入";
            if(owner < 0 && short_ > 0)
                detail += "　あと " + Money(short_) + " 足りない";
            choices.push_back({project.name, detail, m_match->CanBuy(index, i), owner >= 0, [this, i] { Submit(BuyProject{i}); }, Money(price)});
        }
        const std::string discount = (m_match->State().discount > 0 ? "　" + std::to_string(m_match->State().discount) + "% 引き" : "") + "　所持金 " + Money(m_match->Current().cash);
        // 登録基準と評価、季節の恵み（何月に何%）
        std::string footer;
        if(!heritage.criteria.empty())
            footer = "登録基準 " + GameData::CriteriaMarks(heritage) + "\n" + Paper::Wrap(m_data.Appraisal(heritage), 25);
        std::string blessings;
        for(const u32 b : m_data.blessingsOf[index]) {
            std::string months;
            for(i32 month = 1; month <= 12; ++month) {
                if(m_data.BlessesIn(b, index, month))
                    months += (months.empty() ? "" : "・") + std::to_string(month);
            }
            const BlessingData& blessing = m_data.blessings.Rows()[b];
            blessings += (blessings.empty() ? "季節の恵み　" : "　") + months + "月 " + blessing.name + " " + std::to_string(blessing.percent) + "%";
        }
        if(!blessings.empty())
            footer += (footer.empty() ? "" : "\n") + blessings;
        // この遺産で起きることのある出来事（何月に何%）
        std::string places;
        for(const u32 e : m_data.placeEventsOf[index]) {
            const PlaceEventData& event = m_data.placeEvents.Rows()[e];
            std::string           months;
            for(i32 month = 1; month <= 12 && !event.months.empty(); ++month) {
                if(m_data.PlaceEventIn(e, index, month))
                    months += (months.empty() ? "" : "・") + std::to_string(month);
            }
            places += (places.empty() ? "この地の出来事　" : "　") + (months.empty() ? "" : months + "月 ") + event.name + " " + std::to_string(event.percent) + "%";
        }
        if(!places.empty())
            footer += (footer.empty() ? "" : "\n") + places;
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name,
                  "修復度 " + std::to_string(percent) + "%" + discount,
                  percent == 100 ? heritage.restoredText : heritage.ruinText,
                  std::move(choices),
                  {"旅を続ける", "", true, false, [this] { Submit(EndInvest{}); }}, footer);
    }

    //----------------------------------------------------------------------------
    //! 手札の画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowCardPanel() {
        std::vector<Choice> choices;
        for(u32 i = 0; i < m_match->Current().cards.size(); ++i) {
            const CardData& card = m_data.cards.Rows()[m_match->Current().cards[i]];
            choices.push_back({card.name, card.text, m_match->CanUse(i), false, [this, i] {
                                   const CardData& used = m_data.cards.Rows()[m_match->Current().cards[i]];
                                   if(!used.TargetsPlayer() && used.effect != CardEffect::Choose) {
                                       Submit(UseCard{i});
                                       return;
                                   }
                                   m_pendingCard = static_cast<i32>(i);
                                   m_viewDirty   = true;
                               }});
        }
        m_panel.Show(m_scene, PanelLook::Postcards, "手札", "", "1つの番に1枚だけ使えます", std::move(choices), {"", "", true, false, [this] { StartDice(); }});
    }

    //----------------------------------------------------------------------------
    //! カードの対象を選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowTargetPanel() {
        const u32           slot   = static_cast<u32>(m_pendingCard);
        const CardData&     card   = m_data.cards.Rows()[m_match->Current().cards[slot]];
        const MatchState&   state  = m_match->State();
        const auto          choose = [this, slot](u32 target) {
            return [this, slot, target] {
                m_pendingCard = -1;
                Submit(UseCard{slot, target});
            };
        };
        std::vector<Choice> choices;
        if(card.TargetsPlayer()) {
            for(u32 i = 0; i < state.players.size(); ++i) {
                if(i != state.currentPlayer)
                    choices.push_back({state.players[i].name,
                                       "総資産 " + Money(m_match->TotalAssets(i)) + "　灯まで " + std::to_string(m_data.board.Distance(state.players[i].node, state.torchNode))
                                           + " マス",
                                       true,
                                       false,
                                       choose(i)});
            }
        } else {
            for(u32 i = 1; i <= static_cast<u32>(m_data.rules.diceSides); ++i) choices.push_back({std::to_string(i) + " 歩進む", "", true, false, choose(i)});
        }
        m_panel.Show(m_scene, PanelLook::Postcards, card.name, "", card.text, std::move(choices), {"やめる", "", true, false, [this] {
                                                                     m_pendingCard = -1;
                                                                     m_viewDirty   = true;
                                                                 }});
    }

    //----------------------------------------------------------------------------
    //! 事業を手放す画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowSellPanel() {
        constexpr u32       kPerPage = 5;
        const auto          owned    = m_match->OwnedProjects(m_match->State().currentPlayer);
        const u32           pages    = (static_cast<u32>(owned.size()) + kPerPage - 1) / kPerPage;
        const u32           page     = m_sellPage % pages;
        std::vector<Choice> choices;
        for(u32 i = page * kPerPage; i < owned.size() && i < (page + 1) * kPerPage; ++i) {
            const SellProject   sell     = owned[i];
            const HeritageData& heritage = m_data.heritages.Rows()[sell.heritage];
            const ProjectData&  project  = heritage.projects[sell.project];
            choices.push_back({project.name,
                               heritage.name + "　+" + Money(m_match->Refund(sell.heritage, sell.project)) + "　年 " + std::to_string(project.yieldPercent) + "%",
                               true,
                               false,
                               [this, sell] { Submit(sell); }});
        }
        m_panel.Show(m_scene, PanelLook::Tickets, "資金が尽きた",
                  "所持金 " + Money(m_match->Current().cash),
                  "負債が無くなるまで、事業を手放してください",
                  std::move(choices),
                  {"ほかの事業を見る（" + std::to_string(page + 1) + "/" + std::to_string(pages) + "）", "", pages > 1, false, [this] {
                       ++m_sellPage;
                       m_viewDirty = true;
                   }});
    }

    //----------------------------------------------------------------------------
    //! すべて修復し終えて、旅を終えるかを選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowFarewellPanel() {
        std::vector<Choice> choices;
        choices.push_back({"ここで旅を終える", "結果を発表します", true, false, [this] { Submit(Farewell{true}); }});
        m_panel.Show(m_scene, PanelLook::Tags, "すべての遺産が甦った", "旅はあと " + std::to_string(m_match->State().totalYears - m_match->State().year) + " 年残っています", "", std::move(choices),
                     {"旅を続ける", "", true, false, [this] { Submit(Farewell{false}); }});
    }

    //----------------------------------------------------------------------------
    //! 一休みの画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowPausePanel() {
        std::vector<Choice> choices;
        choices.push_back({"タイトルへ戻る", m_options.autosave ? "次は、最後の手番の初めから続けられます" : "この旅は記録されません", true, false, [this] { m_toTitle = true; }});
        choices.push_back({"記録帳を読む", "訪れた遺産を読み返す", true, false, [this] {
                               m_panel.Clear(m_scene);
                               m_journalView.Open(m_scene, m_sound, m_journal);
                           }});
        choices.push_back({"操作を見る", "", true, false, [this] {
                               m_panel.Clear(m_scene);
                               OpenHelp();
                           }});
        const bool quizzes = SaveFile::ReadQuizzes();
        choices.push_back({std::string("旅のクイズ　") + (quizzes ? "あり" : "なし"), "初めての遺産で1問、正解すると賞金", true, false, [this, quizzes] {
                               SaveFile::WriteQuizzes(!quizzes);
                               m_match->EnableQuizzes(!quizzes);
                               m_sound.Play(m_scene, Se::Select);
                               ShowPausePanel();
                           }});
        choices.push_back({std::string("CPU の速さ　") + kCpuSpeedNames[m_cpuSpeed], "CPU の番の動きを見せる速さ（F でも変わる）", true, false, [this] {
                               ChangeCpuSpeed();
                               m_sound.Play(m_scene, Se::Select);
                               ShowPausePanel();
                           }});
        choices.push_back({std::string("止まるマス　") + (m_autoStop ? "自動で止まる" : "Enter で決める"), "歩き終えたら、そのマスに止まる", true, false, [this] {
                               m_autoStop = !m_autoStop;
                               SaveFile::WriteAutoStop(m_autoStop);
                               m_sound.Play(m_scene, Se::Select);
                               ShowPausePanel();
                           }});
        const int volume = SaveFile::ReadVolume();
        choices.push_back({"音量　" + std::to_string(volume) + "%", "", true, false, [this, volume] {
                               const int next = volume >= 100 ? 0 : std::min(100, volume + 10);
                               GetEngineContext(m_scene).audioManager->SetMasterVolume(static_cast<float>(next) / 100.0f);
                               SaveFile::WriteVolume(next);
                               m_sound.Play(m_scene, Se::Select);
                               ShowPausePanel();
                           }});
        m_panel.Show(m_scene, PanelLook::Tags, "一休み", "", "", std::move(choices), {"旅に戻る", "", true, false, [this] {
                         m_paused    = false;
                         m_viewDirty = true;
                         m_panel.Clear(m_scene);
                     }});
    }

    //----------------------------------------------------------------------------
    //! 操作の一覧を開きます。
    //----------------------------------------------------------------------------
    void BoardScene::OpenHelp() {
        //! 操作の1行です。
        struct Line {
            const char* key;
            const char* text;
        };
        constexpr Line kMove[]  = {{"Space", "押している間振り、離すと放る。もう一度で止める"},
                                   {"旗をクリック", "ちょうど止まれる所まで、一気に進む"},
                                   {"明るいマスをクリック", "1歩進む"},
                                   {"WASD・矢印", "その向きへ1歩進む"},
                                   {"右クリック・Backspace", "戻る（一気に進んだ分はまとめて）"},
                                   {"Enter", "ここに止まる（自動で止まる設定では要らない）"}};
        constexpr Line kOther[] = {{"ホイール", "進む先を選ぶ間、引いたり寄ったりする"},
                                   {"Tab", "押している間、地図を見渡す"},
                                   {"F", "CPU の番の速さを変える（ふつう・速い・とても速い）"},
                                   {"数字キー", "手札や事業を選ぶ"},
                                   {"F11", "全画面にする"},
                                   {"Esc", "一休みする"}};
        m_closeHelp = false;
        m_sound.Play(m_scene, Se::Card);
        m_help.Turn(m_scene);
        const auto page = [this](const char* title, const auto& lines, float x) {
            m_help.Write(m_scene, title, hlslpp::float2(x, -240), kPen, 1.0f, Paper::Align::Left, 0, true);
            float y = -170.0f;
            for(const Line& line : lines) {
                m_help.Write(m_scene, line.key, hlslpp::float2(x, y), kRed, 0.6f);
                m_help.Write(m_scene, line.text, hlslpp::float2(x + 14.0f, y + 30.0f), kPen, 0.54f, Paper::Align::Left, 460);
                y += 72.0f;
            }
        };
        page("進む", kMove, -520.0f);
        page("見る・選ぶ", kOther, 60.0f);
        m_help.Tape(m_scene, "閉じる（Esc）", hlslpp::float2(470, 284), 170, [this] { m_closeHelp = true; });
    }

    //----------------------------------------------------------------------------
    //! 決算の演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::PlaySettlement(const std::vector<GameEvent>& events, float& delay) {
        // 収益が入る前の額から、入った後の額へ棒を伸ばす
        struct Line {
            u32 player;
            i64 income, after;
        };
        std::vector<Line> lines;
        std::vector<u32>  order;
        i64               top = 1;
        for(const GameEvent& event : events) {
            if(event.type != EventType::YearSettled)
                continue;
            lines.push_back({event.player, event.amount, m_match->TotalAssets(event.player)});
            order.push_back(event.player);
            top = std::max(top, lines.back().after);
        }
        const auto ratio = [top](i64 amount) { return static_cast<float>(amount) / static_cast<float>(top); };
        // 年が変わった後に演出するので、決算した年は1つ前（最後の年は変わらない）
        const MatchState& state = m_match->State();
        const i32         year  = state.phase == Phase::MatchEnd || state.phase == Phase::AwaitFarewell ? state.year : state.year - 1;
        m_sequencer.Schedule(delay, [this, lines, order, ratio, year] {
            m_panel.Clear(m_scene);
            std::vector<LedgerView::Entry> entries;
            for(const u32 player : order) entries.push_back({m_match->State().players[player].name, PlayerColor(player), "済"});
            m_ledger.Open(m_scene, std::to_string(year) + "年目の決算", "一年の実り", m_worldRatio, entries);
            for(std::size_t i = 0; i < lines.size(); ++i)
                m_ledger.SetRow(m_scene, i, "総資産 " + Money(lines[i].after - lines[i].income), ratio(lines[i].after - lines[i].income), false);
            m_hud.Say("一年の実りを数える");
            m_sound.Play(m_scene, Se::Result);
        });
        delay += 1.6f;
        for(std::size_t i = 0; i < lines.size(); ++i) {
            m_sequencer.Schedule(delay, [this, line = lines[i], i, ratio] {
                m_ledger.SetRow(m_scene, i, "総資産 " + Money(line.after) + "　（収益 +" + Money(line.income) + "）", ratio(line.after), true);
                if(line.income > 0)
                    m_sound.Play(m_scene, Se::Gain);
            });
            delay += 0.8f;
        }
        delay += 1.8f;
        m_sequencer.Schedule(delay, [this] { m_ledger.Close(m_scene); });
    }

    //----------------------------------------------------------------------------
    //! 結果発表の演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::PlayResult(float& delay) {
        std::vector<u32> order;
        for(u32 i = 0; i < m_match->State().players.size(); ++i) {
            order.push_back(i);
            Tsukino::Core::Log::Info("Result: player " + std::to_string(i + 1) + " total " + std::to_string(m_match->TotalAssets(i)));
        }
        std::stable_sort(order.begin(), order.end(), [this](u32 a, u32 b) { return m_match->TotalAssets(a) > m_match->TotalAssets(b); });
        const i64 top = std::max<i64>(1, m_match->TotalAssets(order.front()));
        m_sequencer.Schedule(delay, [this, order] {
            std::vector<LedgerView::Entry> entries;
            for(std::size_t i = 0; i < order.size(); ++i) entries.push_back({m_match->State().players[order[i]].name, PlayerColor(order[i]), std::to_string(i + 1) + "位"});
            m_ledger.Open(m_scene, "旅の終わり", std::to_string(m_match->State().year) + "年の旅の記録", m_worldRatio, entries);
            m_hud.Say("復興の旅は終わった");
            m_sound.Play(m_scene, Se::Event);
        });
        delay += 1.6f;
        // 下の順位から明かす
        for(std::size_t i = order.size(); i-- > 0;) {
            const i64 assets = m_match->TotalAssets(order[i]);
            m_sequencer.Schedule(delay, [this, i, assets, top] {
                m_ledger.SetRow(m_scene, i, "総資産 " + Money(assets), static_cast<float>(assets) / static_cast<float>(top), true);
                m_sound.Play(m_scene, i == 0 ? Se::Torch : Se::Gain);
            });
            delay += 1.0f;
        }
        m_sequencer.Schedule(delay, [this, name = m_match->State().players[order.front()].name] { m_hud.Say("世界をもっとも照らしたのは " + name); });
        delay += 0.5f;
    }

    //----------------------------------------------------------------------------
    //! コマ・カメラ・遺産の名前を動かします。
    //----------------------------------------------------------------------------
    void BoardScene::Animate(float deltaTime) {
        using Tsukino::Core::Math::Easing::Damp;
        auto&       registry = m_scene.GetRegistry();
        const auto& input    = *GetEngineContext(m_scene).inputSystem;

        const float far = m_data.IsEarth() ? std::max(1.0f, float(registry.GetComponent<TransformComponent>(m_camera).position.y) / 75.0f) : 1.0f;
        for(u32 i = 0; i < m_pawns.size(); ++i) {
            // 同じマスのコマが重ならないように、人ごとに置く位置をずらす
            const auto     sharing = std::count(m_shownNodes.begin(), m_shownNodes.end(), m_shownNodes[i]);
            const float    spread  = sharing > 1 ? 0.42f * far : 0.0f;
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
            transform.position = std::abs(dx) > m_world.Width() * 0.5f
                                     ? target
                                     : hlslpp::float3(Damp(float(transform.position.x), float(target.x), 11.0f, deltaTime),
                                                      Damp(float(transform.position.y), float(target.y), 18.0f, deltaTime),
                                                      Damp(float(transform.position.z), float(target.z), 11.0f, deltaTime));
            // 高くから見渡すときは、コマを大きくする
            transform.scale = hlslpp::float3(far, far, far);
            transform.dirty = true;
        }

        // 忘却の影は、憑いた人の後ろに揺れながら付いていく
        registry.GetComponent<ModelComponent>(m_shadow).visible = m_shownShadow >= 0;
        if(m_shownShadow >= 0) {
            const hlslpp::float3 pawn   = registry.GetComponent<TransformComponent>(m_pawns[m_shownShadow]).position;
            auto&                shadow = registry.GetComponent<TransformComponent>(m_shadow);
            const float          sway   = std::sin(m_time * 2.2f);
            const float          x      = float(pawn.x) + 0.75f + sway * 0.12f;
            const float          z      = float(pawn.z) + 0.2f;
            // 遠くの人へ移るときは、世界を横切らせない
            const bool  jump = std::abs(x - float(shadow.position.x)) + std::abs(z - float(shadow.position.z)) > 12.0f;
            const float y   = float(pawn.y) + 0.35f + std::sin(m_time * 3.1f) * 0.1f;
            shadow.position = jump ? hlslpp::float3(x, y, z)
                                  : hlslpp::float3(Damp(float(shadow.position.x), x, 4.0f, deltaTime), y, Damp(float(shadow.position.z), z, 4.0f, deltaTime));
            shadow.scale    = hlslpp::float3(1.0f + sway * 0.06f, 1.0f - sway * 0.06f, 1.0f + sway * 0.06f);
            shadow.dirty    = true;
        }

        // Tab の間は、後ろの世界が見えるように成績表を画面の外へ逃がす
        m_ledger.Update(m_scene, input.IsKeyDown(KeyCode::Tab), deltaTime);
        m_panel.Animate(m_scene, deltaTime);

        // サイコロは、画面の中央より少し手前に転がす
        if(!m_paused) {
            const float x = float(m_focus.x) + 3.0f, z = float(m_focus.z) - 2.6f;
            m_dice.Update(m_scene, hlslpp::float3(x, m_world.Height(x, z), z), deltaTime * (m_rolling ? 1.0f : PlaySpeed(m_shownPlayer)));
        }

        // 灯は明滅させる
        const float flicker = std::sin(m_time * 3.0f);
        SetColor(m_nodes[m_shownTorch], kGold, 1.6f + flicker * 0.6f);
        auto& beam    = registry.GetComponent<TransformComponent>(m_beam);
        beam.position = m_nodePositions[m_shownTorch];
        beam.scale    = hlslpp::float3(1.0f + flicker * 0.08f, 1.0f, 1.0f + flicker * 0.08f) * hlslpp::float1(far);
        beam.dirty    = true;

        AnimateRestoration(deltaTime);
        AnimateCamera(deltaTime);
        AnimateReachable();
        PlaceLabels();
        m_hud.SetCurrent(m_shownPlayer);
        m_hud.Update(m_scene, m_zoom, deltaTime);
    }

    //----------------------------------------------------------------------------
    //! 遺産の見た目を、修復度に近づけます。
    //----------------------------------------------------------------------------
    void BoardScene::AnimateRestoration(float deltaTime) {
        using Tsukino::Core::Math::Easing::Damp;
        auto& registry = m_scene.GetRegistry();
        float sum      = 0.0f;
        int   normal   = 0;
        bool  changed  = false;
        for(std::size_t i = 0; i < m_landmarks.size(); ++i) {
            LandmarkView& view = m_landmarks[i];
            normal += view.kind == HeritageKind::Normal ? 1 : 0;
            const float before = view.shown;
            view.shown = Damp(view.shown, view.target, 1.6f, deltaTime);
            // 追いついた物は止めて、絵の描き直しを休む
            if(std::abs(view.shown - view.target) < 0.0005f)
                view.shown = view.target;
            changed |= view.shown != before;
            if(view.bloom > 0.0f) {
                view.bloom = std::max(0.0f, view.bloom - deltaTime / 3.5f);
                changed    = true;
            }
            const float p = view.shown;
            sum += p;
            // 点光源は数に限りがあるので、見ている所の近くだけ灯す
            auto& light     = registry.GetComponent<PointLightComponent>(view.light);
            light.intensity = std::clamp((p - 0.6f) / 0.4f, 0.0f, 1.0f) * 8.0f;
            // 待つ地には、訪れた人が置いた灯がともる
            if(view.kind == HeritageKind::Waiting && m_visited[i])
                light.intensity = 6.0f;
            light.enabled   = false;
            if(light.intensity > 0.0f) {
                const hlslpp::float3 offset = registry.GetComponent<TransformComponent>(view.light).position - m_focus;
                light.enabled               = std::abs(float(offset.x)) < 32.0f && std::abs(float(offset.z)) < 24.0f;
            }
            if(p == before && deltaTime > 0.0f)
                continue;

            // 崩れた建物が立ち上がりながら、色 → 緑 → 明かり の順に戻る
            auto& building = registry.GetComponent<TransformComponent>(view.building);
            building.scale = hlslpp::float3(1.0f, view.kind == HeritageKind::Normal ? 0.4f + 0.6f * p : 1.0f, 1.0f);
            building.dirty = true;

            const float green = std::clamp((p - 0.25f) / 0.5f, 0.0f, 1.0f);
            auto&       grove = registry.GetComponent<TransformComponent>(view.grove);
            grove.scale       = hlslpp::float3(1.0f, std::max(green, 0.01f), 1.0f);
            grove.dirty       = true;
            registry.GetComponent<ModelComponent>(view.grove).visible = green > 0.02f && registry.GetComponent<ModelComponent>(view.building).visible;
        }
        if(changed)
            PaintColor();
        m_worldRatio = sum / static_cast<float>(std::max(normal, 1));
        m_hud.SetWorld(m_scene, m_worldRatio);
    }

    //----------------------------------------------------------------------------
    //! 色を戻す絵を描き直します。
    //----------------------------------------------------------------------------
    void BoardScene::PaintColor() {
        // 遺産ごとの「戻しきれずに残る割合」を掛け合わせると、重なった所に継ぎ目が出ない
        m_faded.assign(static_cast<size_t>(m_maskWidth) * m_maskHeight, 1.0f);
        const float cellX = m_world.Width() / static_cast<float>(m_maskWidth), cellZ = m_world.Depth() / static_cast<float>(m_maskHeight);
        // 遺産が込み合う地図では、1つで戻る範囲を狭くする
        const float reach = std::clamp(std::sqrt(28.0f / static_cast<float>(m_landmarks.size())), 0.5f, 1.0f);
        for(u32 i = 0; i < m_landmarks.size(); ++i) {
            const float p = m_landmarks[i].shown;
            if(p <= 0.001f && !m_visited[i] && m_landmarks[i].bloom <= 0.0f)
                continue;
            // 季節の恵みは、広がってから元へ戻る
            const float bloom    = std::sin(m_landmarks[i].bloom * 3.14159265f);
            const float radius   = 4.0f + 12.0f * reach * std::sqrt(p) + (m_visited[i] ? 2.0f : 0.0f) + 14.0f * bloom;
            const float strength = std::max(bloom, p <= 0.001f ? (m_visited[i] ? 0.45f : 0.0f) : std::min(1.0f, p * 40.0f) * std::min(1.0f, 0.5f + p * 2.0f));    // 最初の1件でも、はっきり変わる
            const float x        = float(m_buildingSpots[i].x) + m_world.Width() * 0.5f;
            const float z        = float(m_buildingSpots[i].z) + m_world.Depth() * 0.5f;
            const int   left = std::max(0, static_cast<int>((x - radius) / cellX)), right = std::min(static_cast<int>(m_maskWidth) - 1, static_cast<int>((x + radius) / cellX));
            const int   top = std::max(0, static_cast<int>((z - radius) / cellZ)), bottom = std::min(static_cast<int>(m_maskHeight) - 1, static_cast<int>((z + radius) / cellZ));
            for(int r = top; r <= bottom; ++r) {
                for(int c = left; c <= right; ++c) {
                    const float dx = (static_cast<float>(c) + 0.5f) * cellX - x, dz = (static_cast<float>(r) + 0.5f) * cellZ - z;
                    const float t      = std::clamp((radius - std::sqrt(dx * dx + dz * dz)) / (radius * 0.6f), 0.0f, 1.0f);
                    const float inside = t * t * (3.0f - 2.0f * t);
                    m_faded[static_cast<size_t>(r) * m_maskWidth + static_cast<size_t>(c)] *= 1.0f - inside * strength;
                }
            }
        }
        m_maskPixels.resize(m_faded.size());
        for(size_t i = 0; i < m_faded.size(); ++i) m_maskPixels[i] = static_cast<Tsukino::u8>((1.0f - m_faded[i]) * 255.0f + 0.5f);
        GetEngineContext(m_scene).renderer->GetResources().UpdateTexture(m_colorMask, 0, 0, m_maskWidth, m_maskHeight, m_maskPixels.data(), m_maskWidth);
    }

    //----------------------------------------------------------------------------
    //! シーンを終えます。
    //----------------------------------------------------------------------------
    void BoardScene::OnExit() {
        m_sequencer.Clear();
        GetEngineContext(m_scene).renderer->GetResources().DestroyTexture(m_colorMask);
        m_colorMask = {};
    }

    //----------------------------------------------------------------------------
    //! 進む先がすべて入る、見渡し方を求めます。
    //----------------------------------------------------------------------------
    hlslpp::float3 BoardScene::FitReachable(const hlslpp::float3& page) const {
        constexpr float kHalfWidth = 118.0f, kHalfDepth = 60.0f;    // 高さの倍率 1 で、手帳に隠れずに見える範囲の半分
        constexpr float kMaxHeight = 4.2f;                          // これより高いと、遠くが描かれなくなる
        const auto&     here       = m_nodePositions[m_match->Current().node];
        float           left = float(here.x), right = left, front = float(here.z), behind = front;
        bool            outside = false;
        for(const u32 node : Targets()) {
            const float x = float(m_nodePositions[node].x), z = float(m_nodePositions[node].z);
            left    = std::min(left, x);
            right   = std::max(right, x);
            front   = std::min(front, z);
            behind  = std::max(behind, z);
            outside = outside || std::abs(x - float(page.x)) > kHalfWidth * float(page.y) || std::abs(z - float(page.z)) > kHalfDepth * float(page.y);
        }
        if(!outside)
            return page;
        const float fit = std::max((right - left) * 0.5f / kHalfWidth, (behind - front) * 0.5f / kHalfDepth);
        const float height = std::clamp(fit, std::min(float(page.y), kMaxHeight), kMaxHeight);
        return hlslpp::float3((left + right) * 0.5f, height, (front + behind) * 0.5f - 10.0f * height);    // 下は手帳に隠れるので、上へ寄せる
    }

    //----------------------------------------------------------------------------
    //! 進む先のどれかが、画面の外か、紙の下に隠れているかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsTargetHidden() {
        auto&                registry = m_scene.GetRegistry();
        EngineContext&       context  = GetEngineContext(m_scene);
        const auto&          lens     = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));
        const auto           targets = Targets();
        return std::any_of(targets.begin(), targets.end(), [&](u32 node) {
            // 地図の反対の端や、空路のはるか先は、少し引いただけでは入らない
            const hlslpp::float3 away = m_nodePositions[node] - m_focus;
            if(std::abs(float(away.x)) > 60.0f || std::abs(float(away.z)) > 40.0f)
                return false;
            hlslpp::float2 pixel(0, 0);
            if(!CameraUtility::WorldToScreenPoint(lens, m_nodePositions[node], screen, pixel))
                return true;
            // 紙は画面の端に寄せてあるので、端からの距離で比べる
            const auto  at     = GetUICanvas(registry).ToUI(pixel);
            const auto  corner = GetUICanvas(registry).ToUI(hlslpp::float2(0, 0));
            const float left = float(at.x - corner.x), right = 1280.0f - float(corner.x) - float(at.x);
            const float top = float(at.y - corner.y), bottom = 720.0f - float(corner.y) - float(at.y);
            return left < 40.0f || right < 40.0f || top < 50.0f || bottom < 135.0f || (left < 330.0f && top < 480.0f);
        });
    }

    //----------------------------------------------------------------------------
    //! 明るいマスと旗を、引いて見ても狙える大きさにし、選んでいる道を光らせます。
    //----------------------------------------------------------------------------
    void BoardScene::AnimateReachable() {
        constexpr float kSmallest = 11.0f;    // 引いても保つ、マスの半径（高さ720の画面での画素）
        auto&           registry  = m_scene.GetRegistry();
        const auto      resize    = [&](u32 node, float scale) {
            auto& tile = registry.GetComponent<TransformComponent>(m_nodes[node]);
            tile.scale = hlslpp::float3(scale, scale, scale);
            tile.dirty = true;
        };
        for(const u32 node : m_enlarged) {
            resize(node, 1.0f);
            if(node != m_shownTorch)
                UpdateNodeColor(node);
        }
        m_enlarged.clear();
        for(const Entity flag : m_flags) registry.GetComponent<ModelComponent>(flag).visible = false;
        if(m_paused || m_sequencer.IsBusy() || !IsChoosingWay())
            return;
        const auto&          lens    = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float3 eye     = registry.GetComponent<TransformComponent>(m_camera).position;
        const i32            hovered = m_hud.IsPointed(m_scene) ? -1 : PickTarget();
        const float          pixel   = std::tan(lens.fov * 3.14159f / 360.0f) / 360.0f;    // 距離 1 での、1画素の大きさ
        for(const auto& link : m_data.board.GetGraph().Links(m_match->Current().node)) {
            if(!IsReachable(link.to))
                continue;
            const float radius = m_data.board.Node(link.to).heritage >= 0 ? 0.95f : 0.55f;
            const float wanted = kSmallest * pixel * float(hlslpp::length(m_nodePositions[link.to] - eye));
            resize(link.to, std::max(1.0f, wanted / radius) * (static_cast<i32>(link.to) == hovered ? 1.35f : 1.0f));
            m_enlarged.push_back(link.to);
        }

        // 止まれるマスに、旗を立てる。真上から見ても旗と分かるように、奥へ傾けて正面を向ける
        const hlslpp::float3     toEye = eye - lens.lookAtTarget;
        const hlslpp::quaternion lean  = hlslpp::quaternion::rotation_x(0.8f * std::atan2(float(toEye.y), -float(toEye.z)));
        for(std::size_t i = 0; i < m_ways.size(); ++i) {
            constexpr float kFlagHeight = 1.76f;
            constexpr float kShortest   = 36.0f;    // 引いても保つ、旗の高さ（高さ720の画面での画素）
            if(i == m_flags.size()) {
                m_flags.push_back(CreateModel(m_scene, m_flagModel, hlslpp::float3(0, 0, 0)));
                SetColor(m_flags.back(), FromSrgb8(238, 232, 218), 0.5f);
            }
            const u32   node  = m_ways[i].back();
            const float scale = std::max(1.0f, kShortest * pixel * float(hlslpp::length(m_nodePositions[node] - eye)) / kFlagHeight) * (static_cast<i32>(node) == hovered ? 1.35f : 1.0f);
            auto&       flag  = registry.GetComponent<TransformComponent>(m_flags[i]);
            flag.position     = m_nodePositions[node] + hlslpp::float3(0, kTileHeight, 0);
            flag.scale        = hlslpp::float3(scale, scale, scale);
            flag.rotation     = lean;
            flag.dirty        = true;
            registry.GetComponent<ModelComponent>(m_flags[i]).visible = true;
        }

        // 選んでいる旗までの道を光らせる
        const auto* way = hovered >= 0 && !IsReachable(static_cast<u32>(hovered)) ? WayTo(static_cast<u32>(hovered)) : nullptr;
        if(!way)
            return;
        for(std::size_t i = 1; i < way->size(); ++i) {
            const u32   node   = (*way)[i];
            const float radius = m_data.board.Node(node).heritage >= 0 ? 0.95f : 0.55f;
            const float wanted = kSmallest * 0.6f * pixel * float(hlslpp::length(m_nodePositions[node] - eye));
            registry.GetComponent<ModelComponent>(m_nodes[node]).visible = true;
            if(node != m_shownTorch)
                UpdateNodeColor(node, true);
            if(!IsReachable(node))
                resize(node, std::max(1.15f, wanted / radius));
            m_enlarged.push_back(node);
        }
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
        const bool overview = ended || (!m_paused && !m_memoryView.IsOpen() && context.inputSystem->IsKeyDown(KeyCode::Tab));
        // 進む先を選ぶ間は、ホイールで引いたまま選べる
        if(!IsChoosingWay()) {
            m_pull   = 0.0f;
            m_pulled = false;
        } else if(!m_paused) {
            const float wheel = context.inputSystem->GetWheelDelta();
            m_pulled          = m_pulled || wheel != 0.0f;
            m_pull            = std::clamp(m_pull - wheel * kPullStep, 0.0f, 1.0f);
            // 人が動かすまでは、進む先が見えるところまで、ひとりでに少し引く
            if(!m_pulled && m_pull < kAutoPull && m_zoom > m_pull - 0.03f && m_walk.empty() && !m_sequencer.IsBusy() && IsTargetHidden())
                m_pull += deltaTime * 0.5f;
        }
        m_zoom              = Damp(m_zoom, overview ? 1.0f : m_pull, ended ? 1.2f : 6.0f, deltaTime);
        m_close             = Damp(m_close, m_panel.IsOpen() && m_match->State().phase == Phase::AwaitInvest ? 1.0f : 0.0f, 4.0f, deltaTime);

        // コマが端をまたいだときは、世界を横切らずに移す
        const hlslpp::float3 target = m_nodePositions[m_lookNode >= 0 ? static_cast<u32>(m_lookNode) : m_shownNodes[m_shownPlayer]];
        if(std::abs(float(target.x) - float(m_focus.x)) > m_world.Width() * 0.5f)
            m_focus = target;
        m_focus = hlslpp::float3(Damp(float(m_focus.x), float(target.x), 4.0f, deltaTime), 0.3f, Damp(float(m_focus.z), float(target.z), 4.0f, deltaTime));

        // 投資の画面が右に出るので、寄るときは遺産を左へ寄せる
        const hlslpp::float3 subject = m_focus + hlslpp::float3(2.4f, 0.0f, 0.6f) * m_close - hlslpp::float3(0.0f, 0.0f, 2.0f) * m_lower;
        // 進む先を選ぶ間は、下が手帳に隠れるので、コマを少し上に映す
        m_lower = Damp(m_lower, IsChoosingWay() ? 1.0f : 0.0f, 4.0f, deltaTime);
        const bool           wraps   = m_data.pages.front().map.Wraps() && !m_data.IsEarth();
        const Atlas::Page&   page    = m_world.Pages()[m_world.PageAt(float(m_focus.x), float(m_focus.z))];
        hlslpp::float3       wide(page.x, page.height, page.z);
        // ひとつの世界の盤では、ホイールで引くと今いる地方を、Tab で世界全体を見せる
        if(m_data.IsEarth() && !overview)
            wide = hlslpp::float3(m_focus.x, 1.4f, m_focus.z);
        if((m_data.IsAtlas() || (m_data.IsEarth() && !overview)) && IsChoosingWay() && m_match->State().StepsLeft() > 0)
            wide = FitReachable(wide);
        const bool first = float(m_sky.y) < 0.0f || m_zoom < 0.01f;
        m_sky            = first ? wide : hlslpp::float3(Damp(float(m_sky.x), float(wide.x), 4.0f, deltaTime), Damp(float(m_sky.y), float(wide.y), 4.0f, deltaTime), Damp(float(m_sky.z), float(wide.z), 4.0f, deltaTime));
        const float          height  = float(m_sky.y);
        const hlslpp::float3 center  = wraps ? hlslpp::float3(0, 0, -4.2f) : hlslpp::float3(float(m_sky.x), 0, float(m_sky.z) - 9.0f * height);
        const hlslpp::float3 sky     = wraps ? hlslpp::float3(0, 116, -38) : hlslpp::float3(0, 186, -62) * hlslpp::float1(height);
        const hlslpp::float3 focus   = hlslpp::lerp(subject, center, hlslpp::float1(m_zoom));
        const hlslpp::float3 back    = hlslpp::lerp(hlslpp::float3(0, 17, -15), hlslpp::float3(0, 8, -9.5f), hlslpp::float1(m_close));
        auto&                eye     = registry.GetComponent<TransformComponent>(m_camera);
        auto&                lens    = registry.GetComponent<CameraComponent>(m_camera);
        eye.position      = focus + hlslpp::lerp(back, sky, hlslpp::float1(m_zoom));
        eye.dirty         = true;
        lens.lookAtTarget = focus;
        lens.dirty        = true;
        ShowNearby();
    }

    //----------------------------------------------------------------------------
    //! 遺産の名前を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::PlaceLabels() {
        auto&                registry = m_scene.GetRegistry();
        EngineContext&       context  = GetEngineContext(m_scene);
        const auto&          lens     = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));

        // 成績の本を読んでいる間は、地名を出さない
        const bool ledger = m_ledger.IsOpen() && !context.inputSystem->IsKeyDown(KeyCode::Tab);

        // 灯と進む先を先頭に、あとは番号順に場所を取る
        std::vector<u32> order = {m_shownTorch};
        const auto       isTarget = [&](u32 node) { return IsReachable(node) || WayTo(node); };
        for(u32 i = 0; i < m_labelWidths.size(); ++i) {
            if(i != m_shownTorch && isTarget(i))
                order.push_back(i);
        }
        for(u32 i = 0; i < m_labelWidths.size(); ++i) {
            if(i != m_shownTorch && !isTarget(i))
                order.push_back(i);
        }

        struct Box {
            float x, y, halfWidth;
        };
        std::vector<Box> placed;
        for(const u32 i : order) {
            // 世界全体を見渡すときは、名前で地図が埋まらないように、灯と進む先だけにする
            if(placed.size() == m_labels.size() || (m_data.IsEarth() && m_shownReach > 1.0e4f && i != m_shownTorch && !isTarget(i)))
                break;
            if(!registry.GetComponent<ModelComponent>(m_nodes[i]).visible)
                continue;
            hlslpp::float2 pixel(0, 0);
            const bool     visible  = CameraUtility::WorldToScreenPoint(lens, m_nodePositions[i] + hlslpp::float3(0, 0, -1.2f), screen, pixel);
            const auto     position = GetUICanvas(registry).ToUI(pixel);
            // 画面の端では、名前が切れないように内側へ寄せる
            const float margin = m_labelWidths[i] + 6.0f;
            const auto  corner = GetUICanvas(registry).ToUI(hlslpp::float2(0, 0));
            const float edge   = float(corner.x);
            const bool  inside = float(position.x) > edge && float(position.x) < 1280.0f - edge;
            const Box   box{inside ? std::clamp(float(position.x), edge + margin, std::max(edge + margin, 1280.0f - edge - margin)) : float(position.x), float(position.y), m_labelWidths[i]};
            // 紙の隙間から、切れた名前を覗かせない
            const float fromLeft = box.x - edge - box.halfWidth, fromTop = box.y - float(corner.y);
            const bool  covered  = ledger || (m_zoom < 0.4f && fromTop < 480.0f && fromLeft < (fromTop < 190.0f ? 320.0f : 235.0f));
            if(!visible || !inside || covered || box.y < float(corner.y) || box.y > 720.0f - float(corner.y) || std::any_of(placed.begin(), placed.end(), [&](const Box& other) {
                   return std::abs(box.x - other.x) < box.halfWidth + other.halfWidth && std::abs(box.y - other.y) < 18.0f;
               }))
                continue;
            const Entity entity = m_labels[placed.size()];
            placed.push_back(box);
            auto& font = registry.GetComponent<FontComponent>(entity);
            if(font.text != m_data.heritages.Rows()[i].name)
                font.text = m_data.heritages.Rows()[i].name;
            font.color     = i == m_shownTorch ? kGold : m_landmarks[i].kind == HeritageKind::Normal ? kPaper : kDim;
            auto& label    = registry.GetComponent<TransformComponent>(entity);
            label.position = hlslpp::float3(box.x, box.y, 0.0f);
            label.dirty    = true;
        }
        for(std::size_t i = placed.size(); i < m_labels.size(); ++i) {
            auto& label    = registry.GetComponent<TransformComponent>(m_labels[i]);
            label.position = hlslpp::float3(-1000, -1000, 0);
            label.dirty    = true;
        }
    }

    //----------------------------------------------------------------------------
    //! 光の粒を撒きます。
    //----------------------------------------------------------------------------
    void BoardScene::Sparkle(const hlslpp::float3& position, int count, const hlslpp::float4& colorA, const hlslpp::float4& colorB) {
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
        params.colorA     = colorA;
        params.colorB     = colorB;
        BurstEmitter::Emit(m_scene, m_glow, params, position + hlslpp::float3(0, 0.4f, 0), m_sparkleRandom);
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
    void BoardScene::UpdateNodeColor(u32 node, bool lit) {
        hlslpp::float4 color;
        switch(m_data.board.Node(node).type) {
            case SpaceType::Income: color = FromSrgb8(58, 96, 132); break;
            case SpaceType::Loss: color = FromSrgb8(138, 58, 46); break;
            case SpaceType::Card: color = FromSrgb8(88, 110, 60); break;
            case SpaceType::Bonus: color = FromSrgb8(86, 156, 170); break;
            case SpaceType::Event: color = FromSrgb8(112, 76, 138); break;
            case SpaceType::Heritage:
                // 修復が進むほど、灰から金へ。記憶の地と待つ地は、静かな石の色のまま
                if(m_data.heritages.Rows()[m_data.board.Node(node).heritage].kind != HeritageKind::Normal) {
                    color = FromSrgb8(78, 80, 86);
                    break;
                }
                color = hlslpp::lerp(
                    FromSrgb8(128, 124, 118), kGold, hlslpp::float1(static_cast<float>(m_match->RestorationPercent(m_data.board.Node(node).heritage)) / 100.0f));
                break;
        }
        SetColor(m_nodes[node], color, lit || IsReachable(node) ? 1.5f : 0.0f);
    }

    //----------------------------------------------------------------------------
    //! マスの名前を返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::NodeName(u32 node) const {
        const i32 heritage = m_data.board.Node(node).heritage;
        return heritage >= 0 ? m_data.heritages.Rows()[heritage].name : m_data.board.Node(node).id;
    }

}    // namespace LostHeritage
