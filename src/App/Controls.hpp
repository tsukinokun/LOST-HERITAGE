//----------------------------------------------------------------------------
//! @file   Controls.hpp
//! @brief  だれが、どの機器の、どのボタンで操作するか
//! @detail 一休み（Esc・START）と数字キーとマウスは、割り当てに関わらず決まっています。
//----------------------------------------------------------------------------
#pragma once
#include <Tsukino/Core/Input/InputActionMap.hpp>
#include <Tsukino/Core/Input/InputSystem.hpp>

#include <array>
#include <string>

// 名前空間 : LostHeritage
namespace LostHeritage {

    //! ボタンを割り当てられる操作です。
    enum class Act : Tsukino::u8 {
        Decide,      // 決める・サイコロを振る
        Back,        // 戻る
        Up,          // 上
        Down,        // 下
        Left,        // 左
        Right,       // 右
        Prev,        // 前の旗・項目
        Next,        // 次の旗・項目
        Overview,    // 世界を見渡す
        Speed,       // 早送り・CPU の速さ
        Count
    };

    inline constexpr std::size_t kActCount = static_cast<std::size_t>(Act::Count);

    //! プレイヤー1人の割り当てです。
    struct PlayerControls {
        int                                                device = 0;    // 0 はキーボードとマウス、1〜4 はコントローラー
        std::array<Tsukino::Input::InputBinding, kActCount> bindings;     // 操作ごとのキーとボタン（どちらの機器の分も持つ）
    };

    //! だれが、どの機器の、どのボタンで操作するかを持ち、今操作してよい人の入力だけを読みます。
    class Controls {
    public:
        using InputSystem   = Tsukino::Input::InputSystem;
        using KeyCode       = Tsukino::Input::KeyCode;
        using GamepadButton = Tsukino::Input::GamepadButton;

        static constexpr int kPlayers = 4;     // 割り当てを持つ人数
        static constexpr int kDevices = 5;     // 機器の数（キーボードとコントローラー4台）
        static constexpr int kDefault = -1;    // だれの物でもない、最初の割り当て

        //! 最初の割り当てで作ります。
        Controls();

        //! ゲームで使う割り当てを返します。
        //! @return 割り当て（場面をまたいで同じ物）
        [[nodiscard]] static Controls& Get();

        //! 操作してよい人を決めます。
        //! @param  [in] player    ボタンの割り当てを使う人（kDefault なら最初の割り当て）
        //! @param  [in] anyDevice どの機器からでも受け取るか（false なら、その人の機器だけ）
        void SetOwner(int player, bool anyDevice);

        //! 最後に使われた機器を見て、画面に出すボタンの名前を合わせます。毎フレーム、SetOwner の後に呼びます。
        //! @param  [in] input 入力
        //! @return 名前が変わったら true
        bool Refresh(const InputSystem& input);

        //! 押された瞬間かを返します。マウスが使えるなら、右クリックも戻る操作になります。
        //! @param  [in] input 入力
        //! @param  [in] act   操作
        //! @return 押された瞬間なら true
        [[nodiscard]] bool IsPressed(const InputSystem& input, Act act) const;

        //! 押されているかを返します。
        //! @param  [in] input 入力
        //! @param  [in] act   操作
        //! @return 押されていれば true
        [[nodiscard]] bool IsDown(const InputSystem& input, Act act) const;

        //! 決める操作か、左クリックの瞬間かを返します。
        //! @param  [in] input 入力
        //! @return その瞬間なら true
        [[nodiscard]] bool IsTapped(const InputSystem& input) const;

        //! 決める操作か、左クリックが続いているかを返します。
        //! @param  [in] input 入力
        //! @return 続いていれば true
        [[nodiscard]] bool IsHeld(const InputSystem& input) const;

        //! 一休みの操作（Esc・START）の瞬間かを返します。だれの機器からでも受け取ります。
        //! @param  [in] input 入力
        //! @return その瞬間なら true
        [[nodiscard]] static bool IsPausePressed(const InputSystem& input);

        //! キーボードとマウスで操作してよいかを返します。
        //! @return よければ true
        [[nodiscard]] bool UsesKeyboard() const noexcept { return m_anyDevice || Owner().device == 0; }

        //! 引いたり寄ったりする量を、右スティックから読みます。
        //! @param  [in] input 入力
        //! @return -1〜1（上が正）
        [[nodiscard]] float Zoom(const InputSystem& input) const;

        //! 画面にコントローラーのボタンの名前を出すかを返します。
        //! @return コントローラーなら true、キーボードなら false
        [[nodiscard]] bool ShowsPad() const noexcept { return m_showsPad; }

        //! 操作に当たるボタンの名前を返します。
        //! @param  [in] act 操作
        //! @return 名前（例 "SPACE"、"A"）
        [[nodiscard]] std::string Name(Act act) const { return NameOf(Owner(), act, m_showsPad); }

