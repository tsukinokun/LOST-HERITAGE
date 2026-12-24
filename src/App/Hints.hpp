//----------------------------------------------------------------------------
//! @file   Hints.hpp
//! @brief  はじめての人への案内
//----------------------------------------------------------------------------
#pragma once
#include "App/SaveFile.hpp"

#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! はじめての人への案内です。人の番で、ある場面に初めてなったときに、付箋を1枚出します。
    //! 見た案内は hints.txt に残すので、試合をまたいで2度は出ません。
    class Hints {
    public:
        //! 設定と、もう見た案内を読みます。
        void Load() { m_settings = SaveFile::ReadHints(); }

        //! 場面に合わせて付箋を出し替えます。出している案内が候補にあれば、出したままにします。
        //! そうでなければ、候補のうち最初のまだ見ていない物を出します。
        //! @param  [in] scene      シーン
        //! @param  [in] candidates 今の場面に合う案内の id（先の物ほど先に出す。無ければ空）
        void Show(Tsukino::ECS::Scene& scene, const std::vector<std::string>& candidates);

        //! 付箋をしまいます。
        //! @param  [in] scene シーン
        void Clear(Tsukino::ECS::Scene& scene);

        //! 案内を出すかを返します。
        //! @return 出すなら true
        [[nodiscard]] bool IsOn() const noexcept { return m_settings.on; }

        //! 案内を出すかを切り替えます。出すようにしたときは、見た記録を消して最初から出します。
        //! @param  [in] scene シーン
        void Toggle(Tsukino::ECS::Scene& scene);

        //! まだ見ていない案内かを返します。
        //! @param  [in] id 場面の id
        //! @return 出すなら true（案内を出さない設定なら false）
        [[nodiscard]] bool IsNew(const std::string& id) const;

        //! 案内の文を返します（はじめての旅の付箋でも使う）。
        //! @param  [in] id 場面の id
        //! @return 文（{決める} などは、まだボタンの名前にしていない。無ければ空）
        [[nodiscard]] static std::string Text(const std::string& id);

        //! 文の {決める}・{戻る}・{前}・{次}・{上下左右}・{見渡す}・{速さ} を、今の人のボタンの名前にします。
        //! @param  [in] text 文
        //! @return 文
        [[nodiscard]] static std::string Fill(std::string text);

    private:
        using Entity = Tsukino::ECS::Entity;

        SaveFile::HintSettings m_settings;      // 設定と、もう見た案内
        std::string            m_current;       // 出している案内の id
        std::vector<Entity>    m_parts;         // 付箋と、その上の物
    };

}    // namespace LostHeritage
