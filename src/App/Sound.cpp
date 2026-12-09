//----------------------------------------------------------------------------
//! @file   Sound.cpp
//! @brief  音楽と効果音の実装
//----------------------------------------------------------------------------
#include "App/Sound.hpp"

#include <Tsukino/Audio/AudioManager.hpp>
#include <Tsukino/Core/Math/Easing.hpp>
#include <Tsukino/Engine/Asset/AssetManager.hpp>
#include <Tsukino/Engine/Asset/Audio/AudioAsset.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <memory>
#include <string>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::EngineIntegration;

    namespace {
        //----------------------------------------------------------------------------
        //! 音のアセットを返します。
        //! @param  [in] scene  シーン
        //! @param  [in] handle ハンドル
        //! @return アセット（読めていなければ空）
        //----------------------------------------------------------------------------
        std::shared_ptr<Tsukino::Asset::AudioAsset> Find(Tsukino::ECS::Scene& scene, Tsukino::Asset::AssetHandle handle) {
            if(!handle.IsValid())
                return nullptr;
            return std::dynamic_pointer_cast<Tsukino::Asset::AudioAsset>(GetEngineContext(scene).assetManager->Get(handle));
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 音を読み込みます。
    //----------------------------------------------------------------------------
    void Sound::Load(Tsukino::ECS::Scene& scene) {
        constexpr const char* kEffects[] = {"Dice", "Step", "Gain", "Loss", "Torch", "Restore", "Shadow", "Card", "Event", "Blessing", "Result", "Select"};
        static_assert(std::size(kEffects) == static_cast<std::size_t>(Se::Count));
        for(std::size_t i = 0; i < m_effects.size(); ++i) m_effects[i] = LoadAsset(scene, std::string("Assets/Sound/") + kEffects[i] + ".wav");

        constexpr const char* kMusic[kLayers] = {"Wind", "Piano", "Strings", "Bells"};
        m_ready                               = true;
        for(int i = 0; i < kLayers; ++i) {
            m_music[i] = LoadAsset(scene, std::string("Assets/Sound/Music") + kMusic[i] + ".wav");
            if(const auto asset = Find(scene, m_music[i]))
                GetEngineContext(scene).audioManager->Prepare(*asset);
            else
                m_ready = false;
        }
    }

    //----------------------------------------------------------------------------
    //! 効果音を鳴らします。
    //----------------------------------------------------------------------------
    void Sound::Play(Tsukino::ECS::Scene& scene, Se se) {
        const auto handle = m_effects[static_cast<std::size_t>(se)];
        if(handle.IsValid())
            PlayAudio(scene, handle, 0.8f);
    }

    //----------------------------------------------------------------------------
    //! 音楽を進めます。
    //----------------------------------------------------------------------------
    void Sound::Update(Tsukino::ECS::Scene& scene, float restoration, float deltaTime) {
        if(!m_ready)
            return;
        auto&                                                            audio = *GetEngineContext(scene).audioManager;
        std::array<std::shared_ptr<Tsukino::Asset::AudioAsset>, kLayers> layers;
        for(int i = 0; i < kLayers; ++i) {
            layers[i] = Find(scene, m_music[i]);
            if(!layers[i] || !audio.IsPrepared(*layers[i]))
                return;
        }
        // 拍がずれないように、4本を同時に鳴らし始める
        if(!audio.IsPlaying(*layers[0])) {
            for(const auto& layer : layers) audio.Play(*layer, true, 0.0f);
        }

        const auto  rise              = [&](float from, float to) { return std::clamp((restoration - from) / (to - from), 0.0f, 1.0f); };
        const float targets[kLayers] = {0.30f - 0.22f * rise(0.1f, 0.7f), 0.5f, 0.32f * rise(0.08f, 0.3f), 0.28f * rise(0.3f, 0.6f)};
        for(int i = 0; i < kLayers; ++i) {
            m_volumes[i] = Tsukino::Core::Math::Easing::Damp(m_volumes[i], m_quiet ? 0.0f : targets[i], m_quiet ? 1.6f : 0.8f, deltaTime);
            audio.SetVolume(*layers[i], m_volumes[i]);
        }
    }

}    // namespace LostHeritage
