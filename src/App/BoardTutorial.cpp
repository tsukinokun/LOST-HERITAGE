//----------------------------------------------------------------------------
//! @file   BoardTutorial.cpp
//! @brief  盤面のシーンの実装（はじめての旅の付箋）
//! @detail 付箋が次にすることを示し、それをするまで、ほかの操作（サイコロ・カード・投資・旅を続ける）を止めておきます。
//!         サイコロは学ぶ場面に合う目で止め（DiceView::Aim）、進む先も1つに絞ります。
//----------------------------------------------------------------------------
#include "App/BoardSceneParts.hpp"
#include "App/Hints.hpp"
#include "Rules/Tutorial.hpp"

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace BoardSceneParts;

    namespace {
        //! 場面で、次にすることです。
        enum class Task {
            Read,        // 読んで、決める操作で次へ
            Look,        // 世界を見渡す
            Roll,        // サイコロを振る
            Walk,        // 進む先を選んで止まる
            Answer,      // クイズに答える
            Discount,    // 遺産に止まってから、割引のカードを使う
            Buy,         // 事業を買う
            Know,        // この遺産を知る
            Leave,       // 旅を続けて、次の自分の番を待つ
            Card,        // サイコロの前に、カードを使う
            Wheel,       // ルーレットを止める
            Free,        // 好きに遊ぶ（年末の決算まで）
            Settle,      // 決算の帳面を見る
            Finish,      // おしまい
        };

        //! 場面1つです。
        struct Lesson {
            Task        task;    // 次にすること
            i32         leg;     // サイコロと進む先（Tutorial::kLegs の番号。無ければ -1）
            const char* text;    // 文（"@id " で始まれば、はじめての案内の文を先に置く）
        };

        // {灯} は灯の遺産の名前、{歩} は出す目になる。{決める} などは、今の人のボタンの名前になる
        constexpr Lesson kLessons[] = {
            {Task::Read, -1, "ようこそ、はじめての旅へ。色の抜けた世界をめぐり、世界遺産を修復していこう。この付箋が、次にすることを教えてくれる"},
            {Task::Read, -1, "金色に光る遺産が「灯」。一番乗りすると援助金がもらえる。灯までのマス数は、画面にいつも出ている"},
            {Task::Look, -1, "{見渡す} を押している間、世界を見渡せる。押してみよう"},
            {Task::Roll, 0, "@dice まずは万里の長城まで、{歩}マス進もう"},
            {Task::Walk, 0, "万里の長城へ進もう。下の行に選び方が出ている。{速さ} で、カーソルで選ぶか、旗を順に選ぶかを切り替えられる"},
            {Task::Answer, -1, "@quiz"},
            {Task::Discount, -1, "手札の「職人の約束」は、遺産に止まってから使うカード。メニューから使うと、この番の修復が3割引きになる"},
            {Task::Buy, -1, "@invest まずは「修復に投資する」を選び、事業を1つ買おう"},
            {Task::Know, -1, "次は「この遺産を知る」を開こう（投資の画面からは {戻る} でもどる）。紹介と登録基準が読める"},
            {Task::Leave, -1, "読めたら、もどって「旅を続ける」。次は CPU の番。CPU の番は {速さ} で速くできる"},
            {Task::Card, 1, "@cards 「追い風の帆」を使って、サイコロを2個にしよう"},
            {Task::Roll, 1, "灯の{灯}まで{歩}マス。2個のサイコロで、ちょうどの目を出そう"},
            {Task::Walk, 1, "灯の{灯}へ進もう。灯には、ちょうどの目で止まらないと着かない"},
            {Task::Wheel, -1, "灯に一番乗り！　ルーレットを止めて、援助金を受け取ろう"},
            {Task::Read, -1, "@shadow 灯に着くと、灯からいちばん遠い人に影が憑く。灯は、また別の遺産にともる"},
            {Task::Buy, -1, "援助金で、事業をもう1つ買おう"},
            {Task::Leave, -1, "「旅を続ける」で番を終えよう"},
            {Task::Read, -1, "道のマスにも意味がある。青は収入、赤は損失、緑はカード。白い雲のぶっ飛びのマスでは、遠くの遺産へ飛ぶ"},
            {Task::Roll, 2, "隣の青い収入のマスへ、{歩}歩だけ進もう"},
            {Task::Walk, 2, "隣の収入のマスへ進もう"},
            {Task::Wheel, -1, "ルーレットを止めて、収入を受け取ろう。損失のマスでも、同じように払う額が決まる"},
            {Task::Leave, -1, "これで番はおしまい。次が、この年の最後の番"},
            {Task::Free, -1, "最後の番は、好きに進もう。年の終わりの決算で、持っている事業から収益が入る"},
            {Task::Settle, -1, "決算で、持っている事業の収益が入った。所持金がマイナスのまま番を終えられないときは、事業を半額で手放す。{決める} で帳面を閉じる"},
            {Task::Finish, -1, "総資産（所持金＋投資額）の多い人が勝ち。これで、はじめての旅はおしまい。{決める} でタイトルへ"},
        };
        constexpr std::size_t kLessonCount = std::size(kLessons);

        constexpr int kNoteOrder   = 40;    // 重なりの順（はじめての案内と同じ）
        constexpr int kEndingOrder = 56;    // 旅の終わりの重なりの順（決算と結果の帳面より上）
    }    // namespace

    //----------------------------------------------------------------------------
    //! はじめての旅で、今その操作をしてよいかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::TutorialAllows(TutorialLock lock, u32 card) const {
        if(!m_options.tutorial)
            return true;
        const Task task = kLessons[m_lesson].task;
        if(task == Task::Free || task == Task::Settle || task == Task::Finish)
            return true;
        switch(lock) {
            case TutorialLock::Dice: return task == Task::Roll;
            case TutorialLock::Card: {
                const std::string& id = m_data.cards.Rows()[card].id;
                return (task == Task::Card && id == "tailwind") || (task == Task::Discount && id == "craftsman");
            }
            case TutorialLock::Invest: return task != Task::Discount;    // 割引のカードを先に使う
            case TutorialLock::Leave: return task == Task::Leave;
        }
        return true;
    }

    //----------------------------------------------------------------------------
    //! はじめての旅で、進む先のマスを返します。
    //----------------------------------------------------------------------------
    i32 BoardScene::TutorialGoal() const {
        if(!m_options.tutorial)
            return -1;
        const Lesson& lesson = kLessons[m_lesson];
        if((lesson.task != Task::Roll && lesson.task != Task::Walk) || lesson.leg < 0)
            return -1;
        return Tutorial::Goal(*m_match, Tutorial::kLegs[lesson.leg]);
    }

    //----------------------------------------------------------------------------
    //! はじめての旅で、サイコロごとに出す目を返します。
    //----------------------------------------------------------------------------
    std::vector<i32> BoardScene::TutorialFaces() const {
        if(!m_options.tutorial)
            return {};
        const Lesson& lesson = kLessons[m_lesson];
        if(lesson.task != Task::Roll || lesson.leg < 0)
            return {};
        const i32 total = Tutorial::Dice(*m_match, Tutorial::kLegs[lesson.leg]);
        return total > 0 ? Tutorial::Faces(*m_match, total) : std::vector<i32>{};
    }

    //----------------------------------------------------------------------------
    //! はじめての旅の付箋を、次の場面にします。
    //----------------------------------------------------------------------------
    void BoardScene::NextLesson() {
        m_lesson      = std::min(m_lesson + 1, kLessonCount - 1);
        m_lessonMonth = m_match->State().month;
        m_lessonOwned = m_match->OwnedProjects(0).size();
        m_looked      = 0.0f;
        m_knew        = false;
        m_viewDirty   = true;    // 選べる物が変わる
    }

    //----------------------------------------------------------------------------
    //! はじめての旅で、付箋を読む場面なら、読み終える操作を受け取ります。
    //----------------------------------------------------------------------------
    bool BoardScene::HandleTutorial() {
        if(!m_options.tutorial)
            return false;
        const Task task = kLessons[m_lesson].task;
        if(task == Task::Look)
            return true;    // 見渡すまで、サイコロは振らない
        if(task != Task::Read)
            return false;
        if(Controls::Get().IsTapped(*GetEngineContext(m_scene).inputSystem)) {
            m_sound.Play(m_scene, Se::Select);
            NextLesson();
        }
        return true;
    }

    //----------------------------------------------------------------------------
    //! はじめての旅の付箋を、済んだら次の場面へ進め、今の場面に合わせて書き直します。
    //----------------------------------------------------------------------------
    void BoardScene::UpdateTutorial(float deltaTime) {
        if(!m_options.tutorial)
            return;
        const MatchState& state    = m_match->State();
        const Phase       phase    = state.phase;
        const bool        idle     = !m_sequencer.IsBusy() && !m_cardView.IsOpen() && !m_rolling;
        const bool        looking  = Controls::Get().IsDown(*GetEngineContext(m_scene).inputSystem, Act::Overview);
        const auto        usable   = [this, &state](const char* id) {
            const auto& cards = m_match->Current().cards;
            for(u32 i = 0; i < cards.size() && !m_match->Current().isCpu; ++i) {
                if(m_data.cards.Rows()[cards[i]].id == id && m_match->CanUse(i))
                    return state.phase == Phase::AwaitAction || state.phase == Phase::AwaitInvest;
            }
            return false;
        };
        const auto buyable = [this] {
            const i32 heritage = m_match->CurrentHeritage();
            for(u32 i = 0; heritage >= 0 && i < m_match->State().owners[static_cast<u32>(heritage)].size(); ++i) {
                if(m_match->CanBuy(static_cast<u32>(heritage), i))
                    return true;
            }
            return false;
        };
        if(kLessons[m_lesson].task == Task::Look && looking)
            m_looked += deltaTime;

        // 済んだ場面と、今は来ない場面（クイズが出なかったなど）を飛ばす
        for(std::size_t guard = 0; guard < kLessonCount; ++guard) {
            const Task task = kLessons[m_lesson].task;
            bool       done = false;
            switch(task) {
                case Task::Read: break;
                case Task::Look: done = m_looked >= 0.6f && !looking; break;
                case Task::Roll: done = phase != Phase::AwaitAction; break;
                case Task::Walk: done = phase != Phase::AwaitMove; break;
                case Task::Answer: done = phase != Phase::AwaitQuiz; break;
                case Task::Discount: done = m_match->Discount() > 0 || phase != Phase::AwaitInvest || !usable("craftsman"); break;
                case Task::Buy: done = m_match->OwnedProjects(0).size() > m_lessonOwned || phase != Phase::AwaitInvest || !buyable(); break;
                case Task::Know: done = m_knew || phase != Phase::AwaitInvest; break;
                case Task::Leave: done = (phase == Phase::AwaitAction && state.currentPlayer == 0 && state.month != m_lessonMonth) || phase == Phase::MatchEnd; break;
                case Task::Card: done = state.cardUsed || phase != Phase::AwaitAction || !usable("tailwind"); break;
                case Task::Wheel: done = phase != Phase::AwaitRoulette && phase != Phase::AwaitQuiz && phase != Phase::AwaitPlaceChoice && phase != Phase::AwaitMove; break;
                case Task::Free: done = phase == Phase::MatchEnd; break;
                case Task::Settle: done = phase == Phase::MatchEnd && idle && m_ledgerWait.empty(); break;
                case Task::Finish: break;
            }
            // 決算は演出の途中で始まるので、演出を待たない。ほかは、演出を見終えてから次へ
            if(task != Task::Free && task != Task::Settle && !idle)
                done = false;
            if(!done || m_lesson + 1 >= kLessonCount)
                break;
            NextLesson();
        }

        // 付箋の文。場面と違う物を待っているときは、そのやり方を先に書く
        const Lesson& lesson = kLessons[m_lesson];
        std::string   text   = lesson.text;
        if(text.rfind('@', 0) == 0) {
            const std::size_t space = text.find(' ');
            const std::string id    = text.substr(1, space == std::string::npos ? std::string::npos : space - 1);
            text                    = Hints::Text(id) + (space == std::string::npos ? "" : "。" + text.substr(space + 1));
            for(std::size_t at; (at = text.find("。。")) != std::string::npos;) text.erase(at, 3);
        }
        const bool mine = !m_match->Current().isCpu;
        if(mine && phase == Phase::AwaitQuiz && lesson.task != Task::Answer)
            text = Hints::Text("quiz");
        else if(mine && phase == Phase::AwaitPlaceChoice)
            text = Hints::Text("place");
        else if(mine && phase == Phase::AwaitSell)
            text = Hints::Text("sell");
        else if(mine && phase == Phase::AwaitRoulette && lesson.task != Task::Wheel)
            text = "ルーレットを止めよう。止めた面で、もらえる物が決まる";
        const auto replace = [&text](const std::string& mark, const std::string& name) {
            for(std::size_t at; (at = text.find(mark)) != std::string::npos;) text.replace(at, mark.size(), name);
        };
        replace("{灯}", NodeName(state.torchNode));
        if(lesson.leg >= 0)
            replace("{歩}", std::to_string(Tutorial::Dice(*m_match, Tutorial::kLegs[lesson.leg])));
        text = Paper::Wrap(Hints::Fill(text), 16);
        if(lesson.task == Task::Read)
            text += "\n" + Hints::Fill("（{決める}：次へ）");

        const std::string title = "はじめての旅　" + std::to_string(m_lesson + 1) + "/" + std::to_string(kLessonCount);
        // 旅の終わりには、帳面の右のページの下（2人なら空いている）へ移し、帳面より上に出す
        const bool ending = phase == Phase::MatchEnd;
        if(!m_lessonNote.empty() && ending != m_lessonEnding) {
            for(const Entity entity : m_lessonNote) m_scene.DestroyEntity(entity);
            m_lessonNote.clear();
        }
        if(m_lessonNote.empty()) {
            // ふだんは左の、プレイヤーの欄の下。進む先や選ぶ画面に掛からない
            const int    order = ending ? kEndingOrder : kNoteOrder;
            const Entity paper = Paper::Picture(m_scene, "Scrap2", ending ? hlslpp::float2(890, 466) : hlslpp::float2(180, 470), hlslpp::float2(340, 236), order);
            m_lessonNote       = {paper,
                                  Paper::Picture(m_scene, "Thumb", hlslpp::float2(-146, -96), hlslpp::float2(36, 36), order + 1, paper),
                                  Paper::Write(m_scene, title, hlslpp::float2(-118, -94), kRed, 0.42f, order + 1, paper, true),
                                  Paper::Write(m_scene, text, hlslpp::float2(-146, 16), kPen, 0.44f, order + 1, paper)};
            m_lessonText   = title + text;
            m_lessonEnding = ending;
        } else if(title + text != m_lessonText) {
            Paper::SetText(m_scene, m_lessonNote[2], title);
            Paper::SetText(m_scene, m_lessonNote[3], text);
            m_lessonText = title + text;
        }
    }

}    // namespace LostHeritage
