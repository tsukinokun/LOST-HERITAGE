//----------------------------------------------------------------------------
//! @file   NameView.hpp
//! @brief  プレイヤーの名前を書く画面
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>

#include <array>
#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    class Sound;

    //! プレイヤーの名前を書く画面です。1人を選んでキーボードで書き、Enter で決めます。
    class NameView {
    public:
        static constexpr int    kPlayers = 4;     // 名前を持つプレイヤーの数
        static constexpr size_t kLength  = 8;     // 名前の長さの上限（文字）

        //! 画面を開きます。
        //! @param  [in] scene シーン
        //! @param  [in] sound 音（閉じるまで残しておく）
        void Open(Tsukino::ECS::Scene& scene, Sound& sound);

        //! 動かし、操作を受け取ります。閉じるときに名前を保存します。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return !m_parts.empty(); }

    private:
        using Entity = Tsukino::ECS::Entity;
        using Scene  = Tsukino::ECS::Scene;

        //! 書き始めます。
        void BeginEdit(Scene& scene, int row);

        //! 書き終えます。
        //! @param  [in] keep 書いた名前を使うなら true
        void EndEdit(Scene& scene, bool keep);

        //! 画面を閉じ、名前を保存します。
        void Close(Scene& scene);

        //! 行の文字を書き直します。
        void Refresh(Scene& scene);

        std::vector<Entity>                    m_parts;              // 画面の部品
        Entity                                 m_sheet = entt::null; // 台紙
        Entity                                 m_guide = entt::null; // 操作の案内
        std::array<Entity, kPlayers>           m_rows{};             // 行の紙
        std::array<Entity, kPlayers>           m_texts{};            // 行の文字
        std::array<std::string, kPlayers>      m_names;              // 名前
        Sound*                                 m_sound    = nullptr; // 音
        int                                    m_cursor   = 0;       // 選んでいる行
        int                                    m_editing  = -1;      // 書いている行（-1 なら書いていない）
        bool                                   m_composed = false;   // 前のフレームで変換中だったか（変換の確定の Enter で決めないように）
        float                                  m_time     = 0.0f;    // 開いてからの時間
    };

}    // namespace LostHeritage
