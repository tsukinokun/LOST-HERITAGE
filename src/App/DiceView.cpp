//----------------------------------------------------------------------------
//! @file   DiceView.cpp
//! @brief  盤の上で転がるサイコロの実装
//----------------------------------------------------------------------------
#include "App/DiceView.hpp"

#include <Tsukino/BuiltIn/ECS/Component/ModelComponent.hpp>
#include <Tsukino/BuiltIn/ECS/Component/TransformComponent.hpp>
#include <Tsukino/Core/Math/Color.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>
#include <Tsukino/GraphicsCommon/Material/MaterialData.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float3;
    using hlslpp::quaternion;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::GraphicsCommon::MaterialData;
    using Tsukino::GraphicsCommon::MeshBuilder;
    using Tsukino::i32;

    namespace {
        constexpr float kPi       = 3.14159265f;
        constexpr float kSize     = 1.25f;    // 一辺の長さ
        constexpr float kRate     = 15.0f;    // 1秒に転がるコマ数
        constexpr float kFly      = 0.42f;    // 手を離れてから盤に落ちるまでの時間
        constexpr float kRestTime = 1.1f;     // 止まってから見せておく時間

        //! 面の向きです。
        struct Side {
            float3 normal, u, v;    // 外向きと、面の上の2つの向き
        };

        //! 目の数から、面の向きを返します。
        Side SideOf(int face) {
            switch(face) {
                case 1: return {float3(0, 1, 0), float3(1, 0, 0), float3(0, 0, 1)};
                case 6: return {float3(0, -1, 0), float3(1, 0, 0), float3(0, 0, 1)};
                case 3: return {float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1)};
                case 4: return {float3(-1, 0, 0), float3(0, 1, 0), float3(0, 0, 1)};
                case 2: return {float3(0, 0, 1), float3(1, 0, 0), float3(0, 1, 0)};
                default: return {float3(0, 0, -1), float3(1, 0, 0), float3(0, 1, 0)};
            }
        }

        //! 目の数の面を上に向ける回転を返します。
        quaternion Upright(int face) {
            switch(face) {
                case 6: return quaternion::rotation_x(kPi);
                case 3: return quaternion::rotation_z(kPi * 0.5f);
                case 4: return quaternion::rotation_z(-kPi * 0.5f);
                case 2: return quaternion::rotation_x(-kPi * 0.5f);
                case 5: return quaternion::rotation_x(kPi * 0.5f);
                default: return quaternion(0.0f, 0.0f, 0.0f, 1.0f);
            }
        }

        //! 面の上に丸い目を描きます。
        void Pip(MeshBuilder& builder, const Side& side, float u, float v, float radius) {
            constexpr int kSegments = 18;
            const float3  center    = side.normal * 0.504f + side.u * u + side.v * v;
            const auto    middle    = builder.AddVertex(center, side.normal, hlslpp::float2(0, 0));
            Tsukino::u32  first = 0, previous = 0;
            for(int i = 0; i < kSegments; ++i) {
                const float angle  = static_cast<float>(i) / kSegments * kPi * 2.0f;
                const auto  vertex = builder.AddVertex(center + (side.u * std::cos(angle) + side.v * std::sin(angle)) * radius, side.normal, hlslpp::float2(0, 0));
                if(i == 0)
                    first = vertex;
                else
                    builder.AddTriangle(middle, previous, vertex);
                previous = vertex;
            }
            builder.AddTriangle(middle, previous, first);
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! サイコロを作ります。
    //----------------------------------------------------------------------------
    void DiceView::Create(Tsukino::ECS::Scene& scene) {
        MeshBuilder body, pips, one;
        // 角を落とした箱に見せるため、少しずつ大きさを変えた3つの箱を重ねる
        body.AddBox(float3(0, 0, 0), float3(1.0f, 0.9f, 0.9f));
        body.AddBox(float3(0, 0, 0), float3(0.9f, 1.0f, 0.9f));
        body.AddBox(float3(0, 0, 0), float3(0.9f, 0.9f, 1.0f));
        body.AddBox(float3(0, 0, 0), float3(0.96f, 0.96f, 0.96f));
        for(int face = 1; face <= 6; ++face) {
            const Side      side = SideOf(face);
            constexpr float d    = 0.24f;
            if(face == 1) {
                Pip(one, side, 0, 0, 0.17f);
                continue;
            }
            if(face % 2 == 1)
                Pip(pips, side, 0, 0, 0.09f);
            Pip(pips, side, d, d, 0.09f);
            Pip(pips, side, -d, -d, 0.09f);
            if(face >= 4) {
                Pip(pips, side, d, -d, 0.09f);
                Pip(pips, side, -d, d, 0.09f);
            }
            if(face == 6) {
                Pip(pips, side, d, 0, 0.09f);
                Pip(pips, side, -d, 0, 0.09f);
            }
        }
        // 色の抜けた世界でも白く見えるように、トゥーンで描く
        MaterialData material;
        material.shadingModel   = Tsukino::GraphicsCommon::ShadingModel::Toon;
        material.toonShadeColor = float3(0.62f, 0.58f, 0.52f);
        material.baseColor      = FromSrgb8(238, 230, 210);
        const auto bodyAsset    = CreateModelAsset(scene, "die_body", body.Build(), material);
        material.baseColor      = FromSrgb8(48, 38, 32);
        const auto pipsAsset    = CreateModelAsset(scene, "die_pips", pips.Build(), material);
        material.baseColor      = FromSrgb8(176, 48, 36);
        const auto oneAsset     = CreateModelAsset(scene, "die_one", one.Build(), material);

        auto& registry = scene.GetRegistry();
        for(std::size_t i = 0; i < kMax; ++i) {
            Die die;
            die.body = CreateModel(scene, bodyAsset, float3(0, 0, 0));
            die.pips = CreateModel(scene, pipsAsset, float3(0, 0, 0));
            die.one  = CreateModel(scene, oneAsset, float3(0, 0, 0));
            for(const auto entity : {die.body, die.pips, die.one}) {
                registry.GetComponent<ModelComponent>(entity).visible     = false;
                registry.GetComponent<ModelComponent>(entity).doubleSided = true;
            }
            m_dice.push_back(die);
        }
    }

    //----------------------------------------------------------------------------
    //! 手の中で振り始めます。
    //----------------------------------------------------------------------------
    void DiceView::Shake(std::size_t count) {
        m_count = std::clamp<std::size_t>(count, 1, kMax);
        m_mode  = Mode::Shaking;
        m_time  = 0.0f;
    }

    //----------------------------------------------------------------------------
    //! 放ります。
    //----------------------------------------------------------------------------
    void DiceView::Throw(const std::vector<Spin>& spins) {
        m_count = std::clamp<std::size_t>(spins.size(), 1, kMax);
        m_mode  = Mode::Rolling;
        m_auto  = false;
        m_time  = 0.0f;
        m_rest  = 0.0f;
        m_aim.clear();
        for(std::size_t i = 0; i < m_count && i < spins.size(); ++i) {
            m_dice[i].spin     = spins[i];
            m_dice[i].position = 0.0f;
            m_dice[i].stop     = -1;
        }
    }

    //----------------------------------------------------------------------------
    //! 出目の決まったサイコロを放ります。
    //----------------------------------------------------------------------------
    void DiceView::Show(const std::vector<i32>& faces) {
        std::vector<Spin> spins;
        // 何コマ目で止めるかを先に決め、そこから逆にたどって始まりの面を決める
        for(std::size_t i = 0; i < faces.size(); ++i) {
            const i32 travel = static_cast<i32>((kFly + 0.1f + 0.12f * static_cast<float>(i)) * kRate) + 3;
            spins.push_back({6, ((faces[i] - 1 - travel) % 6 + 6) % 6, 3});
        }
        Throw(spins);
        m_auto = true;
    }

    //----------------------------------------------------------------------------
    //! 転がっているサイコロを1個止めます。
    //----------------------------------------------------------------------------
    bool DiceView::Stop() {
        if(m_mode != Mode::Rolling || m_time < kFly * 0.6f)
            return false;
        for(std::size_t i = 0; i < m_count; ++i) {
            Die& die = m_dice[i];
            if(die.stop >= 0)
                continue;
            die.stop = static_cast<i32>(die.position);
            if(i < m_aim.size() && m_aim[i] > 0)
                die.stop = die.spin.StopFor(m_aim[i] - 1, static_cast<i32>(std::ceil(die.position)));
            die.from     = die.position;
            die.stopTime = 0.0f;
            return true;
        }
        return false;
    }

    //----------------------------------------------------------------------------
    //! 振るのをやめて、しまいます。
    //----------------------------------------------------------------------------
    void DiceView::Cancel() {
        m_mode = Mode::Hidden;
    }

    //----------------------------------------------------------------------------
    //! 押したサイコロが止まりきったかを返します。
    //----------------------------------------------------------------------------
    bool DiceView::IsSettled(const Die& die) {
        return die.stop >= 0 && die.position >= static_cast<float>(die.stop + die.spin.slip) - 0.001f;
    }

    //----------------------------------------------------------------------------
    //! 止められるサイコロが残っているかを返します。
    //----------------------------------------------------------------------------
    bool DiceView::IsRolling() const {
        return m_mode == Mode::Rolling && m_dice[m_count - 1].stop < 0;
    }

    //----------------------------------------------------------------------------
    //! 放ってから、1個でも止めたかを返します。
    //----------------------------------------------------------------------------
    bool DiceView::HasStopped() const {
        return m_mode == Mode::Rolling && m_dice[0].stop >= 0;    // 止める順は、先頭から
    }

    //----------------------------------------------------------------------------
    //! 振り始めてから、すべて止まるまでの間かを返します。
    //----------------------------------------------------------------------------
    bool DiceView::IsBusy() const {
        if(m_mode != Mode::Rolling)
            return m_mode == Mode::Shaking;
        for(std::size_t i = 0; i < m_count; ++i) {
            if(!IsSettled(m_dice[i]))
                return true;
        }
        return m_rest < 0.25f;    // 止まったのを目で確かめる間
    }

    //----------------------------------------------------------------------------
    //! サイコロごとの、押したコマ数を返します。
    //----------------------------------------------------------------------------
    std::vector<i32> DiceView::Stops() const {
        std::vector<i32> stops;
        for(std::size_t i = 0; i < m_count; ++i) stops.push_back(std::max(0, m_dice[i].stop));
        return stops;
    }

    //----------------------------------------------------------------------------
    //! サイコロを動かします。
    //----------------------------------------------------------------------------
    void DiceView::Update(Tsukino::ECS::Scene& scene, const float3& floor, float deltaTime) {
        auto& registry = scene.GetRegistry();
        m_time += deltaTime;
        // 転がり始めたら、カメラが動いても場所を変えない
        if(m_mode != Mode::Rolling)
            m_floor = floor;

        if(m_mode == Mode::Rolling) {
            for(std::size_t i = 0; i < m_count; ++i) {
                Die& die = m_dice[i];
                if(die.stop < 0) {
                    die.position += deltaTime * kRate;
                    const i32 limit = static_cast<i32>((kFly + 0.1f + 0.12f * static_cast<float>(i)) * kRate);
                    if(m_auto && die.position >= static_cast<float>(limit)) {
                        die.stop     = limit;
                        die.from     = static_cast<float>(limit);
                        die.position = die.from;
                        die.stopTime = 0.0f;
                    }
                    continue;
                }
                // 今の速さのまま滑り始め、だんだん遅くなって止まる
                const float distance = static_cast<float>(die.stop + die.spin.slip) - die.from;
                const float seconds  = std::max(0.3f, 2.0f * distance / kRate);
                die.stopTime += deltaTime;
                const float t = std::min(1.0f, die.stopTime / seconds);
                die.position  = die.from + distance * (1.0f - (1.0f - t) * (1.0f - t));
            }
            const bool settled = std::all_of(m_dice.begin(), m_dice.begin() + static_cast<std::ptrdiff_t>(m_count), [](const Die& die) { return IsSettled(die); });
            m_rest             = settled ? m_rest + deltaTime : 0.0f;
            if(m_rest > kRestTime)
                m_mode = Mode::Hidden;
        }

        for(std::size_t i = 0; i < m_dice.size(); ++i) {
            const Die& die     = m_dice[i];
            const bool visible = m_mode != Mode::Hidden && i < m_count;
            const float lane   = (static_cast<float>(i) - static_cast<float>(m_count - 1) * 0.5f);
            float3      position;
            quaternion  rotation(0.0f, 0.0f, 0.0f, 1.0f);
            float       scale = kSize;
            if(m_mode == Mode::Shaking) {
                // 手の中で、せわしなくぶつかり合う
                const float t = m_time * 21.0f + static_cast<float>(i) * 2.1f;
                position      = m_floor + float3(lane * 1.1f + std::sin(t) * 0.22f, 4.4f + std::sin(t * 1.7f) * 0.28f, -0.8f + std::cos(t * 1.3f) * 0.2f);
                rotation      = hlslpp::mul(quaternion::rotation_x(m_time * 9.0f + t * 0.2f), quaternion::rotation_z(m_time * 7.0f - static_cast<float>(i)));
            } else if(m_mode == Mode::Rolling) {
                const int  step = static_cast<int>(die.position);
                const auto a    = Upright(die.spin.At(step) + 1);
                const auto b    = Upright(die.spin.At(step + 1) + 1);
                rotation        = hlslpp::mul(hlslpp::slerp(a, b, hlslpp::float1(die.position - static_cast<float>(step))), quaternion::rotation_y(0.35f - 0.5f * static_cast<float>(i)));
                // 放物線で落ち、転がる間は角で跳ねる
                const float t    = std::min(1.0f, m_time / kFly);
                const float hop  = std::abs(std::sin((die.position - static_cast<float>(step)) * kPi)) * 0.32f;
                const float bump = t >= 1.0f ? std::abs(std::sin((m_time - kFly) * 11.0f)) * std::exp(-(m_time - kFly) * 5.0f) * 0.9f : 0.0f;
                const float fall = 4.4f * (1.0f - t * t) + std::sin(t * kPi) * 0.6f;
                position         = m_floor + float3(lane * (1.1f + 0.8f * t), kSize * 0.5f + hop + bump + fall * (t < 1.0f ? 1.0f : 0.0f), -0.8f * (1.0f - t));
                scale *= 1.0f - std::clamp((m_rest - kRestTime + 0.2f) / 0.2f, 0.0f, 1.0f);
            }
            for(const auto entity : {die.body, die.pips, die.one}) {
                registry.GetComponent<ModelComponent>(entity).visible = visible;
                auto& transform    = registry.GetComponent<TransformComponent>(entity);
                transform.position = position;
                transform.rotation = rotation;
                transform.scale    = float3(scale, scale, scale);
                transform.dirty    = true;
            }
        }
    }

}    // namespace LostHeritage
