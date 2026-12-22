//----------------------------------------------------------------------------
//! @file   Notebook.hpp
//! @brief  画面いっぱいに開く手帳の見開き
//----------------------------------------------------------------------------
#pragma once
#include "App/Paper.hpp"

#include <functional>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 画面いっぱいに開く手帳の見開きです。貼った紙を押すと、決めておいた処理を呼びます。
    class Notebook {
    public:
        using Entity = Tsukino::ECS::Entity;
        using Scene  = Tsukino::ECS::Scene;

        static constexpr int kOrder = 100;    // 見開きの重なりの順（貼る物は kOrder + 1 から）

        //! 新しい見開きにします。開いていなければ開きます。
        //! @param  [in] scene シーン
        //! @param  [in] paper 見開きの絵（開くときだけ効く）
        void Turn(Scene& scene, const std::string& paper = "Spread");

        //! 閉じます。
        //! @param  [in] scene シーン
        void Close(Scene& scene);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return m_book != entt::null; }

        //! 見開きを返します。
        //! @return エンティティ（開いていなければ null）
        [[nodiscard]] Entity Book() const noexcept { return m_book; }

        //! 画像を貼ります。
        //! @param  [in] scene  シーン
        //! @param  [in] name   画像の名前
        //! @param  [in] center 位置（見開きの真ん中から）
        //! @param  [in] size   大きさ
        //! @param  [in] depth  重なりの順（見開きから）
        //! @param  [in] parent 親（null なら見開き）
        //! @return エンティティ
        Entity Picture(Scene& scene, const std::string& name, const hlslpp::float2& center, const hlslpp::float2& size, int depth = 1, Entity parent = entt::null);

        //! 文字を書きます。
        //! @param  [in] scene    シーン
        //! @param  [in] text     文
        //! @param  [in] position 位置（見開きの真ん中から）
        //! @param  [in] color    色
        //! @param  [in] scale    大きさ
        //! @param  [in] align    揃え
        //! @param  [in] maxWidth 収める幅
        //! @param  [in] title    明朝で書くか
        //! @param  [in] parent   親（null なら見開き）
        //! @return エンティティ
        Entity Write(Scene&                scene,
                     const std::string&    text,
                     const hlslpp::float2& position,
                     const hlslpp::float4& color,
                     float                 scale,
                     Paper::Align          align    = Paper::Align::Left,
                     float                 maxWidth = 0.0f,
                     bool                  title    = false,
                     Entity                parent   = entt::null);

        //! 貼った物を、押せるようにします。
        //! @param  [in] scene  シーン
        //! @param  [in] body   貼った物
        //! @param  [in] tilt   傾き
        //! @param  [in] action 押したときの処理
        void Button(Scene& scene, Entity body, float tilt, std::function<void()> action);

        //! 文字を書いたテープを、押せるように貼ります。
        //! @param  [in] scene  シーン
        //! @param  [in] text   文
        //! @param  [in] center 位置（見開きの真ん中から）
        //! @param  [in] width  幅
        //! @param  [in] action 押したときの処理
        //! @return テープ
        Entity Tape(Scene& scene, const std::string& text, const hlslpp::float2& center, float width, std::function<void()> action);

        //! 題を添えた写真を、押せるように貼ります。
        //! @param  [in] scene   シーン
        //! @param  [in] picture 画像の名前（横3：縦2）
        //! @param  [in] center  位置（見開きの真ん中から）
        //! @param  [in] width   幅
        //! @param  [in] caption 題
        //! @param  [in] detail  題の下に添える文
        //! @param  [in] action  押したときの処理
        //! @return 写真
        Entity Photo(Scene&                scene,
                     const std::string&    picture,
                     const hlslpp::float2& center,
                     float                 width,
                     const std::string&    caption,
                     const std::string&    detail,
                     std::function<void()> action);

        //! 自分で置いた物を、めくるときに一緒に剥がすようにします。
        //! @param  [in] entity 置いた物
        void Keep(Entity entity) { m_parts.push_back(entity); }

        //! 動かし、押された物の処理を呼びます。前・次の操作で1つずつ選び、決める操作で押すこともできます。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        //! @param  [in] listen    操作を受け取るか（false なら動かすだけ）
        void Update(Scene& scene, float deltaTime, bool listen = true);

        //! 選んでいる物を返します。
        //! @return 貼った順の番号（選んでいなければ -1）
        [[nodiscard]] int Focus() const noexcept { return m_focus; }

        //! 選んでいる物を変えます。
        //! @param  [in] focus 貼った順の番号（-1 なら選ばない）
        void SetFocus(int focus) { m_focus = focus < static_cast<int>(m_items.size()) ? focus : -1; }

        //! 選んでいる物を、次か前へ動かします。
        //! @param  [in] step 向き（1 か -1）
        void MoveFocus(int step);

        //! 押せる物の数を返します。
        //! @return 数
        [[nodiscard]] int ItemCount() const noexcept { return static_cast<int>(m_items.size()); }

        //! その物が押され続けているかを返します。
        //! @param  [in] scene シーン
        //! @param  [in] body  貼った物
        //! @return 押されていれば true
        [[nodiscard]] bool IsHeld(Scene& scene, Entity body) const;

    private:
        //! 押せる物です。
        struct Item {
            Entity                body{};
            float                 tilt  = 0.0f;
            float                 hover = 0.0f;
            hlslpp::float4        tint{1.0f, 1.0f, 1.0f, 1.0f};    // 元の色
            std::function<void()> action;
        };

        //! 貼った物を剥がします。
        void Clear(Scene& scene);

        Entity              m_book = entt::null;    // 見開き
        std::vector<Entity> m_parts;                // 貼った物
        std::vector<Item>   m_items;                // 押せる物
        int                 m_focus = -1;           // 前・次の操作で選んでいる物（選んでいなければ -1）
        float               m_open = 0.0f;          // 開いてからの時間
        float               m_time = 0.0f;          // めくってからの時間
    };

}    // namespace LostHeritage
