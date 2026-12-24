//----------------------------------------------------------------------------
//! @file   Match.hpp
//! @brief  1試合の進行（ターンのステートマシン）
//! @detail 人も CPU も Submit に Command を渡して進めます。ルールの結果はその場で決まり、
//!         起きたことを GameEvent の列で返すので、表示側は後からそれを演出として再生します。
//!         描画を知らないため、テストや自動対戦では窓を出さずに回せます。
//----------------------------------------------------------------------------
#pragma once
#include "Rules/GameData.hpp"
#include "Rules/Spin.hpp"

#include <Tsukino/Core/Math/Random.hpp>
#include <Tsukino/Core/State/StateMachine.hpp>

#include <algorithm>
#include <string>
#include <variant>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! 進行の段階です。Await で始まる物と MatchEnd だけが止まり、ほかは次へ自動で進みます。
    enum class Phase {
        TurnStart,         // 手番の始まり
        AwaitAction,       // 【待ち】サイコロを振る
        AwaitMove,         // 【待ち】1マスずつ進む
        Landing,           // 止まった
        Arrival,           // 灯に着いた
        AwaitInvest,       // 【待ち】修復に投資する
        AwaitListen,       // 【待ち】記憶の地で、聴くか先へ進む
        AwaitQuiz,         // 【待ち】初めての遺産のクイズに答える（人だけ）
        AwaitPlaceChoice,  // 【待ち】遺産の出来事で、どうするかを選ぶ
        SpaceEffect,       // マスの効果
        AwaitRoulette,     // 【待ち】お金のルーレットを止める
        ShadowTurn,        // 忘却の影のいたずら
        AwaitSell,         // 【待ち】負債を返すために事業を手放す
        TurnEnd,           // 手番の終わり
        MonthEnd,          // 全員の手番が済んだ
        YearSettlement,    // 年末決算
        AwaitFarewell,     // 【待ち】盤をすべて修復し終えた。ここで旅を終えるか、最後の年まで続けるか
        MatchEnd,          // 【終わり】
    };

    //! サイコロを振る操作です。
    struct RollDice {
        std::vector<i32> stops;    // サイコロごとの、押したコマ数（足りない分は 0）
    };
    //! ルーレットを止める操作です。
    struct StopRoulette {
        i32 stop = 0;    // 押したコマ数
    };
    //! 隣のマスへ1歩進む操作です（直前のマスを指すと、1歩戻る）。
    struct StepTo {
        u32 node;    // 行き先のマス
    };
    //! 1歩戻る操作です。
    struct StepBack {};
    //! 止まるマスを確定する操作です。
    struct ConfirmMove {};
    //! 今いる遺産の修復事業を買う操作です。
    struct BuyProject {
        u32 project;    // 事業の番号
    };
    //! 投資を終える操作です。
    struct EndInvest {};

    //! 手札のカードを使う操作です（サイコロを振る前に、1つの手番で1枚まで）。
    struct UseCard {
        u32 slot;          // 手札の何枚目か
        u32 target = 0;    // 対象（相手を選ぶカードならプレイヤーの番号、出目を選ぶカードなら出目）
    };
    //! 事業を手放す操作です。
    struct SellProject {
        u32 heritage;    // 遺産の番号
        u32 project;     // 事業の番号
    };

    //! 記憶の地で、聴くか先へ進むかの操作です。
    struct Listen {
        bool listen = true;    // 聴くか
    };

    //! クイズに答える操作です。
    struct AnswerQuiz {
        u32 choice = 0;    // 選んだ番号
    };

    //! 遺産の出来事で、どうするかを選ぶ操作です。
    struct ChoosePlace {
        u32 choice = 0;    // 選んだ番号
    };

    //! 盤をすべて修復し終えた後の、旅を終えるか続けるかの操作です。
    struct Farewell {
        bool end = true;    // 終えるか
    };

    //! プレイヤーの操作です。
    using Command = std::variant<RollDice, StepTo, StepBack, ConfirmMove, BuyProject, EndInvest, UseCard, SellProject, StopRoulette, Farewell, Listen, AnswerQuiz, ChoosePlace>;

    //! 起きたことの種類です。
    enum class EventType {
        TurnStarted,       // 手番が始まった
        DiceRolled,        // サイコロを振った（amount: 出目。遺産の出来事で足した分も含む）
        Stepped,           // 1歩進んだ・戻った（node: 今のマス）
        CashChanged,       // マスの効果で所持金が変わった（amount: 増減）
        HeritageVisited,   // 遺産に止まった（node: 遺産のマス）
        TorchReached,      // 灯に着いた（node: 灯のマス、amount: 賞金）
        TorchMoved,        // 灯が移った（node: 新しい灯のマス）
        ProjectBought,     // 事業を買った（node: 遺産のマス、index: 事業の番号、amount: 費用）
        SoleRestored,      // 1人で全事業をそろえた（node: 遺産のマス）
        CardDrawn,         // カードを引いた（index: カードの番号）
        HandFull,          // 手札がいっぱいで引けなかった
        CardUsed,          // カードを使った（index: カードの番号、amount: 対象）
        CashGiven,         // カードや出来事で所持金が変わった（amount: 増減）
        Teleported,        // マスをたどらずに移った（node: 今のマス）
        ShadowMoved,       // 忘却の影が憑いた（player: 憑かれた人）
        ShadowTook,        // 影が金を奪った（amount: 増減）
        ShadowWeathered,   // 影が事業を風化させた（node: 遺産のマス、index: 事業の番号）
        ShadowIdled,       // 影は何もしなかった
        ShadowLeft,        // 影が離れた
        ShadowWarded,      // お守りが影のいたずらを防いだ（player: 守られた人）
        MemoryHeard,       // 記憶の地で聴いた（node: 遺産のマス）
        ProjectSold,       // 事業を手放した（node: 遺産のマス、index: 事業の番号、amount: 戻った金額）
        QuizAnswered,      // クイズに答えた（node: 遺産のマス、index: 選んだ番号、amount: 正解なら 1。正解なら続く CashGiven が賞金）
        Blessing,          // 季節の恵み（node: 遺産のマス、index: 恵みの番号。続く CashGiven が受け取った分）
        PlaceEvent,        // 遺産の出来事が起きた（node: 遺産のマス、index: 出来事の番号。選択肢が無ければ、効果が続く）
        PlaceChosen,       // 遺産の出来事で選んだ（node: 遺産のマス、index: 出来事の番号、amount: 選んだ番号。効果が続く）
        PlaceEffected,     // 遺産の出来事の、起きたことの残らない効果（index: PlaceEffect の番号、amount: 量）
        WorldEvent,        // 世界の出来事（index: 出来事の番号、amount: 地域の番号。地域が関わらなければ -1）
        MonthStarted,      // 月が変わった
        YearSettled,       // 年末決算（amount: 収益。プレイヤーごとに1つ）
        ShadowGrew,        // 影が育った（player: 憑かれた人、amount: 育ち具合 1＝濃い影 2＝大いなる影）
        MatchEnded,        // 試合が終わった（いつも最後に置く。数を数える表の大きさに使う）
    };

    //! 起きたこと1つです。使わない項目は 0 のままになります。
    struct GameEvent {
        EventType type;          // 種類
        u32       player = 0;    // プレイヤーの番号
        u32       node   = 0;    // マスの番号
        u32       index  = 0;    // 種類ごとの番号
        i64       amount = 0;    // 種類ごとの量
    };

    //! ルーレットの種類です。
    enum class RouletteKind {
        Income,    // 収入
        Loss,      // 損失
        Torch,     // 灯の援助金
        Card,      // カードのマスで引くカード
        Leap,      // ぶっ飛びのマスで飛ぶ先
    };

    //! CPU の性格です。
    enum class CpuStyle {
        Balanced,     // 旅人。ほどほどに何でもする
        Explorer,     // 探検家。ひたすら灯を追う
        Investor,     // 篤志家。修復に惜しみなく使う
        Trickster,    // 策士。カードを集めて邪魔をする
    };

    //! プレイヤー1人の状態です。
    struct PlayerState {
        std::string name;             // 名前
        bool        isCpu = false;    // CPU か
        i64         cash  = 0;        // 所持金（万。負にもなる）
        u32         node  = 0;        // 止まっているマス
        CpuStyle    style = CpuStyle::Balanced;    // CPU の性格

        std::vector<u32> cards;             // 手札（カードの番号）
        bool             slowed = false;    // 次のサイコロの目が半分までになるか
        i32              boost  = 0;        // 次のサイコロの目に足す数
        i32              shields = 0;       // 影のいたずらを防ぐお守りの数
    };

    //! クイズの問いの種類です。
    enum class QuizKind {
        Place,        // ある国
        Criterion,    // 登録基準
        Category,     // 文化・自然・複合
    };

    //! クイズ1問です。
    struct Quiz {
        u32                      heritage = 0;                   // 遺産の番号
        QuizKind                 kind     = QuizKind::Place;     // 問いの種類
        std::vector<std::string> choices;                        // 選択肢
        u32                      answer   = 0;                   // 正解の番号
        std::string              criterion;                      // 正解の登録基準（"i"〜"x"。登録基準の問いでなければ空）
    };

    //! 試合の状態です。ここにある値だけで、試合の続きを再現できます。
    struct MatchState {
        Phase                         phase = Phase::TurnStart;    // 進行の段階
        Tsukino::Core::Math::Random   random;                      // 乱数
        std::vector<PlayerState>      players;                     // プレイヤー
        std::vector<std::vector<i32>> owners;                      // [遺産][事業] の持ち主（いなければ -1）
        u32                           currentPlayer = 0;           // 手番のプレイヤー
        u32                           torchNode     = 0;           // 灯のあるマス
        i32                           year          = 1;           // 今の年（1 から）
        i32                           totalYears    = 3;           // 試合の年数
        i32                           month         = 1;           // 今の月（1〜12）
        bool                          lingering     = false;       // 盤をすべて修復した後も、旅を続けると決めたか
        i32                           dice          = 0;           // サイコロの出目
        i32                           shadowPlayer  = -1;          // 忘却の影に憑かれた人（いなければ -1）
        bool                          cardUsed      = false;       // この手番でカードを使ったか
        i32                           diceCount     = 1;           // この手番で振るサイコロの数
        i32                           fixedDice     = 0;           // カードで選んだ出目（0 なら選んでいない）
        i32                           discount      = 0;           // この手番の修復の割引（百分率）
        i32                           monthDiscount = 0;           // この月の、全員の修復の割引（百分率。世界の出来事）
        bool                          shadowResting = false;       // この月は影がいたずらをしないか（世界の出来事）
        std::vector<i32>              diceFaces;                   // サイコロごとの出目（見せるためだけに使う）
        RouletteKind                  roulette      = RouletteKind::Income;    // 回しているルーレット
        i32                           shadowAge = 0;                           // 影が今の人に憑いてからの月数（育ち具合を決める）
        std::vector<u32>              torchHistory;                            // これまで灯が灯った遺産（古い順）
        std::vector<u32>              rouletteFaces;                           // カードのルーレットならカードの番号、ぶっ飛びなら遺産の番号（手番の初めには空なので記録しない）
        std::vector<u32>              path;                        // この手番で通ったマス（先頭は出発したマス）
        bool                          quizzes = false;             // 人が初めての遺産に止まったとき、クイズを出すか（記録しない。画面の設定に従う）
        std::vector<u8>               quizzed;                     // [遺産] この試合で出したクイズの種類の印（1 << QuizKind）
        Quiz                          quiz;                        // 出しているクイズ
        i32                           placeEvent = -1;             // 選ばせている遺産の出来事（無ければ -1）

        //! 残りの歩数を返します。
        //! @return 残りの歩数
        [[nodiscard]] i32 StepsLeft() const { return path.empty() ? 0 : dice - static_cast<i32>(path.size() - 1); }
    };

    //! 操作の結果です。
    struct CommandResult {
        bool                   accepted = false;    // 受け付けたか（false なら状態は変わっていない）
        std::string            reason;              // 受け付けなかった理由
        std::vector<GameEvent> events;              // 起きたこと（起きた順）
    };

    //! 試合の参加者です。
    struct PlayerSetup {
        std::string name;             // 名前
        bool        isCpu = false;    // CPU か
        CpuStyle    style = CpuStyle::Balanced;    // CPU の性格
    };

    //! 1試合を進めます。
    class Match {
    public:
        //! 試合を始めます。
        //! @param  [in] data    マスターデータ（試合より長生きすること）
        //! @param  [in] players 参加者（1〜4人）
        //! @param  [in] years   試合の年数（1 以上）
        //! @param  [in] seed    乱数の種。同じ種で同じ操作をすれば、必ず同じ結果になる
        Match(const GameData& data, const std::vector<PlayerSetup>& players, i32 years, Tsukino::u64 seed);

        //! 保存した状態から続きを始めます。
        //! @param  [in] data  マスターデータ（試合より長生きすること）
        //! @param  [in] state 状態（入力待ちの段階で取り出した物）
        Match(const GameData& data, MatchState state);

        //! 手番のプレイヤーの操作を行います。
        //! @param  [in] command 操作
        //! @return 結果
        CommandResult Submit(const Command& command);

        //! 試合の状態を返します。
        //! @return 状態
        [[nodiscard]] const MatchState& State() const noexcept { return m_state; }

        //! マスターデータを返します。
        //! @return マスターデータ
        [[nodiscard]] const GameData& Data() const noexcept { return *m_data; }

        //! 試合の始まりに起きたことを返します。
        //! @return 起きたこと
        [[nodiscard]] const std::vector<GameEvent>& OpeningEvents() const noexcept { return m_openingEvents; }

        //! 手番のプレイヤーを返します。
        //! @return プレイヤー
        [[nodiscard]] const PlayerState& Current() const { return m_state.players[m_state.currentPlayer]; }

        //! 手番のプレイヤーがいる遺産の番号を返します。
        //! @return 遺産の番号（遺産にいなければ -1）
        [[nodiscard]] i32 CurrentHeritage() const { return m_data->board.Node(Current().node).heritage; }

        //! 手番のプレイヤーがこれから振るサイコロを返します。
        //! @return サイコロの並び（出目をカードで選んでいれば空）
        [[nodiscard]] std::vector<Spin> DiceSpins() const;

        //! 今回しているルーレットを返します。
        //! @return ルーレット
        [[nodiscard]] Spin RouletteSpin() const;

        //! 今回しているルーレットの、面ごとの金額を返します。
        //! @return 所持金の増減（万）
        [[nodiscard]] std::vector<i64> RouletteAmounts() const;

        //! 今回しているルーレットの面の数を返します。
        //! @return 面の数
        [[nodiscard]] i32 RouletteFaces() const;

        //! 影の育ち具合を返します。
        //! @return 0＝忘却の影、1＝濃い影、2＝大いなる影
        [[nodiscard]] i32 ShadowLevel() const;

        //! 事業の今の値打ちを返します（年が進むと上がる。値段・売値・総資産のもと）。
        //! @param  [in] heritage 遺産の番号
        //! @param  [in] project  事業の番号
        //! @return 値打ち（万）
        [[nodiscard]] i64 Value(u32 heritage, u32 project) const;

        //! 総資産（所持金＋投資額）を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 総資産（万）
        [[nodiscard]] i64 TotalAssets(u32 player) const;

        //! 投資額（持っている事業の費用の合計）を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 投資額（万）
        [[nodiscard]] i64 Invested(u32 player) const { return TotalAssets(player) - m_state.players[player].cash; }

        //! 今の修復の割引を返します（この手番の分と、この月の全員の分を足し、90 まで）。
        //! @return 割引（百分率）
        [[nodiscard]] i32 Discount() const { return std::min(m_state.discount + m_state.monthDiscount, 90); }

        //! 遺産の修復度を返します。
        //! @param  [in] heritage 遺産の番号
        //! @return 修復度（0〜100）
        [[nodiscard]] i32 RestorationPercent(u32 heritage) const;

        //! 人のプレイヤーが「記憶のカード」をもらえる遺産かを返します。
        //! @param  [in] heritage 遺産の番号
        //! @return すべて修復され、事業を持つ人のプレイヤーがいれば true
        [[nodiscard]] bool EarnsCard(u32 heritage) const;

        //! 盤のすべての遺産を修復し終えたかを返します。
        //! @return 修復し終えていれば true
        [[nodiscard]] bool IsEverythingRestored() const;

        //! 遺産の全事業を1人で持っている人を返します。
        //! @param  [in] heritage 遺産の番号
        //! @return プレイヤーの番号（いなければ -1）
        [[nodiscard]] i32 SoleRestorer(u32 heritage) const;

        //! 1年分の収益を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 収益（万）
        [[nodiscard]] i64 YearlyIncome(u32 player) const;

        //! 手番のプレイヤーがその事業を買うときの値段を返します。
        //! @param  [in] heritage 遺産の番号
        //! @param  [in] project  事業の番号
        //! @return 値段（万）
        [[nodiscard]] i64 Price(u32 heritage, u32 project) const;

        //! 事業を手放したときに戻る金額を返します。
        //! @param  [in] heritage 遺産の番号
        //! @param  [in] project  事業の番号
        //! @return 金額（万）
        [[nodiscard]] i64 Refund(u32 heritage, u32 project) const;

        //! プレイヤーが持つ事業を返します。
        //! @param  [in] player プレイヤーの番号
        //! @return 事業の並び（費用の小さい順）
        [[nodiscard]] std::vector<SellProject> OwnedProjects(u32 player) const;

        //! 手番のプレイヤーがそのカードを今使えない理由を返します。
        //! @param  [in] command 使い方
        //! @return 理由（使えるなら空）
        [[nodiscard]] std::string WhyNotUse(const UseCard& command) const;

        //! 手番のプレイヤーが、対象を選べばそのカードを今使えるかを返します。
        //! @param  [in] slot 手札の何枚目か
        //! @return 使えるなら true。
        [[nodiscard]] bool CanUse(u32 slot) const;

        //! 手番のプレイヤーが今その事業を買えるかを返します。
        //! @param  [in] heritage 遺産の番号
        //! @param  [in] project  事業の番号
        //! @return 買えれば true。
        [[nodiscard]] bool CanBuy(u32 heritage, u32 project) const;

        //! 人が初めての遺産に止まったとき、クイズを出すかを決めます。
        //! @param  [in] on 出すなら true
        void EnableQuizzes(bool on) { m_state.quizzes = on; }

        //! クイズの賞金を返します。
        //! @return 賞金（万）
        [[nodiscard]] i64 QuizReward() const { return Scale(m_data->rules.incomeMin * Growth()); }

        //! 遺産の出来事の金額を、今の年と試合の長さに合わせて返します。
        //! @param  [in] amount 表に書いた金額（1年目の万）
        //! @return 金額（万）
        [[nodiscard]] i64 PlaceCash(i64 amount) const { return Scale(amount * Growth()); }

    private:
        static constexpr i32 kFastYears = 10;    // この年までは、金額が毎年増える
        static constexpr i32 kSlowYears = 4;     // その後は、この年数ごとに増える（長い旅で金額が膨らみすぎないように）

        using Machine = Tsukino::Core::StateMachine<Phase, Match>;

        //! 段階ごとの処理を登録します。
        void ConfigureMachine();

        //! 操作ごとの処理です。
        //! @param  [in] command 操作
        //! @return 受け付けなかった理由（受け付けたら空）
        std::string Handle(const RollDice& command);
        std::string Handle(const StepTo& command);
        std::string Handle(const StepBack& command);
        std::string Handle(const ConfirmMove& command);
        std::string Handle(const BuyProject& command);
        std::string Handle(const EndInvest& command);
        std::string Handle(const UseCard& command);
        std::string Handle(const SellProject& command);
        std::string Handle(const StopRoulette& command);
        std::string Handle(const Farewell& command);
        std::string Handle(const Listen& command);
        std::string Handle(const AnswerQuiz& command);
        std::string Handle(const ChoosePlace& command);

        //! 遺産に止まった後の続きへ進みます（灯・投資・マスの効果）。
        void AfterVisit();

        //! 今いる遺産の出来事を抽選します。当てはまる出来事が無ければ乱数を使いません。
        //! @return 選ばせるために待つなら true（起きなかったか、もう効き終えたなら false）
        bool StartPlaceEvent();

        //! 遺産の出来事の効果を起こします。
        //! @param  [in] effects 効果
        void ApplyPlaceEffects(const std::vector<PlaceEffectData>& effects);

        //! 遺産で出せるクイズの種類を返します。
        //! @param  [in] heritage 遺産の番号
        //! @return 種類の印（1 << QuizKind）
        [[nodiscard]] u8 QuizKindsOf(u32 heritage) const;

        //! ほかの遺産のある国を、同じ地域を先に集めます（国のクイズの選択肢）。
        //! @param  [in] heritage 遺産の番号
        //! @return 国の名前
        [[nodiscard]] std::vector<std::string> OtherPlaces(u32 heritage) const;

        //! 今いる遺産のクイズを作ります。
        //! @param  [in] heritage 遺産の番号
        void MakeQuiz(u32 heritage);

        //! 次の年を始めます。
        void StartYear();

        //! 年が進むほど増える金額の、1年目に対する倍率を返します。
        //! @return 倍率
        [[nodiscard]] i64 Growth() const { return m_state.year <= kFastYears ? m_state.year : kFastYears + (m_state.year - kFastYears) / kSlowYears; }

        //! 次の段階を予約します。
        //! @param  [in] phase 段階
        void Go(Phase phase) { m_machine.RequestChange(phase); }

        //! 予約された段階へ、入力待ちになるまで進めます。
        void Advance();

        //! 起きたことを記録します。
        //! @param  [in] event 起きたこと
        void Emit(GameEvent event) { m_events.push_back(event); }

        //! 金額に、試合の長さに応じた倍率を掛けます。
        //! @param  [in] amount 金額（万）
        //! @return 倍率を掛けた金額
        [[nodiscard]] i64 Scale(i64 amount) const { return amount * m_data->rules.EconomyPercent(m_state.totalYears) / 100; }

        //! サイコロを乱数から作ります。
        //! @param  [in,out] random 乱数
        //! @return サイコロの並び
        [[nodiscard]] std::vector<Spin> MakeDice(Tsukino::Core::Math::Random& random) const;

        //! ルーレットの面ごとの百分率を返します。
        //! @return 百分率の並び
        [[nodiscard]] const std::vector<i64>& RoulettePercents() const;

        //! ルーレットを回します。
        //! @param  [in] kind 種類
        void StartRoulette(RouletteKind kind) {
            m_state.roulette = kind;
            Go(Phase::AwaitRoulette);
        }

        //! 灯を別の遺産へ移します。
        void MoveTorch();

        //! 所持金を変え、起きたこととして記録します。
        //! @param  [in] type   起きたことの種類
        //! @param  [in] player プレイヤーの番号
        //! @param  [in] amount 増減（万）
        void ChangeCash(EventType type, u32 player, i64 amount);

        //! カードを1枚引きます。
        //! @param  [in] player プレイヤーの番号
        void DrawCard(u32 player);

        //! 手番のプレイヤーが引くカードのルーレットを回し始めます。
        //! @return 回したら true（手札がいっぱいなら false）
        bool StartCardRoulette();

        //! 手番のプレイヤーが飛ぶ先のルーレットを回し始めます（灯の近く・どこか・灯から遠く、の面）。
        //! @return 回したら true（飛べる遺産が無ければ false）
        bool StartLeapRoulette();

        //! 影を憑かせ、育ち具合を元に戻します。
        //! @param  [in] player 憑かれる人（離れるなら -1）
        void SetShadow(i32 player);

        //! 月が終わるとき、憑いたままの影を育てます。
        void AgeShadow();

        //! 影が灯から最も遠い人に憑きます。
        void AttachShadow();

        //! 影が通り道の人に移ります。
        void PassShadow();

        //! 影がいたずらをします。
        void ShadowMischief();

        //! 世界の出来事を起こします。
        //! @return 起きたら true（選ばれた出来事に当てはまる地域が無ければ false）
        bool StartWorldEvent();

        //! その月の季節の恵みを抽選します。当てはまる遺産に事業を持つ人がいる恵みだけを引きます。
        void Bless();

        //! 手番のプレイヤーを返します。
        //! @return プレイヤー
        PlayerState& Player() { return m_state.players[m_state.currentPlayer]; }

        const GameData*        m_data;             // マスターデータ
        MatchState             m_state;            // 状態
        Machine                m_machine;          // 段階の切り替え
        std::vector<GameEvent> m_events;           // 今の操作で起きたこと
        std::vector<GameEvent> m_openingEvents;    // 試合の始まりに起きたこと
    };

}    // namespace LostHeritage
