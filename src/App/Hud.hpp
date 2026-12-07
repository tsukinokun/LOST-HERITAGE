//----------------------------------------------------------------------------
//! @file   Hud.hpp
//! @brief  盤面の上に広げた、旅の手帳
//! @detail 絵は Tools/make_ui.py が作ります。紙は滑り、札は揺れ、判子は落ちる、というように物ごとに動かします。
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/ECS/Entity/Entity.hpp>
#include <Tsukino/Engine/ECS/Scene.hpp>
#include <Tsukino/Core/typedef.hpp>

#include <hlsl++.h>

#include <string>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 盤面の上に広げた、旅の手帳です。
    class Hud {
    public:
        using Entity = Tsukino::ECS::Entity;

        //! プレイヤーの紙片に書くことです。
        struct PlayerNote {
            std::string    name;      // 名前
            std::string    cash;      // 所持金
            std::string    detail;    // 総資産
            std::string    mark;      // 手札や影の印
            hlslpp::float4 color;     // 指の跡の色（linear）
        };

        //! 手帳を広げます。
        //! @param  [in] scene   シーン
        //! @param  [in] players プレイヤーの人数
        void Create(Tsukino::ECS::Scene& scene, Tsukino::u32 players);

        //! 紙や札を動かします。
        //! @param  [in] scene     シーン
        //! @param  [in] overview  世界を見渡している割合（0〜1）。1 で左の紙を画面の外へ逃がす
        //! @param  [in] deltaTime 経過時間（秒）
        void Update(Tsukino::ECS::Scene& scene, float overview, float deltaTime);

        //! 暦を書き換えます。月が変わると、1枚ちぎれて落ちます。
        //! @param  [in] scene      シーン
        //! @param  [in] year       年
        //! @param  [in] month      月
        //! @param  [in] totalYears 旅の年数
        void SetCalendar(Tsukino::ECS::Scene& scene, int year, int month, int totalYears);

        //! プレイヤーの紙片を書き換えます。
        //! @param  [in] scene  シーン
        //! @param  [in] player プレイヤーの番号
        //! @param  [in] note   書くこと
        void SetPlayer(Tsukino::ECS::Scene& scene, Tsukino::u32 player, const PlayerNote& note);

        //! 手番のプレイヤーの紙片を前に出します。
        //! @param  [in] player プレイヤーの番号
        void SetCurrent(Tsukino::u32 player) { m_current = player; }

        //! 起きたことを書きます。
        //! @param  [in] text 文
        void Say(const std::string& text);

        //! 操作の案内を書きます。
        //! @param  [in] scene シーン
        //! @param  [in] text  文
        void SetGuide(Tsukino::ECS::Scene& scene, const std::string& text);

        //! 灯の行き先を書きます。
        //! @param  [in] scene シーン
        //! @param  [in] text  文
        void SetTorch(Tsukino::ECS::Scene& scene, const std::string& text);

        //! 判子の数を変えます。
        //! @param  [in] scene シーン
        //! @param  [in] text  数（空なら隠す）
        void SetStamp(Tsukino::ECS::Scene& scene, const std::string& text);

        //! 荷札の文を変えます。
        //! @param  [in] scene シーン
        //! @param  [in] text  文（空なら引っこめる）
        //! @param  [in] key   同じ働きのキー
        void SetTag(Tsukino::ECS::Scene& scene, const std::string& text, const std::string& key);

        //! 荷札が押されたかを返します。
        //! @param  [in] scene シーン
        //! @return このフレームに押されたら true
        [[nodiscard]] bool IsTagClicked(Tsukino::ECS::Scene& scene) const;

        //! 世界の修復度を変えます。器の欠片が、金で継がれていきます。
        //! @param  [in] scene シーン
        //! @param  [in] ratio 修復度（0〜1）
        void SetWorld(Tsukino::ECS::Scene& scene, float ratio);

    private:
        //! 画像を置きます。
        //! @param  [in] scene     シーン
        //! @param  [in] name      画像の名前
        //! @param  [in] center    中心の位置
        //! @param  [in] size      大きさ
        //! @param  [in] order     重なりの順
        //! @param  [in] parent    親
        //! @return エンティティ
        Entity Picture(Tsukino::ECS::Scene& scene, const std::string& name, const hlslpp::float2& center, const hlslpp::float2& size, int order, Entity parent);

        //! 文字を書きます。
        //! @param  [in] scene    シーン
        //! @param  [in] position 位置
        //! @param  [in] color    色（linear）
        //! @param  [in] scale    大きさ
        //! @param  [in] order    重なりの順
        //! @param  [in] parent   親
        //! @param  [in] title    明朝で書くか（false なら手書き）
        //! @param  [in] align    揃え（0 で左、1 で真ん中、2 で右）
        //! @return エンティティ
        Entity Write(Tsukino::ECS::Scene& scene, const hlslpp::float2& position, const hlslpp::float4& color, float scale, int order, Entity parent, bool title, int align);

        //! 文字を書き換えます。
        //! @param  [in] scene  シーン
        //! @param  [in] entity 文字のエンティティ
        //! @param  [in] text   文
        static void SetText(Tsukino::ECS::Scene& scene, Entity entity, const std::string& text);

        //! ずれ・傾き・大きさを変えます。
        //! @param  [in] scene    シーン
        //! @param  [in] entity   エンティティ
        //! @param  [in] offset   ずれ
        //! @param  [in] rotation 傾き（ラジアン）
        //! @param  [in] scale    大きさの倍率
        static void Pose(Tsukino::ECS::Scene& scene, Entity entity, const hlslpp::float2& offset, float rotation, float scale);

        //! プレイヤーの紙片です。
        struct Scrap {
            Entity paper{};         // 紙
            Entity thumb{};         // 指の跡
            Entity underline{};     // 下線
            Entity name{};          // 名前
            Entity cash{};          // 所持金
            Entity detail{};        // 総資産
            Entity mark{};          // 手札や影の印
            float  out = 0.0f;      // 前に出ている割合（0〜1）
        };

        std::vector<Scrap> m_scraps;             // プレイヤーの紙片
        Entity             m_calendar{};         // 暦
        Entity             m_monthText{};        // 月
        Entity             m_yearText{};         // 年
        Entity             m_totalText{};        // 旅の年数
        Entity             m_sheet{};            // ちぎれて落ちる1枚
        Entity             m_sheetText{};        // ちぎれた紙の月
        Entity             m_bowl{};             // 器
        Entity             m_bowlTape{};         // 器に添えるテープ
        Entity             m_bowlText{};         // 修復度
        Entity             m_page{};             // 伝言を書く紙
        Entity             m_message{};          // 起きたこと
        Entity             m_guide{};            // 操作の案内
        Entity             m_torchTape{};        // 灯の行き先のテープ
        Entity             m_torchText{};        // 灯の行き先
        Entity             m_tag{};              // 荷札
        Entity             m_string{};           // 紐
        Entity             m_tagText{};          // 荷札の文
        Entity             m_tagKey{};           // 荷札のキー
        Entity             m_stampPaper{};       // 判子を押す紙
        Entity             m_stamp{};            // 判子
        Entity             m_stampText{};        // 判子の数

        std::string  m_words;                // 書いている文
        float        m_written   = 0.0f;     // 書き終えた文字数
        float        m_time      = 0.0f;     // 経過時間
        Tsukino::u32 m_current   = 0;        // 手番のプレイヤー
        int          m_month     = 0;        // 見せている月
        float        m_sheetTime = -1.0f;    // 紙が落ち始めてからの時間（負なら落ちていない）
        int          m_stage     = 0;        // 器の段階
        float        m_bowlTime  = 9.0f;     // 器が継がれてからの時間
        bool         m_stampOn   = false;    // 判子を見せるか
        float        m_stampTime = 0.0f;     // 判子を押してからの時間
        bool         m_tagOn     = false;    // 荷札を見せるか
        float        m_tagOut    = 0.0f;     // 荷札が出ている割合（0〜1）
        float        m_tagHover  = 0.0f;     // 荷札に触れている割合（0〜1）
        float        m_tagSwing  = 0.0f;     // 荷札の揺れの大きさ
        float        m_tagTime   = 0.0f;     // 荷札が揺れ始めてからの時間
    };

}    // namespace LostHeritage
