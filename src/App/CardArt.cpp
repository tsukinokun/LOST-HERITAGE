//----------------------------------------------------------------------------
//! @file   CardArt.cpp
//! @brief  記憶のカードの絵の実装
//----------------------------------------------------------------------------
#include "App/CardArt.hpp"

#include "App/Landmarks.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/Core/IO/DataTable.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>

// 名前空間 : LostHeritage::CardArt
namespace LostHeritage::CardArt {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;

    //! 写真1枚の出どころです。
    struct PhotoData {
        std::string id;         // 世界遺産の番号
        std::string by;         // 「撮影」か「作」（作者不詳なら空）
        std::string author;     // 撮った人
        std::string license;    // ライセンスの短い名前（CC BY-SA 4.0 など）
    };

    template <class Archive>
    void load(Archive& archive, PhotoData& p) {
        archive(cereal::make_nvp("by", p.by), cereal::make_nvp("author", p.author), cereal::make_nvp("license", p.license));
    }

    namespace {
        //----------------------------------------------------------------------------
        //! 写真を探します。
        //! @param  [in] heritage 遺産
        //! @return 写真（無ければ null）
        //----------------------------------------------------------------------------
        const PhotoData* Find(const HeritageData& heritage) {
            static const auto photos = [] {
                Tsukino::IO::DataTable<PhotoData> table;
                if(!table.Load("Assets/Cards/Credits.json", "cards"))
                    Tsukino::Core::Log::Error("The card photos cannot be loaded: " + table.Error());
                return table;
            }();
            return photos.Find(std::to_string(heritage.number));
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 記憶のカードの表を置きます。
    //----------------------------------------------------------------------------
    Entity Place(Scene& scene, const HeritageData& heritage, const float2& center, float width, int order, Entity parent, std::vector<Entity>& parts) {
        const Entity card  = Paper::Picture(scene, "CardFront", center, float2(width, width * kAspect), order, parent);
        const float  photo = width * 624.0f / 720.0f;
        const float2 middle(-width * 4.0f / 720.0f, -width * 15.0f / 720.0f);
        parts.push_back(card);
        const bool   hasPhoto = Find(heritage) != nullptr;
        const float2 size     = hasPhoto ? float2(photo, photo / 1.5f) : float2(photo / 1.5f, photo / 1.5f);
        const Entity picture  = Paper::Picture(scene, "StampColor", middle, size, order + 1, card);
        auto&        sprite   = scene.GetRegistry().GetComponent<SpriteComponent>(picture);
        sprite.raycastTarget  = false;
        parts.push_back(picture);
        if(hasPhoto) {
            sprite.textureHandle = Tsukino::EngineIntegration::LoadAsset(scene, "Assets/Cards/" + std::to_string(heritage.number) + ".jpg");
            const Entity frame = Paper::Picture(scene, "CardFrame", float2(0, 0), float2(width, width * kAspect), order + 2, card);
            scene.GetRegistry().GetComponent<SpriteComponent>(frame).raycastTarget = false;
            parts.push_back(frame);
        } else {
            static const std::vector<std::string> s_Shapes = Landmarks::Shapes();
            const auto                            found    = std::find(s_Shapes.begin(), s_Shapes.end(), Landmarks::ShapeOf(heritage.shape));
            const int                             index    = found == s_Shapes.end() ? 0 : static_cast<int>(found - s_Shapes.begin());
            const float                           left = 0.1f * static_cast<float>(index % 10), upper = 0.1f * static_cast<float>(index / 10);
            sprite.uvRect = float4(left, upper, left + 0.1f, upper + 0.1f);
        }
        parts.push_back(Paper::Write(scene, heritage.name, float2(float(middle.x), width * 0.292f), kPen, width * 0.0011f, order + 3, card, true, Paper::Align::Center, photo));
        // 登録年は、上の縁に小さく書く
        if(heritage.year > 0)
            parts.push_back(Paper::Write(scene, std::to_string(heritage.year) + "年 登録", float2(width * 0.43f, -width * 0.334f), kPencil, width * 0.00095f, order + 3, card, false, Paper::Align::Right));
        return card;
    }

    //----------------------------------------------------------------------------
    //! 写真の出どころを返します。
    //----------------------------------------------------------------------------
    std::string Credit(const HeritageData& heritage) {
        // CC BY と CC BY-SA の写真は、撮った人とライセンスを必ず書く
        const PhotoData* photo = Find(heritage);
        if(!photo)
            return "";
        return (photo->by.empty() ? "" : photo->by + " ") + photo->author + " ／ " + photo->license + "（Wikimedia Commons）";
    }

}    // namespace LostHeritage::CardArt
