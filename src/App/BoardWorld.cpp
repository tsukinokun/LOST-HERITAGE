//----------------------------------------------------------------------------
//! @file   BoardWorld.cpp
//! @brief  盤面のシーンの実装（地形・航路・遺産の建物・色）
//----------------------------------------------------------------------------
#include "App/BoardSceneParts.hpp"

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace BoardSceneParts;

    //----------------------------------------------------------------------------
    //! 地図・マス・コマを置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateBoard() {
        const Board& board = m_data.board;
        m_glow          = LoadAsset(m_scene, "Assets/World/Glow.png");
        m_nodePositions = m_world.Load(m_data);
        // 建物の足元もならしてから、地面・航路・マスを作る。ならした分、マスも下げる
        PlaceBuildings();
        for(u32 i = 0; i < board.NodeCount(); ++i) {
            if(board.Node(i).heritage >= 0)
                m_world.Flatten(float(m_buildingSpots[i].x), float(m_buildingSpots[i].z), kBuildingFoot * 3.0f);
        }
        for(u32 i = 0; i < board.NodeCount(); ++i) {
            if(board.Node(i).page >= 0)
                m_nodePositions[i].y = m_world.Highest(float(m_nodePositions[i].x), float(m_nodePositions[i].z), WorldMap::kTileFoot) + 0.02f;
        }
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
        // 進む先を選ぶカーソルの輪
        m_cursorMark = CreateModel(m_scene, CreateModelAsset(m_scene, "cursor", Landmarks::BuildTile(0.7f), toon), hlslpp::float3(0, 0, 0));
        m_scene.GetRegistry().GetComponent<ModelComponent>(m_cursorMark).visible = false;
        m_scene.GetRegistry().GetComponent<ModelComponent>(m_cursorMark).opacity = 0.75f;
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
        // 旗に合わせて引いている間は、その画角に入る所を見せる
        const bool           framed = m_frame > 0.03f;
        const bool           wide   = !framed && m_zoom > 0.03f;
        const float          reach  = framed ? 40.0f * std::ceil((40.0f + m_frameFar * 0.8f) / 40.0f) : wide ? 150.0f : 52.0f;
        const hlslpp::float3 at     = framed ? m_frameAt : m_focus;
        const float          moved  = std::abs(float(at.x - m_shownFocus.x)) + std::abs(float(at.z - m_shownFocus.z));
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
        m_shownFocus          = at;
        m_shownReach          = reach;
        auto&             registry = m_scene.GetRegistry();
        const std::size_t current  = m_world.PageAt(float(m_focus.x), float(m_focus.z));
        const float       centerX  = wide ? m_world.Pages()[current].x : float(at.x);
        const float       centerZ  = wide ? m_world.Pages()[current].z : float(at.z);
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
            const HeritageData& heritage = m_data.heritages.Rows()[i];
            hlslpp::float3 position = m_buildingSpots[i];
            position.y              = m_world.Highest(float(position.x), float(position.z), kBuildingFoot) + 0.02f;    // 床が地面と同じ高さに重なると、ちらつく
            // 海辺や谷の縁では、低い側にすき間が見えるので台を付ける
            bool steep = false;
            for(int turn = 0; turn < 8; ++turn) {
                const float angle = static_cast<float>(turn) * 0.7853982f;
                steep             = steep || float(position.y) - m_world.Height(float(position.x) + std::cos(angle) * kBuildingFoot, float(position.z) + std::sin(angle) * kBuildingFoot) > 0.08f;
            }
            const Landmarks::Landmark landmark = Landmarks::Build(heritage.shape, steep);
            MaterialData              stone;
            stone.baseColor = landmark.color;
            stone.roughness = 1.0f;
            stone.specular  = 0.05f;
            LandmarkView view;
            view.building = CreateModel(m_scene, CreateModelAsset(m_scene, (steep ? "footing_" : "landmark_") + Landmarks::ShapeOf(heritage.shape), landmark.mesh, stone), position);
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

}    // namespace LostHeritage
