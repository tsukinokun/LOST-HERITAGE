//----------------------------------------------------------------------------
//! @file   BoardSceneParts.hpp
//! @brief  盤面のシーンの .cpp だけが使う、共通の include と小さな関数
//----------------------------------------------------------------------------
#pragma once

#include "App/BoardScene.hpp"

#include "App/Controls.hpp"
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

    namespace BoardSceneParts {
        //----------------------------------------------------------------------------
        //! 決める操作の名前を、クリックでもよいときはそれも添えて返します。
        //! @return 名前（例 "SPACE／クリック"）
        //----------------------------------------------------------------------------
        inline std::string TapName() {
            return Controls::Get().Name(Act::Decide) + (Controls::Get().ShowsPad() ? "" : "／クリック");
        }

        //----------------------------------------------------------------------------
        //! 季節の恵みの光の粒の色を返します（金は灯と修復だけに使うので避ける）。
        //! @param  [in] id 恵みの id
        //! @return 2つの色（HDR）
        //----------------------------------------------------------------------------
        inline std::pair<hlslpp::float4, hlslpp::float4> BlessingColors(const std::string& id) {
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

        inline constexpr float kTileHeight    = 0.14f;     // マスの上面の高さ
        inline constexpr float kPickRadius    = 64.0f;     // クリックを受け取る、マスからの距離（高さ720の画面での画素）
        inline constexpr float kPullStep      = 0.14f;     // ホイール1目盛りで引く量
        inline constexpr float kAutoPull      = 0.30f;     // 進む先を見せるために、ひとりでに引く量の上限
        inline constexpr float kFastForward   = 3.0f;      // 人の番に F を押している間の速さ

        inline constexpr float       kCpuSpeeds[]     = {1.0f, 3.0f, 8.0f};                  // CPU の番の速さの段
        inline constexpr const char* kCpuSpeedNames[] = {"ふつう", "速い", "とても速い"};    // 速さの段の名前

        // 建物はマスの奥に立てる（手前のコマと重ならない）
        inline const hlslpp::float3 kBuildingOffset(0.0f, 0.0f, 1.9f);    // 遺産の建物のいつもの位置（マスの奥）。込み合う所では PlaceBuildings が向きを変える

        //----------------------------------------------------------------------------
        //! プレイヤーの色を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 色（linear）
        //----------------------------------------------------------------------------
        inline hlslpp::float4 PlayerColor(u32 player) {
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
        inline const char* StyleName(CpuStyle style) {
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
        inline std::string RegionName(const std::string& region) {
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

    }    // namespace BoardSceneParts
}    // namespace LostHeritage
