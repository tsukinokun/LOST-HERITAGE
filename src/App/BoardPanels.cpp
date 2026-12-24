//----------------------------------------------------------------------------
//! @file   BoardPanels.cpp
//! @brief  盤面のシーンの実装（選ぶ画面と一休み）
//----------------------------------------------------------------------------
#include "App/BoardSceneParts.hpp"

#include <Tsukino/Core/Window.hpp>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace BoardSceneParts;

    //----------------------------------------------------------------------------
    //! 段階に合わせて、選ぶ画面を作り直します。
    //----------------------------------------------------------------------------
    void BoardScene::RebuildPanel() {
        m_panel.Clear(m_scene);
        if(m_rolling)
            return;

        const MatchState& state = m_match->State();
        if(state.phase != Phase::AwaitAction)
            m_pendingCard = -1;
        if(state.phase != Phase::AwaitSell)
            m_sellPage = 0;
        if(state.phase != Phase::AwaitInvest)
            m_visitPage = VisitPage::Menu;
        if(!IsHumanDeciding())
            return;
        if(state.phase == Phase::AwaitFarewell)
            ShowFarewellPanel();
        else if(state.phase == Phase::AwaitQuiz)
            ShowQuizPanel();
        else if(state.phase == Phase::AwaitPlaceChoice)
            ShowPlaceChoicePanel();
        else if(state.phase == Phase::AwaitInvest && m_visitPage == VisitPage::Invest)
            ShowInvestPanel();
        else if(state.phase == Phase::AwaitInvest && m_visitPage == VisitPage::About)
            ShowAboutPanel();
        else if(state.phase == Phase::AwaitInvest && m_visitPage == VisitPage::Criteria)
            ShowCriteriaPanel();
        else if(state.phase == Phase::AwaitInvest)
            ShowVisitPanel();
        else if(state.phase == Phase::AwaitSell)
            ShowSellPanel();
        else if(state.phase == Phase::AwaitAction && m_pendingCard >= 0)
            ShowTargetPanel();
        else if(state.phase == Phase::AwaitAction && !state.cardUsed && !m_match->Current().cards.empty())
            ShowCardPanel();
    }

    //----------------------------------------------------------------------------
    //! クイズの画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowQuizPanel() {
        const Quiz&         quiz     = m_match->State().quiz;
        const HeritageData& heritage = m_data.heritages.Rows()[quiz.heritage];
        std::string         question;
        switch(quiz.kind) {
            case QuizKind::Place: question = "この遺産がある国は？"; break;
            case QuizKind::Criterion: question = "この遺産の登録基準に含まれるのは？"; break;
            case QuizKind::Category: question = "文化遺産・自然遺産・複合遺産のどれ？"; break;
        }
        std::vector<Choice> choices;
        for(u32 i = 0; i < quiz.choices.size(); ++i) choices.push_back({quiz.choices[i], "", true, false, [this, i] { Submit(AnswerQuiz{i}); }});
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name, "旅のクイズ　正解で +" + Money(m_match->QuizReward()), question, std::move(choices), {"", "", false, false, [] {}});
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事で、どうするかを選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowPlaceChoicePanel() {
        const u32             index = static_cast<u32>(m_match->State().placeEvent);
        const PlaceEventData& event = m_data.placeEvents.Rows()[index];
        const u32             node  = m_match->Current().node;
        std::vector<Choice>   choices;
        for(u32 i = 0; i < event.choices.size(); ++i) {
            std::string detail;
            for(const PlaceEffectData& effect : event.choices[i].effects) detail += (detail.empty() ? "" : "　") + PlaceEffectText(effect);
            choices.push_back({event.choices[i].label, detail.empty() ? "何も起きない" : detail, true, false, [this, i] { Submit(ChoosePlace{i}); }});
        }
        m_panel.Show(m_scene, PanelLook::Tickets, NodeName(node), "この地の出来事　" + event.name, PlaceEventText(index, node), std::move(choices), {"", "", false, false, [] {}});
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事の効果を、短い文にします。
    //----------------------------------------------------------------------------
    std::string BoardScene::PlaceEffectText(const PlaceEffectData& effect) const {
        const std::string amount = std::to_string(std::abs(effect.amount));
        switch(effect.kind) {
            case PlaceEffect::Cash: {
                const i64 cash = m_match->PlaceCash(effect.amount);
                return (cash >= 0 ? "+" : "") + Money(cash);
            }
            case PlaceEffect::Card: return "カード " + amount + " 枚";
            case PlaceEffect::Discount: return "修復 " + amount + "% 引き";
            case PlaceEffect::Yield: return "持ち主に投資額の " + std::string(effect.amount < 0 ? "-" : "+") + amount + "%";
            case PlaceEffect::Slow: return "次のサイコロは半分まで";
            case PlaceEffect::Dice: return "次のサイコロ +" + amount;
        }
        return {};
    }

    //----------------------------------------------------------------------------
    //! 遺産の出来事の文を、遺産の名前を入れて返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::PlaceEventText(u32 event, u32 node) const {
        std::string       text = m_data.placeEvents.Rows()[event].text;
        const std::string mark = "{heritage}";
        for(std::size_t at; (at = text.find(mark)) != std::string::npos;) text.replace(at, mark.size(), NodeName(node));
        return text;
    }

    //----------------------------------------------------------------------------
    //! 遺産に止まったときの画面を切り替えます。
    //----------------------------------------------------------------------------
    void BoardScene::OpenVisitPage(VisitPage page) {
        m_visitPage = page;
        m_knew |= page == VisitPage::About;
        m_viewDirty = true;
    }

    //----------------------------------------------------------------------------
    //! 遺産に止まって、何をするかを選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowVisitPanel() {
        const u32           index    = static_cast<u32>(m_match->CurrentHeritage());
        const HeritageData& heritage = m_data.heritages.Rows()[index];
        const i32           percent  = m_match->RestorationPercent(index);
        // 売り切れか、お金が足りなくても、メニューは出す（状況と、この遺産を知るため）
        bool buyable = false, open = false;
        for(u32 i = 0; i < heritage.projects.size(); ++i) {
            buyable |= m_match->CanBuy(index, i);
            open |= m_match->State().owners[index][i] < 0;
        }
        const std::string investNote = buyable ? "事業を選んで買う" : open ? "所持金が足りない" : heritage.projects.empty() ? "修復する事業が無い" : "すべての事業が修復済み";
        std::vector<Choice> choices;
        const bool lesson = !TutorialAllows(TutorialLock::Invest);    // はじめての旅で、先に別のことをする
        choices.push_back({"修復に投資する", lesson && buyable ? "付箋のことを先にしよう" : investNote, buyable && !lesson, false, [this] { OpenVisitPage(VisitPage::Invest); }});
        choices.back().preferred = true;
        choices.push_back({"この遺産を知る", "紹介と登録基準を読む", true, false, [this] { OpenVisitPage(VisitPage::About); }});
        // 修復の割引のカードは、ここで使う（まだ修復されていない事業があるときだけ）
        for(u32 i = 0; i < m_match->Current().cards.size() && open; ++i) {
            const CardData& card = m_data.cards.Rows()[m_match->Current().cards[i]];
            if(card.effect == CardEffect::Discount && m_match->CanUse(i))
                choices.push_back({"「" + card.name + "」を使う", "この番の修復が " + std::to_string(card.amount) + "% 引き", TutorialAllows(TutorialLock::Card, m_match->Current().cards[i]), false, [this, i] { Submit(UseCard{i}); }});
        }
        std::string footer;
        if(!heritage.criteria.empty())
            footer = "登録基準 " + GameData::CriteriaMarks(heritage) + "\n" + Paper::Wrap(m_data.Appraisal(heritage), 25);
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name,
                  std::string(heritage.fame >= 2 ? "名高い遺産　" : "") + "修復度 " + std::to_string(percent) + "%" + (m_match->Discount() > 0 ? "　" + std::to_string(m_match->Discount()) + "% 引き" : "") + "　所持金 " + Money(m_match->Current().cash),
                  percent == 100 ? heritage.restoredText : heritage.ruinText,
                  std::move(choices),
                  {"旅を続ける", "", TutorialAllows(TutorialLock::Leave), false, [this] { Submit(EndInvest{}); }}, footer);
    }

    //----------------------------------------------------------------------------
    //! 遺産の紹介を読む画面を出します（1枚目）。
    //----------------------------------------------------------------------------
    void BoardScene::ShowAboutPanel() {
        const HeritageData& heritage = m_data.heritages.Rows()[static_cast<u32>(m_match->CurrentHeritage())];
        const AboutData*    about    = m_data.AboutOf(heritage);
        const std::string   kind     = heritage.category == "natural" ? "自然遺産" : heritage.category == "mixed" ? "複合遺産" : "文化遺産";
        const std::string   text     = about && !about->text.empty() ? about->text : m_data.Appraisal(heritage);
        std::vector<Choice> choices;
        choices.push_back({"登録基準を読む", "何が評価されたかと、基準の意味", !heritage.criteria.empty(), false, [this] { OpenVisitPage(VisitPage::Criteria); }});
        choices.push_back({"Wikipedia で読む", "日本語版の記事をブラウザで開く", true, false, [url = m_data.WikipediaUrl(heritage)] { Tsukino::Core::Window::OpenUrl(url); }});
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name, (heritage.place.empty() ? kind : heritage.place + "　" + kind) + (heritage.year > 0 ? "　" + std::to_string(heritage.year) + "年に登録" : ""),
                  "", std::move(choices), {"もどる", "", true, false, [this] { OpenVisitPage(VisitPage::Menu); }, "", true}, Paper::Wrap(text, 25));
    }

    //----------------------------------------------------------------------------
    //! 遺産の登録基準と、その意味を読む画面を出します（2枚目）。
    //----------------------------------------------------------------------------
    void BoardScene::ShowCriteriaPanel() {
        const HeritageData& heritage = m_data.heritages.Rows()[static_cast<u32>(m_match->CurrentHeritage())];
        std::string         text     = heritage.note.empty() ? "" : Paper::Wrap(heritage.note, 25) + "\n";
        for(const std::string& mark : heritage.criteria) {
            const CriterionData& criterion = *m_data.criteria.Find(mark);
            text += (text.empty() ? "" : "\n") + Paper::Wrap("(" + mark + ") " + criterion.label + "：" + criterion.text, 25);
        }
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name, "登録基準 " + GameData::CriteriaMarks(heritage),
                  heritage.year > 0 ? std::to_string(heritage.year) + "年に世界遺産に登録" : "", {},
                  {"もどる", "", true, false, [this] { OpenVisitPage(VisitPage::About); }, "", true}, text);
    }

    //----------------------------------------------------------------------------
    //! 投資の画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowInvestPanel() {
        const u32           index    = static_cast<u32>(m_match->CurrentHeritage());
        const HeritageData& heritage = m_data.heritages.Rows()[index];
        const i32           percent  = m_match->RestorationPercent(index);
        std::vector<Choice> choices;
        for(u32 i = 0; i < heritage.projects.size(); ++i) {
            const ProjectData& project = heritage.projects[i];
            const i32          owner   = m_match->State().owners[index][i];
            const i64          price   = m_match->Price(index, i);
            const i64          short_  = price - m_match->Current().cash;
            std::string        detail  = owner >= 0 ? m_match->State().players[owner].name + " が修復済み" : "年 " + std::to_string(project.yieldPercent) + "% の収入";
            if(owner < 0 && short_ > 0)
                detail += "　あと " + Money(short_) + " 足りない";
            choices.push_back({project.name, detail, m_match->CanBuy(index, i), owner >= 0, [this, i] { Submit(BuyProject{i}); }, Money(price)});
            // 買われていない切符は白、買われた切符は買った人の色（薄めて、文字を読めるように）
            choices.back().paint     = owner >= 0 ? hlslpp::lerp(PlayerColor(static_cast<u32>(owner)), hlslpp::float4(1, 1, 1, 1), hlslpp::float1(0.45f)) : hlslpp::float4(1, 1, 1, 1);
            choices.back().preferred = true;    // 買える物のうち最初の1つを選んでおく
        }
        const std::string discount = (m_match->Discount() > 0 ? "　" + std::to_string(m_match->Discount()) + "% 引き" : "") + "　所持金 " + Money(m_match->Current().cash);
        // 季節の恵み（何月に何%）
        std::string blessings;
        for(const u32 b : m_data.blessingsOf[index]) {
            std::string months;
            for(i32 month = 1; month <= 12; ++month) {
                if(m_data.BlessesIn(b, index, month))
                    months += (months.empty() ? "" : "・") + std::to_string(month);
            }
            const BlessingData& blessing = m_data.blessings.Rows()[b];
            blessings += (blessings.empty() ? "季節の恵み　" : "　") + months + "月 " + blessing.name + " " + std::to_string(blessing.percent) + "%";
        }
        std::string footer = blessings;
        // この遺産で起きることのある出来事（何月に何%）
        std::string places;
        for(const u32 e : m_data.placeEventsOf[index]) {
            const PlaceEventData& event = m_data.placeEvents.Rows()[e];
            std::string           months;
            for(i32 month = 1; month <= 12 && !event.months.empty(); ++month) {
                if(m_data.PlaceEventIn(e, index, month))
                    months += (months.empty() ? "" : "・") + std::to_string(month);
            }
            places += (places.empty() ? "この地の出来事　" : "　") + (months.empty() ? "" : months + "月 ") + event.name + " " + std::to_string(event.percent) + "%";
        }
        if(!places.empty())
            footer += (footer.empty() ? "" : "\n") + places;
        m_panel.Show(m_scene, PanelLook::Tickets, heritage.name,
                  "修復度 " + std::to_string(percent) + "%" + discount,
                  percent == 100 ? heritage.restoredText : heritage.ruinText,
                  std::move(choices),
                  {"もどる", "", true, false, [this] { OpenVisitPage(VisitPage::Menu); }, "", true}, footer);
    }

    //----------------------------------------------------------------------------
    //! 手札の画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowCardPanel() {
        std::vector<Choice> choices;
        for(u32 i = 0; i < m_match->Current().cards.size(); ++i) {
            const CardData& card = m_data.cards.Rows()[m_match->Current().cards[i]];
            // 修復の割引は、遺産に止まってから（メニューで）使う
            const std::string text = card.effect == CardEffect::Discount ? "遺産に止まってから使う" : card.text;
            choices.push_back({card.name, text, m_match->CanUse(i) && TutorialAllows(TutorialLock::Card, m_match->Current().cards[i]), false, [this, i] {
                                   const CardData& used = m_data.cards.Rows()[m_match->Current().cards[i]];
                                   if(!used.TargetsPlayer() && used.effect != CardEffect::Choose) {
                                       Submit(UseCard{i});
                                       return;
                                   }
                                   m_pendingCard = static_cast<i32>(i);
                                   m_viewDirty   = true;
                               }});
        }
        m_panel.Show(m_scene, PanelLook::Postcards, "手札", "", "1つの番に1枚だけ使えます", std::move(choices), {"", "", true, false, [this] { StartDice(); }});
    }

    //----------------------------------------------------------------------------
    //! カードの対象を選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowTargetPanel() {
        const u32           slot   = static_cast<u32>(m_pendingCard);
        const CardData&     card   = m_data.cards.Rows()[m_match->Current().cards[slot]];
        const MatchState&   state  = m_match->State();
        const auto          choose = [this, slot](u32 target) {
            return [this, slot, target] {
                m_pendingCard = -1;
                Submit(UseCard{slot, target});
            };
        };
        std::vector<Choice> choices;
        if(card.TargetsPlayer()) {
            for(u32 i = 0; i < state.players.size(); ++i) {
                if(i != state.currentPlayer)
                    choices.push_back({state.players[i].name,
                                       card.effect == CardEffect::Toll
                                           ? "所持金 " + Money(state.players[i].cash)
                                           : "総資産 " + Money(m_match->TotalAssets(i)) + "　灯まで " + std::to_string(m_data.board.Distance(state.players[i].node, state.torchNode)) + " マス",
                                       true,
                                       false,
                                       choose(i)});
            }
        } else {
            for(u32 i = 1; i <= static_cast<u32>(m_data.rules.diceSides); ++i) choices.push_back({std::to_string(i) + " 歩進む", "", true, false, choose(i)});
        }
        m_panel.Show(m_scene, PanelLook::Postcards, card.name, "", card.text, std::move(choices), {"やめる", "", true, false, [this] {
                                                                     m_pendingCard = -1;
                                                                     m_viewDirty   = true;
                                                                 }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 事業を手放す画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowSellPanel() {
        constexpr u32       kPerPage = 5;
        const auto          owned    = m_match->OwnedProjects(m_match->State().currentPlayer);
        const u32           pages    = (static_cast<u32>(owned.size()) + kPerPage - 1) / kPerPage;
        const u32           page     = m_sellPage % pages;
        std::vector<Choice> choices;
        for(u32 i = page * kPerPage; i < owned.size() && i < (page + 1) * kPerPage; ++i) {
            const SellProject   sell     = owned[i];
            const HeritageData& heritage = m_data.heritages.Rows()[sell.heritage];
            const ProjectData&  project  = heritage.projects[sell.project];
            choices.push_back({project.name,
                               heritage.name + "　+" + Money(m_match->Refund(sell.heritage, sell.project)) + "　年 " + std::to_string(project.yieldPercent) + "%",
                               true,
                               false,
                               [this, sell] { Submit(sell); }});
        }
        m_panel.Show(m_scene, PanelLook::Tickets, "資金が尽きた",
                  "所持金 " + Money(m_match->Current().cash),
                  "負債が無くなるまで、事業を手放してください",
                  std::move(choices),
                  {"ほかの事業を見る（" + std::to_string(page + 1) + "/" + std::to_string(pages) + "）", "", pages > 1, false, [this] {
                       ++m_sellPage;
                       m_viewDirty = true;
                   }});
    }

    //----------------------------------------------------------------------------
    //! すべて修復し終えて、旅を終えるかを選ぶ画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowFarewellPanel() {
        std::vector<Choice> choices;
        choices.push_back({"ここで旅を終える", "結果を発表します", true, false, [this] { Submit(Farewell{true}); }});
        m_panel.Show(m_scene, PanelLook::Tags, "すべての遺産が甦った", "旅はあと " + std::to_string(m_match->State().totalYears - m_match->State().year) + " 年残っています", "", std::move(choices),
                     {"旅を続ける", "", true, false, [this] { Submit(Farewell{false}); }});
    }

    //----------------------------------------------------------------------------
    //! 一休みの画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowPausePanel() {
        std::vector<Choice> choices;
        if(m_options.tutorial)
            choices.push_back({"はじめての旅をやめる", "タイトルへ戻ります（この旅は記録されません）", true, false, [this] { m_toTitle = true; }});
        else
            choices.push_back({"タイトルへ戻る", m_options.autosave ? "次は、最後の手番の初めから続けられます" : "この旅は記録されません", true, false, [this] { m_toTitle = true; }});
        choices.push_back({"記録帳を読む", "訪れた遺産を読み返す", true, false, [this] {
                               m_panel.Clear(m_scene);
                               m_journalView.Open(m_scene, m_sound, m_journal);
                           }});
        choices.push_back({"操作を見る", "", true, false, [this] {
                               m_panel.Clear(m_scene);
                               OpenHelp();
                           }});
        choices.push_back({"設定", "操作の準備、クイズ、CPU の速さ、音量など", true, false, [this] {
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettingsPanel();
                           }});
        m_panel.Show(m_scene, PanelLook::Tags, "一休み", "", "", std::move(choices), {"旅に戻る", "", true, false, [this] {
                         m_paused    = false;
                         m_viewDirty = true;
                         m_panel.Clear(m_scene);
                     }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 設定の画面を出します。
    //----------------------------------------------------------------------------
    void BoardScene::ShowSettingsPanel() {
        std::vector<Choice> choices;
        choices.push_back({"操作の準備", "だれが、どのコントローラーやキーで操作するか", true, false, [this] {
                               m_panel.Clear(m_scene);
                               m_controlsView.Open(m_scene, m_sound, std::max(1, Humans()), false);
                           }});
        const bool quizzes = SaveFile::ReadQuizzes();
        choices.push_back({std::string("旅のクイズ　") + (quizzes ? "あり" : "なし"), "初めての遺産で1問、正解すると賞金", true, false, [this, quizzes] {
                               SaveFile::WriteQuizzes(!quizzes);
                               m_match->EnableQuizzes(!quizzes);
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettingsPanel();
                           }});
        choices.push_back({std::string("CPU の速さ　") + kCpuSpeedNames[m_cpuSpeed], "CPU の番の動きを見せる速さ（" + Controls::Get().Name(Act::Speed) + " でも変わる）", true, false, [this] {
                               ChangeCpuSpeed();
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettingsPanel();
                           }});
        choices.push_back({std::string("止まるマス　") + (m_autoStop ? "自動で止まる" : Controls::Get().Name(Act::Decide) + " で決める"), "歩き終えたら、そのマスに止まる", true, false, [this] {
                               m_autoStop = !m_autoStop;
                               SaveFile::WriteAutoStop(m_autoStop);
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettingsPanel();
                           }});
        choices.push_back({std::string("はじめての案内　") + (m_hints.IsOn() ? "あり" : "なし"), "初めての場面で、遊び方の付箋を出す（ありにすると最初から）", true, false, [this] {
                               m_hints.Toggle(m_scene);
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettingsPanel();
                           }});
        const int volume = SaveFile::ReadVolume();
        choices.push_back({"音量　" + std::to_string(volume) + "%", "", true, false, [this, volume] {
                               const int next = volume >= 100 ? 0 : std::min(100, volume + 10);
                               GetEngineContext(m_scene).audioManager->SetMasterVolume(static_cast<float>(next) / 100.0f);
                               SaveFile::WriteVolume(next);
                               m_sound.Play(m_scene, Se::Select);
                               ShowSettingsPanel();
                           }});
        m_panel.Show(m_scene, PanelLook::Tags, "設定", "", "", std::move(choices), {"もどる", "", true, false, [this] {
                         m_sound.Play(m_scene, Se::Select);
                         ShowPausePanel();
                     }, "", true});
    }

    //----------------------------------------------------------------------------
    //! 操作の一覧を開きます。
    //----------------------------------------------------------------------------
    void BoardScene::OpenHelp() {
        //! 操作の1行です。
        struct Line {
            std::string key;
            std::string text;
        };
        // 1人の旅では、最後に使った機器のボタンを見せる
        const Controls&   controls = Controls::Get();
        const bool        pad      = controls.ShowsPad();
        const std::string decide   = controls.Name(Act::Decide);
        const std::vector<Line> move = {{decide, "押している間振り、離すと放る。もう一度で止める"},
                                        {controls.Name(Act::Prev) + "・" + controls.Name(Act::Next) + (pad ? "" : "・旗をクリック"), pad ? "旗を選ぶ。" + decide + " で、そこまで一気に進む" : "旗を選ぶ（" + decide + " かクリックで、一気に進む）"},
                                        {controls.MoveName() + (pad ? "・左スティック" : "・明るいマスをクリック"), "その向きへ1歩進む"},
                                        {controls.Name(Act::Back) + (pad ? "" : "・右クリック"), "戻る（一気に進んだ分はまとめて）。サイコロは止める前ならやめる"},
                                        {decide, "ここに止まる（自動で止まる設定では要らない）"}};
        const std::vector<Line> other = {{pad ? "右スティック" : "ホイール", "進む先を選ぶ間、引いたり寄ったりする"},
                                         {controls.Name(Act::Overview), "押している間、地図を見渡す"},
                                         {controls.Name(Act::Speed), "自分の番は押している間、早送り。CPU の番は速さを変える"},
                                         {pad ? controls.MoveName() : "数字キー", pad ? "手札や事業を選ぶ（" + decide + " で決める）" : "手札や事業を選ぶ"},
                                         {"F11", "全画面にする"},
                                         {controls.PauseName(), "一休みする（操作のボタンは「設定」で変えられる）"}};
        m_closeHelp = false;
        m_sound.Play(m_scene, Se::Card);
        m_help.Turn(m_scene);
        const auto page = [this](const char* title, const auto& lines, float x) {
            m_help.Write(m_scene, title, hlslpp::float2(x, -240), kPen, 1.0f, Paper::Align::Left, 0, true);
            float y = -170.0f;
            for(const Line& line : lines) {
                m_help.Write(m_scene, line.key, hlslpp::float2(x, y), kRed, 0.6f);
                m_help.Write(m_scene, line.text, hlslpp::float2(x + 14.0f, y + 30.0f), kPen, 0.54f, Paper::Align::Left, 460);
                y += 72.0f;
            }
        };
        page("進む", move, -520.0f);
        page("見る・選ぶ", other, 60.0f);
        m_help.Tape(m_scene, "閉じる（" + controls.Name(Act::Back) + "）", hlslpp::float2(470, 284), 170, [this] { m_closeHelp = true; });
    }

}    // namespace LostHeritage