        //! 上下左右に当たるボタンの名前を、まとめて返します。
        //! @return 名前（例 "矢印"、"十字キー"）
        [[nodiscard]] std::string MoveName() const;

        //! 一休みのボタンの名前を返します。
        //! @return 名前
        [[nodiscard]] const char* PauseName() const noexcept { return m_showsPad ? "START" : "Esc"; }

        //! プレイヤーの割り当てを返します。
        //! @param  [in] player プレイヤー（0〜3）
        //! @return 割り当て
        [[nodiscard]] const PlayerControls& Player(int player) const { return m_players[static_cast<std::size_t>(player)]; }

        //! プレイヤーの機器を変えます。
        //! @param  [in] player プレイヤー
        //! @param  [in] device 機器（0 はキーボードとマウス、1〜4 はコントローラー）
        void SetDevice(int player, int device) { m_players[static_cast<std::size_t>(player)].device = device; }

        //! 今の割り当てを、人が決めた物とします。この後は、つなぎ方で機器を変えません。
        void Keep() noexcept { m_decided = true; }

        //! まだ人が決めていなければ、2人目からに、つながっているコントローラーを順に渡します。
        //! @param  [in] input 入力
        void AssignDevices(const InputSystem& input);

        //! 操作のキーを変えます。ほかの操作と重なれば、入れ替えます。
        //! @param  [in] player プレイヤー
        //! @param  [in] act    操作
        //! @param  [in] key    キー
        //! @return 割り当てられないキーなら false
        bool Rebind(int player, Act act, KeyCode key);

        //! 操作のボタンを変えます。ほかの操作と重なれば、入れ替えます。
        //! @param  [in] player プレイヤー
        //! @param  [in] act    操作
        //! @param  [in] button ボタン
        //! @return 割り当てられないボタンなら false
        bool Rebind(int player, Act act, GamepadButton button);

        //! プレイヤーの、今の機器のボタンを最初の割り当てに戻します。
        //! @param  [in] player プレイヤー
        void Reset(int player);

        //! 割り当てられるキーかを返します。一休み・数字・全画面のキーとマウスは割り当てられません。
        //! @param  [in] key キー
        //! @return 割り当てられるなら true
        [[nodiscard]] static bool CanAssign(KeyCode key);

        //! 割り当てられるボタンかを返します。START は割り当てられません。
        //! @param  [in] button ボタン
        //! @return 割り当てられるなら true
        [[nodiscard]] static bool CanAssign(GamepadButton button);

        //! 機器がつながっているかを返します。
        //! @param  [in] input  入力
        //! @param  [in] device 機器
        //! @return つながっていれば true（キーボードはいつも true）
        [[nodiscard]] static bool IsConnected(const InputSystem& input, int device);

        //! 機器の名前を返します。
        //! @param  [in] device 機器
        //! @return 名前
        [[nodiscard]] static std::string DeviceName(int device);

        //! 操作の名前を返します。
        //! @param  [in] act 操作
        //! @return 名前
        [[nodiscard]] static const char* ActName(Act act);

        //! 割り当てられたボタンの名前を、すべて並べて返します。
        //! @param  [in] player プレイヤー
        //! @param  [in] act    操作
        //! @return 名前（例 "SPACE・ENTER"）
        [[nodiscard]] std::string BindingText(int player, Act act) const;

        //! 記録する文字列にします。
        //! @return 文字列
        [[nodiscard]] std::string Write() const;

        //! 記録した文字列を読みます。おかしな所があれば、すべて最初の割り当てにします。
        //! @param  [in] text 文字列
        //! @return 読めたら true
        bool Read(const std::string& text);

    private:
        //! 操作してよい人の割り当てを返します。
        [[nodiscard]] const PlayerControls& Owner() const noexcept { return m_owner == kDefault ? m_default : m_players[static_cast<std::size_t>(m_owner)]; }

        //! 操作の、先頭のボタンの名前を返します。
        [[nodiscard]] static std::string NameOf(const PlayerControls& player, Act act, bool pad);

        //! 読んでよいコントローラーかを返します。
        [[nodiscard]] bool UsesPad(Tsukino::u32 index) const noexcept { return m_anyDevice || Owner().device == static_cast<int>(index) + 1; }

        PlayerControls                       m_default;               // 最初の割り当て
        std::array<PlayerControls, kPlayers> m_players;               // プレイヤーごとの割り当て
        int                                  m_owner     = kDefault;    // 操作してよい人
        bool                                 m_anyDevice = true;        // どの機器からでも受け取るか
        bool                                 m_showsPad  = false;       // コントローラーのボタンの名前を出すか
        bool                                 m_decided   = false;       // 人が決めた割り当てか（記録から読めたか）
    };

}    // namespace LostHeritage
