//----------------------------------------------------------------------------
//! @file   ChoicePanel.hpp
//! @brief  項目を並べて選ばせる画面
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <hlsl++.h>

#include <functional>
#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 選ぶ画面の1つの項目です。
    struct Choice {
        std::string           label;             // 見出し
        std::string           detail;            // 説明
        bool                  enabled = true;    // 選べるか
        bool                  done    = false;   // もう済んでいるか（切符なら、半券が無く判子が押してある）
        std::function<void()> action;            // 選んだときの処理
        std::string           price;             // 値段（切符の見た目だけ。空なら書かない）
    };

    //! 選ぶ画面の見た目です。
    enum class PanelLook {
        Tickets,      // 手帳の1枚に挟んだ切符
        Postcards,    // 扇に広げた絵葉書
        Tags,         // 紐に下げた荷札
    };

    //! 項目を並べて選ばせる画面です。数字キーかクリックで選び、終わりの荷札は Space・Enter でも選べます。
    class ChoicePanel {
    public:
        //! 画面を出します。前の画面は消えます。
        //! @param  [in,out] scene   シーン
        //! @param  [in]     look    見た目
        //! @param  [in]     title   題
        //! @param  [in]     value   題に添える短い文
        //! @param  [in]     note    説明
        //! @param  [in]     choices 選べる物
        //! @param  [in]     last    終わりの荷札（見出しが空なら、札は出さずにキーだけ受け取る）
        //! @param  [in]     footer  札の下に添える小さな文（切符の見た目だけ。改行で行を分ける）
        void Show(Tsukino::ECS::Scene& scene,
                  PanelLook            look,
                  const std::string&   title,
                  const std::string&   value,
                  const std::string&   note,
                  std::vector<Choice>  choices,
                  Choice               last,
                  const std::string&   footer = "");

        //! 画面を消します。
        //! @param  [in,out] scene シーン
        void Clear(Tsukino::ECS::Scene& scene);

        //! 操作を受け取り、選ばれた物の処理を呼びます。
        //! @param  [in,out] scene シーン
        //! @return 何か選ばれたら true。
        bool Update(Tsukino::ECS::Scene& scene);

        //! 紙や札を動かします。
        //! @param  [in,out] scene     シーン
        //! @param  [in]     deltaTime 経過時間（秒）
        void Animate(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 画面が出ているかを返します。
        //! @return 出ていれば true。
        [[nodiscard]] bool IsOpen() const noexcept { return !m_items.empty(); }

    private:
        using Entity = Tsukino::ECS::Entity;

        //! 並んだ物1つです。最後は、終わりの荷札です。
        struct Item {
            Choice choice;                // 中身
            Entity body  = entt::null;    // 本体（無ければ null）
            Entity stub  = entt::null;    // 半券（無ければ null）
            float  tilt  = 0.0f;          // 傾き
            float  hover = 0.0f;          // 触れられている度合い
            float  torn  = -1.0f;         // 選ばれてからの時間（選ばれていなければ負）
        };

        //! 手帳の1枚と切符を置きます。
        void LayTickets(Tsukino::ECS::Scene& scene, const std::string& title, const std::string& value, const std::string& note, const std::string& footer);

        //! 絵葉書を置きます。
        void LayPostcards(Tsukino::ECS::Scene& scene, const std::string& title, const std::string& note);

        //! 荷札を置きます。
        void LayTags(Tsukino::ECS::Scene& scene, const std::string& title, const std::string& value);

        std::vector<Entity> m_parts;                        // 部品
        std::vector<Item>   m_items;                        // 並んだ物
        Entity              m_base = entt::null;            // 題の紙
        PanelLook           m_look = PanelLook::Tickets;    // 見た目
        std::string         m_title;                        // 題（同じ画面の作り直しかを見分ける）
        float               m_time = 0.0f;                  // 出てからの時間
    };

}    // namespace LostHeritage
