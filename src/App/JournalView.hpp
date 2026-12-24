//----------------------------------------------------------------------------
//! @file   JournalView.hpp
//! @brief  旅の記録帳の画面
//----------------------------------------------------------------------------
#pragma once
#include "App/Notebook.hpp"
#include "App/Sound.hpp"
#include "Rules/Journal.hpp"

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 旅の記録帳の画面です。目次 → 地域の見開き → 遺産1件のページ、とたどります。
    class JournalView {
    public:
        //! 開きます。
        //! @param  [in] scene   シーン
        //! @param  [in] sound   音（閉じるまで残しておく）
        //! @param  [in] journal 記録帳
        void Open(Tsukino::ECS::Scene& scene, Sound& sound, const Journal& journal);

        //! 動かし、操作を受け取ります。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return m_notebook.IsOpen(); }

    private:
        using Entity = Tsukino::ECS::Entity;
        using Scene  = Tsukino::ECS::Scene;

        //! 今の場所のページを書きます。
        void Show(Scene& scene);

        //! 目次を書きます。
        void ShowContents(Scene& scene);

        //! 地域の見開きを書きます。
        void ShowRegion(Scene& scene);

        //! 遺産1件のページを書きます。
        void ShowHeritage(Scene& scene);

        //! 章です。
        enum class Chapter {
            Places,      // 目次と地域
            Memories,    // 記憶の地
            Cards,       // 記憶のカード
        };

        //! 章を開きます。
        //! @param  [in] scene   シーン
        //! @param  [in] chapter 章
        void Open(Scene& scene, Chapter chapter);

        //! 記憶の章を書きます。
        void ShowMemories(Scene& scene);

        //! 記憶のカードの一覧を書きます。
        void ShowCards(Scene& scene);

        //! 記録が条件に合う遺産を返します。
        //! @param  [in] wanted 記録から、合うかを返す関数
        //! @return 遺産
        template <class TWanted>
        [[nodiscard]] std::vector<const HeritageData*> Pick(TWanted wanted) const;

        //! 記憶のカードを貼ります。
        //! @param  [in] scene    シーン
        //! @param  [in] heritage 遺産
        //! @param  [in] center   位置
        //! @param  [in] width    幅
        //! @return カード
        Entity Card(Scene& scene, const HeritageData& heritage, const hlslpp::float2& center, float width);

        //! 見開きを進めます。地域の終わりまで来たら、次の地域へ移ります。
        //! @param  [in] scene シーン
        //! @param  [in] step  進める数（1 か -1）
        void Advance(Scene& scene, int step);

        //! 地域を移ります。
        //! @param  [in] scene シーン
        //! @param  [in] step  進める数（1 か -1）
        void Jump(Scene& scene, int step);

        //! 1つ前の画面に戻ります。目次なら閉じます。
        void Back(Scene& scene);

        //! 切手を貼ります。
        //! @param  [in] scene    シーン
        //! @param  [in] heritage 遺産
        //! @param  [in] center   位置
        //! @param  [in] width    幅
        //! @return 切手
        Entity Stamp(Scene& scene, const HeritageData& heritage, const hlslpp::float2& center, float width);

        //! 地域の見開きの数を返します。
        //! @param  [in] region 地域の番号
        //! @return 数
        [[nodiscard]] static int Spreads(int region);

        Chapter                  m_chapter = Chapter::Places;    // 読んでいる章
        Notebook                 m_notebook;              // 見開き
        Sound*                   m_sound = nullptr;       // 音
        Journal                  m_journal;               // 記録帳
        std::vector<std::string> m_shapes;                // 切手の絵の並び
        int                      m_region   = -1;         // 地域の番号（目次なら -1）
        int                      m_spread   = 0;          // 地域の中の、何番目の見開きか
        const HeritageData*      m_heritage = nullptr;    // 読んでいる遺産（読んでいなければ null）
        int                      m_leaf     = 0;          // 遺産のページの何枚目か（0＝紹介、1＝登録基準）
    };

}    // namespace LostHeritage
