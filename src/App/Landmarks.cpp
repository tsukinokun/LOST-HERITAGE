//----------------------------------------------------------------------------
//! @file   Landmarks.cpp
//! @brief  盤面に立てる遺産・コマ・木の形の実装
//----------------------------------------------------------------------------
#include "App/Landmarks.hpp"

#include <Tsukino/Core/Math/Color.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>

#include <cmath>
#include <functional>
#include <unordered_map>
#include <vector>

// 名前空間 : LostHeritage::Landmarks
namespace LostHeritage::Landmarks {
    using hlslpp::float2;
    using hlslpp::float3;
    using Tsukino::Core::Math::Color::FromSrgb8;
    using Tsukino::GraphicsCommon::MeshBuilder;
    using Tsukino::GraphicsCommon::MeshData;

    namespace {
        constexpr float kPi = 3.14159265f;

        //! 足元の高さから箱を積みます。
        void Block(MeshBuilder& m, float x, float y, float z, float w, float h, float d) {
            m.AddBox(float3(x, y + h * 0.5f, z), float3(w, h, d));
        }

        //! 円錐台を置きます（segments が 4 なら角錐台で、半径は辺の半分）。
        void Cone(MeshBuilder& m, float x, float y, float z, float bottom, float top, float h, Tsukino::u32 segments = 12) {
            const float k = segments == 4 ? 1.41421f : 1.0f;
            m.AddLathe(float3(x, y, z), {float2(bottom * k, 0.0f), float2(top * k, h), float2(0.0f, h)}, segments);
        }

        //! ドームを置きます。
        void Dome(MeshBuilder& m, float x, float y, float z, float radius, float height) {
            std::vector<float2> profile;
            for(int i = 0; i <= 6; ++i) {
                const float a = static_cast<float>(i) / 6.0f * kPi * 0.5f;
                profile.push_back(float2(radius * std::cos(a), height * std::sin(a)));
            }
            m.AddLathe(float3(x, y, z), profile, 16);
        }

        //! 三角屋根を置きます（棟は Z 向き）。
        void Gable(MeshBuilder& m, float y, float w, float h, float d) {
            const float3 fl(-w / 2, y, -d / 2), fr(w / 2, y, -d / 2), ft(0.0f, y + h, -d / 2);
            const float3 bl(-w / 2, y, d / 2), br(w / 2, y, d / 2), bt(0.0f, y + h, d / 2);
            m.AddQuad(fl, ft, fr, fr);
            m.AddQuad(br, bt, bl, bl);
            m.AddQuad(bl, bt, ft, fl);
            m.AddQuad(fr, ft, bt, br);
        }

        //! 遺産1つの作り方です。
        struct Recipe {
            hlslpp::float4                    color;    // 色
            std::function<void(MeshBuilder&)> build;    // 形
        };

