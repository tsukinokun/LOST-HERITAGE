//----------------------------------------------------------------------------
//! @file   BoardPlay.cpp
//! @brief  盤面のシーンの実装（起きたことの再生と決算の演出）
//----------------------------------------------------------------------------
#include "App/BoardSceneParts.hpp"

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace BoardSceneParts;

    //----------------------------------------------------------------------------
    //! 起きたことを、旅の記録帳に書きます。
    //----------------------------------------------------------------------------
    void BoardScene::KeepJournal(const std::vector<GameEvent>& events) {
        bool changed = false;
        m_newCards.clear();
        if(m_options.tutorial)
            return;    // はじめての旅は、記録帳に残さない
        for(const GameEvent& event : events) {
            if(event.type != EventType::HeritageVisited && event.type != EventType::ProjectBought && event.type != EventType::MemoryHeard
               && event.type != EventType::QuizAnswered)
                continue;
            const u32 heritage = static_cast<u32>(m_data.board.Node(event.node).heritage);
            const i32 number   = m_data.heritages.Rows()[heritage].number;
            bool      card     = false;    // カードをもらえるか
            if(event.type == EventType::QuizAnswered) {
                changed |= event.amount > 0 && m_journal.Solve(number);
                continue;
            }
            if(event.type == EventType::ProjectBought) {
                changed |= m_journal.Restore(number, m_match->RestorationPercent(heritage));
                card = m_match->EarnsCard(heritage);
            } else if(event.type == EventType::MemoryHeard) {
                m_journal.Hear(number);
                changed = card = true;
            } else if(!m_match->State().players[event.player].isCpu) {
                const std::chrono::zoned_time now(std::chrono::current_zone(), std::chrono::system_clock::now());
                const std::chrono::year_month_day today(std::chrono::floor<std::chrono::days>(now.get_local_time()));
                m_journal.Visit(number, std::to_string(static_cast<int>(today.year())) + "." + std::to_string(static_cast<unsigned>(today.month())) + "." + std::to_string(static_cast<unsigned>(today.day())));
                changed = true;
                card    = m_data.heritages.Rows()[heritage].kind == HeritageKind::Waiting;
            }
            if(card && m_journal.GiveCard(number)) {
                m_newCards.push_back(heritage);
                changed = true;
            }
        }
        if(changed && m_options.autosave)
            SaveFile::WriteJournal(m_journal);
    }

    //----------------------------------------------------------------------------
    //! 灯を決める演出を予約します。
    //----------------------------------------------------------------------------
    float BoardScene::PlayTorchPick(u32 node, float delay) {
        // 候補は、新しい灯に近い遺産（ふつうの遺産だけ）。決まりは Rules が決めてあるので、見せるだけ
        const auto&      rows = m_data.heritages.Rows();
        std::vector<u32> near;
        for(u32 i = 0; i < rows.size(); ++i) {
            if(i != node && rows[i].kind == HeritageKind::Normal)
                near.push_back(i);
        }
        const auto apart = [&](u32 i) {
            const float dx = m_world.WrappedDelta(float(m_nodePositions[node].x), float(m_nodePositions[i].x));
            const float dz = float(m_nodePositions[i].z) - float(m_nodePositions[node].z);
            return dx * dx + dz * dz;
        };
        std::sort(near.begin(), near.end(), [&](u32 a, u32 b) { return apart(a) < apart(b); });
        near.resize(std::min<std::size_t>(near.size(), 6));
        near.push_back(node);
        if(near.size() < 2) {
            m_sequencer.Schedule(delay, [this, node] { m_shownTorch = node; });
            return 0.0f;
        }

        // 初めは速く、だんだん遅くして、新しい灯で止まる
        constexpr int kHops = 16;
        float         time  = 0.0f;
        m_sequencer.Schedule(delay, [this, node] {
            m_torchShow  = true;
            m_lookNode   = static_cast<i32>(node);
            m_torchFlash = static_cast<i32>(m_shownTorch);
            UpdateNodeColor(m_shownTorch);
        });
        for(int hop = 0; hop < kHops; ++hop) {
            const float t    = static_cast<float>(hop) / static_cast<float>(kHops - 1);
            const u32   lit  = hop == kHops - 1 ? node : near[static_cast<std::size_t>(hop * 5 + hop / 3) % (near.size() - 1)];
            time += 0.06f + 0.34f * t * t;
            m_sequencer.Schedule(delay + time, [this, lit, last = hop == kHops - 1] {
                const i32 before = m_torchFlash;
                m_torchFlash     = static_cast<i32>(lit);
                if(before >= 0 && before != m_torchFlash)
                    UpdateNodeColor(static_cast<u32>(before));
                if(!last) {
                    m_sound.Play(m_scene, Se::Step);
                    return;
                }
                m_shownTorch = lit;
                m_torchFlash = -1;
                m_beamBoost  = 0.6f;
                m_sound.Play(m_scene, Se::Torch);
                Sparkle(m_nodePositions[lit], 40);
            });
        }
        time += 0.3f;
        m_sequencer.Schedule(delay + time + 1.6f, [this] {
            m_torchShow = false;
            m_lookNode  = -1;
        });
        return time;
    }

    //----------------------------------------------------------------------------
    //! 起きたことの演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::Play(const std::vector<GameEvent>& events) {
        float      delay = 0.0f;
        const auto say   = [&](const std::string& text, float wait) {
            m_sequencer.Schedule(delay, [this, text] { m_hud.Say(text); });
            delay += wait;
        };
        const auto se          = [&](Se sound) { m_sequencer.Schedule(delay, [this, sound] { m_sound.Play(m_scene, sound); }); };
        const auto projectName = [this](const GameEvent& event) {
            return m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].projects[event.index].name;
        };
        // 修復度が下がった遺産を見に行く
        const auto lookAtHeritage = [&](const GameEvent& event) {
            m_sequencer.Schedule(delay, [this, event] {
                const u32 heritage           = static_cast<u32>(m_data.board.Node(event.node).heritage);
                m_landmarks[heritage].target = static_cast<float>(m_match->RestorationPercent(heritage)) / 100.0f;
                m_lookNode                   = static_cast<i32>(event.node);
            });
        };
        const auto& players = m_match->State().players;
        for(const GameEvent& event : events) {
            const std::string name = players[event.player].name;
            switch(event.type) {
                case EventType::TurnStarted:
                    m_sequencer.Schedule(delay, [this, event] { m_shownPlayer = event.player; });
                    say(name + " の番です", 0.5f);
                    break;
                case EventType::DiceRolled:
                    // 人のサイコロは、もう自分で止めてある
                    if(!m_rolling) {
                        se(Se::Dice);
                        m_sequencer.Schedule(delay, [this, faces = m_match->State().diceFaces] { m_dice.Show(faces); });
                        say(name + " はサイコロを振った", 1.25f);
                    }
                    m_rolling = false;
                    say(name + " は " + std::to_string(event.amount) + " を出した", 0.5f);
                    break;
                case EventType::Stepped:
                    se(Se::Step);
                    m_sequencer.Schedule(delay, [this, event] { m_shownNodes[event.player] = event.node; });
                    delay += 0.18f;
                    break;
                case EventType::CashChanged:
                    se(event.amount >= 0 ? Se::Gain : Se::Loss);
                    say(event.amount > 0    ? "支援が届いた　+" + Money(event.amount)
                        : event.amount == 0 ? "嵐をやりすごした"
                                            : "嵐で資材を失った　" + Money(event.amount),
                        1.0f);
                    break;
                case EventType::TorchReached:
                    se(Se::Torch);
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_nodePositions[event.node], 60); });
                    say(name + " は灯の援助金を受け取った　+" + Money(event.amount), 1.8f);
                    break;
                case EventType::TorchMoved:
                    say("次の灯は、どこにともるだろう", 0.0f);
                    delay += PlayTorchPick(event.node, delay);
                    say("次の灯は " + NodeName(event.node) + " にともった", 2.2f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ProjectBought:
                    se(Se::Restore);
                    m_sequencer.Schedule(delay, [this, event] {
                        const u32 heritage           = static_cast<u32>(m_data.board.Node(event.node).heritage);
                        m_landmarks[heritage].target = static_cast<float>(m_match->RestorationPercent(heritage)) / 100.0f;
                        Sparkle(m_buildingSpots[event.node], 28);
                    });
                    say(name + " は「" + projectName(event) + "」を修復した", 1.0f);
                    PlayCard(static_cast<u32>(m_data.board.Node(event.node).heritage), delay);
                    break;
                case EventType::SoleRestored:
                    se(Se::Torch);
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_buildingSpots[event.node], 90); });
                    say("単独復興！　" + m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].restoredText, 2.2f);
                    break;
                case EventType::CardDrawn:
                    se(Se::Card);
                    say(name + " は「" + m_data.cards.Rows()[event.index].name + "」を手に入れた", 1.0f);
                    break;
                case EventType::HandFull:
                    say(name + " は、もうカードを持てない", 0.8f);
                    break;
                case EventType::CardUsed: {
                    se(Se::Card);
                    const CardData& card = m_data.cards.Rows()[event.index];
                    say(name + " は「" + card.name + "」を使った" + (card.TargetsPlayer() ? "　→ " + players[event.amount].name : ""), 1.2f);
                    break;
                }
                case EventType::CashGiven:
                    se(event.amount >= 0 ? Se::Gain : Se::Loss);
                    say(name + "　" + (event.amount >= 0 ? "+" : "") + Money(event.amount), 0.8f);
                    break;
                case EventType::Teleported:
                    m_sequencer.Schedule(delay, [this, event] { m_shownNodes[event.player] = event.node; });
                    delay += 0.7f;
                    break;
                case EventType::ShadowMoved:
                    se(Se::Shadow);
                    m_sequencer.Schedule(delay, [this, event] {
                        m_shownShadow      = static_cast<i32>(event.player);
                        m_shownShadowLevel = 0;
                        m_lookNode         = static_cast<i32>(m_shownNodes[event.player]);
                    });
                    say("忘却の影が " + name + " に憑いた", 1.6f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ShadowTook:
                    se(Se::Loss);
                    say("影が " + name + " の資金を呑みこんだ　" + Money(event.amount), 1.2f);
                    break;
                case EventType::ShadowWeathered:
                    se(Se::Shadow);
                    lookAtHeritage(event);
                    say("影が触れ、「" + projectName(event) + "」は忘れられてしまった", 1.8f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ShadowGrew:
                    se(Se::Shadow);
                    m_sequencer.Schedule(delay, [this, event] {
                        m_shownShadowLevel = static_cast<i32>(event.amount);
                        m_lookNode         = static_cast<i32>(m_shownNodes[event.player]);
                    });
                    say(event.amount >= 2 ? "影は大いなる影になった。" + name + " の財も修復も、大きく呑みこもうとしている"
                                          : "影が濃くなった。" + name + " から離れないまま、力を増している",
                        2.0f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::ShadowIdled:
                    say("影は " + name + " を静かに見つめている", 0.8f);
                    break;
                case EventType::ShadowWarded:
                    se(Se::Select);
                    say(name + " のお守りが、影のいたずらを退けた", 1.4f);
                    break;
                case EventType::ShadowLeft:
                    m_sequencer.Schedule(delay, [this] {
                        m_shownShadow      = -1;
                        m_shownShadowLevel = 0;
                    });
                    say("影が、" + name + " からそっと離れていった", 2.0f);
                    break;
                case EventType::MemoryHeard:
                    say("聴いたことを、手帳に残した", 1.2f);
                    PlayCard(static_cast<u32>(m_data.board.Node(event.node).heritage), delay);
                    break;
                case EventType::ProjectSold:
                    se(Se::Loss);
                    lookAtHeritage(event);
                    say(name + " は「" + projectName(event) + "」を手放した　+" + Money(event.amount), 1.4f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                case EventType::Blessing: {
                    // 恵みのあった遺産へ寄り、色が広がって光が舞う。受け取った額は続く CashGiven で出す
                    const BlessingData& blessing = m_data.blessings.Rows()[event.index];
                    std::string         text     = blessing.text;
                    const std::string   mark     = "{heritage}";
                    if(const auto at = text.find(mark); at != std::string::npos)
                        text.replace(at, mark.size(), NodeName(event.node));
                    m_sequencer.Schedule(delay, [this, event] { m_lookNode = static_cast<i32>(event.node); });
                    delay += 0.6f;
                    se(Se::Blessing);
                    const auto [colorA, colorB] = BlessingColors(blessing.id);
                    for(int wave = 0; wave < 4; ++wave) {
                        m_sequencer.Schedule(delay + 0.45f * static_cast<float>(wave), [this, event, wave, colorA, colorB] {
                            if(wave == 0)
                                m_landmarks[static_cast<u32>(m_data.board.Node(event.node).heritage)].bloom = 1.0f;
                            Sparkle(m_buildingSpots[event.node], 70, colorA, colorB);
                        });
                    }
                    say("季節の恵み　" + text, 2.6f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                }
                case EventType::PlaceEvent: {
                    // 出来事の起きた遺産へ寄る。選択肢があれば、選ぶまで見たまま
                    const PlaceEventData& place = m_data.placeEvents.Rows()[event.index];
                    m_sequencer.Schedule(delay, [this, event] { m_lookNode = static_cast<i32>(event.node); });
                    delay += 0.6f;
                    se(Se::Event);
                    m_sequencer.Schedule(delay, [this, event] { Sparkle(m_buildingSpots[event.node], 30, hlslpp::float4(2.2f, 1.8f, 1.2f, 1.0f), hlslpp::float4(2.4f, 2.2f, 1.8f, 1.0f)); });
                    say("この地の出来事　" + PlaceEventText(event.index, event.node), place.choices.empty() ? 2.4f : 1.2f);
                    if(place.choices.empty())
                        m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                }
                case EventType::PlaceChosen: {
                    se(Se::Select);
                    say(m_data.placeEvents.Rows()[event.index].choices[static_cast<std::size_t>(event.amount)].text, 2.2f);
                    m_sequencer.Schedule(delay, [this] { m_lookNode = -1; });
                    break;
                }
                case EventType::PlaceEffected: {
                    const auto        kind   = static_cast<PlaceEffect>(event.index);
                    const std::string amount = std::to_string(event.amount);
                    if(kind == PlaceEffect::Discount) {
                        se(Se::Gain);
                        say("この番の修復が " + amount + "% 引きになった", 1.0f);
                    } else if(kind == PlaceEffect::Slow) {
                        se(Se::Loss);
                        say(name + " の次のサイコロは、半分までになる", 1.0f);
                    } else if(kind == PlaceEffect::Dice) {
                        se(Se::Gain);
                        say(name + " の次のサイコロに +" + amount, 1.0f);
                    } else if(kind == PlaceEffect::Yield) {
                        say(std::string("この遺産の持ち主は、投資額の ") + (event.amount >= 0 ? "" : "マイナス ") + std::to_string(std::abs(event.amount)) + "% を受け取る", 1.0f);
                    }
                    break;
                }
                case EventType::WorldEvent: {
                    se(Se::Event);
                    std::string       text = m_data.events.Rows()[event.index].text;
                    const std::string mark = "{region}";
                    if(const auto at = text.find(mark); at != std::string::npos && event.amount >= 0)
                        text.replace(at, mark.size(), RegionName(m_data.regions[static_cast<std::size_t>(event.amount)]));
                    say(text, 2.0f);
                    // 後に起きたことの残らない効果は、ここで言い添える
                    const WorldEventData& world = m_data.events.Rows()[event.index];
                    if(world.effect == WorldEffect::DiscountAll)
                        say("この月は、みんなの修復が " + std::to_string(world.amount) + "% 引き", 1.2f);
                    else if(world.effect == WorldEffect::ShadowRest)
                        say("この月は、影がいたずらをしない", 1.2f);
                    else if(world.effect == WorldEffect::DiceAll)
                        say("みんなの次のサイコロに +" + std::to_string(world.amount), 1.2f);
                    break;
                }
                case EventType::QuizAnswered: {
                    const Quiz& quiz = m_match->State().quiz;
                    if(event.amount > 0) {
                        se(Se::Gain);
                        m_sequencer.Schedule(delay, [this, event] { Sparkle(m_buildingSpots[event.node], 30, hlslpp::float4(1.6f, 2.0f, 2.4f, 1.0f), hlslpp::float4(2.2f, 2.2f, 2.4f, 1.0f)); });
                        say("正解！　" + quiz.choices[quiz.answer], 1.2f);
                    } else {
                        se(Se::Select);
                        say("答えは「" + quiz.choices[quiz.answer] + "」", 1.8f);
                    }
                    // 登録基準は、短い名前だけでは分からないので意味を添える（何が評価されたかは、続くメニューに出る）
                    if(!quiz.criterion.empty())
                        say(m_data.criteria.Find(quiz.criterion)->text, 2.6f);
                    break;
                }
                case EventType::HeritageVisited: {
                    const HeritageKind kind = m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].kind;
                    if(kind == HeritageKind::Waiting)
                        say("ここは、いま静けさを待っている。灯をひとつ、置いていく。", 2.4f);
                    else if(kind == HeritageKind::Normal && m_options.autosave && !players[event.player].isCpu && m_journal.Find(m_data.heritages.Rows()[m_data.board.Node(event.node).heritage].number).visits == 1) {
                        se(Se::Card);
                        say("記録帳に、新しい切手が増えた", 1.0f);
                        // 初めて訪れた遺産は、何が評価されたかを知らせる（クイズに答えたときに見せるなら、ここでは出さない）
                        if(const HeritageData& heritage = m_data.heritages.Rows()[m_data.board.Node(event.node).heritage]; !heritage.note.empty() && !m_match->State().quizzes)
                            say(heritage.note, 2.6f);
                    }
                    if(m_data.IsLarge() || kind != HeritageKind::Normal)
                        m_sequencer.Schedule(delay, [this, event] {
                            m_visited[event.node] = true;
                            PaintColor();
                        });
                    if(kind == HeritageKind::Waiting)
                        PlayCard(static_cast<u32>(m_data.board.Node(event.node).heritage), delay);
                    break;
                }
                case EventType::MonthStarted:
                    break;
                case EventType::YearSettled:
                    // プレイヤーの分だけ続くので、最初の1つでまとめて見せる
                    if(event.player == 0)
                        PlaySettlement(events, delay);
                    break;
                case EventType::MatchEnded:
                    PlayResult(delay);
                    break;
            }
        }
        // 最後の演出を見せ終えるまで、次の操作を待たせる
        m_sequencer.Schedule(delay, [] {});
    }

    //----------------------------------------------------------------------------
    //! その遺産のカードを今もらったなら、もらう演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::PlayCard(u32 heritage, float& delay) {
        if(std::find(m_newCards.begin(), m_newCards.end(), heritage) == m_newCards.end())
            return;
        m_sequencer.Schedule(delay, [this, heritage] {
            m_panel.Clear(m_scene);
            m_cardView.Open(m_scene, m_sound, m_data.heritages.Rows()[heritage]);
        });
        delay += 0.4f;
    }

    //----------------------------------------------------------------------------
    //! 決算の演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::PlaySettlement(const std::vector<GameEvent>& events, float& delay) {
        // 収益が入る前の額から、入った後の額へ棒を伸ばす
        struct Line {
            u32 player;
            i64 income, after;
        };
        std::vector<Line> lines;
        std::vector<u32>  order;
        i64               top = 1;
        for(const GameEvent& event : events) {
            if(event.type != EventType::YearSettled)
                continue;
            lines.push_back({event.player, event.amount, m_match->TotalAssets(event.player)});
            order.push_back(event.player);
            top = std::max(top, lines.back().after);
        }
        const auto ratio = [top](i64 amount) { return static_cast<float>(amount) / static_cast<float>(top); };
        // 年が変わった後に演出するので、決算した年は1つ前（最後の年は変わらない）
        const MatchState& state = m_match->State();
        const i32         year  = state.phase == Phase::MatchEnd || state.phase == Phase::AwaitFarewell ? state.year : state.year - 1;
        m_sequencer.Schedule(delay, [this, lines, order, ratio, year] {
            m_panel.Clear(m_scene);
            std::vector<LedgerView::Entry> entries;
            for(const u32 player : order) entries.push_back({m_match->State().players[player].name, PlayerColor(player), "済"});
            m_ledger.Open(m_scene, std::to_string(year) + "年目の決算", "一年の実り", m_worldRatio, entries);
            for(std::size_t i = 0; i < lines.size(); ++i)
                m_ledger.SetRow(m_scene, i, "総資産 " + Money(lines[i].after - lines[i].income), ratio(lines[i].after - lines[i].income), false);
            m_hud.Say("一年の実りを数える");
            m_sound.Play(m_scene, Se::Result);
        });
        delay += 1.6f;
        // 人の行の判子は、その人が見終えて決める操作をしたときに押す
        for(std::size_t i = 0; i < lines.size(); ++i) {
            const bool human = !m_match->State().players[lines[i].player].isCpu;
            m_sequencer.Schedule(delay, [this, line = lines[i], i, ratio, human] {
                m_ledger.SetRow(m_scene, i, "総資産 " + Money(line.after) + "　（収益 +" + Money(line.income) + "）", ratio(line.after), true, !human);
                if(line.income > 0)
                    m_sound.Play(m_scene, Se::Gain);
            });
            delay += 0.8f;
        }
        delay += 0.6f;
        // 人がいれば、全員が決める操作をするまで、ここで演出を止める
        m_sequencer.Schedule(delay, [this, order] {
            m_ledgerWait.clear();
            for(std::size_t row = 0; row < order.size(); ++row) {
                if(!m_match->State().players[order[row]].isCpu)
                    m_ledgerWait.push_back({order[row], row});
            }
            if(!m_ledgerWait.empty())
                m_hud.SetGuide(m_scene, "見終えたら、それぞれ " + Controls::Get().Name(Act::Decide) + " を押す");
        });
        delay += 1.2f;
        m_sequencer.Schedule(delay, [this] { m_ledger.Close(m_scene); });
    }

    //----------------------------------------------------------------------------
    //! 決算の帳面で、人がそれぞれ見終えたかを受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleLedgerWait() {
        const auto& input    = *GetEngineContext(m_scene).inputSystem;
        auto&       controls = Controls::Get();
        const bool  alone    = Humans() <= 1;
        for(std::size_t i = 0; i < m_ledgerWait.size();) {
            // 2人以上なら、その人の機器の決める操作だけを見る
            controls.SetOwner(static_cast<int>(m_ledgerWait[i].player), alone);
            if(controls.IsTapped(input)) {
                m_ledger.Stamp(m_ledgerWait[i].row);
                m_sound.Play(m_scene, Se::Select);
                m_ledgerWait.erase(m_ledgerWait.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        UpdateOwner();
        if(m_ledgerWait.empty())
            m_hud.SetGuide(m_scene, "");
    }

    //----------------------------------------------------------------------------
    //! 結果発表の演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::PlayResult(float& delay) {
        std::vector<u32> order;
        for(u32 i = 0; i < m_match->State().players.size(); ++i) {
            order.push_back(i);
            Tsukino::Core::Log::Info("Result: player " + std::to_string(i + 1) + " total " + std::to_string(m_match->TotalAssets(i)));
        }
        std::stable_sort(order.begin(), order.end(), [this](u32 a, u32 b) { return m_match->TotalAssets(a) > m_match->TotalAssets(b); });
        const i64 top = std::max<i64>(1, m_match->TotalAssets(order.front()));
        m_sequencer.Schedule(delay, [this, order] {
            std::vector<LedgerView::Entry> entries;
            for(std::size_t i = 0; i < order.size(); ++i) entries.push_back({m_match->State().players[order[i]].name, PlayerColor(order[i]), std::to_string(i + 1) + "位"});
            m_ledger.Open(m_scene, "旅の終わり", std::to_string(m_match->State().year) + "年の旅の記録", m_worldRatio, entries);
            m_hud.Say("復興の旅は終わった");
            m_sound.Play(m_scene, Se::Event);
        });
        delay += 1.6f;
        // 下の順位から明かす
        for(std::size_t i = order.size(); i-- > 0;) {
            const i64 assets = m_match->TotalAssets(order[i]);
            m_sequencer.Schedule(delay, [this, i, assets, top] {
                m_ledger.SetRow(m_scene, i, "総資産 " + Money(assets), static_cast<float>(assets) / static_cast<float>(top), true);
                m_sound.Play(m_scene, i == 0 ? Se::Torch : Se::Gain);
            });
            delay += 1.0f;
        }
        m_sequencer.Schedule(delay, [this, name = m_match->State().players[order.front()].name] { m_hud.Say("世界をもっとも照らしたのは " + name); });
        delay += 0.5f;
    }

}    // namespace LostHeritage
