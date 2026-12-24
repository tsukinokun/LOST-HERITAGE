//----------------------------------------------------------------------------
//! @file   Hints.cpp
//! @brief  はじめての人への案内の実装
//----------------------------------------------------------------------------
#include "App/Hints.hpp"

#include "App/Controls.hpp"
#include "App/Paper.hpp"
#include "App/Style.hpp"

#include <algorithm>
#include <utility>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using hlslpp::float2;
    using Tsukino::ECS::Scene;

    namespace {
        constexpr int kOrder = 40;    // 重なりの順（盤の手帳と同じくらい。選ぶ画面より下）

        //! 案内1つです。
        struct Hint {
            const char* id;      // 場面の id
            const char* text;    // 文
        };

        // 文は短く。操作は画面の下の行にも出ているので、遊びの決まりを先に書く
        // {決める} などは、今の人のボタンの名前になる
        constexpr Hint kHints[] = {
            {"dice", "{決める} を押している間サイコロを振り、離すと放る。もう一度押すと止まる。止めた瞬間の面で目が決まる"},
            {"cards", "手札のカードは、サイコロの前に1つの番で1枚まで使える。{上下左右}で選んで {決める}"},
            {"torch", "金色の「灯」へ一番乗りすると援助金。ちょうどの目で止まらないと着かない"},
            {"shadow", "忘却の影に憑かれると、番の終わりに資金や事業を奪われる。人のいるマスを通ると、その人に移る"},
            {"move", "{前}・{次} で旗を選び {決める} で、ちょうど止まれる所まで一気に進む。{上下左右}で1歩ずつ、{戻る} で戻る"},
            {"invest", "事業を買うと年末に収益が入る。総資産＝所持金＋投資額で順位が決まる。修復した世界はみんなの物"},
            {"quiz", "初めての遺産では1問。正解すると賞金、間違えても損はしない"},
            {"place", "この地の出来事。切符に書いた効果から1つ選ぶ"},
            {"sell", "所持金がマイナスのまま番を終えられない。事業を半額で手放すと、その分の修復も戻ってしまう"},
            {"settled", "年が明けた。持っている事業の収益が、年末に入っている"},
        };

        //----------------------------------------------------------------------------
        //! 案内の文を返します。
        //! @param  [in] id 場面の id
        //! @return 文（無ければ空）
        //----------------------------------------------------------------------------
        const char* TextOf(const std::string& id) {
            for(const Hint& hint : kHints) {
                if(id == hint.id)
                    return hint.text;
            }
            return "";
        }

        //----------------------------------------------------------------------------
        //! 案内の文を、今の人のボタンの名前を入れて返します。
        //! @param  [in] id 場面の id
        //! @return 文
        //----------------------------------------------------------------------------
        std::string FullText(const std::string& id) {
            return Paper::Wrap(Hints::Fill(Hints::Text(id)), 19);
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 案内の文を返します。
    //----------------------------------------------------------------------------
    std::string Hints::Text(const std::string& id) {
        std::string text = TextOf(id);
        // マウスを使う人には、マウスでの選び方を出す
        if(id == "move" && !Controls::Get().ShowsPad())
            text = "旗をクリックすると、ちょうど止まれる所まで一気に進む。明るいマスで1歩ずつ、右クリックで戻る";
        if(id == "cards" && !Controls::Get().ShowsPad())
            text = "手札のカードは、サイコロの前に1つの番で1枚まで使える。数字キーか、カードをクリック";
        return text;
    }

    //----------------------------------------------------------------------------
    //! 文の印を、今の人のボタンの名前にします。
    //----------------------------------------------------------------------------
    std::string Hints::Fill(std::string text) {
        const Controls&                           controls = Controls::Get();
        const std::pair<const char*, std::string> names[]  = {{"{決める}", controls.Name(Act::Decide)}, {"{戻る}", controls.Name(Act::Back)},         {"{前}", controls.Name(Act::Prev)},
                                                              {"{次}", controls.Name(Act::Next)},       {"{上下左右}", controls.MoveName()},           {"{見渡す}", controls.Name(Act::Overview)},
                                                              {"{速さ}", controls.Name(Act::Speed)}};
        for(const auto& [mark, name] : names) {
            for(std::size_t at; (at = text.find(mark)) != std::string::npos;) text.replace(at, std::string(mark).size(), name);
        }
        return text;
    }

    //----------------------------------------------------------------------------
    //! まだ見ていない案内かを返します。
    //----------------------------------------------------------------------------
    bool Hints::IsNew(const std::string& id) const {
        return m_settings.on && *TextOf(id) != '\0' && std::find(m_settings.seen.begin(), m_settings.seen.end(), id) == m_settings.seen.end();
    }

    //----------------------------------------------------------------------------
    //! 場面に合わせて付箋を出し替えます。
    //----------------------------------------------------------------------------
    void Hints::Show(Scene& scene, const std::vector<std::string>& candidates) {
        if(!m_current.empty() && std::find(candidates.begin(), candidates.end(), m_current) != candidates.end()) {
            Paper::SetText(scene, m_parts.back(), FullText(m_current));    // 機器が変わったら、ボタンの名前も変わる
            return;
        }
        Clear(scene);
        const auto next = std::find_if(candidates.begin(), candidates.end(), [this](const std::string& id) { return IsNew(id); });
        if(next == candidates.end())
            return;
        const std::string& id = *next;
        m_current = id;
        m_settings.seen.push_back(id);
        SaveFile::WriteHints(m_settings);

        const Entity paper = Paper::Picture(scene, "Scrap2", float2(580, 250), float2(420, 156), kOrder);
        m_parts            = {paper,
                              Paper::Picture(scene, "Thumb", float2(-178, -54), float2(36, 36), kOrder + 1, paper),
                              Paper::Write(scene, "はじめての旅", float2(-150, -52), kRed, 0.42f, kOrder + 1, paper, true),
                              Paper::Write(scene, FullText(id), float2(-176, 14), kPen, 0.44f, kOrder + 1, paper)};
    }

    //----------------------------------------------------------------------------
    //! 付箋をしまいます。
    //----------------------------------------------------------------------------
    void Hints::Clear(Scene& scene) {
        m_current.clear();
        for(const Entity entity : m_parts) scene.DestroyEntity(entity);
        m_parts.clear();
    }

    //----------------------------------------------------------------------------
    //! 案内を出すかを切り替えます。
    //----------------------------------------------------------------------------
    void Hints::Toggle(Scene& scene) {
        m_settings.on = !m_settings.on;
        if(m_settings.on)
            m_settings.seen.clear();
        else
            Clear(scene);
        SaveFile::WriteHints(m_settings);
    }

}    // namespace LostHeritage
