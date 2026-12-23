//----------------------------------------------------------------------------
//! @file   LedgerView.hpp
//! @brief  手帳の見開きに書く成績表
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <hlsl++.h>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 手帳の見開きに書く成績表です。
    class LedgerView {
    public:
        //! 1行の見出しです。
        struct Entry {
            std::string    name;     // 名前
            hlslpp::float4 color;    // 色
            std::string    stamp;    // 判子の文字
        };

        //! 見開きを開きます。
        //! @param  [in] scene   シーン
        //! @param  [in] title   題
        //! @param  [in] note    題に添える文
        //! @param  [in] world   世界の修復度（0〜1）
        //! @param  [in] entries 行の見出し
        void Open(Tsukino::ECS::Scene& scene, const std::string& title, const std::string& note, float world, const std::vector<Entry>& entries);

        //! 閉じます。
        //! @param  [in] scene シーン
        void Close(Tsukino::ECS::Scene& scene);

        //! 行を書き換えます。
        //! @param  [in] scene シーン
        //! @param  [in] row   行の番号
        //! @param  [in] text  文
        //! @param  [in] ratio 棒の長さ（0〜1）
        //! @param  [in] done  書き終えたか（判子を押す）。false なら、棒をすぐにその長さにする
        //! @param  [in] stamp done のとき、判子も押すか（false なら棒だけ伸ばし、判子は Stamp で押す）
        void SetRow(Tsukino::ECS::Scene& scene, std::size_t row, const std::string& text, float ratio, bool done, bool stamp = true);

        //! 行に判子を押します。
        //! @param  [in] row 行の番号
        void Stamp(std::size_t row);

        //! 動かします。
        //! @param  [in] scene     シーン
        //! @param  [in] hidden    画面の外へ逃がすか
        //! @param  [in] deltaTime 経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, bool hidden, float deltaTime);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return !m_parts.empty(); }

    private:
        using Entity = Tsukino::ECS::Entity;

        //! 1行です。
        struct Row {
            Entity text{}, bar{}, stamp{}, mark{};
            float  target  = 0.0f;     // 棒の長さ
            float  shown   = 0.0f;     // 見えている棒の長さ
            float  pressed = -1.0f;    // 判子を押してからの時間（押していなければ負）
        };

        std::vector<Entity> m_parts;            // 部品
        std::vector<Row>    m_rows;             // 行
        Entity              m_book{};           // 見開き
        float               m_time  = 0.0f;     // 開いてからの時間
        float               m_aside = 0.0f;     // 画面の外へ逃げている度合い
    };

}    // namespace LostHeritage
