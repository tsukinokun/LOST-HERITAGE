//----------------------------------------------------------------------------
//! @file   ControlsView.hpp
//! @brief  だれが、どの機器の、どのボタンで操作するかを決める画面
//----------------------------------------------------------------------------
#pragma once
#include "App/Controls.hpp"
#include "App/Notebook.hpp"
#include "App/Sound.hpp"

#include <array>
#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 操作の準備の画面です。変えた割り当ては、閉じるときに記録します。
    //! この画面は、変えた割り当てに関わらず、最初の割り当てで動かします（呼ぶ側が Controls::SetOwner で決めておく）。
    class ControlsView {
    public:
        //! 開きます。
        //! @param  [in] scene     シーン
        //! @param  [in] sound     音（閉じるまで残しておく）
        //! @param  [in] players   人の数
        //! @param  [in] departing 旅に出る前か（つながっていない機器があれば、出発できない）
        void Open(Tsukino::ECS::Scene& scene, Sound& sound, int players, bool departing);

        //! 動かし、操作を受け取ります。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        //! @return 決めて閉じたら true（もどるで閉じたときは閉じるだけ）
        bool Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return m_notebook.IsOpen(); }

    private:
        using Entity = Tsukino::ECS::Entity;
        using Scene  = Tsukino::ECS::Scene;

        //! 文字を後から変えられるテープを、押せるように貼ります。
        //! @param  [in] scene  シーン
        //! @param  [in] center 位置（見開きの真ん中から）
        //! @param  [in] width  幅
        //! @param  [in] action 押したときの処理
        //! @return 文字
        Entity Label(Scene& scene, const hlslpp::float2& center, float width, std::function<void()> action);

        //! 選んでいる物を、押された向きへ動かします。
        //! @param  [in] scene シーン
        void Steer(Scene& scene);

        //! 使うボタンが押されるのを待ちます。
        //! @param  [in] scene シーン
        void Listen(Scene& scene);

        //! 文字を今の割り当てに合わせます。
        //! @param  [in] scene シーン
        void Refresh(Scene& scene);

        //! つながっていない機器を選んでいる人を探します。
        //! @param  [in] scene シーン
        //! @return プレイヤー（いなければ -1）
        [[nodiscard]] int FindUnplugged(Scene& scene) const;

        Notebook                              m_notebook;               // 見開き
        Sound*                                m_sound     = nullptr;    // 音
        int                                   m_players   = 1;          // 人の数
        int                                   m_selected  = 0;          // ボタンを見せているプレイヤー
        int                                   m_waiting   = -1;         // ボタンを待っている操作（待っていなければ -1）
        bool                                  m_departing = false;      // 旅に出る前か
        bool                                  m_done      = false;      // 決めたか
        bool                                  m_canceled  = false;      // もどるか
        std::vector<Entity>                   m_names;                  // プレイヤーの名前
        std::vector<Entity>                   m_devices;                // 機器の名前
        std::vector<Entity>                   m_plugs;                  // つながっていないときの文
        std::array<Entity, kActCount>         m_buttons{};              // 操作ごとのボタン
        std::array<Entity, Controls::kDevices> m_numbers{};             // コントローラーの番号（0 は使わない）
        Entity                                m_heading{};              // 右のページの見出し
        Entity                                m_note{};                 // 左のページの知らせ
    };

}    // namespace LostHeritage
