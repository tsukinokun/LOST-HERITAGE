//----------------------------------------------------------------------------
//! @file   Spin.hpp
//! @brief  まわして止める物（サイコロ・ルーレット）
//! @detail 押した瞬間のコマ数が本当に結果を決めます。止まるまでに滑るので、狙い撃ちはできません。
//!         始まりと滑りは乱数で決めるため、種と操作が同じなら結果も同じになります。
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/Math/Random.hpp>
#include <Tsukino/Core/typedef.hpp>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! まわして止める物1つです。
    struct Spin {
        Tsukino::i32 faces = 1;    // 面の数
        Tsukino::i32 start = 0;    // 始まりの面（0 から）
        Tsukino::i32 slip  = 0;    // 押してから止まるまでに滑るコマ数

        //! 始まりから step コマ進んだときの面を返します。
        //! @param  [in] step コマ数（0 以上）
        //! @return 面（0 から）
        [[nodiscard]] Tsukino::i32 At(Tsukino::i32 step) const { return (start + step % faces) % faces; }

        //! stop コマ目で押したときに止まる面を返します。
        //! @param  [in] stop 押したコマ数（0 以上）
        //! @return 面（0 から）
        [[nodiscard]] Tsukino::i32 Result(Tsukino::i32 stop) const { return At(stop % faces + slip); }

        //! from コマ目より後で、その面に止まる、いちばん早いコマ数を返します（はじめての旅で、狙った目を出すのに使う）。
        //! @param  [in] face 面（0 から）
        //! @param  [in] from コマ数（0 以上）
        //! @return コマ数（from 以上。面が無ければ from）
        [[nodiscard]] Tsukino::i32 StopFor(Tsukino::i32 face, Tsukino::i32 from) const {
            for(Tsukino::i32 stop = from; stop < from + faces; ++stop) {
                if(Result(stop) == face)
                    return stop;
            }
            return from;
        }

        //! 乱数から作ります。
        //! @param  [in,out] random  乱数
        //! @param  [in]     faces   面の数
        //! @param  [in]     slipMin 滑るコマ数の下限
        //! @param  [in]     slipMax 滑るコマ数の上限
        //! @return まわして止める物
        [[nodiscard]] static Spin Make(Tsukino::Core::Math::Random& random, Tsukino::i32 faces, Tsukino::i32 slipMin, Tsukino::i32 slipMax) {
            Spin spin;
            spin.faces = faces;
            spin.start = random.NextInt(0, faces - 1);
            spin.slip  = random.NextInt(slipMin, slipMax);
            return spin;
        }
    };

}    // namespace LostHeritage
