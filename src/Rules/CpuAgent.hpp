//----------------------------------------------------------------------------
//! @file   CpuAgent.hpp
//! @brief  操作を決める人（CPU）
//----------------------------------------------------------------------------
#pragma once
#include "Rules/Match.hpp"

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 操作を決める人です。
    class IPlayerAgent {
    public:
        virtual ~IPlayerAgent() = default;

        //! 次の操作を決めます。
        //! @param  [in] match 試合（入力待ちの段階で呼ぶ）
        //! @return 操作
        virtual Command Decide(const Match& match) = 0;
    };

    //! 手番のプレイヤーの性格（PlayerState::style）に沿って決める CPU です。
    class CpuAgent final : public IPlayerAgent {
    public:
        //! 次の操作を決めます。
        //! @param  [in] match 試合（入力待ちの段階で呼ぶ）
        //! @return 操作
        Command Decide(const Match& match) override;
    };

}    // namespace LostHeritage
