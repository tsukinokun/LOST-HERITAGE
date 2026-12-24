//----------------------------------------------------------------------------
//! @file   BoardScene.cpp
//! @brief  盤面のシーンの実装（初期化・更新・入力・移動）
//----------------------------------------------------------------------------
#include "App/BoardSceneParts.hpp"

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace BoardSceneParts;


    //----------------------------------------------------------------------------
    //! シーンを作ります。
    //----------------------------------------------------------------------------
    void BoardScene::OnInitialize(EngineAPI&) {
        AddDefaultSystems(m_scene);
        AddDefaultUISystems(m_scene);
        m_scene.AddSystem(std::make_shared<BurstParticleSystem>(), 0);
        m_scene.AddSystem(std::make_shared<SkyAtmosphereSystem>(), 5);
        m_scene.AddSystem(std::make_shared<BloomSystem>(), 5);
        AddUICamera(m_scene, hlslpp::float2(1280, 720));
        m_camera = AddCamera(m_scene, hlslpp::float3(0, 30, -30), hlslpp::float3(0, 0, 0));
        m_turn.Reveal(m_scene);
        GetEngineContext(m_scene).renderer->SetClearColor(0.10f, 0.095f, 0.085f, 1.0f);

        const Entity light = AddDirectionalLight(m_scene, hlslpp::float3(0.5f, -1.0f, 0.4f), 6.0f);
        auto&        sun   = m_scene.GetRegistry().GetComponent<DirectionalLightComponent>(light);
        sun.color             = hlslpp::float3(1.0f, 0.93f, 0.82f);
        sun.shadow.distance   = 320.0f;
        sun.shadow.splitStart = 25.0f;
        m_scene.GetRegistry().AddComponent<SkyAtmosphereComponent>(light);

        // 忘れられた世界は、色の抜けたセピアにする。修復した所だけ元の色が戻る
        auto& grade      = m_scene.GetRegistry().AddComponent<SurfaceGradeComponent>(light);
        grade.saturation = 0.06f;
        grade.tint       = hlslpp::float3(0.80f, 0.72f, 0.60f);

        auto& bloom     = m_scene.GetRegistry().AddComponent<BloomComponent>(m_camera);
        bloom.threshold = 2.2f;
        bloom.intensity = 0.35f;

        if(m_options.tutorial) {
            // はじめての旅は、ひとつの世界の盤で1人。記録は残さない
            m_options.map      = Tutorial::kMap;
            m_options.humans   = 1;
            m_options.autosave = false;
            m_options.resume   = false;
        }
        if(m_options.resume) {
            if(const auto summary = ReadSaveSummary(SaveFile::ReadMatch(m_options.slot)))
                m_options.map = summary->map;
        }
        if(!m_data.Load("Assets", m_options.map)) {
            CreateUIText(m_scene, "データを読み込めませんでした（Esc・START：タイトルへ）\n" + m_data.error, hlslpp::float2(40, 40), kPaper);
            return;
        }

        std::vector<PlayerSetup> players;
        const auto               names = SaveFile::ReadNames(4);    // 人の名前（タイトルの「名前」で書いた物）
        for(int i = 0; i < 4; ++i) {
            const bool cpu = i >= m_options.humans;
            const CpuStyle style = static_cast<CpuStyle>(i);    // 4人とも違う性格にする
            players.push_back({cpu ? std::string("CPU ") + StyleName(style) : names[static_cast<std::size_t>(i)], cpu, style});
        }
        if(m_options.resume) {
            std::string error;
            if(auto state = ReadSave(m_data, SaveFile::ReadMatch(m_options.slot), error))
                m_match = std::make_unique<Match>(m_data, std::move(*state));
            else {
                Tsukino::Core::Log::Warn("The saved match cannot be loaded: " + error + " (starting a new match)");
                SaveFile::KeepBrokenMatch(m_options.slot);
            }
        }
        if(m_options.tutorial)
            m_match = std::make_unique<Match>(m_data, Tutorial::Start(m_data, names[0], std::string("CPU ") + StyleName(CpuStyle::Balanced)));
        if(!m_match) {
            Tsukino::Core::Log::Info("Match seed: " + std::to_string(m_options.seed));
            m_match = std::make_unique<Match>(m_data, players, m_options.years, m_options.seed);
        }
        m_match->EnableQuizzes(m_options.tutorial || SaveFile::ReadQuizzes());
        m_lessonMonth = m_match->State().month;
        m_cpuSpeed = SaveFile::ReadCpuSpeed();
        m_autoStop = SaveFile::ReadAutoStop();
        m_hints.Load();
        Controls::Get().AssignDevices(*GetEngineContext(m_scene).inputSystem);
        UpdateOwner();
        m_shownTorch  = m_match->State().torchNode;
        m_shownPlayer = m_match->State().currentPlayer;
        m_shownShadow      = m_match->State().shadowPlayer;
        m_shownShadowLevel = m_match->ShadowLevel();
        m_journal = SaveFile::ReadJournal();
        m_visited.assign(m_data.heritages.Rows().size(), false);
        // 全世界の盤と、記憶の地・待つ地では、前の旅で訪れた所にも色が残っている
        for(std::size_t i = 0; i < m_visited.size(); ++i) {
            const HeritageData& heritage = m_data.heritages.Rows()[i];
            if(m_data.IsLarge() || heritage.kind != HeritageKind::Normal)
                m_visited[i] = m_journal.Find(heritage.number).visits > 0;
        }
        m_sound.Load(m_scene);

        // 盤面を作る途中で修復度を書くので、手帳を先に広げる
        CreateHud();
        CreateBoard();
        RefreshView();
        m_hud.Say(m_match->Current().name + " の番です");
        Play(m_match->OpeningEvents());
        m_viewDirty = true;
        Autosave();
    }

    //----------------------------------------------------------------------------
    //! 画面の UI を置きます。
    //----------------------------------------------------------------------------
    void BoardScene::CreateHud() {
        m_hud.Create(m_scene, static_cast<u32>(m_match->State().players.size()));

        for(const HeritageData& heritage : m_data.heritages.Rows()) {
            // UTF-8 の続きのバイトを除いた数が文字数
            const auto letters = std::count_if(heritage.name.begin(), heritage.name.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; });
            m_labelWidths.push_back(static_cast<float>(letters) * 8.2f);
        }
        constexpr std::size_t kLabels = 72;
        for(std::size_t i = 0; i < std::min(kLabels, m_labelWidths.size()); ++i) {
            const Entity label = Paper::Write(m_scene, "", hlslpp::float2(-1000, -1000), kPaper, 0.5f, -1, entt::null, true, Paper::Align::Center);
            m_scene.GetRegistry().GetComponent<FontComponent>(label).outlineWidth = 1.0f;
            m_labels.push_back(label);
        }
        m_torchMark = Paper::Write(m_scene, "", hlslpp::float2(-1000, -1000), kGold, 0.62f, -1, entt::null, true, Paper::Align::Center);
        m_scene.GetRegistry().GetComponent<FontComponent>(m_torchMark).outlineWidth = 1.5f;
    }

    //----------------------------------------------------------------------------
    //! 毎フレームの更新をします。
    //----------------------------------------------------------------------------
    void BoardScene::OnUpdate(EngineAPI& api, float deltaTime) {
        m_time += deltaTime;
        const auto& input    = *GetEngineContext(m_scene).inputSystem;
        const auto& controls = Controls::Get();
        if(!m_match && Controls::IsPausePressed(input))
            m_toTitle = true;
        if(m_match)
            UpdateOwner();
        if(m_match && !m_turn.IsCovering()) {
            // 一休みから戻る操作が、そのまま次の操作にならないようにする
            const bool resting = m_paused, reading = m_journalView.IsOpen() || m_help.IsOpen() || m_controlsView.IsOpen();
            const bool ended = m_match->State().phase == Phase::MatchEnd;
            m_sound.SetQuiet(m_memoryView.IsOpen());
            m_sound.Update(m_scene, m_worldRatio, deltaTime);
            if(m_journalView.IsOpen()) {
                m_journalView.Update(m_scene, deltaTime);
                if(!m_journalView.IsOpen())
                    ShowPausePanel();
            } else if(m_controlsView.IsOpen()) {
                m_controlsView.Update(m_scene, deltaTime);
                if(!m_controlsView.IsOpen()) {
                    // 抜けたので開いたのなら、そのまま旅に戻る（まだ抜けていれば、また開く）
                    if(m_unplugged) {
                        m_unplugged = m_paused = false;
                        m_viewDirty = true;
                    } else {
                        ShowSettingsPanel();
                    }
                }
            } else if(!m_paused && !ended && IsUnplugged()) {
                m_paused = m_unplugged = true;
                m_panel.Clear(m_scene);
                m_controlsView.Open(m_scene, m_sound, Humans(), false);
            } else if(m_help.IsOpen()) {
                m_help.Update(m_scene, deltaTime);
                if(m_closeHelp || Controls::IsPausePressed(input) || controls.IsPressed(input, Act::Decide) || controls.IsPressed(input, Act::Back)) {
                    m_help.Close(m_scene);
                    m_sound.Play(m_scene, Se::Select);
                    ShowPausePanel();
                }
            } else if(Controls::IsPausePressed(input) && !ended && !m_memoryView.IsOpen() && !m_cardView.IsOpen()) {
                m_paused    = !m_paused;
                m_viewDirty = true;
                m_panel.Clear(m_scene);
                if(m_paused)
                    ShowPausePanel();
            }
            if(m_paused) {
                if(resting && !reading && !m_journalView.IsOpen() && !m_help.IsOpen() && !m_controlsView.IsOpen())
                    m_panel.Update(m_scene);
            } else if(m_cardView.IsOpen()) {
                m_cardView.Update(m_scene, deltaTime);
            } else {
                // 一気に進んでいる途中でも、戻る操作を受け取る
                if(!m_walk.empty() && controls.IsPressed(input, Act::Back))
                    m_turnBack = true;
                // CPU の番に早送りの操作をすると、CPU の番の速さが1段変わる
                if(controls.IsPressed(input, Act::Speed) && !ended && m_match->State().players[m_shownPlayer].isCpu) {
                    ChangeCpuSpeed();
                    m_hud.SetGuide(m_scene, CpuGuide());
                    m_sound.Play(m_scene, Se::Select);
                }
                if(!m_ledgerWait.empty())
                    HandleLedgerWait();
                else
                    m_sequencer.Update(deltaTime * PlaySpeed(m_shownPlayer));
                UpdateTutorial(deltaTime);
                if(ended && !m_sequencer.IsBusy() && controls.IsTapped(input))
                    m_toTitle = true;
            }
            // 演出が終わってから、次の操作を受け付ける
            if(!m_paused && !resting && !m_sequencer.IsBusy() && !m_cardView.IsOpen()) {
                if(m_viewDirty)
                    RefreshView();
                if(m_match->State().phase == Phase::AwaitRoulette) {
                    HandleRoulette(deltaTime * PlaySpeed(m_match->State().currentPlayer));
                } else if(m_match->State().phase == Phase::AwaitListen && IsHumanDeciding()) {
                    HandleMemory(deltaTime);
                } else if(m_match->State().phase != Phase::MatchEnd) {
                    if(IsHumanDeciding()) {
                        if(!HandleTutorial())
                            HandleInput();
                    } else
                        Submit(m_cpu.Decide(*m_match));
                }
            }
        }
        if(m_match)
            Animate(deltaTime);
        if(m_toTitle)
            m_turn.Cover();
        if(m_turn.Update(m_scene, deltaTime)) {
            m_toTitle = false;
            api.ChangeScene(std::make_unique<TitleScene>());
        }
        m_scene.Update(deltaTime);
    }

    //----------------------------------------------------------------------------
    //! 人の数を返します。
    //----------------------------------------------------------------------------
    int BoardScene::Humans() const {
        const auto& players = m_match->State().players;
        return static_cast<int>(std::count_if(players.begin(), players.end(), [](const PlayerState& player) { return !player.isCpu; }));
    }

    //----------------------------------------------------------------------------
    //! 番の人のコントローラーが抜けているかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsUnplugged() {
        // 記憶の地とカードの画面は、だれの機器でも閉じられるので、終わるまで待つ
        const MatchState& state = m_match->State();
        return Humans() > 1 && !m_match->Current().isCpu && state.phase != Phase::AwaitFarewell && !m_memoryView.IsOpen() && !m_cardView.IsOpen()
               && !Controls::IsConnected(*GetEngineContext(m_scene).inputSystem, Controls::Get().Player(static_cast<int>(state.currentPlayer)).device);
    }

    //----------------------------------------------------------------------------
    //! 今操作してよい人を決めます。
    //----------------------------------------------------------------------------
    void BoardScene::UpdateOwner() {
        const MatchState& state    = m_match->State();
        const auto&       input    = *GetEngineContext(m_scene).inputSystem;
        auto&             controls = Controls::Get();
        // 演出の間は、演出の上で手番の人が早送りできる
        const u32  player = m_sequencer.IsBusy() || m_cardView.IsOpen() ? m_shownPlayer : state.currentPlayer;
        const bool shared = m_paused || state.phase == Phase::MatchEnd || state.phase == Phase::AwaitFarewell || state.players[player].isCpu
                            || !Controls::IsConnected(input, controls.Player(static_cast<int>(player)).device);
        if(m_controlsView.IsOpen())
            controls.SetOwner(Controls::kDefault, true);
        else if(Humans() <= 1)
            controls.SetOwner(Humans() == 1 ? 0 : Controls::kDefault, true);    // 1人なら、どの機器でもその人の割り当てで動く
        else if(shared)
            controls.SetOwner(Controls::kDefault, true);
        else
            controls.SetOwner(static_cast<int>(player), false);
        if(controls.Refresh(input))
            m_viewDirty = true;    // 案内に書いたボタンの名前を変える
    }

    //----------------------------------------------------------------------------
    //! 演出の速さを返します。
    //----------------------------------------------------------------------------
    float BoardScene::PlaySpeed(u32 player) {
        const bool held = Controls::Get().IsDown(*GetEngineContext(m_scene).inputSystem, Act::Speed);
        const bool cpu  = m_match->State().players[player].isCpu;
        if(cpu)
            return kCpuSpeeds[m_cpuSpeed];
        return held ? kFastForward : 1.0f;
    }

    //----------------------------------------------------------------------------
    //! CPU の番の速さを1段変えて、記録します。いちばん速い次は、ふつうに戻ります。
    //----------------------------------------------------------------------------
    void BoardScene::ChangeCpuSpeed() {
        m_cpuSpeed = (m_cpuSpeed + 1) % static_cast<int>(std::size(kCpuSpeeds));
        SaveFile::WriteCpuSpeed(m_cpuSpeed);
    }

    //----------------------------------------------------------------------------
    //! 今の場面に合う、はじめての案内の id を返します。
    //----------------------------------------------------------------------------
    std::vector<std::string> BoardScene::HintIds() const {
        const MatchState& state = m_match->State();
        if(state.phase == Phase::MatchEnd || state.phase == Phase::AwaitFarewell || m_match->Current().isCpu)
            return {};
        switch(state.phase) {
            case Phase::AwaitAction: {
                std::vector<std::string> ids;
                if(state.shadowPlayer == static_cast<i32>(state.currentPlayer))
                    ids.push_back("shadow");
                if(state.year >= 2 && state.month == 1)
                    ids.push_back("settled");
                if(!m_match->Current().cards.empty())
                    ids.push_back("cards");
                ids.insert(ids.end(), {"dice", "torch"});
                return ids;
            }
            case Phase::AwaitMove: return {"move"};
            case Phase::AwaitQuiz: return {"quiz"};
            case Phase::AwaitPlaceChoice: return {"place"};
            case Phase::AwaitInvest: return m_visitPage == VisitPage::Invest ? std::vector<std::string>{"invest"} : std::vector<std::string>{};
            case Phase::AwaitSell: return {"sell"};
            default: return {};
        }
    }

    //----------------------------------------------------------------------------
    //! CPU の番の案内を返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::CpuGuide() const {
        return std::string("CPU が考えています（速さ：") + kCpuSpeedNames[m_cpuSpeed] + "）　" + Controls::Get().Name(Act::Speed) + "：速さを変える　" + Controls::Get().PauseName() + "：一休み";
    }

    //----------------------------------------------------------------------------
    //! 操作を試合に渡し、起きたことの演出を予約します。
    //----------------------------------------------------------------------------
    void BoardScene::Submit(const Command& command) {
        const bool          cpu    = m_match->Current().isCpu;    // CPU の動きの演出の間は、CPU の番の案内（今の速さ）を出したままにする
        const CommandResult result = m_match->Submit(command);
        if(!result.accepted) {
            Tsukino::Core::Log::Info("Command rejected: " + result.reason);
            return;
        }
        KeepJournal(result.events);
        Play(result.events);
        m_hud.SetTag(m_scene, "", "");
        m_hud.SetGuide(m_scene, cpu && m_match->State().phase != Phase::MatchEnd ? CpuGuide() : "");
        m_viewDirty = true;
        Autosave();
    }

    //----------------------------------------------------------------------------
    //! 手番の初めなら記録し、試合が終わっていれば記録を消します。
    //----------------------------------------------------------------------------
    void BoardScene::Autosave() {
        if(!m_options.autosave)
            return;
        const MatchState& state = m_match->State();
        if(state.phase == Phase::MatchEnd)
            SaveFile::DeleteMatch(m_options.slot);
        else if(state.phase == Phase::AwaitAction && !state.cardUsed)
            SaveFile::WriteMatch(m_options.slot, WriteSave(m_data, state));
    }

    //----------------------------------------------------------------------------
    //! 今の操作を、人が決めるかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsHumanDeciding() const {
        // 旅を終えるかどうかは、人が1人でもいれば人が決める
        const auto& players = m_match->State().players;
        if(m_match->State().phase == Phase::AwaitFarewell)
            return std::any_of(players.begin(), players.end(), [](const PlayerState& player) { return !player.isCpu; });
        return !m_match->Current().isCpu;
    }

    //----------------------------------------------------------------------------
    //! 記憶の地の画面を進めます。
    //----------------------------------------------------------------------------
    void BoardScene::HandleMemory(float deltaTime) {
        if(!m_memoryView.IsOpen()) {
            const HeritageData& heritage = m_data.heritages.Rows()[static_cast<u32>(m_match->CurrentHeritage())];
            m_memoryView.Open(m_scene, heritage, *m_data.MemoryOf(heritage));
        }
        if(const auto heard = m_memoryView.Update(m_scene, deltaTime))
            Submit(Listen{*heard});
    }

    //----------------------------------------------------------------------------
    //! 人の操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleInput() {
        if(m_panel.Update(m_scene)) {
            m_sound.Play(m_scene, Se::Select);
            return;
        }
        if(m_rolling) {
            HandleDice();
            return;
        }
        const auto& input  = *GetEngineContext(m_scene).inputSystem;
        const bool  tag    = Controls::Get().UsesKeyboard() && m_hud.IsTagClicked(m_scene);
        const bool  decide = tag || Controls::Get().IsPressed(input, Act::Decide);

        // 進む先を選ぶ間は、速さの操作で、カーソルで選ぶか旗で選ぶかを切り替える（人ごとに覚える）
        if(IsChoosingWay() && m_walk.empty() && m_undo == 0 && Controls::Get().IsPressed(input, Act::Speed)) {
            bool& flags = m_flagMode[m_match->State().currentPlayer % m_flagMode.size()];
            flags       = !flags;
            m_aim = m_frameNode = -1;
            m_hud.Say(flags ? "旗を順に選んで進む" : "カーソルで地図を見渡して選ぶ");
            m_sound.Play(m_scene, Se::Select);
            m_viewDirty = true;
        }

        switch(m_match->State().phase) {
            case Phase::AwaitAction:
                if(decide && (tag || !m_panel.IsOpen()))
                    StartDice();
                break;
            case Phase::AwaitMove:
                HandleMove(decide);
                break;
            default:
                break;
        }
    }

    //----------------------------------------------------------------------------
    //! 進む操作と戻る操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleMove(bool confirm) {
        const auto&       input = *GetEngineContext(m_scene).inputSystem;
        const auto&       controls = Controls::Get();
        const MatchState& state = m_match->State();
        if((controls.IsPressed(input, Act::Back) || m_turnBack) && state.path.size() > 1) {
            // 一気に進んだ分は、まとめて戻る
            m_undo = m_jump > 0 && m_jump < state.path.size() ? m_jump : state.path.size() - 1;
            m_jump = 0;
            m_frameNode = -1;
            m_walk.clear();
        }
        m_turnBack = false;
        if(m_undo > 0) {
            if(state.path.size() > m_undo)
                Submit(StepBack{});
            if(state.path.size() <= m_undo)
                m_undo = 0;
            return;
        }
        if(!m_walk.empty()) {
            const u32 next = m_walk.back();
            m_walk.pop_back();
            Submit(StepTo{next});
            if(state.path.back() != next)
                m_walk.clear();
            return;
        }
        // 自動で止まる設定なら、最後の1歩の演出が終わったところで止まる（演出の間に戻る操作をすれば戻れる）
        if((confirm || m_autoStop) && state.StepsLeft() == 0) {
            // はじめての旅では、付箋の行き先に着くまで止まらない（そこへ行けないときは、どこでも止まれる）
            if(const i32 goal = TutorialGoal(); goal >= 0 && static_cast<i32>(m_match->Current().node) != goal) {
                const auto ways = m_data.board.PathsExactly(state.path.front(), static_cast<u32>(state.dice));
                if(std::any_of(ways.begin(), ways.end(), [goal](const std::vector<u32>& way) { return static_cast<i32>(way.back()) == goal; })) {
                    if(confirm)
                        m_hud.Say(NodeName(static_cast<u32>(goal)) + " へ進もう（" + controls.Name(Act::Back) + "：戻る）");
                    return;
                }
            }
            m_jump = 0;
            Submit(ConfirmMove{});
            return;
        }
        AimFlag();
        // カーソルで選ぶ人は、前・次の操作でカーソルを旗へ飛ばす。方向の操作はカーソルを動かす
        if(UsesCursor() && m_aim >= 0) {
            m_cursor    = m_nodePositions[static_cast<u32>(m_aim)];
            m_aim       = -1;
            m_frameNode = -1;
        }
        i32 node = UsesCursor() ? -1 : NeighborFromArrowKeys();
        if(node < 0 && controls.UsesKeyboard() && input.IsKeyPressed(KeyCode::LButton) && !m_hud.IsPointed(m_scene))
            node = PickTarget();
        if(node < 0 && confirm)
            node = UsesCursor() ? m_cursorPick : m_aim;
        if(node < 0)
            return;
        m_aim = m_frameNode = -1;
        const auto* way = WayTo(static_cast<u32>(node));
        if(way && !m_data.board.IsNeighbor(m_match->Current().node, static_cast<u32>(node))) {
            m_jump = state.path.size();
            m_walk.assign(way->rbegin(), way->rend() - 1);
        } else {
            m_jump = 0;
            Submit(StepTo{static_cast<u32>(node)});
        }
    }

    //----------------------------------------------------------------------------
    //! 前・次の操作で、行き先の旗を選びます。
    //----------------------------------------------------------------------------
    void BoardScene::AimFlag() {
        const auto& input = *GetEngineContext(m_scene).inputSystem;
        const int   step  = Controls::Get().IsPressed(input, Act::Next) ? 1 : Controls::Get().IsPressed(input, Act::Prev) ? -1 : 0;
        i32         moveX = 0, moveY = 0;
        input.GetMouseDelta(&moveX, &moveY);
        if(Controls::Get().UsesKeyboard() && !Controls::Get().ShowsPad() && (moveX != 0 || moveY != 0))
            m_aim = -1;    // マウスで選び始めた
        if(step == 0 || m_ways.empty())
            return;
        // 画面の左から右へ順に選ぶ
        std::vector<u32> flags;
        for(const auto& way : m_ways) flags.push_back(way.back());
        const float here = float(m_nodePositions[m_match->Current().node].x);
        const auto  side = [&](u32 node) { return m_world.WrappedDelta(here, float(m_nodePositions[node].x)); };
        std::sort(flags.begin(), flags.end(), [&](u32 a, u32 b) { return side(a) != side(b) ? side(a) < side(b) : a < b; });
        const int  count = static_cast<int>(flags.size());
        const auto found = std::find(flags.begin(), flags.end(), static_cast<u32>(m_aim));
        const int  at    = m_aim < 0 || found == flags.end() ? (step > 0 ? 0 : count - 1) : (static_cast<int>(found - flags.begin()) + step + count) % count;
        m_aim            = static_cast<i32>(flags[static_cast<std::size_t>(at)]);
        m_frameNode      = m_aim;    // コマと旗が入るように、カメラを動かす
        m_pull           = 0.0f;     // 手で引いていた分は忘れ、進んだらふだんの近さに戻す
        m_pulled         = false;
        m_sound.Play(m_scene, Se::Step);
    }

    //----------------------------------------------------------------------------
    //! 1クリックで行けるマスを返します。
    //----------------------------------------------------------------------------
    std::vector<u32> BoardScene::Targets() const {
        std::vector<u32> targets;
        const auto&      path = m_match->State().path;
        for(const auto& link : m_data.board.GetGraph().Links(m_match->Current().node)) {
            // 歩き終えたら、来た道へ戻るだけ
            if(m_match->State().StepsLeft() > 0 || (path.size() > 1 && link.to == path[path.size() - 2]))
                targets.push_back(link.to);
        }
        for(const auto& way : m_ways) targets.push_back(way.back());
        return targets;
    }

    //----------------------------------------------------------------------------
    //! 残りの歩数でちょうど止まれる、そのマスへの道を返します。
    //----------------------------------------------------------------------------
    const std::vector<u32>* BoardScene::WayTo(u32 node) const {
        const auto found = std::find_if(m_ways.begin(), m_ways.end(), [node](const auto& way) { return way.back() == node; });
        return found == m_ways.end() ? nullptr : &*found;
    }

    //----------------------------------------------------------------------------
    //! サイコロを手に取って振り始めます。
    //----------------------------------------------------------------------------
    void BoardScene::StartDice() {
        if(!TutorialAllows(TutorialLock::Dice)) {
            m_hud.Say("付箋に書いたことを、先にしよう");
            return;
        }
        m_rolling = true;
        m_rattle  = 0.0f;
        m_panel.Clear(m_scene);
        m_dice.Shake(m_match->State().fixedDice > 0 ? 1 : static_cast<std::size_t>(m_match->State().diceCount));
        m_hud.SetTag(m_scene, "", "");
        m_hud.SetGuide(m_scene, DiceGuide());
        m_hud.Say("手の中で、サイコロが鳴っている");
    }

    //----------------------------------------------------------------------------
    //! サイコロを振るのをやめて、番の初めの画面に戻します。
    //----------------------------------------------------------------------------
    void BoardScene::CancelDice() {
        // 出目は試合に渡すまで決まらず、振り直しても同じ並びから始まる
        m_rolling   = false;
        m_viewDirty = true;
        m_dice.Cancel();
        m_sound.Play(m_scene, Se::Select);
        m_hud.Say("サイコロを、いったん置いた");
    }

    //----------------------------------------------------------------------------
    //! サイコロを振っている間の、下の案内を返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::DiceGuide() const {
        const Controls&   controls = Controls::Get();
        const std::string back     = (controls.ShowsPad() ? "" : "右クリック／") + controls.Name(Act::Back) + "：やめる";
        if(m_dice.IsShaking())
            return "離すと放る　" + back;
        return TapName() + "：サイコロを止める" + (m_dice.HasStopped() ? "" : "　" + back);
    }

    //----------------------------------------------------------------------------
    //! 振っている・転がっているサイコロの操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleDice() {
        constexpr float kMinShake = 0.3f;    // 短く押しても、これだけは振る
        constexpr float kMaxRoll  = 5.0f;    // 押さなければ、この時間で止まる
        const auto&     input     = *GetEngineContext(m_scene).inputSystem;
        // 1個でも止めた後は、出目が見えているのでやめられない
        if(!m_dice.HasStopped() && Controls::Get().IsPressed(input, Act::Back)) {
            CancelDice();
            return;
        }
        if(m_dice.IsShaking()) {
            if(m_dice.Time() >= m_rattle) {
                m_rattle += 0.4f;
                m_sound.Play(m_scene, Se::Dice);
            }
            const bool held = Controls::Get().IsHeld(input);
            if(held || m_dice.Time() < kMinShake)
                return;
            m_sound.Play(m_scene, Se::Dice);
            if(m_match->State().fixedDice > 0) {
                m_dice.Show({m_match->State().fixedDice});
            } else {
                m_dice.Throw(m_match->DiceSpins());
                m_dice.Aim(TutorialFaces());    // はじめての旅では、学ぶ場面に合う目で止める
            }
            m_hud.SetTag(m_scene, "止める！", Controls::Get().Name(Act::Decide));
            m_hud.SetGuide(m_scene, DiceGuide());
            m_hud.Say("どこで止めようか");
            return;
        }
        const bool press = Controls::Get().IsTapped(input);
        if(m_dice.IsRolling() && m_match->State().fixedDice == 0 && (press || m_dice.Time() > kMaxRoll) && m_dice.Stop()) {
            m_sound.Play(m_scene, Se::Step);
            m_hud.SetGuide(m_scene, DiceGuide());
        }
        if(!m_dice.IsBusy())
            Submit(RollDice{m_dice.Stops()});
    }

    //----------------------------------------------------------------------------
    //! 回っているルーレットを進め、止める操作を受け取ります。
    //----------------------------------------------------------------------------
    void BoardScene::HandleRoulette(float deltaTime) {
        constexpr float kMaxSpin = 8.0f;    // 押さなければ、この時間で止まる
        const auto&     input    = *GetEngineContext(m_scene).inputSystem;
        const bool      cpu      = m_match->Current().isCpu;
        // 灯に着いたら、援助金のルーレットの前に、光の柱を伸ばして祝う
        if(!m_roulette.IsOpen() && m_match->State().roulette == RouletteKind::Torch) {
            constexpr float kArrival = 2.6f;
            const u32       torch    = m_match->State().torchNode;
            if(m_arrival < 0.0f) {
                m_arrival   = 0.0f;
                m_beamBoost = 1.0f;
                m_lookNode  = static_cast<i32>(torch);
                m_sound.Play(m_scene, Se::Torch);
                m_hud.Say(m_match->Current().name + " が灯にたどり着いた！");
                Sparkle(m_nodePositions[torch], 80);
            }
            const float before = m_arrival;
            m_arrival += deltaTime * (cpu ? PlaySpeed(m_match->State().currentPlayer) : 1.0f);
            // 花火のように、間を置いて粒を打ち上げる
            for(const float at : {0.55f, 1.1f, 1.6f}) {
                if(before < at && m_arrival >= at) {
                    Sparkle(m_nodePositions[torch] + hlslpp::float3(0.0f, 1.5f + at * 2.0f, 0.0f), 50, PlayerColor(m_match->State().currentPlayer), kGold);
                    m_sound.Play(m_scene, Se::Gain);
                }
            }
            if(m_arrival < kArrival)
                return;
            m_lookNode = -1;
        }
        if(!m_roulette.IsOpen()) {
            // カードのルーレットならカードの名前、ぶっ飛びなら飛ぶ先の遺産の名前を面に書く
            std::vector<std::string> names;
            for(const u32 face : m_match->State().rouletteFaces)
                names.push_back(m_match->State().roulette == RouletteKind::Card ? m_data.cards.Rows()[face].name : m_data.heritages.Rows()[face].name);
            m_roulette.Open(m_scene, m_match->State().roulette, m_match->RouletteSpin(), m_match->RouletteAmounts(), names);
            if(cpu) {
                const Command command = m_cpu.Decide(*m_match);
                if(const auto* stop = std::get_if<StopRoulette>(&command))
                    m_roulette.StopAt(stop->stop);
            } else {
                m_hud.SetTag(m_scene, "止める！", Controls::Get().Name(Act::Decide));
                m_hud.SetGuide(m_scene, TapName() + "：ルーレットを止める");
            }
            const RouletteKind kind = m_match->State().roulette;
            m_hud.Say(kind == RouletteKind::Loss ? "風が強くなってきた……" : kind == RouletteKind::Card ? "どのカードが出るだろう" : kind == RouletteKind::Leap ? "どこへ飛ばされるだろう" : "いくら届くだろう");
        }
        if(!cpu && m_roulette.IsSpinning()) {
            const bool press = Controls::Get().IsTapped(input);
            if((press || m_roulette.Time() > kMaxSpin) && m_roulette.Stop())
                m_hud.SetTag(m_scene, "", "");
        }
        const auto signals = m_roulette.Update(m_scene, deltaTime);
        if(signals.tick)
            m_sound.Play(m_scene, Se::Step);
        if(signals.settled && m_roulette.IsBest())
            m_sound.Play(m_scene, Se::Result);
        if(signals.finished) {
            m_arrival      = -1.0f;
            const i32 stop = m_roulette.StopCount();
            m_roulette.Close(m_scene);
            Submit(StopRoulette{stop});
        }
    }

    //----------------------------------------------------------------------------
    //! マウスの下にある、1クリックで行けるマスを探します。
    //----------------------------------------------------------------------------
    i32 BoardScene::PickTarget() {
        EngineContext& context = GetEngineContext(m_scene);
        i32            mouseX = 0, mouseY = 0;
        context.inputSystem->GetMousePosition(&mouseX, &mouseY);
        const hlslpp::float2 mouse(static_cast<float>(mouseX), static_cast<float>(mouseY));
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));

        // マスは小さいので、少し外れたクリックも近いマスとして受け取る。引いて見ても狙いやすさが変わらないように、画面の上で測る
        const auto& lens    = m_scene.GetRegistry().GetComponent<CameraComponent>(m_camera);
        float       nearest = kPickRadius * float(screen.y) / 720.0f;
        i32         picked  = -1;
        for(const u32 node : Targets()) {
            hlslpp::float2 pixel(0, 0);
            if(!CameraUtility::WorldToScreenPoint(lens, m_nodePositions[node], screen, pixel))
                continue;
            const float length = hlslpp::length(pixel - mouse);
            if(length < nearest) {
                nearest = length;
                picked  = static_cast<i32>(node);
            }
        }
        return picked;
    }

    //----------------------------------------------------------------------------
    //! 手番の人が、カーソルで進む先を選ぶかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::UsesCursor() const {
        return !m_flagMode[m_match->State().currentPlayer % m_flagMode.size()];
    }

    //----------------------------------------------------------------------------
    //! 進む先を選ぶカーソルを動かします。
    //----------------------------------------------------------------------------
    void BoardScene::MoveCursor(float deltaTime) {
        auto&      registry = m_scene.GetRegistry();
        const bool active   = IsChoosingWay() && UsesCursor() && m_match->State().StepsLeft() > 0 && !m_paused && !m_sequencer.IsBusy() && m_walk.empty() && m_undo == 0;
        auto&      model    = registry.GetComponent<ModelComponent>(m_cursorMark);
        if(!active) {
            m_cursorOn      = false;
            m_cursorPick    = -1;
            model.visible   = false;
            return;
        }
        const hlslpp::float3 here = m_nodePositions[m_match->Current().node];
        if(!m_cursorOn) {
            m_cursorOn = true;
            m_cursor   = here;
        }
        // 引いて見ているほど、速く大きく動かす
        const auto& input = *GetEngineContext(m_scene).inputSystem;
        const auto  held  = [&](Act act) { return Controls::Get().IsDown(input, act) ? 1.0f : 0.0f; };
        const float reach = 1.0f + m_zoom * 3.0f;
        const float speed = 5.0f * reach;
        const float x     = float(m_cursor.x) + (held(Act::Right) - held(Act::Left)) * speed * deltaTime;
        const float z     = float(m_cursor.z) + (held(Act::Up) - held(Act::Down)) * speed * deltaTime;
        // 端をまたいでも、コマから半周より遠くへは行かない
        m_cursor = hlslpp::float3(float(here.x) + m_world.WrappedDelta(float(here.x), x), 0.0f, z);

        // 近くにある、行ける旗かマスに合わせる
        float nearest = 1.2f * reach;
        m_cursorPick  = -1;
        for(const u32 node : Targets()) {
            const float dx     = m_world.WrappedDelta(x, float(m_nodePositions[node].x));
            const float dz     = float(m_nodePositions[node].z) - z;
            const float length = std::sqrt(dx * dx + dz * dz);
            if(length < nearest) {
                nearest      = length;
                m_cursorPick = static_cast<i32>(node);
            }
        }
        const hlslpp::float3 at    = m_cursorPick >= 0 ? m_nodePositions[static_cast<u32>(m_cursorPick)] : hlslpp::float3(x, m_world.Highest(x, z, 0.5f), z);
        const float          pulse = 1.0f + std::sin(m_time * 6.0f) * 0.08f;
        auto&                ring  = registry.GetComponent<TransformComponent>(m_cursorMark);
        ring.position              = at + hlslpp::float3(0.0f, kTileHeight + 0.08f, 0.0f);
        ring.scale                 = hlslpp::float3(1.0f, 0.4f, 1.0f) * ((1.0f + m_zoom * 1.5f) * pulse * (m_cursorPick >= 0 ? 1.3f : 0.8f));
        ring.dirty                 = true;
        model.visible              = true;
        SetColor(m_cursorMark, PlayerColor(m_match->State().currentPlayer), m_cursorPick >= 0 ? 1.4f : 0.6f);
    }

    //----------------------------------------------------------------------------
    //! 人が進む先を選ぶ段階かを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsChoosingWay() const {
        return m_match->State().phase == Phase::AwaitMove && !m_match->Current().isCpu;
    }

    //----------------------------------------------------------------------------
    //! 今クリックで選べるマスかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsReachable(u32 node) const {
        return IsChoosingWay() && m_match->State().StepsLeft() > 0 && m_data.board.IsNeighbor(m_match->Current().node, node);
    }

    //----------------------------------------------------------------------------
    //! 上下左右の操作の向きにある、隣のマスを探します。
    //----------------------------------------------------------------------------
    i32 BoardScene::NeighborFromArrowKeys() {
        const auto& input = *GetEngineContext(m_scene).inputSystem;
        const auto  way   = [&](Act act) { return Controls::Get().IsPressed(input, act) ? 1.0f : 0.0f; };
        const float x     = way(Act::Right) - way(Act::Left);
        const float z     = way(Act::Up) - way(Act::Down);
        if(x == 0.0f && z == 0.0f)
            return -1;

        const u32 current = m_match->Current().node;
        float     best    = 0.0f;
        i32       picked  = -1;
        for(const auto& link : m_data.board.GetGraph().Links(current)) {
            const float dx    = m_world.WrappedDelta(float(m_nodePositions[current].x), float(m_nodePositions[link.to].x));
            const float dz    = float(m_nodePositions[link.to].z) - float(m_nodePositions[current].z);
            const float score = (dx * x + dz * z) / std::sqrt(dx * dx + dz * dz + 0.0001f);
            if(score > best) {
                best   = score;
                picked = static_cast<i32>(link.to);
            }
        }
        return picked;
    }

    //----------------------------------------------------------------------------
    //! 表示を試合の状態に合わせます。
    //----------------------------------------------------------------------------
    void BoardScene::RefreshView() {
        m_viewDirty             = false;
        const MatchState& state = m_match->State();

        m_hud.SetCalendar(m_scene, state.year, state.month, state.totalYears);
        for(u32 i = 0; i < state.players.size(); ++i) {
            const PlayerState& player = state.players[i];
            m_hud.SetPlayer(m_scene,
                            i,
                            {player.name,
                             Money(player.cash),
                             "計 " + Money(m_match->TotalAssets(i)),
                             std::string(player.cards.empty() ? "" : "札" + std::to_string(player.cards.size()))
                                 + (state.shadowPlayer == static_cast<i32>(i) ? " 影" : "") + (player.shields > 0 ? " 守" : ""),
                             PlayerColor(i)});
        }
        for(u32 i = 0; i < m_nodes.size(); ++i) UpdateNodeColor(i);
        UpdateOwnerFlags();
        for(u32 i = 0; i < m_landmarks.size(); ++i) m_landmarks[i].target = static_cast<float>(m_match->RestorationPercent(i)) / 100.0f;
        // 進んでいる間は、残りの歩数を大きく見せる
        m_hud.SetStamp(m_scene, state.phase == Phase::AwaitMove && state.StepsLeft() > 0 ? std::to_string(state.StepsLeft()) : "");

        // 歩いている途中からは、来た道へ引き返さずに止まれるマスを探す
        m_ways.clear();
        if(m_aim >= 0 && state.StepsLeft() == 0)
            m_aim = -1;
        if(!IsChoosingWay()) {
            m_aim = -1;
            m_walk.clear();
            m_jump = m_undo = 0;
            m_turnBack = false;
        } else if(state.StepsLeft() > 0 && m_walk.empty() && m_undo == 0) {
            m_ways = m_data.board.PathsExactly(state.path.back(), static_cast<u32>(state.StepsLeft()), state.path.size() > 1 ? static_cast<i32>(state.path[state.path.size() - 2]) : -1);
            // はじめての旅では、付箋の行き先の旗だけを立てる
            const i32 goal = TutorialGoal();
            if(std::any_of(m_ways.begin(), m_ways.end(), [goal](const std::vector<u32>& way) { return static_cast<i32>(way.back()) == goal; }))
                std::erase_if(m_ways, [goal](const std::vector<u32>& way) { return static_cast<i32>(way.back()) != goal; });
        }

        if(m_aim >= 0 && !WayTo(static_cast<u32>(m_aim)))
            m_aim = -1;
        if(m_frameNode >= 0 && !WayTo(static_cast<u32>(m_frameNode)))
            m_frameNode = -1;

        RebuildPanel();
        const auto&       controls = Controls::Get();
        const bool        pad      = controls.ShowsPad();
        const std::string decide   = controls.Name(Act::Decide);
        const std::string pick     = pad ? controls.MoveName() + "で選び " + decide : "数字キー／クリック";    // 選ぶ画面での選び方
        std::string       guide;
        if(state.phase == Phase::AwaitFarewell) {
            guide = "世界のすべてに、色が戻った";
        } else if(state.phase != Phase::MatchEnd && m_match->Current().isCpu) {
            guide = CpuGuide();
        } else if(state.phase == Phase::MatchEnd) {
            guide = controls.Name(Act::Overview) + "：世界を見渡す　" + TapName() + "：タイトルへ";
        } else if(m_pendingCard >= 0) {
            guide = pick + "：選ぶ　" + controls.Name(pad ? Act::Back : Act::Decide) + "：やめる";
        } else if(state.phase == Phase::AwaitAction) {
            guide = (m_panel.IsOpen() ? (pad ? pick : std::string("数字キー")) + "：カードを使う　" : std::string()) + controls.Name(Act::Overview) + "：世界を見渡す　" + controls.PauseName() + "：一休み";
        } else if(state.phase == Phase::AwaitMove) {
            const std::string back = pad ? controls.Name(Act::Back) : "右クリック／" + controls.Name(Act::Back);
            if(state.StepsLeft() == 0)
                guide = m_autoStop ? "" : back + "：戻る";
            else if(UsesCursor())
                guide = "あと " + std::to_string(state.StepsLeft()) + " 歩　" + controls.MoveName() + "：カーソル　" + decide + "：そこへ進む　" + controls.Name(Act::Prev) + "・" + controls.Name(Act::Next) + "：旗へ　"
                        + (pad ? "右スティック" : "ホイール") + "：見渡す　" + controls.Name(Act::Speed) + "：旗で選ぶ　" + back + "：戻る";
            else if(pad)
                guide = "あと " + std::to_string(state.StepsLeft()) + " 歩　" + controls.Name(Act::Prev) + "・" + controls.Name(Act::Next) + "：旗を選ぶ　" + decide + "：一気に進む　" + controls.MoveName() + "：1歩　右スティック：見渡す　"
                        + controls.Name(Act::Speed) + "：カーソルで選ぶ　" + back + "：戻る";
            else
                guide = "あと " + std::to_string(state.StepsLeft()) + " 歩　旗をクリック：一気に進む　明るいマス／" + controls.MoveName() + "：1歩　ホイール：見渡す　" + controls.Name(Act::Speed) + "：カーソルで選ぶ　" + back + "：戻る";
        } else if(state.phase == Phase::AwaitQuiz) {
            guide = pick + "：答える";
        } else if(state.phase == Phase::AwaitPlaceChoice) {
            guide = pick + "：選ぶ";
        } else if(state.phase == Phase::AwaitInvest) {
            const std::string back = controls.Name(Act::Back) + "：もどる";
            if(m_visitPage == VisitPage::Menu)
                guide = pick + "：選ぶ" + (pad ? "" : "　" + decide + "：選んでいる物に決める");
            else
                guide = (m_visitPage == VisitPage::Invest ? pick + "：修復に投資する　" : m_visitPage == VisitPage::About ? pick + "：選ぶ　" : std::string()) + back;
        } else if(state.phase == Phase::AwaitSell) {
            guide = pick + "：事業を手放す" + (pad ? "" : "　" + decide + "：ほかの事業を見る");
        }
        m_hud.SetGuide(m_scene, guide);
        if(!m_options.tutorial)
            m_hints.Show(m_scene, HintIds());    // はじめての旅では、付箋が代わりに教える

        const bool mine = state.phase != Phase::MatchEnd && !m_match->Current().isCpu;
        m_hud.SetTorch(m_scene,
                       state.phase == Phase::MatchEnd ? ""
                                                      : "灯　" + NodeName(state.torchNode) + "まで "
                                                            + std::to_string(m_data.board.Distance(m_match->Current().node, state.torchNode)) + " マス");
        if(m_rolling) {
            // 振っている途中で一休みしたときは、その続きに戻す
            m_hud.SetTag(m_scene, m_dice.IsShaking() ? "" : "止める！", controls.Name(Act::Decide));
            m_hud.SetGuide(m_scene, DiceGuide());
        } else if(mine && state.phase == Phase::AwaitRoulette && m_roulette.IsOpen()) {
            m_hud.SetTag(m_scene, m_roulette.IsSpinning() ? "止める！" : "", controls.Name(Act::Decide));
            m_hud.SetGuide(m_scene, TapName() + "：ルーレットを止める");
        } else if(mine && state.phase == Phase::AwaitAction && m_pendingCard < 0)
            m_hud.SetTag(m_scene, "サイコロを振る", controls.Name(Act::Decide));
        else if(mine && state.phase == Phase::AwaitMove && state.StepsLeft() == 0 && !m_autoStop)
            m_hud.SetTag(m_scene, "ここに止まる", controls.Name(Act::Decide));
        else
            m_hud.SetTag(m_scene, "", "");
    }

    //----------------------------------------------------------------------------
    //! シーンを終えます。
    //----------------------------------------------------------------------------
    void BoardScene::OnExit() {
        m_sequencer.Clear();
        GetEngineContext(m_scene).renderer->GetResources().DestroyTexture(m_colorMask);
        m_colorMask = {};
    }

    //----------------------------------------------------------------------------
    //! 進む先がすべて入る、見渡し方を求めます。
    //----------------------------------------------------------------------------
    hlslpp::float3 BoardScene::FitReachable(const hlslpp::float3& page) const {
        constexpr float kHalfWidth = 118.0f, kHalfDepth = 60.0f;    // 高さの倍率 1 で、手帳に隠れずに見える範囲の半分
        constexpr float kMaxHeight = 4.2f;                          // これより高いと、遠くが描かれなくなる
        const auto&     here       = m_nodePositions[m_match->Current().node];
        float           left = float(here.x), right = left, front = float(here.z), behind = front;
        bool            outside = false;
        for(const u32 node : Targets()) {
            const float x = float(m_nodePositions[node].x), z = float(m_nodePositions[node].z);
            left    = std::min(left, x);
            right   = std::max(right, x);
            front   = std::min(front, z);
            behind  = std::max(behind, z);
            outside = outside || std::abs(x - float(page.x)) > kHalfWidth * float(page.y) || std::abs(z - float(page.z)) > kHalfDepth * float(page.y);
        }
        if(!outside)
            return page;
        const float fit = std::max((right - left) * 0.5f / kHalfWidth, (behind - front) * 0.5f / kHalfDepth);
        const float height = std::clamp(fit, std::min(float(page.y), kMaxHeight), kMaxHeight);
        return hlslpp::float3((left + right) * 0.5f, height, (front + behind) * 0.5f - 10.0f * height);    // 下は手帳に隠れるので、上へ寄せる
    }

    //----------------------------------------------------------------------------
    //! コマと旗が、紙に隠れずにちょうど入る画角を求めます。
    //----------------------------------------------------------------------------
    hlslpp::float3 BoardScene::FitFlag(u32 node) {
        constexpr float kFlagRoom = 60.0f;    // マスの上に立つ旗の分
        constexpr float kNameRoom = 60.0f;    // マスに添える名前の、左右の分
        constexpr float kTapeRoom = 30.0f;    // 案内の上に貼った、灯の帯の分
        auto&           registry  = m_scene.GetRegistry();
        EngineContext&  context   = GetEngineContext(m_scene);
        const auto&     lens      = registry.GetComponent<CameraComponent>(m_camera);
        // 手帳の右、残りの歩数の下、案内の上の四角に収める（UI の座標。真ん中からの距離で、上が正）
        const float scale  = GetUICanvas(registry).scale;
        const float width  = static_cast<float>(context.window->GetWidth()) / scale, height = static_cast<float>(context.window->GetHeight()) / scale;
        const float middleX = (kViewBook - kViewSide) * 0.5f, middleY = (kViewBottom + kTapeRoom - kViewStamp - kFlagRoom) * 0.5f;
        const float halfX   = std::max(60.0f, (width - kViewBook - kViewSide) * 0.5f - kNameRoom), halfY = std::max(60.0f, (height - kViewBottom - kTapeRoom - kViewStamp - kFlagRoom) * 0.5f);
        const float focal   = height * 0.5f / std::tan(lens.fov * 3.14159f / 360.0f);

        const hlslpp::float3 here = m_nodePositions[m_match->Current().node], there = m_nodePositions[node];
        const float          x0 = float(here.x), z0 = float(here.z), x1 = float(there.x), z1 = float(there.z);

        // 距離を決めたときの、2つのマスが四角の真ん中に来る見る位置と、四角に収まるか
        hlslpp::float3 at(0, 0, 0);
        const auto     fits = [&](float distance) {
            const hlslpp::float3 back = FrameBack(distance);
            const float          down = float(back.y) / distance, ahead = -float(back.z) / distance;
            const auto           depth = [&](float z) { return std::max(0.1f, distance + z * ahead); };
            const auto           rise  = [&](float z) { return z * down * focal / depth(z); };
            float                low = std::min(z0, z1) - distance, high = std::max(z0, z1) + distance;
            for(int i = 0; i < 32; ++i) {
                const float z = (low + high) * 0.5f;
                (rise(z0 - z) + rise(z1 - z) > middleY * 2.0f ? low : high) = z;
            }
            const float z = (low + high) * 0.5f;
            const float a = focal / depth(z0 - z), b = focal / depth(z1 - z);
            const float x = (x0 * a + x1 * b - middleX * 2.0f) / (a + b);
            at            = hlslpp::float3(x, 0.0f, z);
            return std::abs((x0 - x) * a - (x1 - x) * b) <= halfX * 2.0f && std::abs(rise(z0 - z) - rise(z1 - z)) <= halfY * 2.0f;
        };
        float close = kFrameNear, far = kFrameFar;
        if(fits(close))
            far = close;
        for(int i = 0; i < 24 && far > close; ++i) {
            const float distance = (close + far) * 0.5f;
            (fits(distance) ? far : close) = distance;
        }
        static_cast<void>(fits(far));    // 見る位置を、決めた距離に合わせる
        return hlslpp::float3(at.x, far, at.z);
    }

    //----------------------------------------------------------------------------
    //! 進む先のどれかが、画面の外か、紙の下に隠れているかを返します。
    //----------------------------------------------------------------------------
    bool BoardScene::IsTargetHidden() {
        auto&                registry = m_scene.GetRegistry();
        EngineContext&       context  = GetEngineContext(m_scene);
        const auto&          lens     = registry.GetComponent<CameraComponent>(m_camera);
        const hlslpp::float2 screen(static_cast<float>(context.window->GetWidth()), static_cast<float>(context.window->GetHeight()));
        const auto           targets = Targets();
        return std::any_of(targets.begin(), targets.end(), [&](u32 node) {
            // 地図の反対の端や、空路のはるか先は、少し引いただけでは入らない
            const hlslpp::float3 away = m_nodePositions[node] - m_focus;
            if(std::abs(float(away.x)) > 60.0f || std::abs(float(away.z)) > 40.0f)
                return false;
            hlslpp::float2 pixel(0, 0);
            if(!CameraUtility::WorldToScreenPoint(lens, m_nodePositions[node], screen, pixel))
                return true;
            // 紙は画面の端に寄せてあるので、端からの距離で比べる
            const auto  at     = GetUICanvas(registry).ToUI(pixel);
            const auto  corner = GetUICanvas(registry).ToUI(hlslpp::float2(0, 0));
            const float left = float(at.x - corner.x), right = 1280.0f - float(corner.x) - float(at.x);
            const float top = float(at.y - corner.y), bottom = 720.0f - float(corner.y) - float(at.y);
            return left < kViewSide || right < kViewSide || top < kViewTop || bottom < kViewBottom || (left < kViewBook && top < 480.0f);
        });
    }

    //----------------------------------------------------------------------------
    //! マスの名前を返します。
    //----------------------------------------------------------------------------
    std::string BoardScene::NodeName(u32 node) const {
        const i32 heritage = m_data.board.Node(node).heritage;
        return heritage >= 0 ? m_data.heritages.Rows()[heritage].name : m_data.board.Node(node).id;
    }

}    // namespace LostHeritage
