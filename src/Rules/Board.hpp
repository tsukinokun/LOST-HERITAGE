//----------------------------------------------------------------------------
//! @file   Board.hpp
//! @brief  盤面（マスとつながりのグラフ）
//! @detail 遺産を点、航路を線として受け取り、途中のマスを自動で作ります。
//!         位置は緯度経度で持ち、画面の座標への変換は表示側で行います。
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/Container/Graph.hpp>
#include <Tsukino/Core/typedef.hpp>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using Tsukino::i32;
    using Tsukino::i64;
    using Tsukino::u32;
    using Tsukino::u8;

    //! 地球上の位置です。
    struct GeoPoint {
        double lat = 0.0;    // 緯度（北が正）
        double lon = 0.0;    // 経度（東が正。-180 以上 180 以下）
    };

    //! 2点の間を補間します。経度は近い側へ回ります（日付変更線をまたげる）。
    //! @param  [in] a 始点
    //! @param  [in] b 終点
    //! @param  [in] t 割合（0 で始点、1 で終点）
    //! @return 間の位置
    [[nodiscard]] GeoPoint Interpolate(const GeoPoint& a, const GeoPoint& b, double t);

    //! マスの種類です。
    enum class SpaceType {
        Income,      // 収入
        Loss,        // 損失
        Card,        // カード
        Heritage,    // 遺産
        Bonus,       // ボーナス（額が2倍の収入）
        Event,       // イベント（世界の出来事が起きる）
        Leap,        // ぶっ飛び（ルーレットで遠くの遺産へ飛ぶ。盤の長い道の真ん中に置く）
    };

    //! 航路の種類です。
    enum class RouteKind {
        Land,    // 陸路
        Sea,     // 海路
        Air,     // 空路
    };

    //! 遺産のあるマスの元になる情報です。
    struct BoardSite {
        std::string id;          // 遺産の id（マスの id にもなる）
        GeoPoint    position;    // 位置
        i32         page = 0;    // 何枚目の地図にあるか
    };

    //! JSON に書かれた航路1本です。
    struct RouteData {
        std::string              id;        // 航路の id
        std::string              from;      // 出発する遺産の id
        std::string              to;        // 行き先の遺産の id
        std::string              kind;      // land / sea / air
        std::vector<std::string> spaces;    // 途中のマスの種類（income / loss / card）
    };

    //! マス1つです。
    struct BoardNode {
        std::string id;               // 遺産の id、または「航路の id.番号」
        SpaceType   type;             // 種類
        GeoPoint    position;         // 位置
        i32         heritage = -1;    // 遺産の番号（遺産でなければ -1）
        i32         page     = 0;     // 何枚目の地図にあるか（地図と地図の間なら -1）
    };

    //! マスどうしのつながり1本です。
    struct BoardEdge {
        u32       a;       // マス
        u32       b;       // マス
        RouteKind kind;    // 航路の種類
    };

    //! 盤面です。作った後は変わりません。
    class Board {
    public:
        using GraphType = Tsukino::Core::Graph<BoardNode, BoardEdge>;

        //! 遺産と航路から盤面を作ります。
        //! @param  [in]  sites  遺産（並び順が遺産の番号・マスの番号になる）
        //! @param  [in]  routes 航路
        //! @param  [out] error  作れなかった理由
        //! @return 作れて、行き止まりや孤立したマスも無ければ true。
        bool Build(const std::vector<BoardSite>& sites, const std::vector<RouteData>& routes, std::string& error);

        //! グラフを返します。
        //! @return グラフ
        [[nodiscard]] const GraphType& GetGraph() const noexcept { return m_graph; }

        //! マスを返します。
        //! @param  [in] node マスの番号
        //! @return マス
        [[nodiscard]] const BoardNode& Node(u32 node) const { return m_graph.Node(node); }

        //! マスの数を返します。
        //! @return マスの数
        [[nodiscard]] u32 NodeCount() const noexcept { return m_graph.NodeCount(); }

        //! 隣り合っているかを返します。
        //! @param  [in] a マスの番号
        //! @param  [in] b マスの番号
        //! @return 隣なら true。
        [[nodiscard]] bool IsNeighbor(u32 a, u32 b) const;

        //! 2つのマスの間の、最短のマス数を返します。
        //! @param  [in] from 始点のマス
        //! @param  [in] to   終点のマス。終点ごとに覚えるので、何度も調べるときは変わらない方をこちらにする
        //! @return マス数
        [[nodiscard]] u32 Distance(u32 from, u32 to) const;

        //! ちょうど steps 歩で止まれるマスへの道を、止まれるマスごとに1本ずつ返します。
        //! 直前のマスへ引き返す動きは含みません（引き返すのは1歩の取り消しになるため）。
        //! @param  [in] start 出発するマス
        //! @param  [in] steps 歩数
        //! @param  [in] came  start の直前にいたマス（1歩目でここへ引き返す道は含まない。無ければ -1）
        //! @return 道の並び。1本の道は start から止まるマスまでの並びで、長さは steps + 1
        [[nodiscard]] std::vector<std::vector<u32>> PathsExactly(u32 start, u32 steps, i32 came = -1) const;

    private:
        GraphType                             m_graph;        // マスとつながり
        mutable std::vector<std::vector<u32>> m_distances;    // [終点][始点] の距離（まだ調べていない終点は空）
    };

}    // namespace LostHeritage