        // clang-format off
        //! 遺産ごとの作り方を返します。
        const std::unordered_map<std::string, Recipe>& Recipes() {
            static const std::unordered_map<std::string, Recipe> recipes = {
                {"giza", {FromSrgb8(222, 184, 120), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.2f, 0.9f, 0, 1.2f, 4);
                    Cone(m, -1.1f, 0, -0.4f, 0.5f, 0, 0.7f, 4);
                    Cone(m, 1.0f, 0, -0.6f, 0.35f, 0, 0.5f, 4);
                }}},
                {"timbuktu", {FromSrgb8(196, 142, 92), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.0f, 0.5f, 1.0f);
                    Cone(m, -0.4f, 0.5f, 0, 0.35f, 0.15f, 1.1f, 4);
                    for(int i = 0; i < 5; ++i) Cone(m, -0.9f + i * 0.45f, 0.5f, -0.45f, 0.1f, 0, 0.3f, 4);
                    for(int i = 0; i < 3; ++i) Block(m, -0.4f, 0.7f + i * 0.25f, 0, 0.8f - i * 0.12f, 0.04f, 0.04f);
                }}},
                {"lalibela", {FromSrgb8(184, 104, 84), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0, 1.1f, 1.1f, 0.12f, 4);
                    for(int i = 0; i < 3; ++i) {
                        const float w = 1.5f - i * 0.12f;
                        Block(m, 0, 0.12f + i * 0.35f, 0, w, 0.33f, 0.5f - i * 0.04f);
                        Block(m, 0, 0.12f + i * 0.35f, 0, 0.5f - i * 0.04f, 0.33f, w);
                    }
                }}},
                {"great_zimbabwe", {FromSrgb8(150, 132, 110), [](MeshBuilder& m) {
                    m.AddLathe(float3(0, 0, 0), {float2(1.1f, 0), float2(1.05f, 0.5f), float2(0.9f, 0.5f), float2(0.9f, 0.02f)}, 20);
                    Cone(m, 0.25f, 0, 0.1f, 0.38f, 0.18f, 1.2f);
                    Cone(m, -0.4f, 0, -0.2f, 0.22f, 0.16f, 0.4f);
                }}},
                {"acropolis", {FromSrgb8(236, 226, 204), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 1.7f, 0.12f, 2.1f);
                    Block(m, 0, 0.12f, 0, 1.5f, 0.1f, 1.9f);
                    for(int i = 0; i < 4; ++i)
                        for(int j = 0; j < 5; ++j)
                            if(i == 0 || i == 3 || j == 0 || j == 4) Cone(m, -0.6f + i * 0.4f, 0.22f, -0.8f + j * 0.4f, 0.09f, 0.07f, 0.75f, 8);
                    Block(m, 0, 0.22f, 0, 0.8f, 0.75f, 1.2f);
                    Block(m, 0, 0.97f, 0, 1.5f, 0.14f, 1.9f);
                    Gable(m, 1.11f, 1.5f, 0.35f, 1.9f);
                }}},
                {"rome", {FromSrgb8(216, 186, 146), [](MeshBuilder& m) {
                    for(int i = 0; i < 18; ++i) {
                        const float a = i / 18.0f * 2 * kPi;
                        for(int k = 0; k < (i < 12 ? 3 : 2); ++k) Cone(m, std::cos(a), k * 0.33f, std::sin(a), 0.1f, 0.1f, 0.26f, 4);
                    }
                    for(int k = 0; k < 2; ++k)
                        m.AddLathe(float3(0, 0.24f + k * 0.33f, 0), {float2(1.1f, 0), float2(1.1f, 0.09f), float2(0.85f, 0.09f), float2(0.85f, 0)}, 18);
                    m.AddLathe(float3(0, 0, 0), {float2(0.82f, 0), float2(0.82f, 0.6f), float2(0.3f, 0.05f), float2(0, 0.05f)}, 18);
                }}},
                {"mont_saint_michel", {FromSrgb8(172, 166, 152), [](MeshBuilder& m) {
                    m.AddLathe(float3(0, 0, 0), {float2(1.1f, 0), float2(1.0f, 0.25f), float2(0.6f, 0.55f), float2(0.35f, 0.7f), float2(0, 0.7f)}, 10);
                    for(int i = 0; i < 7; ++i) Block(m, std::cos(i * 0.9f) * 0.75f, 0.25f, std::sin(i * 0.9f) * 0.75f, 0.22f, 0.3f, 0.2f);
                    Block(m, 0, 0.6f, 0, 0.8f, 0.4f, 0.4f);
                    Cone(m, 0, 0.9f, 0, 0.16f, 0.14f, 0.4f, 4);
                    Cone(m, 0, 1.3f, 0, 0.14f, 0, 0.7f, 4);
                }}},
                {"stonehenge", {FromSrgb8(150, 152, 148), [](MeshBuilder& m) {
                    for(int i = 0; i < 12; ++i) {
                        if(i == 4 || i == 9)
                            continue;
                        const float a = i / 12.0f * 2 * kPi;
                        Block(m, std::cos(a), 0, std::sin(a), 0.2f, 0.65f, 0.2f);
                    }
                    for(int i : {0, 1, 2, 6, 7}) {
                        const float a = (i + 0.5f) / 12.0f * 2 * kPi;
                        Block(m, std::cos(a) * 0.97f, 0.65f, std::sin(a) * 0.97f, 0.45f, 0.12f, 0.45f);
                    }
                    for(int i = 0; i < 3; ++i) Block(m, -0.4f + i * 0.4f, 0, i == 1 ? 0.3f : 0.05f, 0.22f, 0.9f, 0.16f);
                }}},
                {"alhambra", {FromSrgb8(204, 120, 84), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.2f, 0.45f, 0.7f);
                    Block(m, -0.8f, 0, -0.1f, 0.55f, 1.0f, 0.7f);
                    Block(m, 0.15f, 0, 0.15f, 0.6f, 1.25f, 0.6f);
                    Block(m, 0.95f, 0, -0.1f, 0.45f, 0.8f, 0.6f);
                    for(int i = 0; i < 4; ++i) Block(m, -0.07f + i * 0.15f, 1.25f, -0.1f, 0.08f, 0.1f, 0.08f);
                }}},
                {"kyoto", {FromSrgb8(176, 66, 50), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 1.3f, 0.12f, 1.3f);
                    for(int i = 0; i < 5; ++i) {
                        const float w = 0.45f - i * 0.05f, y = 0.12f + i * 0.34f;
                        Cone(m, 0, y, 0, w, w, 0.2f, 4);
                        Cone(m, 0, y + 0.2f, 0, w + 0.28f, w * 0.6f, 0.16f, 4);
                    }
                    Cone(m, 0, 1.8f, 0, 0.05f, 0.01f, 0.55f, 6);
                }}},
                {"great_wall", {FromSrgb8(168, 150, 122), [](MeshBuilder& m) {
                    for(int i = 0; i < 9; ++i) {
                        const float x = -1.4f + i * 0.35f, z = std::sin(i * 0.8f) * 0.25f, h = 0.4f + 0.12f * std::sin(i * 0.6f);
                        Block(m, x, 0, z, 0.4f, h, 0.35f);
                        Block(m, x, h, z - 0.14f, 0.16f, 0.1f, 0.07f);
                        Block(m, x, h, z + 0.14f, 0.16f, 0.1f, 0.07f);
                    }
                    for(float x : {-1.0f, 0.75f}) {
                        Cone(m, x, 0, 0.1f, 0.34f, 0.28f, 0.9f, 4);
                        Cone(m, x, 0.9f, 0.1f, 0.36f, 0.1f, 0.2f, 4);
                    }
                }}},
                {"angkor", {FromSrgb8(158, 142, 112), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.0f, 0.2f, 1.6f);
                    Block(m, 0, 0.2f, 0, 1.4f, 0.25f, 1.1f);
                    const auto tower = [&](float x, float z, float s) {
                        m.AddLathe(float3(x, 0.2f, z), {float2(0.22f * s, 0), float2(0.26f * s, 0.5f * s), float2(0.2f * s, 0.85f * s), float2(0.09f * s, 1.15f * s), float2(0, 1.3f * s)}, 8);
                    };
                    tower(0, 0, 1.25f);
                    for(float x : {-0.65f, 0.65f})
                        for(float z : {-0.5f, 0.5f}) tower(x, z, 0.8f);
                }}},
                {"taj_mahal", {FromSrgb8(242, 238, 230), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.2f, 0.15f, 2.0f);
                    Block(m, 0, 0.15f, 0, 1.1f, 0.65f, 1.0f);
                    Block(m, 0, 0.15f, -0.5f, 0.45f, 0.8f, 0.12f);
                    Cone(m, 0, 0.8f, 0, 0.34f, 0.34f, 0.15f, 16);
                    m.AddLathe(float3(0, 0.95f, 0), {float2(0.34f, 0), float2(0.42f, 0.18f), float2(0.36f, 0.4f), float2(0.15f, 0.58f), float2(0, 0.8f)}, 16);
                    for(float x : {-0.95f, 0.95f})
                        for(float z : {-0.85f, 0.85f}) {
                            Cone(m, x, 0.15f, z, 0.1f, 0.07f, 1.0f, 8);
                            Dome(m, x, 1.15f, z, 0.1f, 0.15f);
                        }
                    for(float x : {-0.4f, 0.4f}) Dome(m, x, 0.8f, -0.3f, 0.15f, 0.22f);
                }}},
                {"borobudur", {FromSrgb8(130, 124, 112), [](MeshBuilder& m) {
                    for(int i = 0; i < 5; ++i) Cone(m, 0, i * 0.15f, 0, 1.15f - i * 0.17f, 1.12f - i * 0.17f, 0.15f, 4);
                    for(int i = 0; i < 12; ++i) Dome(m, std::cos(i / 6.0f * kPi) * 0.42f, 0.75f, std::sin(i / 6.0f * kPi) * 0.42f, 0.09f, 0.17f);
                    Dome(m, 0, 0.75f, 0, 0.26f, 0.35f);
                    Cone(m, 0, 1.08f, 0, 0.06f, 0.01f, 0.3f, 8);
                }}},
                {"samarkand", {FromSrgb8(64, 148, 176), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.3f, 1.9f, 0.6f, 0.9f);
                    Block(m, -0.42f, 0, -0.25f, 0.18f, 1.15f, 0.3f);
                    Block(m, 0.42f, 0, -0.25f, 0.18f, 1.15f, 0.3f);
                    Block(m, 0, 0.95f, -0.25f, 1.0f, 0.22f, 0.3f);
                    for(float x : {-0.95f, 0.95f}) Cone(m, x, 0, -0.1f, 0.13f, 0.09f, 1.3f, 10);
                    Cone(m, 0, 0.6f, 0.4f, 0.4f, 0.4f, 0.3f, 16);
                    Dome(m, 0, 0.9f, 0.4f, 0.45f, 0.55f);
                }}},
                {"petra", {FromSrgb8(214, 124, 98), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.45f, 2.2f, 1.6f, 0.8f);
                    Block(m, -0.95f, 0, 0.1f, 0.5f, 1.9f, 0.9f);
                    Block(m, 0.95f, 0, 0.1f, 0.5f, 1.8f, 0.9f);
                    for(int i = 0; i < 4; ++i) Cone(m, -0.48f + i * 0.32f, 0, -0.1f, 0.08f, 0.07f, 0.65f, 8);
                    Block(m, 0, 0.65f, -0.05f, 1.25f, 0.12f, 0.35f);
                    Cone(m, 0, 0.77f, -0.05f, 0.18f, 0.16f, 0.42f, 10);
                    Cone(m, 0, 1.19f, -0.05f, 0.22f, 0, 0.22f, 10);
                }}},
                {"statue_of_liberty", {FromSrgb8(112, 176, 152), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0, 0.8f, 0.75f, 0.15f, 8);
                    Cone(m, 0, 0.15f, 0, 0.4f, 0.28f, 0.6f, 4);
                    m.AddLathe(float3(0, 0.75f, 0), {float2(0.26f, 0), float2(0.18f, 0.5f), float2(0.22f, 0.75f), float2(0.08f, 0.85f), float2(0.11f, 0.95f), float2(0.1f, 1.05f), float2(0, 1.1f)}, 10);
                    for(int i = -2; i <= 2; ++i) Cone(m, i * 0.06f, 1.82f, 0, 0.02f, 0, 0.16f, 4);
                    Cone(m, 0.2f, 1.4f, 0, 0.06f, 0.05f, 0.75f, 6);
                    Cone(m, 0.2f, 2.15f, 0, 0.08f, 0.02f, 0.18f, 6);
                }}},
                {"grand_canyon", {FromSrgb8(202, 104, 68), [](MeshBuilder& m) {
                    const auto mesa = [&](float x, float z, float s, int tiers) {
                        for(int i = 0; i < tiers; ++i) Cone(m, x, i * 0.24f, z, s * (1 - i * 0.16f), s * (0.9f - i * 0.16f), 0.24f, 9);
                    };
                    mesa(-0.75f, 0.2f, 0.65f, 5);
                    mesa(0.75f, 0.3f, 0.7f, 4);
                    mesa(0.1f, 0.9f, 0.4f, 3);
                    mesa(0.2f, -0.6f, 0.35f, 2);
                }}},
                {"chichen_itza", {FromSrgb8(206, 200, 176), [](MeshBuilder& m) {
                    for(int i = 0; i < 7; ++i) Cone(m, 0, i * 0.15f, 0, 1.05f - i * 0.11f, 1.0f - i * 0.11f, 0.15f, 4);
                    Block(m, 0, 1.05f, 0, 0.5f, 0.3f, 0.5f);
                    for(int i = 0; i < 7; ++i) Block(m, 0, i * 0.15f, -0.55f + i * 0.055f, 0.3f, 0.15f, 1.15f - i * 0.11f);
                }}},
                {"machu_picchu", {FromSrgb8(132, 150, 104), [](MeshBuilder& m) {
                    m.AddLathe(float3(0.3f, 0, 0.9f), {float2(0.8f, 0), float2(0.5f, 0.8f), float2(0.25f, 1.6f), float2(0, 1.9f)}, 7);
                    for(int i = 0; i < 5; ++i) Block(m, -0.1f, 0, -0.8f + i * 0.28f, 2.0f - i * 0.2f, 0.14f * (i + 1), 0.28f);
                    for(int i = 0; i < 4; ++i) Block(m, -0.7f + i * 0.4f, 0.65f, 0.35f, 0.26f, 0.2f, 0.2f);
                }}},
                {"rapa_nui", {FromSrgb8(122, 116, 106), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.2f, 0.14f, 0.6f);
                    for(int i = 0; i < 4; ++i) {
                        const float x = -0.8f + i * 0.53f, h = 0.55f + 0.1f * (i % 2);
                        Block(m, x, 0.14f, 0, 0.36f, h, 0.28f);
                        Block(m, x, 0.14f + h, -0.02f, 0.28f, 0.48f, 0.28f);
                        Block(m, x, 0.14f + h + 0.1f, -0.2f, 0.09f, 0.24f, 0.1f);
                        Block(m, x, 0.14f + h + 0.36f, -0.16f, 0.3f, 0.08f, 0.1f);
                    }
                }}},
                {"sydney_opera", {FromSrgb8(240, 238, 230), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.2f, 0.2f, 1.3f);
                    // 三角の帆を、大きさを変えて並べる
                    const auto sail = [&](float x, float z, float s) {
                        const float3 top(x - 0.45f * s, 0.2f + 1.2f * s, z), front(x - 0.1f * s, 0.2f, z), back(x + 0.75f * s, 0.2f, z);
                        const float3 left(x + 0.15f * s, 0.2f, z - 0.42f * s), right(x + 0.15f * s, 0.2f, z + 0.42f * s);
                        m.AddQuad(front, top, left, left);
                        m.AddQuad(left, top, back, back);
                        m.AddQuad(right, top, front, front);
                        m.AddQuad(back, top, right, right);
                    };
                    sail(-0.5f, -0.3f, 1.0f);
                    sail(0.15f, -0.3f, 0.8f);
                    sail(0.7f, -0.3f, 0.5f);
                    sail(-0.4f, 0.35f, 0.85f);
                    sail(0.2f, 0.35f, 0.65f);
                }}},
                {"galapagos", {FromSrgb8(96, 104, 84), [](MeshBuilder& m) {
                    // 火口のある島と、ゾウガメ
                    m.AddLathe(float3(0.35f, 0, 0.3f), {float2(0.95f, 0), float2(0.55f, 0.5f), float2(0.3f, 0.95f), float2(0.2f, 0.95f), float2(0, 0.75f)}, 11);
                    Dome(m, -0.65f, 0.1f, -0.5f, 0.42f, 0.4f);
                    Block(m, -1.1f, 0.16f, -0.5f, 0.2f, 0.16f, 0.18f);
                    for(int i = 0; i < 4; ++i) Block(m, -0.9f + (i & 1) * 0.5f, 0, -0.75f + (i >> 1) * 0.5f, 0.16f, 0.16f, 0.16f);
                }}},
                {"iguazu", {FromSrgb8(150, 196, 206), [](MeshBuilder& m) {
                    // 馬蹄形に並ぶ水の幕
                    for(int i = 0; i < 11; ++i) {
                        const float a = kPi * static_cast<float>(i) / 10.0f, h = 0.75f + 0.18f * std::abs(std::sin(i * 2.7f));
                        Block(m, std::cos(a) * 1.0f, 0, std::sin(a) * 0.9f - 0.3f, 0.27f, h, 0.27f);
                    }
                    Dome(m, 0, 0, -0.1f, 0.55f, 0.14f);
                }}},
                {"victoria_falls", {FromSrgb8(170, 206, 216), [](MeshBuilder& m) {
                    // 一直線の長い滝と、立ちのぼる水けむり
                    Block(m, 0, 0, 0.45f, 2.3f, 0.75f, 0.7f);
                    for(int i = 0; i < 9; ++i) Block(m, -1.0f + i * 0.25f, 0, 0.05f, 0.17f, 0.72f, 0.16f);
                    for(int i = 0; i < 5; ++i) Dome(m, -0.8f + i * 0.4f, 0.3f + 0.1f * (i % 2), -0.3f, 0.26f, 0.8f + 0.2f * ((i * 2) % 3));
                }}},
                {"thingvellir", {FromSrgb8(112, 124, 92), [](MeshBuilder& m) {
                    // 裂け目をはさむ2枚の岩壁と、小さな教会
                    for(int i = 0; i < 7; ++i) {
                        const float z = -0.9f + i * 0.3f;
                        Block(m, -0.75f, 0, z, 0.5f, 0.75f + 0.2f * std::sin(i * 2.1f), 0.28f);
                        Block(m, -0.05f, 0, z, 0.35f, 0.45f + 0.15f * std::sin(i * 1.7f), 0.28f);
                    }
                    Block(m, 0.75f, 0, 0, 0.5f, 0.35f, 0.75f);
                    Cone(m, 0.75f, 0.35f, 0, 0.27f, 0, 0.35f, 4);
                    Cone(m, 0.75f, 0.35f, -0.3f, 0.13f, 0, 0.75f, 4);
                }}},
                {"great_barrier_reef", {FromSrgb8(236, 112, 124), [](MeshBuilder& m) {
                    for(int i = 0; i < 11; ++i) {
                        const float r = 0.28f * std::sqrt(static_cast<float>(i)), x = std::cos(i * 2.4f) * r, z = std::sin(i * 2.4f) * r;
                        if(i % 3 == 0)
                            Dome(m, x, 0, z, 0.3f, 0.35f);
                        else if(i % 3 == 1)
                            m.AddLathe(float3(x, 0, z), {float2(0.07f, 0), float2(0.1f, 0.4f), float2(0.35f, 0.55f), float2(0, 0.5f)}, 9);
                        else
                            for(int k = 0; k < 3; ++k) Cone(m, x + std::cos(k * 2.1f) * 0.13f, 0, z + std::sin(k * 2.1f) * 0.13f, 0.06f, 0.03f, 0.5f + k * 0.15f, 6);
                    }
                }}},
                {"te_wahipounamu", {FromSrgb8(186, 206, 216), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.3f, 0.95f, 0, 1.9f, 6);
                    Cone(m, -0.8f, 0, 0, 0.65f, 0, 1.2f, 5);
                    Cone(m, 0.8f, 0, -0.1f, 0.7f, 0, 1.4f, 7);
                }}},
            };
            return recipes;
        }
        // clang-format on
    }    // namespace

    //----------------------------------------------------------------------------
    //! 遺産の見た目を作ります。
    //----------------------------------------------------------------------------
    Landmark Build(const std::string& heritageId) {
        MeshBuilder builder;
        const auto  it = Recipes().find(heritageId);
        if(it == Recipes().end()) {
            Cone(builder, 0, 0, 0, 0.3f, 0.2f, 1.5f, 4);
            return {builder.Build(), FromSrgb8(180, 170, 150)};
        }
        it->second.build(builder);
        return {builder.Build(), it->second.color};
    }

    //----------------------------------------------------------------------------
    //! コマの形を作ります。
    //----------------------------------------------------------------------------
    MeshData BuildPawn() {
        MeshBuilder         builder;
        std::vector<float2> profile = {float2(0.4f, 0), float2(0.4f, 0.1f), float2(0.28f, 0.18f), float2(0.14f, 0.62f), float2(0.22f, 0.68f), float2(0.12f, 0.74f)};
        for(int i = 2; i <= 8; ++i) {
            const float a = -kPi * 0.5f + static_cast<float>(i) / 8.0f * kPi;
            profile.push_back(float2(0.24f * std::cos(a), 0.93f + 0.24f * std::sin(a)));
        }
        builder.AddLathe(float3(0, 0, 0), profile, 20);
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! 忘却の影の形を作ります。
    //----------------------------------------------------------------------------
    MeshData BuildShadow() {
        // 裾のほつれた、しずく形の布
        MeshBuilder builder;
        builder.AddLathe(float3(0, 0, 0),
                         {float2(0.05f, 0.0f), float2(0.3f, 0.12f), float2(0.2f, 0.3f), float2(0.36f, 0.55f), float2(0.34f, 0.8f), float2(0.2f, 1.05f), float2(0, 1.4f)},
                         16);
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! マスの形を作ります。
    //----------------------------------------------------------------------------
    MeshData BuildTile(float radius) {
        MeshBuilder builder;
        // 斜面でも浮かないように、足を地面の下まで伸ばす
        builder.AddLathe(float3(0, 0, 0), {float2(radius, -1.0f), float2(radius, 0.08f), float2(radius - 0.08f, 0.14f), float2(0, 0.14f)}, 24);
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! 遺産を囲む木立の形を作ります。
    //----------------------------------------------------------------------------
    MeshData BuildGrove() {
        MeshBuilder builder;
        for(int i = 0; i < 16; ++i) {
            // 手前（マスの側）は空けておく
            const float angle  = (-0.1f + static_cast<float>(i) / 15.0f * 1.2f) * kPi;
            const float radius = 1.45f + 0.4f * std::abs(std::sin(static_cast<float>(i) * 5.3f));
            const float size   = 0.7f + 0.4f * std::abs(std::sin(static_cast<float>(i) * 3.7f));
            const float x = std::cos(angle) * radius, z = std::sin(angle) * radius;
            Cone(builder, x, 0.0f, z, 0.05f * size, 0.05f * size, 0.2f * size, 5);
            Cone(builder, x, 0.15f * size, z, 0.24f * size, 0.1f * size, 0.3f * size, 7);
            Cone(builder, x, 0.38f * size, z, 0.18f * size, 0, 0.35f * size, 7);
        }
        return builder.Build();
    }

    //----------------------------------------------------------------------------
    //! 灯の光の柱の形を作ります。
    //----------------------------------------------------------------------------
    MeshData BuildBeam() {
        MeshBuilder builder;
        builder.AddLathe(float3(0, 0, 0), {float2(0.55f, 0), float2(0.3f, 6.0f), float2(0, 14.0f)}, 20);
        return builder.Build();
    }

}    // namespace LostHeritage::Landmarks
