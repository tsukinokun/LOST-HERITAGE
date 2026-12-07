//----------------------------------------------------------------------------
//! @file   MemoryView.hpp
//! @brief  記憶の地で、立ち止まって聴く画面
//----------------------------------------------------------------------------
#pragma once
#include "App/Notebook.hpp"
#include "Rules/GameData.hpp"

#include <optional>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 記憶の地で、立ち止まって聴く画面です。音も飾りも無い、白いページに書きます。
    class MemoryView {
    public:
        //! 開きます。
        //! @param  [in] scene    シーン
        //! @param  [in] heritage 遺産（閉じるまで残しておく）
        //! @param  [in] memory   話（閉じるまで残しておく）
        void Open(Tsukino::ECS::Scene& scene, const HeritageData& heritage, const MemoryData& memory);

        //! 動かし、操作を受け取ります。
        //! @param  [in] scene     シーン
        //! @param  [in] deltaTime 経過時間（秒）
        //! @return 聴き終えたら true、先へ進んだら false（まだなら空）
        std::optional<bool> Update(Tsukino::ECS::Scene& scene, float deltaTime);

        //! 開いているかを返します。
        //! @return 開いていれば true
        [[nodiscard]] bool IsOpen() const noexcept { return m_notebook.IsOpen(); }

    private:
        //! ゆっくり浮かぶ文です。
        struct Line {
            Tsukino::ECS::Entity entity{};
            float                start = 0.0f;    // 浮かび始める時間
        };

        //! 話を書きます。
        //! @param  [in] scene シーン
        void Tell(Tsukino::ECS::Scene& scene);

        Notebook            m_notebook;              // 白いページ
        const HeritageData* m_heritage = nullptr;    // 遺産
        const MemoryData*   m_memory   = nullptr;    // 話
        std::vector<Line>   m_lines;                 // 浮かぶ文
        bool                m_telling = false;       // 話を書いたか
        bool                m_listen  = false;       // 聴くと決めたか
        std::optional<bool> m_result;                // 選んだ物
        float               m_time = 0.0f;           // ページを開いてからの時間
        float               m_end  = 0.0f;           // すべての文が浮かぶ時間
    };

}    // namespace LostHeritage
