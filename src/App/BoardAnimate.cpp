//----------------------------------------------------------------------------
//! @file   BoardAnimate.cpp
//! @brief  盤面のシーンの実装（動き・カメラ・名札）
//----------------------------------------------------------------------------
#include "App/BoardSceneParts.hpp"

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace BoardSceneParts;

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
            // 並んで立つときや山を越えるときに、足元が地面に埋まらないようにする
            const auto ground = [&](const hlslpp::float3& at) { return m_world.Highest(float(at.x), float(at.z), 0.4f * far) + 0.02f; };
            target.y          = std::max(float(target.y), ground(target)) + lift;
            // 地図の端をまたぐときは、世界を横切らせずに反対の端へ移す
            transform.position = std::abs(dx) > m_world.Width() * 0.5f
                                     ? target
                                     : hlslpp::float3(Damp(float(transform.position.x), float(target.x), 11.0f, deltaTime),
                                                      Damp(float(transform.position.y), float(target.y), 18.0f, deltaTime),
                                                      Damp(float(transform.position.z), float(target.z), 11.0f, deltaTime));
            transform.position.y = std::max(float(transform.position.y), ground(transform.position));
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
            // 育つほど大きくなる（濃い影は1.35倍、大いなる影は1.8倍）
            m_shadowSize    = Damp(m_shadowSize, m_shownShadowLevel >= 2 ? 1.8f : m_shownShadowLevel == 1 ? 1.35f : 1.0f, 3.0f, deltaTime);
            shadow.scale    = hlslpp::float3(1.0f + sway * 0.06f, 1.0f - sway * 0.06f, 1.0f + sway * 0.06f) * m_shadowSize;
            shadow.dirty    = true;
        }

        // 見渡す操作の間は、後ろの世界が見えるように成績表を画面の外へ逃がす
        m_ledger.Update(m_scene, Controls::Get().IsDown(input, Act::Overview), deltaTime);
        m_panel.Animate(m_scene, deltaTime);

        // サイコロは、画面の中央より少し手前に転がす
        if(!m_paused) {
            const float x = float(m_focus.x) + 3.0f, z = float(m_focus.z) - 2.6f;
            m_dice.Update(m_scene, hlslpp::float3(x, m_world.Highest(x, z, 1.0f), z), deltaTime * (m_rolling ? 1.0f : PlaySpeed(m_shownPlayer)));
        }

        // 灯は明滅させる。灯を決める演出の間は、光っている候補に柱を立てる。着いたときは柱を太く高く伸ばす
        const float flicker = std::sin(m_time * 3.0f);
        const u32   lit     = m_torchFlash >= 0 ? static_cast<u32>(m_torchFlash) : m_shownTorch;
        m_beamBoost         = std::max(0.0f, m_beamBoost - deltaTime * (m_arrival >= 0.0f ? 0.15f : 0.8f));
        SetColor(m_nodes[lit], kGold, 1.6f + flicker * 0.6f + m_beamBoost * 2.0f);
        SetColor(m_beam, kGold, 1.0f + m_beamBoost * 2.5f);
        auto& beam    = registry.GetComponent<TransformComponent>(m_beam);
        beam.position = m_nodePositions[lit];
        beam.scale    = hlslpp::float3((1.0f + flicker * 0.08f) * (1.0f + m_beamBoost * 1.6f), 1.0f + m_beamBoost * 1.2f, (1.0f + flicker * 0.08f) * (1.0f + m_beamBoost * 1.6f)) * hlslpp::float1(far);
        beam.dirty    = true;

        AnimateRestoration(deltaTime);
        MoveCursor(deltaTime);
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
        const i32            hovered = m_cursorPick >= 0 ? m_cursorPick : m_aim >= 0 ? m_aim : !Controls::Get().UsesKeyboard() || Controls::Get().ShowsPad() || m_hud.IsPointed(m_scene) ? -1 : PickTarget();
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
            // 選んでいる旗は、弾みながら左右に揺れる
            const bool  chosen = static_cast<i32>(node) == hovered;
            const float hop    = chosen ? std::abs(std::sin(m_time * 5.0f)) * 0.3f * scale : 0.0f;
            const float swing  = chosen ? std::sin(m_time * 5.0f) * 0.22f : 0.0f;
            flag.position      = m_nodePositions[node] + hlslpp::float3(0, kTileHeight + hop, 0);
            flag.scale        = hlslpp::float3(scale, scale, scale);
            flag.rotation     = hlslpp::mul(hlslpp::quaternion::rotation_z(swing), lean);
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

        // 見渡す操作の間と試合の終わりは世界全体を見渡す。投資するときは遺産に寄る
        const bool ended    = !m_sequencer.IsBusy() && m_match->State().phase == Phase::MatchEnd;
        const bool overview = ended || (!m_paused && !m_memoryView.IsOpen() && Controls::Get().IsDown(*context.inputSystem, Act::Overview));
        // 進む先を選ぶ間は、ホイールか右スティックで引いたまま選べる
        if(!IsChoosingWay()) {
            m_pull   = 0.0f;
            m_pulled = false;
        } else if(!m_paused) {
            const float wheel = (Controls::Get().UsesKeyboard() ? context.inputSystem->GetWheelDelta() : 0.0f) + Controls::Get().Zoom(*context.inputSystem) * deltaTime * 1.2f / kPullStep;
            if(wheel != 0.0f && m_frameNode >= 0) {
                // 旗に合わせた画角から、そのまま続けて引いたり寄ったりする
                const float sky = m_data.pages.front().map.Wraps() && !m_data.IsEarth() ? 116.0f : 186.0f * std::max(0.2f, float(m_sky.y));
                m_pull          = std::clamp((float(FrameBack(m_frameFar).y) - 17.0f) / (sky - 17.0f), 0.0f, 1.0f);
                m_frameNode     = -1;
            }
            m_pulled          = m_pulled || wheel != 0.0f;
            m_pull            = std::clamp(m_pull - wheel * kPullStep, 0.0f, 1.0f);
            // 人が動かすまでは、進む先が見えるところまで、ひとりでに少し引く
            if(!m_pulled && m_frameNode < 0 && m_frame < 0.05f && m_pull < kAutoPull && m_zoom > m_pull - 0.03f && m_walk.empty() && !m_sequencer.IsBusy() && IsTargetHidden())
                m_pull += deltaTime * 0.5f;
        }
        // 灯を決める演出の間は、候補が見えるように少し引く
        m_zoom              = Damp(m_zoom, overview ? 1.0f : std::max(m_pull, m_torchShow ? 0.35f : 0.0f), ended ? 1.2f : 6.0f, deltaTime);
        m_close             = Damp(m_close, m_panel.IsOpen() && m_match->State().phase == Phase::AwaitInvest ? 1.0f : 0.0f, 4.0f, deltaTime);

        // コマが端をまたいだときは、世界を横切らずに移す
        // カーソルで選ぶ間は、カーソルを追う
        const hlslpp::float3 target = m_lookNode >= 0 ? m_nodePositions[static_cast<u32>(m_lookNode)] : m_cursorOn ? m_cursor : m_nodePositions[m_shownNodes[m_shownPlayer]];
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
        // ひとつの世界の盤では、ホイールで引くと今いる地方を、見渡す操作で世界全体を見せる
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
        // 旗を選んだら、コマと旗がちょうど入る所へ動く。旗を替えたときは、今の画角から続けて動く
        if(m_frameNode >= 0) {
            const hlslpp::float3 fit   = FitFlag(static_cast<u32>(m_frameNode));
            const bool           fresh = m_frame < 0.01f;
            m_frameAt  = fresh ? hlslpp::float3(fit.x, 0.0f, fit.z) : hlslpp::float3(Damp(float(m_frameAt.x), float(fit.x), 5.0f, deltaTime), 0.0f, Damp(float(m_frameAt.z), float(fit.z), 5.0f, deltaTime));
            m_frameFar = fresh ? float(fit.y) : Damp(m_frameFar, float(fit.y), 5.0f, deltaTime);
        }
        m_frame = Damp(m_frame, m_frameNode >= 0 && !overview ? 1.0f : 0.0f, 5.0f, deltaTime);
        auto&                eye     = registry.GetComponent<TransformComponent>(m_camera);
        auto&                lens    = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float3 stand   = focus + hlslpp::lerp(back, sky, hlslpp::float1(m_zoom));
        const hlslpp::float3 framed  = m_frame > 0.001f ? m_frameAt + FrameBack(m_frameFar) : stand;
        eye.position      = hlslpp::lerp(stand, framed, hlslpp::float1(m_frame));
        eye.dirty         = true;
        lens.lookAtTarget = m_frame > 0.001f ? hlslpp::lerp(focus, m_frameAt, hlslpp::float1(m_frame)) : focus;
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
        const bool ledger = m_ledger.IsOpen() && !Controls::Get().IsDown(*context.inputSystem, Act::Overview);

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
        PlaceTorchMark();
    }

    //----------------------------------------------------------------------------
    //! 灯が画面の外にあるとき、画面の端にその向きを示す印を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::PlaceTorchMark() {
        auto&                registry = m_scene.GetRegistry();
        EngineContext&       context  = GetEngineContext(m_scene);
        const auto&          lens     = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));
        auto&                mark = registry.GetComponent<TransformComponent>(m_torchMark);
        hlslpp::float2       pixel(0, 0);
        const bool           front  = CameraUtility::WorldToScreenPoint(lens, m_nodePositions[m_shownTorch], screen, pixel);
        const auto           at     = GetUICanvas(registry).ToUI(pixel);
        const auto           corner = GetUICanvas(registry).ToUI(hlslpp::float2(0, 0));
        // 紙と重ならないよう、左の紙の幅と下の手帳の高さだけ内側を、見えている範囲とする
        const float left = float(corner.x) + 390.0f, right = 1280.0f - float(corner.x) - 70.0f;
        const float top = float(corner.y) + 40.0f, bottom = 720.0f - float(corner.y) - 150.0f;
        const float x = float(at.x), y = float(at.y);
        const bool  hidden = m_ledger.IsOpen() || m_panel.IsOpen() || m_match->State().phase == Phase::MatchEnd;
        if(hidden || (front && x > left && x < right && y > top && y < bottom)) {
            mark.position = hlslpp::float3(-1000, -1000, 0);
            mark.dirty    = true;
            return;
        }
        // 画面の真ん中から灯への向き（カメラの後ろなら逆になる）
        const float cx = (left + right) * 0.5f, cy = (top + bottom) * 0.5f;
        float       dx = (x - cx) * (front ? 1.0f : -1.0f), dy = (y - cy) * (front ? 1.0f : -1.0f);
        if(std::abs(dx) < 1e-3f && std::abs(dy) < 1e-3f)
            dy = -1.0f;
        // 向きを4つに分けて矢印を選ぶ（斜めの矢印は字の形に無い）。印は縁に置くので、どちらへ行けばよいかは位置でもわかる
        static const char* const kArrows[4] = {"→", "↓", "←", "↑"};
        const float              angle      = std::atan2(dy, dx);
        const int                sector     = (static_cast<int>(std::lround(angle / (3.14159265f / 2.0f))) + 4) % 4;
        // 範囲の縁まで伸ばす
        const float scale = std::min(std::abs(dx) > 1e-3f ? ((dx > 0 ? right : left) - cx) / dx : 1e9f, std::abs(dy) > 1e-3f ? ((dy > 0 ? bottom : top) - cy) / dy : 1e9f);
        const std::string distance = std::to_string(m_data.board.Distance(m_match->Current().node, m_shownTorch));
        const std::string text     = dx < 0 ? std::string(kArrows[sector]) + " 灯 " + distance : "灯 " + distance + " " + kArrows[sector];
        auto&             font     = registry.GetComponent<FontComponent>(m_torchMark);
        if(font.text != text)
            font.text = text;
        mark.position = hlslpp::float3(cx + dx * scale, cy + dy * scale + std::sin(m_time * 4.0f) * 2.0f, 0.0f);
        mark.dirty    = true;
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
    //! 事業を持つ人の色の旗を、遺産の建物の脇に立て直します。
    //----------------------------------------------------------------------------
    void BoardScene::UpdateOwnerFlags() {
        auto&       registry = m_scene.GetRegistry();
        std::size_t used     = 0;
        const auto  plant    = [&](const hlslpp::float3& at, u32 owner, float size, float turn) {
            if(used == m_ownerFlags.size())
                m_ownerFlags.push_back(CreateModel(m_scene, m_flagModel, hlslpp::float3(0, 0, 0)));
            const Entity flag = m_ownerFlags[used++];
            SetColor(flag, PlayerColor(owner), 0.35f);
            auto& transform    = registry.GetComponent<TransformComponent>(flag);
            transform.position = at;
            transform.scale    = hlslpp::float3(size, size, size);
            transform.rotation = hlslpp::quaternion::rotation_y(turn);
            transform.dirty    = true;
            registry.GetComponent<ModelComponent>(flag).visible = true;
        };
        const auto& owners = m_match->State().owners;
        for(u32 h = 0; h < owners.size(); ++h) {
            // 持ち主ごとに1本。1人で全部持てば、大きな旗を1本
            std::vector<u32> holders;
            for(const i32 owner : owners[h]) {
                if(owner >= 0 && std::find(holders.begin(), holders.end(), static_cast<u32>(owner)) == holders.end())
                    holders.push_back(static_cast<u32>(owner));
            }
            if(holders.empty())
                continue;
            const bool sole = holders.size() == 1 && std::all_of(owners[h].begin(), owners[h].end(), [](i32 owner) { return owner >= 0; });
            // 建物の手前（カメラの側）の地面に、横に並べて立てる
            const auto ground = [&](float dx, float dz) {
                const float x = float(m_buildingSpots[h].x) + dx, z = float(m_buildingSpots[h].z) + dz;
                return hlslpp::float3(x, std::max(m_world.Highest(x, z, 0.2f), float(m_nodePositions[h].y)), z);
            };
            if(sole) {
                plant(ground(-1.7f, -1.1f), holders.front(), 1.1f, 0.3f);
                continue;
            }
            std::sort(holders.begin(), holders.end());
            for(std::size_t k = 0; k < holders.size(); ++k) plant(ground(-1.9f + static_cast<float>(k) * 0.55f, -1.3f), holders[k], 0.7f, 0.15f * static_cast<float>(k));
        }
        for(std::size_t i = used; i < m_ownerFlags.size(); ++i) registry.GetComponent<ModelComponent>(m_ownerFlags[i]).visible = false;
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
            case SpaceType::Leap: color = FromSrgb8(226, 226, 232); break;    // 雲の白
            case SpaceType::Heritage:
                // 遺産のマスは石の色のまま（金色は灯だけに使う。修復は建物の色と、持ち主の旗で見せる）。記憶の地と待つ地は、暗い石の色
                color = m_data.heritages.Rows()[m_data.board.Node(node).heritage].kind != HeritageKind::Normal ? FromSrgb8(78, 80, 86) : FromSrgb8(128, 124, 118);
                break;
        }
        SetColor(m_nodes[node], color, lit || IsReachable(node) ? 1.5f : 0.0f);
    }

}    // namespace LostHeritage
