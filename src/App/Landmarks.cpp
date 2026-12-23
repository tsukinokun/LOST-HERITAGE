//----------------------------------------------------------------------------
//! @file   Landmarks.cpp
//! @brief  盤面に立てる遺産・コマ・木の形の実装
//----------------------------------------------------------------------------
#include "App/Landmarks.hpp"

#include <Tsukino/Core/Math/Color.hpp>
#include <Tsukino/GraphicsCommon/Mesh/MeshBuilder.hpp>

#include <algorithm>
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

        //! 寄棟の屋根を置きます（棟は X 向き）。
        void Roof(MeshBuilder& m, float x, float y, float z, float w, float d, float h, float ridge) {
            const float3 a(x - w / 2, y, z - d / 2), b(x + w / 2, y, z - d / 2), c(x + w / 2, y, z + d / 2), e(x - w / 2, y, z + d / 2);
            const float3 left(x - ridge / 2, y + h, z), right(x + ridge / 2, y + h, z);
            m.AddQuad(a, left, right, b);
            m.AddQuad(c, right, left, e);
            m.AddQuad(e, left, a, a);
            m.AddQuad(b, right, c, c);
        }

        //! 瓦屋根の建物を置きます。
        void Hall(MeshBuilder& m, float x, float y, float z, float w, float h, float d) {
            Block(m, x, y, z, w, h, d);
            Roof(m, x, y + h, z, w * 1.15f + 0.15f, d * 1.15f + 0.15f, 0.12f + d * 0.28f, w * 0.75f);
        }

        //! 遺産1つの作り方です。
        struct Recipe {
            hlslpp::float4                    color;    // 色
            std::function<void(MeshBuilder&)> build;    // 形
        };

        // clang-format off
        //! 形ごとの作り方を返します。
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
                // ここから下は、手作りの形が無い遺産で使い回す、種別ごとの形
                {"mountain", {FromSrgb8(128, 142, 112), [](MeshBuilder& m) {
                    Cone(m, 0.1f, 0, 0.4f, 0.8f, 0.05f, 1.7f, 7);
                    Cone(m, -0.7f, 0, 0.2f, 0.55f, 0.04f, 1.1f, 6);
                    Cone(m, 0.8f, 0, 0.1f, 0.5f, 0.04f, 0.95f, 5);
                    for(int i = 0; i < 5; ++i) Block(m, -0.1f + i * 0.06f, 0, -0.8f + i * 0.16f, 0.4f, 0.12f * (i + 1), 0.16f);
                    Hall(m, 0.15f, 0.6f, 0, 0.45f, 0.22f, 0.3f);
                }}},
                {"palace", {FromSrgb8(190, 92, 60), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 2.3f, 0.12f, 1.3f);
                    Block(m, 0, 0.12f, 0, 2.0f, 0.1f, 1.0f);
                    Hall(m, 0, 0.22f, 0, 1.5f, 0.35f, 0.7f);
                    Hall(m, 0, 0.75f, 0, 1.05f, 0.2f, 0.5f);
                    for(float x : {-1.0f, 1.0f}) Hall(m, x, 0.12f, -0.4f, 0.35f, 0.3f, 0.3f);
                }}},
                {"grotto", {FromSrgb8(188, 152, 112), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.5f, 2.4f, 1.5f, 0.6f);
                    Block(m, -0.9f, 0, 0.3f, 0.6f, 1.7f, 0.7f);
                    Block(m, 0.95f, 0, 0.35f, 0.5f, 1.3f, 0.7f);
                    Cone(m, 0.05f, 0, -0.05f, 0.5f, 0.35f, 0.3f, 10);
                    m.AddLathe(float3(0.05f, 0.25f, 0), {float2(0.34f, 0), float2(0.3f, 0.4f), float2(0.1f, 0.6f), float2(0.18f, 0.75f), float2(0.15f, 0.95f), float2(0, 1.05f)}, 10);
                    for(int i = 0; i < 4; ++i) Block(m, -0.85f + (i & 1) * 1.8f, 0.4f + (i >> 1) * 0.5f, 0.0f, 0.25f, 0.3f, 0.12f);
                }}},
                {"tomb", {FromSrgb8(120, 142, 84), [](MeshBuilder& m) {
                    Dome(m, 0, 0, 0.35f, 0.85f, 0.75f);
                    m.AddLathe(float3(0, 0, 0.35f), {float2(0.95f, 0), float2(0.95f, 0.14f), float2(0.8f, 0.14f)}, 18);
                    Block(m, 0, 0, -0.65f, 0.5f, 0.2f, 0.25f);
                    for(int i = 0; i < 4; ++i) Cone(m, (i & 1) ? 0.6f : -0.6f, 0, -0.5f - (i >> 1) * 0.35f, 0.1f, 0.07f, 0.45f, 6);
                }}},
                {"fossil", {FromSrgb8(196, 176, 136), [](MeshBuilder& m) {
                    for(int i = 0; i < 4; ++i) Block(m, 0.15f * i, i * 0.17f, 0.25f + 0.1f * i, 2.0f - i * 0.3f, 0.17f, 1.1f - i * 0.18f);
                    for(int i = 0; i < 14; ++i) {
                        const float a = i * 0.62f, r = 0.5f - i * 0.032f;
                        Dome(m, -0.45f + std::cos(a) * r, 0.02f, -0.6f + std::sin(a) * r, 0.16f - i * 0.008f, 0.16f);
                    }
                }}},
                {"lake", {FromSrgb8(112, 190, 200), [](MeshBuilder& m) {
                    for(int i = 0; i < 4; ++i) m.AddLathe(float3(-0.5f + i * 0.35f, 0, -0.6f + i * 0.42f), {float2(0.75f - i * 0.08f, 0), float2(0.75f - i * 0.08f, 0.1f + i * 0.14f), float2(0.6f - i * 0.08f, 0.05f + i * 0.14f), float2(0, 0.05f + i * 0.14f)}, 16);
                    Cone(m, 0.9f, 0, 0.9f, 0.6f, 0, 1.4f, 6);
                }}},
                {"karst", {FromSrgb8(150, 156, 132), [](MeshBuilder& m) {
                    for(int i = 0; i < 9; ++i) {
                        const float x = std::cos(i * 2.4f) * 0.32f * std::sqrt(static_cast<float>(i)), z = 0.2f + std::sin(i * 2.4f) * 0.26f * std::sqrt(static_cast<float>(i)), h = 1.7f - i * 0.12f;
                        m.AddLathe(float3(x, 0, z), {float2(0.28f, 0), float2(0.2f, h * 0.5f), float2(0.22f, h * 0.8f), float2(0.1f, h), float2(0, h)}, 7);
                    }
                }}},
                {"temple", {FromSrgb8(168, 92, 64), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.1f, 1.8f, 0.14f, 1.2f);
                    Hall(m, 0, 0.14f, 0.1f, 1.2f, 0.4f, 0.75f);
                    for(int i = 0; i < 3; ++i) Hall(m, 1.0f, i * 0.36f, 0.5f, 0.34f - i * 0.06f, 0.2f, 0.34f - i * 0.06f);
                    Cone(m, 1.0f, 1.2f, 0.5f, 0.04f, 0.01f, 0.4f, 6);
                }}},
                {"castle", {FromSrgb8(232, 228, 216), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.1f, 0.95f, 0.75f, 0.45f, 4);
                    for(int i = 0; i < 3; ++i) Hall(m, 0, 0.45f + i * 0.42f, 0.1f, 1.1f - i * 0.28f, 0.26f, 0.95f - i * 0.25f);
                    Cone(m, -1.0f, 0, -0.5f, 0.35f, 0.28f, 0.3f, 4);
                    Hall(m, -1.0f, 0.3f, -0.5f, 0.45f, 0.25f, 0.4f);
                }}},
                {"forest", {FromSrgb8(72, 116, 66), [](MeshBuilder& m) {
                    for(int i = 0; i < 9; ++i) {
                        const float x = std::cos(i * 2.4f) * 0.35f * std::sqrt(static_cast<float>(i)), z = std::sin(i * 2.4f) * 0.3f * std::sqrt(static_cast<float>(i)), s = i == 0 ? 1.5f : 0.8f + 0.1f * (i % 3);
                        Cone(m, x, 0, z, 0.1f * s, 0.07f * s, 0.5f * s, 6);
                        Dome(m, x, 0.4f * s, z, 0.34f * s, 0.55f * s);
                    }
                }}},
                {"garden", {FromSrgb8(150, 166, 128), [](MeshBuilder& m) {
                    m.AddLathe(float3(-0.4f, 0, -0.4f), {float2(0.8f, 0), float2(0.8f, 0.08f), float2(0.7f, 0.04f), float2(0, 0.04f)}, 18);
                    for(int i = 0; i < 6; ++i) Block(m, -0.9f + i * 0.2f, 0.05f, -0.4f, 0.18f, 0.06f + 0.22f * std::sin(i / 5.0f * kPi), 0.22f);
                    Hall(m, 0.65f, 0.1f, 0.4f, 0.8f, 0.35f, 0.6f);
                    Hall(m, 0.65f, 0.6f, 0.4f, 0.5f, 0.22f, 0.4f);
                    Cone(m, -0.7f, 0, 0.6f, 0.4f, 0.1f, 0.6f, 5);
                }}},
                {"monastery", {FromSrgb8(236, 226, 210), [](MeshBuilder& m) {
                    for(int i = 0; i < 4; ++i) Cone(m, 0, i * 0.32f, 0.35f + i * 0.08f, 1.05f - i * 0.2f, 0.98f - i * 0.2f, 0.32f, 4);
                    Block(m, 0, 1.28f, 0.55f, 0.6f, 0.3f, 0.35f);
                    Roof(m, 0, 1.58f, 0.55f, 0.8f, 0.5f, 0.18f, 0.5f);
                    for(float x : {-1.1f, 1.1f}) {
                        Dome(m, x, 0.15f, -0.4f, 0.25f, 0.3f);
                        Cone(m, x, 0, -0.4f, 0.28f, 0.25f, 0.15f, 4);
                        Cone(m, x, 0.43f, -0.4f, 0.06f, 0.01f, 0.35f, 6);
                    }
                }}},
                {"gassho", {FromSrgb8(142, 112, 76), [](MeshBuilder& m) {
                    for(float x : {-0.75f, 0.35f}) {
                        Block(m, x, 0, x * 0.3f, 0.75f, 0.28f, 1.0f);
                        Roof(m, x, 0.28f, x * 0.3f, 0.95f, 1.2f, 1.0f, 0.95f);
                    }
                    Block(m, 1.05f, 0, -0.6f, 0.35f, 0.2f, 0.4f);
                    Roof(m, 1.05f, 0.2f, -0.6f, 0.45f, 0.55f, 0.45f, 0.45f);
                }}},
                {"torii", {FromSrgb8(206, 74, 48), [](MeshBuilder& m) {
                    for(float x : {-0.6f, 0.6f}) {
                        Cone(m, x, 0, -0.1f, 0.11f, 0.09f, 1.35f, 10);
                        for(float z : {-0.4f, 0.2f}) Cone(m, x, 0, z, 0.06f, 0.05f, 0.55f, 6);
                    }
                    Block(m, 0, 1.0f, -0.1f, 1.5f, 0.12f, 0.12f);
                    Block(m, 0, 1.3f, -0.1f, 1.9f, 0.14f, 0.2f);
                    Hall(m, 0, 0, 0.9f, 1.4f, 0.3f, 0.4f);
                }}},
                {"oldtown", {FromSrgb8(150, 128, 112), [](MeshBuilder& m) {
                    for(int i = 0; i < 8; ++i) Hall(m, -0.95f + (i % 4) * 0.62f, 0, (i < 4 ? -0.4f : 0.55f) + 0.08f * (i % 3), 0.45f, 0.26f + 0.08f * (i % 3), 0.4f);
                    Block(m, 0.1f, 0, 0.1f, 0.4f, 0.75f, 0.4f);
                    Hall(m, 0.1f, 0.75f, 0.1f, 0.4f, 0.25f, 0.4f);
                }}},
                {"altar", {FromSrgb8(72, 104, 160), [](MeshBuilder& m) {
                    for(int i = 0; i < 3; ++i) Cone(m, 0, i * 0.1f, 0.1f, 1.1f - i * 0.15f, 1.1f - i * 0.15f, 0.1f, 24);
                    for(int i = 0; i < 3; ++i) {
                        Cone(m, 0, 0.3f + i * 0.4f, 0.1f, 0.5f - i * 0.1f, 0.5f - i * 0.1f, 0.22f, 18);
                        Cone(m, 0, 0.5f + i * 0.4f, 0.1f, 0.72f - i * 0.13f, i == 2 ? 0.04f : 0.42f - i * 0.1f, i == 2 ? 0.45f : 0.18f, 18);
                    }
                }}},
                {"dolmen", {FromSrgb8(148, 146, 138), [](MeshBuilder& m) {
                    for(float x : {-0.45f, 0.35f}) Block(m, x, 0, 0.1f, 0.2f, 0.6f, 0.8f);
                    Block(m, -0.05f, 0.6f, 0.1f, 1.4f, 0.22f, 1.1f);
                    for(int i = 0; i < 3; ++i) Block(m, -0.9f + i * 0.95f, 0, 1.0f - 0.2f * (i % 2), 0.2f, 1.1f + 0.2f * i, 0.14f);
                }}},
                {"canal", {FromSrgb8(148, 164, 164), [](MeshBuilder& m) {
                    for(int i = 0; i < 9; ++i) {
                        const float a = i / 8.0f * kPi;
                        Block(m, -1.0f + i * 0.25f, std::max(0.0f, 0.55f * std::sin(a) - 0.1f), 0, 0.26f, 0.18f, 0.5f);
                    }
                    for(float x : {-1.0f, -0.45f, 0.45f, 1.0f}) Block(m, x, 0, 0, 0.15f, 0.3f, 0.5f);
                    Block(m, 0, 0.02f, -0.75f, 0.9f, 0.14f, 0.32f);
                    Roof(m, 0, 0.16f, -0.75f, 0.45f, 0.3f, 0.18f, 0.4f);
                    Hall(m, 0.9f, 0, 0.8f, 0.6f, 0.3f, 0.4f);
                }}},
                {"village", {FromSrgb8(176, 160, 130), [](MeshBuilder& m) {
                    for(int i = 0; i < 6; ++i) Hall(m, std::cos(i * 1.05f) * 0.85f, 0, 0.1f + std::sin(i * 1.05f) * 0.7f, 0.5f, 0.28f, 0.4f);
                    m.AddLathe(float3(0, 0, 0.1f), {float2(0.35f, 0), float2(0.35f, 0.07f), float2(0, 0.04f)}, 14);
                }}},
                {"steppe", {FromSrgb8(230, 222, 204), [](MeshBuilder& m) {
                    for(int i = 0; i < 3; ++i) {
                        const float x = -0.75f + i * 0.75f, z = i == 1 ? 0.5f : -0.2f;
                        Cone(m, x, 0, z, 0.38f, 0.38f, 0.28f, 16);
                        Cone(m, x, 0.28f, z, 0.42f, 0.08f, 0.22f, 16);
                    }
                    Cone(m, 0, 0, -0.5f, 0.25f, 0.05f, 0.3f, 7);
                    Cone(m, 0, 0.3f, -0.5f, 0.02f, 0.02f, 0.7f, 5);
                }}},
                {"church", {FromSrgb8(226, 208, 172), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.4f, 0.8f, 0.6f, 1.2f);
                    Gable(m, 0.6f, 0.95f, 0.4f, 1.0f);
                    Block(m, 0, 0, -0.3f, 1.2f, 0.85f, 0.2f);
                    Cone(m, 0, 0.85f, -0.3f, 0.2f, 0.2f, 0.35f, 4);
                    Cone(m, 0, 1.2f, -0.3f, 0.24f, 0, 0.45f, 4);
                    Block(m, 0, 1.6f, -0.3f, 0.05f, 0.3f, 0.05f);
                    Block(m, 0, 1.73f, -0.3f, 0.18f, 0.05f, 0.05f);
                }}},
                {"terrace", {FromSrgb8(128, 166, 116), [](MeshBuilder& m) {
                    for(int i = 0; i < 7; ++i) m.AddLathe(float3(0.1f * i, i * 0.14f, 0.1f * i), {float2(1.15f - i * 0.13f, 0), float2(1.15f - i * 0.13f, 0.16f), float2(1.1f - i * 0.13f, 0.13f), float2(0, 0.13f)}, 11 + i);
                    Hall(m, 0.65f, 0.95f, 0.65f, 0.3f, 0.2f, 0.25f);
                }}},
                {"tower", {FromSrgb8(160, 136, 112), [](MeshBuilder& m) {
                    for(int i = 0; i < 6; ++i) {
                        Cone(m, 0, 0.1f + i * 0.28f, 0.1f, 0.42f - i * 0.045f, 0.4f - i * 0.045f, 0.2f, 8);
                        Cone(m, 0, 0.3f + i * 0.28f, 0.1f, 0.55f - i * 0.05f, 0.36f - i * 0.045f, 0.08f, 8);
                    }
                    Cone(m, 0, 0, 0.1f, 0.7f, 0.65f, 0.1f, 8);
                    Cone(m, 0, 1.78f, 0.1f, 0.1f, 0.01f, 0.35f, 8);
                }}},
                {"tulou", {FromSrgb8(196, 160, 110), [](MeshBuilder& m) {
                    for(int k = 0; k < 2; ++k) {
                        const float x = k ? 0.85f : -0.35f, z = k ? -0.35f : 0.3f, s = k ? 0.55f : 0.95f;
                        m.AddLathe(float3(x, 0, z), {float2(s, 0), float2(s * 0.97f, 0.6f), float2(s * 1.12f, 0.58f), float2(s * 0.85f, 0.74f), float2(s * 0.62f, 0.58f), float2(s * 0.7f, 0.55f), float2(s * 0.7f, 0.02f)}, 24);
                        Hall(m, x, 0, z, s * 0.4f, 0.16f, s * 0.35f);
                    }
                }}},
                {"ruins", {FromSrgb8(184, 160, 124), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.1f, 2.1f, 0.16f, 1.5f);
                    Block(m, 0.1f, 0.16f, 0.3f, 1.4f, 0.14f, 0.8f);
                    for(int i = 0; i < 8; ++i) Cone(m, -0.45f + (i % 4) * 0.36f, 0.3f, 0.1f + (i / 4) * 0.45f, 0.08f, 0.07f, 0.15f + 0.16f * ((i * 3) % 4), 8);
                    for(float x : {-0.9f, 0.9f}) Block(m, x, 0.16f, -0.5f, 0.3f, 0.35f, 0.25f);
                }}},
                {"route", {FromSrgb8(156, 146, 124), [](MeshBuilder& m) {
                    for(int i = 0; i < 7; ++i) Block(m, std::sin(i * 0.9f) * 0.35f, 0, -0.9f + i * 0.28f, 0.7f, 0.06f + i * 0.07f, 0.26f);
                    Block(m, -0.4f, 0.45f, 0.95f, 0.12f, 0.6f, 0.12f);
                    Block(m, 0.5f, 0.45f, 0.95f, 0.12f, 0.6f, 0.12f);
                    Roof(m, 0.05f, 1.05f, 0.95f, 1.3f, 0.5f, 0.28f, 0.9f);
                    for(float x : {-1.0f, 1.0f}) Cone(m, x, 0, -0.3f, 0.12f, 0.05f, 0.6f, 5);
                }}},
                {"ice", {FromSrgb8(214, 230, 238), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.5f, 0.8f, 0.05f, 1.3f, 6);
                    Cone(m, 0.75f, 0, 0.35f, 0.5f, 0.04f, 0.85f, 6);
                    for(int i = 0; i < 8; ++i) Cone(m, -1.0f + (i % 4) * 0.6f + 0.15f * (i / 4), 0, -0.75f + (i / 4) * 0.45f, 0.26f, 0.22f, 0.1f + 0.05f * (i % 3), 5 + i % 3);
                }}},
                {"bamboo", {FromSrgb8(104, 150, 74), [](MeshBuilder& m) {
                    for(int i = 0; i < 16; ++i) {
                        const float x = std::cos(i * 2.4f) * 0.28f * std::sqrt(static_cast<float>(i)), z = 0.2f + std::sin(i * 2.4f) * 0.22f * std::sqrt(static_cast<float>(i)), h = 1.2f + 0.2f * (i % 4);
                        Cone(m, x, 0, z, 0.04f, 0.03f, h, 6);
                        Cone(m, x, h * 0.7f, z, 0.16f, 0, h * 0.4f, 5);
                    }
                    Dome(m, -0.2f, 0, -0.85f, 0.28f, 0.35f);
                    Dome(m, -0.2f, 0.3f, -0.95f, 0.18f, 0.25f);
                }}},
                {"mine", {FromSrgb8(140, 124, 104), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.4f, 1.1f, 0.3f, 1.2f, 7);
                    Block(m, -0.28f, 0, -0.55f, 0.14f, 0.6f, 0.4f);
                    Block(m, 0.28f, 0, -0.55f, 0.14f, 0.6f, 0.4f);
                    Block(m, 0, 0.6f, -0.55f, 0.8f, 0.14f, 0.4f);
                    Block(m, 0, 0.05f, -1.0f, 0.3f, 0.2f, 0.4f);
                    Hall(m, 0.95f, 0, -0.4f, 0.5f, 0.28f, 0.4f);
                }}},
                {"volcano", {FromSrgb8(112, 122, 150), [](MeshBuilder& m) {
                    m.AddLathe(float3(0, 0, 0.2f), {float2(1.3f, 0), float2(0.75f, 0.45f), float2(0.42f, 1.0f), float2(0.2f, 1.5f), float2(0.14f, 1.5f), float2(0, 1.38f)}, 16);
                }}},
                {"island", {FromSrgb8(96, 140, 104), [](MeshBuilder& m) {
                    m.AddLathe(float3(-0.3f, 0, 0.2f), {float2(0.95f, 0), float2(0.8f, 0.15f), float2(0.45f, 0.7f), float2(0.1f, 0.95f), float2(0, 0.95f)}, 9);
                    m.AddLathe(float3(0.85f, 0, -0.4f), {float2(0.4f, 0), float2(0.3f, 0.12f), float2(0.1f, 0.45f), float2(0, 0.45f)}, 8);
                    for(int i = 0; i < 4; ++i) {
                        Cone(m, -0.9f + i * 0.35f, 0.15f, -0.4f, 0.04f, 0.03f, 0.55f, 5);
                        Cone(m, -0.9f + i * 0.35f, 0.65f, -0.4f, 0.26f, 0.02f, 0.16f, 6);
                    }
                }}},
                {"rockart", {FromSrgb8(176, 108, 84), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.5f, 2.1f, 1.2f, 0.5f);
                    Block(m, -0.8f, 0, 0.35f, 0.6f, 1.45f, 0.6f);
                    Block(m, 0.75f, 0, 0.3f, 0.7f, 0.95f, 0.6f);
                    for(int i = 0; i < 4; ++i) {
                        const float x = -0.15f + (i & 1) * 0.5f, y = 0.35f + (i >> 1) * 0.45f;
                        Block(m, x, y, 0.22f, 0.24f, 0.1f, 0.08f);
                        Block(m, x - 0.1f, y - 0.1f, 0.22f, 0.04f, 0.12f, 0.06f);
                        Block(m, x + 0.1f, y - 0.1f, 0.22f, 0.04f, 0.12f, 0.06f);
                        Block(m, x + 0.14f, y + 0.06f, 0.22f, 0.07f, 0.14f, 0.06f);
                    }
                }}},
                {"mill", {FromSrgb8(176, 96, 72), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.2f, 2.2f, 0.6f, 0.7f);
                    Roof(m, 0, 0.6f, 0.2f, 2.35f, 0.85f, 0.32f, 2.35f);
                    Block(m, 0.75f, 0, -0.6f, 0.6f, 0.4f, 0.5f);
                    Roof(m, 0.75f, 0.4f, -0.6f, 0.7f, 0.6f, 0.22f, 0.7f);
                    Cone(m, -0.8f, 0, -0.5f, 0.16f, 0.1f, 1.6f, 10);
                }}},
                {"academy", {FromSrgb8(120, 104, 88), [](MeshBuilder& m) {
                    Hall(m, 0, 0, 0.5f, 1.3f, 0.4f, 0.5f);
                    for(float x : {-0.9f, 0.9f}) Hall(m, x, 0, -0.1f, 0.45f, 0.3f, 0.75f);
                    Hall(m, 0, 0, -0.75f, 0.6f, 0.35f, 0.25f);
                }}},
                {"harbor", {FromSrgb8(188, 160, 124), [](MeshBuilder& m) {
                    Block(m, 0, 0.05f, 0, 1.6f, 0.25f, 0.5f);
                    Block(m, -0.75f, 0.2f, 0, 0.3f, 0.3f, 0.45f);
                    Block(m, 0.75f, 0.2f, 0, 0.25f, 0.2f, 0.4f);
                    for(int i = 0; i < 3; ++i) {
                        Cone(m, -0.5f + i * 0.5f, 0.3f, 0, 0.04f, 0.03f, 1.3f, 6);
                        Block(m, -0.5f + i * 0.5f, 0.6f, 0, 0.42f, 0.75f - 0.12f * std::abs(i - 1), 0.05f);
                    }
                }}},
                {"mangrove", {FromSrgb8(84, 132, 84), [](MeshBuilder& m) {
                    for(int i = 0; i < 6; ++i) {
                        const float x = -0.85f + (i % 3) * 0.8f + 0.2f * (i / 3), z = -0.35f + (i / 3) * 0.85f;
                        for(int k = 0; k < 4; ++k) Cone(m, x + std::cos(k * 1.57f) * 0.15f, 0, z + std::sin(k * 1.57f) * 0.15f, 0.04f, 0.03f, 0.35f, 5);
                        Dome(m, x, 0.3f, z, 0.42f, 0.5f);
                    }
                }}},
                {"wetland", {FromSrgb8(150, 160, 140), [](MeshBuilder& m) {
                    for(int i = 0; i < 5; ++i) m.AddLathe(float3(std::cos(i * 1.26f) * 0.7f, 0, 0.1f + std::sin(i * 1.26f) * 0.6f), {float2(0.4f, 0), float2(0.35f, 0.07f), float2(0, 0.07f)}, 10);
                    for(int i = 0; i < 4; ++i) {
                        const float x = -0.75f + i * 0.5f, z = (i & 1) ? 0.45f : -0.3f;
                        Cone(m, x, 0, z, 0.02f, 0.02f, 0.4f, 5);
                        Dome(m, x, 0.38f, z, 0.16f, 0.16f);
                        Cone(m, x - 0.12f, 0.45f, z, 0.03f, 0.02f, 0.28f, 5);
                    }
                }}},
                {"pithouse", {FromSrgb8(150, 120, 80), [](MeshBuilder& m) {
                    for(int i = 0; i < 3; ++i) Cone(m, -0.75f + i * 0.75f, 0, i == 1 ? 0.6f : -0.1f, 0.48f, 0.05f, 0.75f, 9);
                    for(float x : {-0.15f, 0.15f}) Cone(m, x, 0, -0.75f, 0.06f, 0.05f, 1.1f, 6);
                    Block(m, 0, 0.7f, -0.75f, 0.5f, 0.07f, 0.3f);
                }}},
                {"desert", {FromSrgb8(222, 184, 118), [](MeshBuilder& m) {
                    for(int i = 0; i < 5; ++i) {
                        const float x = -0.8f + (i * 0.67f) - (i / 3) * 1.6f, z = (i / 3) * 0.8f - 0.2f;
                        m.AddLathe(float3(x, 0, z), {float2(0.65f, 0), float2(0.35f, 0.25f), float2(0.06f, 0.6f + 0.1f * (i % 2)), float2(0, 0.6f + 0.1f * (i % 2))}, 5);
                    }
                }}},
                {"kiln", {FromSrgb8(202, 214, 226), [](MeshBuilder& m) {
                    for(int i = 0; i < 5; ++i) Dome(m, -0.8f + i * 0.4f, i * 0.12f, 0.5f, 0.4f, 0.35f);
                    Cone(m, 1.1f, 0, 0.5f, 0.16f, 0.12f, 1.2f, 8);
                    m.AddLathe(float3(-0.2f, 0, -0.55f), {float2(0.2f, 0), float2(0.4f, 0.35f), float2(0.36f, 0.6f), float2(0.14f, 0.8f), float2(0.2f, 0.95f), float2(0, 0.9f)}, 16);
                }}},
                {"te_wahipounamu", {FromSrgb8(186, 206, 216), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.3f, 0.95f, 0, 1.9f, 6);
                    Cone(m, -0.8f, 0, 0, 0.65f, 0, 1.2f, 5);
                    Cone(m, 0.8f, 0, -0.1f, 0.7f, 0, 1.4f, 7);
                }}},
                {"town", {FromSrgb8(206, 150, 112), [](MeshBuilder& m) {
                    for(int i = 0; i < 9; ++i) Hall(m, -0.85f + (i % 3) * 0.8f + (i / 3) * 0.1f, 0, 0.75f - (i / 3) * 0.62f, 0.55f, 0.35f + (i * 5 % 4) * 0.12f, 0.42f);
                    Block(m, -0.05f, 0, 0.2f, 0.34f, 1.3f, 0.34f);
                    Cone(m, -0.05f, 1.3f, 0.2f, 0.24f, 0, 0.6f, 4);
                }}},
                {"cathedral", {FromSrgb8(214, 206, 190), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.45f, 0.75f, 0.85f, 1.5f);
                    Gable(m, 0.85f, 0.85f, 0.45f, 1.5f);
                    Block(m, 0, 0, 0.6f, 1.7f, 0.7f, 0.45f);
                    for(float x : {-0.45f, 0.45f}) {
                        Block(m, x, 0, -0.35f, 0.42f, 1.2f, 0.42f);
                        Cone(m, x, 1.2f, -0.35f, 0.24f, 0, 0.9f, 8);
                        for(int i = 0; i < 4; ++i) Block(m, x * 1.35f, 0, 0.0f + i * 0.35f, 0.1f, 0.6f, 0.1f);
                    }
                    Cone(m, 0, 0.9f, 0.6f, 0.12f, 0, 1.0f, 8);
                }}},
                {"abbey", {FromSrgb8(196, 176, 148), [](MeshBuilder& m) {
                    for(float z : {-0.6f, 0.75f}) Block(m, 0, 0, z, 1.9f, 0.42f, 0.35f);
                    for(float x : {-0.8f, 0.8f}) Block(m, x, 0, 0.1f, 0.35f, 0.42f, 1.5f);
                    Roof(m, 0, 0.42f, -0.6f, 2.0f, 0.5f, 0.2f, 1.6f);
                    Hall(m, 0, 0, 0.75f, 1.7f, 0.65f, 0.5f);
                    Block(m, 0.7f, 0, 0.75f, 0.4f, 1.35f, 0.4f);
                    Cone(m, 0.7f, 1.35f, 0.75f, 0.26f, 0, 0.45f, 4);
                }}},
                {"fortress", {FromSrgb8(170, 154, 130), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.1f, 1.15f, 1.0f, 0.25f, 7);
                    for(int i = 0; i < 5; ++i) {
                        const float a = i / 5.0f * 2 * kPi + 0.3f;
                        Cone(m, std::cos(a) * 0.9f, 0.1f, 0.1f + std::sin(a) * 0.75f, 0.22f, 0.2f, 0.9f, 10);
                        Cone(m, std::cos(a) * 0.9f, 1.0f, 0.1f + std::sin(a) * 0.75f, 0.27f, 0.27f, 0.14f, 10);
                    }
                    m.AddLathe(float3(0, 0.2f, 0.1f), {float2(0.88f, 0), float2(0.85f, 0.5f), float2(0.74f, 0.5f), float2(0.74f, 0)}, 10);
                    Block(m, 0.1f, 0.2f, 0.2f, 0.5f, 1.3f, 0.5f);
                    for(int i = 0; i < 4; ++i) Block(m, 0.1f + ((i & 1) ? 0.2f : -0.2f), 1.5f, 0.2f + ((i & 2) ? 0.2f : -0.2f), 0.12f, 0.15f, 0.12f);
                }}},
                {"chateau", {FromSrgb8(230, 214, 188), [](MeshBuilder& m) {
                    Hall(m, 0, 0, 0.4f, 1.6f, 0.6f, 0.5f);
                    Hall(m, 0, 0.1f, 0.35f, 0.6f, 0.75f, 0.6f);
                    for(float x : {-0.9f, 0.9f}) {
                        Cone(m, x, 0, 0.35f, 0.26f, 0.26f, 0.8f, 10);
                        Cone(m, x, 0.8f, 0.35f, 0.32f, 0, 0.6f, 10);
                        for(int i = 0; i < 3; ++i) Dome(m, x * 0.75f, 0, -0.9f + i * 0.35f, 0.13f, 0.24f);
                    }
                    m.AddLathe(float3(0, 0, -0.55f), {float2(0.4f, 0), float2(0.4f, 0.1f), float2(0.33f, 0.06f), float2(0.05f, 0.06f), float2(0.03f, 0.4f), float2(0, 0.4f)}, 14);
                }}},
                {"medina", {FromSrgb8(210, 168, 120), [](MeshBuilder& m) {
                    for(int i = 0; i < 12; ++i) {
                        const float h = 0.3f + (i * 7 % 5) * 0.12f;
                        Block(m, -0.9f + (i % 4) * 0.6f, 0, 0.7f - (i / 4) * 0.6f, 0.52f, h, 0.5f);
                        if(i % 3 == 1) Dome(m, -0.9f + (i % 4) * 0.6f, h, 0.7f - (i / 4) * 0.6f, 0.2f, 0.18f);
                    }
                    Block(m, 0.35f, 0, 0.3f, 0.3f, 1.5f, 0.3f);
                    Block(m, 0.35f, 1.5f, 0.3f, 0.18f, 0.25f, 0.18f);
                }}},
                {"mosque", {FromSrgb8(92, 152, 168), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.3f, 1.3f, 0.6f, 1.1f);
                    Block(m, 0, 0, -0.3f, 0.6f, 0.85f, 0.15f);
                    Cone(m, 0, 0.6f, 0.35f, 0.45f, 0.45f, 0.2f, 16);
                    Dome(m, 0, 0.8f, 0.35f, 0.5f, 0.55f);
                    for(float x : {-0.5f, 0.5f}) Dome(m, x, 0.6f, 0.0f, 0.17f, 0.2f);
                    for(float x : {-0.95f, 0.95f}) {
                        Cone(m, x, 0, -0.1f, 0.12f, 0.09f, 1.4f, 10);
                        Cone(m, x, 1.1f, -0.1f, 0.17f, 0.17f, 0.07f, 10);
                        Cone(m, x, 1.4f, -0.1f, 0.1f, 0, 0.35f, 10);
                    }
                }}},
                {"columns", {FromSrgb8(226, 208, 176), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.3f, 2.1f, 0.12f, 1.0f);
                    Block(m, 0, 0.12f, 0.3f, 1.9f, 0.1f, 0.8f);
                    for(int i = 0; i < 5; ++i) Cone(m, -0.8f + i * 0.4f, 0.22f, 0.0f, 0.1f, 0.08f, i == 3 ? 0.5f : 1.0f, 10);
                    for(int i = 0; i < 3; ++i) Cone(m, -0.8f + i * 0.4f, 0.22f, 0.6f, 0.1f, 0.08f, 1.0f, 10);
                    Block(m, -0.4f, 1.22f, 0.0f, 1.1f, 0.14f, 0.22f);
                    Block(m, 0.5f, 0, -0.7f, 0.22f, 0.22f, 0.22f);
                    Cone(m, 1.0f, 0, -0.75f, 0.1f, 0.1f, 0.3f, 10);
                }}},
                {"vineyard", {FromSrgb8(132, 150, 84), [](MeshBuilder& m) {
                    for(int i = 0; i < 5; ++i)
                        for(int j = 0; j < 7; ++j) Dome(m, -1.0f + j * 0.33f, 0.04f * i, -0.8f + i * 0.35f, 0.13f, 0.28f);
                    Hall(m, 0.4f, 0.1f, 1.0f, 0.8f, 0.4f, 0.4f);
                    Cone(m, -0.3f, 0.1f, 1.0f, 0.2f, 0.2f, 0.7f, 10);
                    Cone(m, -0.3f, 0.8f, 1.0f, 0.25f, 0, 0.3f, 10);
                }}},
                {"savanna", {FromSrgb8(178, 160, 88), [](MeshBuilder& m) {
                    for(int i = 0; i < 3; ++i) {
                        const float x = -0.8f + i * 0.8f, z = i == 1 ? 0.7f : 0.2f, s = i == 1 ? 1.2f : 0.85f;
                        Cone(m, x, 0, z, 0.07f * s, 0.05f * s, 0.8f * s, 6);
                        Cone(m, x, 0.8f * s, z, 0.25f * s, 0.65f * s, 0.16f * s, 9);
                        Dome(m, x, 0.96f * s, z, 0.65f * s, 0.14f * s);
                    }
                    for(int i = 0; i < 3; ++i) {
                        const float x = -0.5f + i * 0.5f;
                        Block(m, x, 0.2f, -0.6f, 0.34f, 0.2f, 0.14f);
                        for(int k = 0; k < 4; ++k) Block(m, x + ((k & 1) ? 0.13f : -0.13f), 0, -0.6f + ((k & 2) ? 0.04f : -0.04f), 0.04f, 0.2f, 0.04f);
                        Block(m, x + 0.2f, 0.32f, -0.6f, 0.1f, 0.24f, 0.1f);
                    }
                }}},
                {"modern", {FromSrgb8(222, 222, 216), [](MeshBuilder& m) {
                    Block(m, -0.5f, 0, 0.4f, 0.8f, 1.3f, 0.6f);
                    Block(m, 0.35f, 0.35f, 0.2f, 1.4f, 0.28f, 0.8f);
                    for(int i = 0; i < 3; ++i) Block(m, 0.0f + i * 0.45f, 0, 0.0f, 0.07f, 0.35f, 0.07f);
                    Block(m, 0.4f, 0.63f, 0.3f, 0.7f, 0.22f, 0.5f);
                    for(int i = 0; i < 4; ++i) Block(m, -0.5f, 0.2f + i * 0.28f, 0.09f, 0.7f, 0.12f, 0.06f);
                    Cone(m, 1.0f, 0, -0.5f, 0.3f, 0.3f, 0.15f, 18);
                }}},
                {"cave", {FromSrgb8(140, 126, 108), [](MeshBuilder& m) {
                    m.AddLathe(float3(0, 0, 0.4f), {float2(1.1f, 0), float2(1.0f, 0.5f), float2(0.6f, 1.1f), float2(0.3f, 1.3f), float2(0, 1.35f)}, 9);
                    for(float x : {-0.42f, 0.42f}) Cone(m, x, 0, -0.65f, 0.25f, 0.14f, 0.85f, 6);
                    Block(m, 0, 0.75f, -0.6f, 1.1f, 0.22f, 0.4f);
                    for(int i = 0; i < 4; ++i) {
                        Cone(m, -0.25f + i * 0.17f, 0.45f + (i & 1) * 0.1f, -0.62f, 0.01f, 0.06f, 0.35f, 5);
                        Cone(m, -0.22f + i * 0.16f, 0, -0.75f, 0.07f, 0, 0.16f + (i & 1) * 0.1f, 5);
                    }
                }}},
                {"stupa", {FromSrgb8(224, 196, 132), [](MeshBuilder& m) {
                    for(int i = 0; i < 3; ++i) Cone(m, 0, i * 0.13f, 0.1f, 1.05f - i * 0.14f, 1.02f - i * 0.14f, 0.13f, 4);
                    m.AddLathe(float3(0, 0.39f, 0.1f), {float2(0.7f, 0), float2(0.66f, 0.3f), float2(0.42f, 0.6f), float2(0.24f, 0.7f), float2(0.16f, 1.0f), float2(0.06f, 1.5f), float2(0, 1.75f)}, 16);
                    for(int i = 0; i < 4; ++i) m.AddLathe(float3((i & 1) ? 0.9f : -0.9f, 0.1f, 0.1f + ((i & 2) ? 0.85f : -0.85f)), {float2(0.18f, 0), float2(0.16f, 0.15f), float2(0.05f, 0.3f), float2(0, 0.55f)}, 10);
                }}},
                {"stave", {FromSrgb8(120, 84, 56), [](MeshBuilder& m) {
                    for(int i = 0; i < 3; ++i) {
                        Block(m, 0, i * 0.5f, 0.2f, 1.3f - i * 0.35f, 0.3f, 1.4f - i * 0.4f);
                        Gable(m, 0.3f + i * 0.5f, 1.6f - i * 0.4f, 0.4f, 1.5f - i * 0.35f);
                    }
                    Block(m, 0, 1.5f, 0.2f, 0.25f, 0.3f, 0.25f);
                    Cone(m, 0, 1.75f, 0.2f, 0.2f, 0, 0.6f, 4);
                }}},
                {"windmill", {FromSrgb8(186, 160, 130), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0.3f, 0.55f, 0.35f, 1.1f, 8);
                    Dome(m, 0, 1.1f, 0.3f, 0.36f, 0.3f);
                    for(int i = 1; i < 6; ++i) {
                        const float r = i * 0.17f;
                        for(int k = 0; k < 4; ++k) Block(m, ((k & 1) ? r : -r) * 0.75f, 1.12f + ((k & 2) ? r : -r) * 0.75f, -0.12f, 0.17f, 0.17f, 0.05f);
                    }
                    m.AddLathe(float3(-0.9f, 0, -0.4f), {float2(0.4f, 0), float2(0.4f, 0.06f), float2(0, 0.04f)}, 14);
                }}},
                {"bridge", {FromSrgb8(180, 170, 152), [](MeshBuilder& m) {
                    for(int i = 0; i < 4; ++i) Block(m, -0.9f + i * 0.6f, 0, 0.1f, 0.18f, 0.8f, 0.5f);
                    for(int i = 0; i < 13; ++i) Block(m, -1.2f + i * 0.2f, 0.62f + 0.14f * std::abs(std::sin(i * 0.5236f + 0.2f)), 0.1f, 0.2f, 0.18f, 0.46f);
                    Block(m, 0, 0.9f, 0.1f, 2.6f, 0.14f, 0.5f);
                    for(int i = 0; i < 7; ++i) Block(m, -1.1f + i * 0.36f, 1.04f, 0.1f, 0.1f, 0.24f, 0.4f);
                    Block(m, 0, 1.28f, 0.1f, 2.4f, 0.08f, 0.44f);
                }}},
                {"rail", {FromSrgb8(150, 110, 92), [](MeshBuilder& m) {
                    for(int i = 0; i < 5; ++i) Block(m, -1.0f + i * 0.5f, 0, 0.1f, 0.16f, 0.6f, 0.35f);
                    Block(m, 0, 0.6f, 0.1f, 2.5f, 0.12f, 0.45f);
                    for(int i = 0; i < 3; ++i) Block(m, -0.75f + i * 0.62f, 0.78f, 0.1f, 0.54f, 0.32f, 0.3f);
                    Block(m, 1.05f, 0.78f, 0.1f, 0.3f, 0.4f, 0.3f);
                    Cone(m, 0.8f, 1.1f, 0.1f, 0.06f, 0.09f, 0.25f, 8);
                    Cone(m, 0, 0, 0.9f, 0.9f, 0, 1.2f, 6);
                }}},
                {"mission", {FromSrgb8(198, 116, 84), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0.4f, 1.0f, 0.75f, 1.2f);
                    Block(m, 0, 0, -0.25f, 1.3f, 0.85f, 0.2f);
                    Block(m, 0, 0.85f, -0.25f, 0.7f, 0.3f, 0.2f);
                    Dome(m, 0, 1.1f, -0.25f, 0.25f, 0.25f);
                    Block(m, 0.95f, 0, 0.1f, 0.4f, 1.2f, 0.4f);
                    Cone(m, 0.95f, 1.2f, 0.1f, 0.26f, 0, 0.3f, 4);
                    Block(m, -0.9f, 0, -0.7f, 0.06f, 0.6f, 0.06f);
                    Block(m, -0.9f, 0.4f, -0.7f, 0.26f, 0.06f, 0.06f);
                }}},
                {"village_africa", {FromSrgb8(182, 128, 84), [](MeshBuilder& m) {
                    for(int i = 0; i < 6; ++i) {
                        const float a = i / 6.0f * 2 * kPi, s = 0.8f + 0.2f * (i % 2);
                        Cone(m, std::cos(a) * 0.85f, 0, 0.1f + std::sin(a) * 0.7f, 0.3f * s, 0.28f * s, 0.4f * s, 10);
                        Cone(m, std::cos(a) * 0.85f, 0.4f * s, 0.1f + std::sin(a) * 0.7f, 0.42f * s, 0, 0.5f * s, 10);
                    }
                    Cone(m, 0, 0, 0.1f, 0.08f, 0.06f, 0.6f, 6);
                    Dome(m, 0, 0.55f, 0.1f, 0.4f, 0.45f);
                }}},
                {"longhouse", {FromSrgb8(148, 116, 78), [](MeshBuilder& m) {
                    for(int i = 0; i < 7; ++i) {
                        const float w = 0.5f - std::abs(i - 3) * 0.05f;
                        Block(m, -0.9f + i * 0.3f, 0, 0.3f, 0.3f, 0.25f, w * 1.4f);
                    }
                    Roof(m, 0, 0.22f, 0.3f, 2.3f, 1.0f, 0.65f, 1.8f);
                    for(int i = 0; i < 2; ++i) Cone(m, -0.7f + i * 1.4f, 0, -0.65f, 0.12f, 0.04f, 0.5f, 4);
                    Dome(m, 0, 0, -0.65f, 0.35f, 0.2f);
                }}},
                {"cenotaph", {FromSrgb8(150, 148, 144), [](MeshBuilder& m) {
                    Block(m, 0, 0, 0, 1.5f, 0.1f, 1.1f);
                    Block(m, 0, 0.1f, 0, 1.1f, 0.1f, 0.75f);
                    Block(m, 0, 0.2f, 0, 0.55f, 0.75f, 0.16f);
                }}},
                {"lantern", {FromSrgb8(140, 136, 128), [](MeshBuilder& m) {
                    Cone(m, 0, 0, 0, 0.4f, 0.3f, 0.12f, 6);
                    Cone(m, 0, 0.12f, 0, 0.11f, 0.09f, 0.5f, 6);
                    Cone(m, 0, 0.62f, 0, 0.16f, 0.28f, 0.1f, 6);
                    Cone(m, 0, 0.72f, 0, 0.18f, 0.18f, 0.26f, 6);
                    Cone(m, 0, 0.98f, 0, 0.42f, 0.04f, 0.2f, 6);
                    Dome(m, 0, 1.18f, 0, 0.07f, 0.12f);
                }}},
                {"hamlet", {FromSrgb8(162, 122, 84), [](MeshBuilder& m) {
                    for(int i = 0; i < 4; ++i) {
                        const float x = -0.75f + (i % 2) * 1.2f, z = 0.6f - (i / 2) * 1.0f;
                        Block(m, x, 0, z, 0.8f, 0.32f, 0.55f);
                        Roof(m, x, 0.32f, z, 1.05f, 0.8f, 0.5f, 0.75f);
                    }
                    Block(m, -0.1f, 0, 0.1f, 0.2f, 0.9f, 0.2f);
                    Cone(m, -0.1f, 0.9f, 0.1f, 0.16f, 0, 0.35f, 4);
                }}},
            };
            return recipes;
        }
        // clang-format on

        //! 別の形を借りる種別です。
        const std::unordered_map<std::string, std::string>& Aliases() {
            static const std::unordered_map<std::string, std::string> aliases = {{"canyon", "grand_canyon"}, {"reef", "great_barrier_reef"}, {"falls", "iguazu"},
                                                                                 {"pyramid", "chichen_itza"}, {"megalith", "stonehenge"}, {"hindu", "angkor"},
                                                                                 {"glacier", "te_wahipounamu"}, {"dunes", "desert"}, {"works", "mill"}};
            return aliases;
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 形の id を返します。
    //----------------------------------------------------------------------------
    std::vector<std::string> Shapes() {
        std::vector<std::string> shapes;
        for(const auto& [id, recipe] : Recipes()) shapes.push_back(id);
        std::sort(shapes.begin(), shapes.end());
        return shapes;
    }

    //----------------------------------------------------------------------------
    //! 別の形を借りる種別なら、その形の id にします。
    //----------------------------------------------------------------------------
    std::string ShapeOf(const std::string& kind) {
        const auto found = Aliases().find(kind);
        return found == Aliases().end() ? kind : found->second;
    }

    //----------------------------------------------------------------------------
    //! 遺産の見た目を作ります。
    //----------------------------------------------------------------------------
    Landmark Build(const std::string& shape, bool footing) {
        MeshBuilder builder;
        // 崩れた建物は高さを 0.4 倍に潰すので、その分も深く伸ばす。丸いマスと見間違えないように、角のある岩にする
        if(footing)
            builder.AddLathe(float3(0, 0, 0), {float2(1.4f, -1.1f), float2(1.1f, 0.0f), float2(0.0f, 0.0f)}, 7);
        const auto  it = Recipes().find(ShapeOf(shape));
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
    //! 行き先の目印の旗の形を作ります。
    //----------------------------------------------------------------------------
    MeshData BuildFlag() {
        MeshBuilder builder;
        builder.AddLathe(float3(0, 0, 0), {float2(0.07f, 0.0f), float2(0.07f, 1.7f), float2(0, 1.76f)}, 8);
        // 手前と奥のどちらから見ても見えるように、裏表を張る
        const float3 top(0, 1.68f, 0), bottom(0, 0.94f, 0), upper(1.0f, 1.36f, 0), lower(1.0f, 1.26f, 0);
        builder.AddQuad(bottom, top, upper, lower);
        builder.AddQuad(lower, upper, top, bottom);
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
