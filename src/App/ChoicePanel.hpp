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

    //! 選ぶ画面の1行です。
    struct Choice {
        std::string           label;             // 見出し
        std::string           detail;            // 説明
        bool                  enabled = true;    // 選べるか
        bool                  gold    = false;   // 説明を金色にするか
        std::function<void()> action;            // 選んだときの処理
    };

    //! 項目を並べて選ばせる画面です。数字キーかクリックで選び、いちばん下のボタンは Space・Enter でも選べます。
    class ChoicePanel {
    public:
        //! 画面を出します。前の画面は消えます。
        //! @param  [in,out] scene    シーン
        //! @param  [in]     position 左上の位置
        //! @param  [in]     title    題
        //! @param  [in]     value    題の下の金色の文
        //! @param  [in]     note     説明
        //! @param  [in]     choices  選べる物
        //! @param  [in]     last     いちばん下のボタン
        void Show(Tsukino::ECS::Scene&  scene,
                  const hlslpp::float2& position,
                  const std::string&    title,
                  const std::string&    value,
                  const std::string&    note,
                  std::vector<Choice>   choices,
                  Choice                last);

        //! 画面を消します。
        //! @param  [in,out] scene シーン
        void Clear(Tsukino::ECS::Scene& scene);

        //! 操作を受け取り、選ばれた物の処理を呼びます。
        //! @param  [in,out] scene シーン
        //! @return 何か選ばれたら true。
        bool Update(Tsukino::ECS::Scene& scene);

        //! 画面が出ているかを返します。
        //! @return 出ていれば true。
        [[nodiscard]] bool IsOpen() const noexcept { return !m_parts.empty(); }

    private:
        std::vector<Tsukino::ECS::Entity> m_parts;      // 部品
        std::vector<Tsukino::ECS::Entity> m_buttons;    // ボタン（最後は、いちばん下のボタン）
        std::vector<Choice>               m_choices;    // ボタンごとの中身
    };

}    // namespace LostHeritage
