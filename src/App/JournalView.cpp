//----------------------------------------------------------------------------
//! @file   JournalView.cpp
//! @brief  旅の記録帳の画面の実装
//----------------------------------------------------------------------------
#include "App/JournalView.hpp"

#include "App/CardArt.hpp"
#include "App/Catalog.hpp"
#include "App/Controls.hpp"
#include "App/Landmarks.hpp"
#include "App/Style.hpp"

#include <Tsukino/BuiltIn/ECS/Component/SpriteComponent.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>
#include <Tsukino/Core/Window.hpp>
#include <Tsukino/EngineIntegration/EngineContext.hpp>
#include <Tsukino/EngineIntegration/Scene/SceneHelpers.hpp>

#include <algorithm>
#include <cmath>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using namespace Tsukino::BuiltIn::ECS;
    using hlslpp::float2;
    using hlslpp::float4;
    using Paper::Align;
    using Tsukino::ECS::Entity;
    using Tsukino::ECS::Scene;
    using Tsukino::Input::KeyCode;

    namespace {
        constexpr int kColumns = 4, kRows = 3;            // 片側のページに貼る切手の数
        constexpr int kStamps  = kColumns * kRows * 2;    // 見開きに貼る切手の数
        constexpr int kSheet   = 10;                      // 切手の絵の、縦と横の数
        constexpr int kCards   = 8;                       // 見開きに貼るカードの数
    }    // namespace

    //----------------------------------------------------------------------------
    //! 開きます。
    //----------------------------------------------------------------------------
    void JournalView::Open(Scene& scene, Sound& sound, const Journal& journal) {
        m_sound    = &sound;
        m_journal  = journal;
        m_shapes   = Landmarks::Shapes();
        m_region   = -1;
        m_chapter  = Chapter::Places;
        m_heritage = nullptr;
        Show(scene);
    }

    //----------------------------------------------------------------------------
    //! 今の場所のページを書きます。
    //----------------------------------------------------------------------------
    void JournalView::Show(Scene& scene) {
        m_notebook.Turn(scene);
        m_sound->Play(scene, Se::Card);
        if(m_heritage)
            ShowHeritage(scene);
        else if(m_chapter == Chapter::Memories)
            ShowMemories(scene);
        else if(m_chapter == Chapter::Cards)
            ShowCards(scene);
        else if(m_region >= 0)
            ShowRegion(scene);
        else
            ShowContents(scene);
        const bool inside = m_heritage || m_region >= 0 || m_chapter != Chapter::Places;
        m_notebook.Tape(scene, (inside ? "もどる（" : "閉じる（") + Controls::Get().Name(Act::Back) + "）", float2(inside ? -420.0f : -470.0f, 284), inside ? 270.0f : 170.0f, [this, &scene] { Back(scene); });
    }

    //----------------------------------------------------------------------------
    //! 目次を書きます。
    //----------------------------------------------------------------------------
    void JournalView::ShowContents(Scene& scene) {
        const Catalog& catalog = Catalog::Get();
        m_notebook.Write(scene, "旅の記録帳", float2(-290, -220), kPen, 1.3f, Align::Center, 420, true);
        m_notebook.Write(scene, "遺産に止まると、切手が増えていく", float2(-290, -170), kPencil, 0.5f, Align::Center);
        m_notebook.Write(scene, Controls::Get().Name(Act::Prev) + "・" + Controls::Get().Name(Act::Next) + "：えらぶ　" + Controls::Get().Name(Act::Decide) + "：ひらく", float2(-290, -146), kPencil, 0.42f, Align::Center);
        if(catalog.maps.empty()) {
            m_notebook.Write(scene, "遺産の目録を読み込めませんでした", float2(-290, 0), kRed, 0.55f, Align::Center);
            return;
        }
        const Catalog::Progress total = Catalog::Count(catalog.maps.front(), m_journal);
        const int               stage = std::clamp(static_cast<int>(std::ceil(static_cast<float>(total.percent) * 0.09f - 0.02f)), 0, 9);
        const float             left = 0.2f * static_cast<float>(stage % 5), upper = 0.5f * static_cast<float>(stage / 5);
        const Entity            bowl = m_notebook.Picture(scene, "Bowl", float2(-290, 10), float2(290, 290));
        scene.GetRegistry().GetComponent<SpriteComponent>(bowl).uvRect = float4(left, upper, left + 0.2f, upper + 0.5f);
        m_notebook.Write(scene, "訪れた遺産　" + std::to_string(total.visited) + " ／ " + std::to_string(catalog.maps.front().heritages.size()), float2(-290, 180), kPen, 0.66f, Align::Center);
        m_notebook.Write(scene, "これまでに取り戻した世界　" + std::to_string(total.percent) + "%", float2(-290, 216), kPen, 0.55f, Align::Center);
        if(const i32 solved = m_journal.SolvedCount(); solved > 0)
            m_notebook.Write(scene, "クイズに正解した遺産　" + std::to_string(solved), float2(-290, 246), kPencil, 0.5f, Align::Center);
        m_notebook.Tape(scene, "記憶の地（M）", float2(-302, 284), 158, [this, &scene] { Open(scene, Chapter::Memories); });
        m_notebook.Tape(scene, "記憶のカード（C）", float2(-112, 284), 200, [this, &scene] { Open(scene, Chapter::Cards); });
        for(std::size_t i = 0; i < catalog.regions.size(); ++i) {
            const Catalog::Map& map    = catalog.regions[i];
            const float2        at(110.0f + 178.0f * static_cast<float>(i % 3), -250.0f + 116.0f * static_cast<float>(i / 3));
            const std::string   detail = std::to_string(Catalog::Count(map, m_journal).visited) + " ／ " + std::to_string(map.heritages.size());
            m_notebook.Photo(scene, "Map_" + map.id, at, 90, map.name, detail, [this, &scene, i] {
                m_region = static_cast<int>(i);
                m_spread = 0;
                Show(scene);
            });
        }
    }

    //----------------------------------------------------------------------------
    //! 地域の見開きを書きます。
    //----------------------------------------------------------------------------
    void JournalView::ShowRegion(Scene& scene) {
        const Catalog::Map&     map      = Catalog::Get().regions[static_cast<std::size_t>(m_region)];
        const Catalog::Progress progress = Catalog::Count(map, m_journal);
        const std::string       count    = "訪れた遺産 " + std::to_string(progress.visited) + " ／ " + std::to_string(map.heritages.size()) + "　修復 " + std::to_string(progress.percent) + "%";
        m_notebook.Write(scene, map.name, float2(-540, -274), kPen, 0.85f, Align::Left, 270, true);
        m_notebook.Write(scene, count, float2(40, -272), kPencil, 0.48f);
        m_notebook.Write(scene, std::to_string(m_spread + 1) + " ／ " + std::to_string(Spreads(m_region)), float2(540, -272), kPencil, 0.48f, Align::Right);
        for(int i = 0; i < kStamps; ++i) {
            const std::size_t index = static_cast<std::size_t>(m_spread * kStamps + i);
            if(index >= map.heritages.size())
                break;
            const HeritageData& heritage = *map.heritages[index];
            const int           column = i % kColumns, row = i / kColumns % kRows, page = i / (kColumns * kRows);
            const float2        at((page == 0 ? -484.0f : 96.0f) + 129.0f * static_cast<float>(column), -183.0f + 164.0f * static_cast<float>(row));
            const bool          known = m_journal.Find(heritage.number).visits > 0;
            const Entity        stamp = Stamp(scene, heritage, at, 104.0f);
            if(!known) {
                // まだの所は、どこの国かだけを書いておく
                m_notebook.Write(scene, heritage.place, float2(0, 0), kPencil, 0.38f, Align::Center, 84.0f, false, stamp);
                continue;
            }
            m_notebook.Write(scene, Paper::Wrap(heritage.name, 10), float2(0, 76), kPen, 0.38f, Align::Center, 124.0f, false, stamp);
            m_notebook.Button(scene, stamp, static_cast<float>((i * 5 + m_spread) % 7 - 3) * 0.014f, [this, &scene, &heritage] {
                m_heritage = &heritage;
                m_leaf     = 0;
                Show(scene);
            });
        }
        m_notebook.Tape(scene, "前のページ", float2(310, 284), 150, [this, &scene] { Advance(scene, -1); });
        m_notebook.Tape(scene, "次のページ", float2(470, 284), 150, [this, &scene] { Advance(scene, 1); });
    }

    //----------------------------------------------------------------------------
    //! 記録が条件に合う遺産を返します。
    //----------------------------------------------------------------------------
    template <class TWanted>
    std::vector<const HeritageData*> JournalView::Pick(TWanted wanted) const {
        std::vector<const HeritageData*> picked;
        for(const Catalog::Map& map : Catalog::Get().regions) {
            for(const HeritageData* heritage : map.heritages) {
                if(wanted(m_journal.Find(heritage->number)))
                    picked.push_back(heritage);
            }
        }
        return picked;
    }

    //----------------------------------------------------------------------------
    //! 章を開きます。
    //----------------------------------------------------------------------------
    void JournalView::Open(Scene& scene, Chapter chapter) {
        m_chapter = chapter;
        m_spread  = 0;
        Show(scene);
    }

    //----------------------------------------------------------------------------
    //! 記憶の章を書きます。
    //----------------------------------------------------------------------------
    void JournalView::ShowMemories(Scene& scene) {
        // 集める物ではないので、数や割合は書かない
        m_notebook.Write(scene, "記憶の地", float2(-540, -262), kPen, 0.95f, Align::Left, 0, true);
        m_notebook.Write(scene, "立ち止まって聴いたことを、ここに残していく", float2(540, -262), kPencil, 0.45f, Align::Right);
        const auto heard = Pick([](const JournalEntry& entry) { return entry.heard; });
        if(heard.empty())
            m_notebook.Write(scene, "まだ、白いページ", float2(-290, -20), kPencil, 0.6f, Align::Center);
        for(std::size_t i = 0; i < heard.size(); ++i) {
            const float2 at(i < 10 ? -290.0f : 290.0f, -200.0f + 46.0f * static_cast<float>(i % 10));
            m_notebook.Tape(scene, heard[i]->name, at, 420, [this, &scene, heritage = heard[i]] {
                m_heritage = heritage;
                m_leaf     = 0;
                Show(scene);
            });
        }
    }

    //----------------------------------------------------------------------------
    //! 記憶のカードの一覧を書きます。
    //----------------------------------------------------------------------------
    void JournalView::ShowCards(Scene& scene) {
        const auto cards = Pick([](const JournalEntry& entry) { return entry.card; });
        const int  pages = std::max(1, (static_cast<int>(cards.size()) + kCards - 1) / kCards);
        m_notebook.Write(scene, "記憶のカード", float2(-540, -270), kPen, 0.9f, Align::Left, 0, true);
        m_notebook.Write(scene, std::to_string(cards.size()) + "枚　　" + std::to_string(m_spread + 1) + " ／ " + std::to_string(pages), float2(540, -270), kPencil, 0.48f, Align::Right);
        if(cards.empty())
            m_notebook.Write(scene, "遺産を100%まで修復すると、力を貸した人に届く", float2(-290, -20), kPencil, 0.55f, Align::Center);
        for(int i = 0; i < kCards; ++i) {
            const std::size_t index = static_cast<std::size_t>(m_spread * kCards + i);
            if(index >= cards.size())
                break;
            const float2 at((i % 4 < 2 ? -420.0f : 160.0f) + 262.0f * static_cast<float>(i % 2), -128.0f + 226.0f * static_cast<float>(i / 4));
            m_notebook.Button(scene, Card(scene, *cards[index], at, 252.0f), static_cast<float>((i * 5 + m_spread) % 7 - 3) * 0.012f, [this, &scene, heritage = cards[index]] {
                m_heritage = heritage;
                m_leaf     = 0;
                Show(scene);
            });
        }
        if(pages > 1) {
            m_notebook.Tape(scene, "前のページ", float2(310, 284), 150, [this, &scene] { Advance(scene, -1); });
            m_notebook.Tape(scene, "次のページ", float2(470, 284), 150, [this, &scene] { Advance(scene, 1); });
        }
    }

    //----------------------------------------------------------------------------
    //! 記憶のカードを貼ります。
    //----------------------------------------------------------------------------
    Entity JournalView::Card(Scene& scene, const HeritageData& heritage, const float2& center, float width) {
        std::vector<Entity> parts;
        const Entity        card = CardArt::Place(scene, heritage, center, width, Notebook::kOrder + 2, m_notebook.Book(), parts);
        for(const Entity part : parts) m_notebook.Keep(part);
        return card;
    }

    //----------------------------------------------------------------------------
    //! 遺産1件のページを書きます。
    //----------------------------------------------------------------------------
    void JournalView::ShowHeritage(Scene& scene) {
        const HeritageData& heritage = *m_heritage;
        const JournalEntry  entry    = m_journal.Find(heritage.number);
        if(entry.card) {
            Paper::Pose(scene, Card(scene, heritage, float2(-290, -36), 530.0f), float2(0, 0), -0.02f);
            m_notebook.Write(scene, CardArt::Credit(heritage), float2(-290, 190), kPencil, 0.36f, Align::Center, 520);
        } else {
            Paper::Pose(scene, Stamp(scene, heritage, float2(-290, -14), 330.0f), float2(0, 0), -0.03f);
        }

        const std::string kind = heritage.category == "natural" ? "自然遺産" : heritage.category == "mixed" ? "複合遺産" : "文化遺産";
        m_notebook.Write(scene, heritage.name, float2(56, -226), kPen, 1.0f, Align::Left, 480, true);
        const Entity line = m_notebook.Picture(scene, "Underline", float2(190, -196), float2(270, 14));
        scene.GetRegistry().GetComponent<SpriteComponent>(line).tintColor = kRed;
        m_notebook.Write(scene, heritage.place.empty() ? kind : heritage.place + "　・　" + kind, float2(56, -160), kPen, 0.6f, Align::Left, 480);
        if(heritage.year > 0)
            m_notebook.Write(scene, std::to_string(heritage.year) + "年に世界遺産に登録" + (heritage.criteria.empty() ? "" : "　登録基準 " + GameData::CriteriaMarks(heritage)),
                             float2(56, -124), kPencil, 0.55f, Align::Left, 480);
        const GameData& data = Catalog::Get().data;
        // 文は真ん中の高さで置かれるので、上の端を揃えるために行の数だけ下げる（1行は大きさ1でおよそ47）
        const auto fromTop = [](const std::string& text, float top, float scale) {
            const auto lines = static_cast<float>(std::count(text.begin(), text.end(), '\n') + 1);
            return top + lines * 47.0f * scale * 0.5f;
        };
        m_notebook.Tape(scene, "Wikipedia で読む", float2(170, 230), 220, [url = data.WikipediaUrl(heritage)] { Tsukino::Core::Window::OpenUrl(url); });
        m_notebook.Tape(scene, m_leaf == 0 ? "登録基準を読む" : "紹介にもどる", float2(420, 230), 200, [this, &scene] { Advance(scene, m_leaf == 0 ? 1 : -1); });
        m_notebook.Write(scene, "日本語版 Wikipedia の記事をブラウザで開きます", float2(56, 264), kPencil, 0.42f);

        // 2枚目：何が評価されたかと、当てはまる登録基準の意味
        if(m_leaf == 1) {
            // 記憶の地は1枚目に話を書くので、紹介はここに書く
            const AboutData* about = data.MemoryOf(heritage) ? data.AboutOf(heritage) : nullptr;
            std::string      text  = (about && !about->text.empty() ? Paper::Wrap(about->text, 27) + "\n\n" : std::string()) + Paper::Wrap(data.Appraisal(heritage), 27);
            for(const std::string& mark : heritage.criteria) {
                const CriterionData& criterion = *data.criteria.Find(mark);
                text += "\n\n" + Paper::Wrap("(" + mark + ") " + criterion.label + "：" + criterion.text, 27);
            }
            m_notebook.Write(scene, text, float2(56, fromTop(text, -100.0f, 0.45f)), kPen, 0.45f, Align::Left, 490);
            return;
        }
        const MemoryData* memory = data.MemoryOf(heritage);
        const AboutData*  about  = data.AboutOf(heritage);
        if(memory && entry.heard) {
            m_notebook.Write(scene, Paper::Wrap(memory->text, 25), float2(56, -4), kPen, 0.55f, Align::Left, 490);
            m_notebook.Write(scene, Paper::Wrap(memory->question, 25), float2(56, 140), kPen, 0.55f, Align::Left, 490, true);
            m_notebook.Write(scene, "出典：" + memory->source, float2(56, 190), kPencil, 0.38f, Align::Left, 490);
            return;
        }
        // 1枚目：紹介（書いていなければ、何が評価されたか）と、旅の記録
        const std::string intro = memory ? "ここには、まだ聴いていない話がある。" : about && !about->text.empty() ? about->text : data.Appraisal(heritage);
        const std::string wrapped = Paper::Wrap(intro, 26);
        m_notebook.Write(scene, wrapped, float2(56, fromTop(wrapped, -100.0f, 0.5f)), kPen, 0.5f, Align::Left, 490);
        m_notebook.Write(scene, "初めて訪れた日　" + entry.day + "　訪れた回数　" + std::to_string(entry.visits) + "回", float2(56, 100), kPencil, 0.5f);
        std::string record = entry.solved ? "クイズに正解した" : "";
        if(heritage.kind == HeritageKind::Normal)
            record = (entry.percent >= 100 ? "すべて修復した" : "修復度　" + std::to_string(entry.percent) + "%") + (record.empty() ? "" : "　" + record);
        m_notebook.Write(scene, record, float2(56, 134), kPencil, 0.5f);
    }

    //----------------------------------------------------------------------------
    //! 切手を貼ります。
    //----------------------------------------------------------------------------
    Entity JournalView::Stamp(Scene& scene, const HeritageData& heritage, const float2& center, float width) {
        const JournalEntry entry = m_journal.Find(heritage.number);
        const float2       size(width, width * 120.0f / 104.0f);
        const Entity       stamp = m_notebook.Picture(scene, entry.visits > 0 ? "Stamp" : "StampBlank", center, size);
        if(entry.visits == 0)
            return stamp;
        const auto found = std::find(m_shapes.begin(), m_shapes.end(), Landmarks::ShapeOf(heritage.shape));
        if(found != m_shapes.end()) {
            const int   index = static_cast<int>(found - m_shapes.begin());
            const float cell  = 1.0f / static_cast<float>(kSheet);
            const float left = cell * static_cast<float>(index % kSheet), upper = cell * static_cast<float>(index / kSheet);
            // 線の絵の上に、修復した分だけ濃く色を重ねる
            for(const bool color : {false, true}) {
                const Entity art    = m_notebook.Picture(scene, color ? "StampColor" : "StampInk", float2(0, 0), float2(width * 0.8f, width * 0.8f), color ? 3 : 2, stamp);
                auto&        sprite = scene.GetRegistry().GetComponent<SpriteComponent>(art);
                sprite.uvRect       = float4(left, upper, left + cell, upper + cell);
                if(color)
                    sprite.tintColor = float4(1, 1, 1, static_cast<float>(entry.percent) / 100.0f);
            }
        }
        if(entry.percent >= 100)
            m_notebook.Picture(scene, "Kintsugi", float2(0, 0), size, 4, stamp);
        return stamp;
    }

    //----------------------------------------------------------------------------
    //! 地域の見開きの数を返します。
    //----------------------------------------------------------------------------
    int JournalView::Spreads(int region) {
        return std::max(1, (static_cast<int>(Catalog::Get().regions[static_cast<std::size_t>(region)].heritages.size()) + kStamps - 1) / kStamps);
    }

    //----------------------------------------------------------------------------
    //! 見開きを進めます。
    //----------------------------------------------------------------------------
    void JournalView::Advance(Scene& scene, int step) {
        // 遺産のページは、紹介と登録基準の2枚をめくる
        if(m_heritage) {
            if(m_leaf + step == 0 || m_leaf + step == 1) {
                m_leaf += step;
                Show(scene);
            }
            return;
        }
        if(m_chapter == Chapter::Memories)
            return;
        if(m_chapter == Chapter::Cards) {
            const int count = static_cast<int>(Pick([](const JournalEntry& entry) { return entry.card; }).size());
            if(m_spread + step >= 0 && (m_spread + step) * kCards < count) {
                m_spread += step;
                Show(scene);
            }
            return;
        }
        if(m_region >= 0 && m_spread + step >= 0 && m_spread + step < Spreads(m_region)) {
            m_spread += step;
            Show(scene);
            return;
        }
        Jump(scene, step);
        // 前の地域へ戻るときは、その終わりのページから
        if(step < 0 && m_region >= 0 && Spreads(m_region) > 1) {
            m_spread = Spreads(m_region) - 1;
            Show(scene);
        }
    }

    //----------------------------------------------------------------------------
    //! 地域を移ります。
    //----------------------------------------------------------------------------
    void JournalView::Jump(Scene& scene, int step) {
        // 目次も1つに数えて、ひと回りする
        const int count = static_cast<int>(Catalog::Get().regions.size()) + 1;
        m_region        = (m_region + 1 + step + count) % count - 1;
        m_spread        = 0;
        Show(scene);
    }

    //----------------------------------------------------------------------------
    //! 1つ前の画面に戻ります。
    //----------------------------------------------------------------------------
    void JournalView::Back(Scene& scene) {
        if(m_heritage) {
            m_heritage = nullptr;
        } else if(m_chapter != Chapter::Places) {
            m_chapter = Chapter::Places;
        } else if(m_region >= 0) {
            m_region = -1;
        } else {
            m_notebook.Close(scene);
            m_sound->Play(scene, Se::Select);
            return;
        }
        Show(scene);
    }

    //----------------------------------------------------------------------------
    //! 動かし、操作を受け取ります。
    //----------------------------------------------------------------------------
    void JournalView::Update(Scene& scene, float deltaTime) {
        const auto& input = *Tsukino::EngineIntegration::GetEngineContext(scene).inputSystem;
        const bool  atIndex = !m_heritage && m_region < 0 && m_chapter == Chapter::Places;
        const auto& controls = Controls::Get();
        if(Controls::IsPausePressed(input) || controls.IsPressed(input, Act::Back))
            Back(scene);
        else if(controls.IsPressed(input, Act::Right))
            Advance(scene, 1);
        else if(controls.IsPressed(input, Act::Left))
            Advance(scene, -1);
        else if(controls.IsPressed(input, Act::Down) && !m_heritage && m_chapter == Chapter::Places)
            Jump(scene, 1);
        else if(controls.IsPressed(input, Act::Up) && !m_heritage && m_chapter == Chapter::Places)
            Jump(scene, -1);
        else if(controls.UsesKeyboard() && input.IsKeyPressed(KeyCode::M) && atIndex)
            Open(scene, Chapter::Memories);
        else if(controls.UsesKeyboard() && input.IsKeyPressed(KeyCode::C) && atIndex)
            Open(scene, Chapter::Cards);
        m_notebook.Update(scene, deltaTime);
    }

}    // namespace LostHeritage
