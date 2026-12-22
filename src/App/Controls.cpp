//----------------------------------------------------------------------------
//! @file   Controls.cpp
//! @brief  だれが、どの機器の、どのボタンで操作するかの実装
//----------------------------------------------------------------------------
#include "App/Controls.hpp"

#include <Tsukino/Core/Input/InputNames.hpp>

#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>

// 名前空間 : LostHeritage
namespace LostHeritage {
    using Tsukino::i32;
    using Tsukino::u32;
    using Tsukino::Input::GamepadButton;
    using Tsukino::Input::InputBinding;
    using Tsukino::Input::InputDevice;
    using Tsukino::Input::InputSystem;
    using Tsukino::Input::KeyCode;
    using Tsukino::Input::kMaxGamepads;

    namespace {
        constexpr int kVersion = 1;    // 記録の形式の番号

        //----------------------------------------------------------------------------
        //! 最初の割り当てを作ります。
        //! @return 割り当て
        //----------------------------------------------------------------------------
        PlayerControls MakeDefault() {
            PlayerControls made;
            const auto     set = [&](Act act, std::vector<KeyCode> keys, std::vector<GamepadButton> buttons) {
                made.bindings[static_cast<std::size_t>(act)] = InputBinding{std::move(keys), std::move(buttons), 0};
            };
            set(Act::Decide, {KeyCode::Space, KeyCode::Enter}, {GamepadButton::A});
            set(Act::Back, {KeyCode::Backspace}, {GamepadButton::B});
            set(Act::Up, {KeyCode::Up, KeyCode::W}, {GamepadButton::DPadUp, GamepadButton::LeftStickUp});
            set(Act::Down, {KeyCode::Down, KeyCode::S}, {GamepadButton::DPadDown, GamepadButton::LeftStickDown});
            set(Act::Left, {KeyCode::Left, KeyCode::A}, {GamepadButton::DPadLeft, GamepadButton::LeftStickLeft});
            set(Act::Right, {KeyCode::Right, KeyCode::D}, {GamepadButton::DPadRight, GamepadButton::LeftStickRight});
            set(Act::Prev, {KeyCode::Q}, {GamepadButton::LeftShoulder});
            set(Act::Next, {KeyCode::E}, {GamepadButton::RightShoulder});
            set(Act::Overview, {KeyCode::Tab}, {GamepadButton::Y});
            set(Act::Speed, {KeyCode::F}, {GamepadButton::X});
            return made;
        }

        //----------------------------------------------------------------------------
        //! 操作に1つだけ割り当て、ほかの操作と重なった分を入れ替えます。
        //! @param  [in,out] player 割り当て
        //! @param  [in]     act    操作
        //! @param  [in]     value  キーかボタン
        //! @param  [in]     member InputBinding のうち、変える並び
        //----------------------------------------------------------------------------
        template <class TValue>
        void Swap(PlayerControls& player, Act act, TValue value, std::vector<TValue> InputBinding::*member) {
            auto&        changed = player.bindings[static_cast<std::size_t>(act)].*member;
            const TValue before  = changed.front();
            changed.assign(1, value);
            for(std::size_t i = 0; i < kActCount; ++i) {
                auto& other = player.bindings[i].*member;
                if(&other == &changed)
                    continue;
                std::erase(other, value);
                if(other.empty())
                    other.push_back(before);    // ほかに押す物が無くなった操作には、元のボタンを渡す
            }
        }

        //----------------------------------------------------------------------------
        //! 並びを文字列に書きます。
        //! @param  [in,out] stream 書く先
        //! @param  [in]     values 並び
        //----------------------------------------------------------------------------
        template <class TValue>
        void WriteList(std::ostream& stream, const std::vector<TValue>& values) {
            stream << ' ' << values.size();
            for(const TValue value : values) stream << ' ' << static_cast<int>(value);
        }

        //----------------------------------------------------------------------------
        //! 並びを文字列から読みます。
        //! @param  [in,out] stream 読む元
        //! @param  [out]    values 並び
        //! @return 数も中身も正しければ true
        //----------------------------------------------------------------------------
        template <class TValue>
        bool ReadList(std::istream& stream, std::vector<TValue>& values) {
            int count = 0;
            if(!(stream >> count) || count < 1 || count > 4)
                return false;
            values.clear();
            for(int i = 0; i < count; ++i) {
                int value = 0;
                if(!(stream >> value) || value < 0 || value > 255 || !Controls::CanAssign(static_cast<TValue>(value)))
                    return false;
                values.push_back(static_cast<TValue>(value));
            }
            return true;
        }
    }    // namespace

    //----------------------------------------------------------------------------
    //! 最初の割り当てで作ります。
    //----------------------------------------------------------------------------
    Controls::Controls()
        : m_default(MakeDefault()) {
        m_players.fill(m_default);
    }

    //----------------------------------------------------------------------------
    //! ゲームで使う割り当てを返します。
    //----------------------------------------------------------------------------
    Controls& Controls::Get() {
        static Controls controls;
        return controls;
    }

    //----------------------------------------------------------------------------
    //! 操作してよい人を決めます。
    //----------------------------------------------------------------------------
    void Controls::SetOwner(int player, bool anyDevice) {
        m_owner     = player >= 0 && player < kPlayers ? player : kDefault;
        m_anyDevice = anyDevice;
    }

    //----------------------------------------------------------------------------
    //! 画面に出すボタンの名前を合わせます。
    //----------------------------------------------------------------------------
    bool Controls::Refresh(const InputSystem& input) {
        const bool before = m_showsPad;
        m_showsPad        = m_anyDevice ? input.GetLastInputDevice() == InputDevice::Gamepad : Owner().device > 0;
        return before != m_showsPad;
    }

    //----------------------------------------------------------------------------
    //! 押された瞬間かを返します。
    //----------------------------------------------------------------------------
    bool Controls::IsPressed(const InputSystem& input, Act act) const {
        const InputBinding& binding = Owner().bindings[static_cast<std::size_t>(act)];
        if(UsesKeyboard()) {
            if(act == Act::Back && input.IsKeyPressed(KeyCode::RButton))
                return true;
            if(std::any_of(binding.keys.begin(), binding.keys.end(), [&](KeyCode key) { return input.IsKeyPressed(key); }))
                return true;
        }
        for(u32 i = 0; i < kMaxGamepads; ++i) {
            if(UsesPad(i) && std::any_of(binding.buttons.begin(), binding.buttons.end(), [&](GamepadButton button) { return input.GetGamepad(i).IsButtonPressed(button); }))
                return true;
        }
        return false;
    }

    //----------------------------------------------------------------------------
    //! 押されているかを返します。
    //----------------------------------------------------------------------------
    bool Controls::IsDown(const InputSystem& input, Act act) const {
        const InputBinding& binding = Owner().bindings[static_cast<std::size_t>(act)];
        if(UsesKeyboard() && std::any_of(binding.keys.begin(), binding.keys.end(), [&](KeyCode key) { return input.IsKeyDown(key); }))
            return true;
        for(u32 i = 0; i < kMaxGamepads; ++i) {
            if(UsesPad(i) && std::any_of(binding.buttons.begin(), binding.buttons.end(), [&](GamepadButton button) { return input.GetGamepad(i).IsButtonDown(button); }))
                return true;
        }
        return false;
    }

    //----------------------------------------------------------------------------
    //! 決める操作か、左クリックの瞬間かを返します。
    //----------------------------------------------------------------------------
    bool Controls::IsTapped(const InputSystem& input) const {
        return IsPressed(input, Act::Decide) || (UsesKeyboard() && input.IsKeyPressed(KeyCode::LButton));
    }

    //----------------------------------------------------------------------------
    //! 決める操作か、左クリックが続いているかを返します。
    //----------------------------------------------------------------------------
    bool Controls::IsHeld(const InputSystem& input) const {
        return IsDown(input, Act::Decide) || (UsesKeyboard() && input.IsKeyDown(KeyCode::LButton));
    }

    //----------------------------------------------------------------------------
    //! 一休みの操作の瞬間かを返します。
    //----------------------------------------------------------------------------
    bool Controls::IsPausePressed(const InputSystem& input) {
        return input.IsKeyPressed(KeyCode::Escape) || input.IsButtonPressed(GamepadButton::Start);
    }

    //----------------------------------------------------------------------------
    //! 引いたり寄ったりする量を、右スティックから読みます。
    //----------------------------------------------------------------------------
    float Controls::Zoom(const InputSystem& input) const {
        float zoom = 0.0f;
        for(u32 i = 0; i < kMaxGamepads; ++i) {
            const float tilt = float(input.GetGamepad(i).GetRightStick().y);
            if(UsesPad(i) && std::abs(tilt) > std::abs(zoom))
                zoom = tilt;
        }
        return zoom;
    }

    //----------------------------------------------------------------------------
    //! 上下左右に当たるボタンの名前を、まとめて返します。
    //----------------------------------------------------------------------------
    std::string Controls::MoveName() const {
        std::string name;
        bool        same = true;
        for(const Act act : {Act::Up, Act::Left, Act::Down, Act::Right}) {
            const InputBinding &mine = Owner().bindings[static_cast<std::size_t>(act)], &first = m_default.bindings[static_cast<std::size_t>(act)];
            same = same && (m_showsPad ? mine.buttons == first.buttons : mine.keys == first.keys);
            name += Name(act);
        }
        return same ? (m_showsPad ? "十字キー" : "WASD・矢印") : name;
    }

    //----------------------------------------------------------------------------
    //! つながっているコントローラーを順に渡します。
    //----------------------------------------------------------------------------
    void Controls::AssignDevices(const InputSystem& input) {
        if(m_decided)
            return;
        int device = 0;
        for(int player = 1; player < kPlayers; ++player) {
            do ++device;
            while(device < kDevices && !IsConnected(input, device));
            SetDevice(player, device < kDevices ? device : 0);
        }
    }

    //----------------------------------------------------------------------------
    //! 操作のキーを変えます。
    //----------------------------------------------------------------------------
    bool Controls::Rebind(int player, Act act, KeyCode key) {
        if(!CanAssign(key))
            return false;
        Swap(m_players[static_cast<std::size_t>(player)], act, key, &InputBinding::keys);
        return true;
    }

    //----------------------------------------------------------------------------
    //! 操作のボタンを変えます。
    //----------------------------------------------------------------------------
    bool Controls::Rebind(int player, Act act, GamepadButton button) {
        if(!CanAssign(button))
            return false;
        Swap(m_players[static_cast<std::size_t>(player)], act, button, &InputBinding::buttons);
        return true;
    }

    //----------------------------------------------------------------------------
    //! 今の機器のボタンを最初の割り当てに戻します。
    //----------------------------------------------------------------------------
    void Controls::Reset(int player) {
        PlayerControls& changed = m_players[static_cast<std::size_t>(player)];
        for(std::size_t i = 0; i < kActCount; ++i) {
            if(changed.device == 0)
                changed.bindings[i].keys = m_default.bindings[i].keys;
            else
                changed.bindings[i].buttons = m_default.bindings[i].buttons;
        }
    }

    //----------------------------------------------------------------------------
    //! 割り当てられるキーかを返します。
    //----------------------------------------------------------------------------
    bool Controls::CanAssign(KeyCode key) {
        const bool mouse  = key == KeyCode::LButton || key == KeyCode::RButton || key == KeyCode::MButton;
        const bool number = key >= KeyCode::D0 && key <= KeyCode::D9;
        // 名前の無いキーは、画面に出せないので受け取らない
        return !mouse && !number && key != KeyCode::Escape && key != KeyCode::F11 && *Tsukino::Input::GetKeyDisplayName(key) != '\0';
    }

    //----------------------------------------------------------------------------
    //! 割り当てられるボタンかを返します。
    //----------------------------------------------------------------------------
    bool Controls::CanAssign(GamepadButton button) {
        return button < GamepadButton::Count && button != GamepadButton::Start;
    }

    //----------------------------------------------------------------------------
    //! 機器がつながっているかを返します。
    //----------------------------------------------------------------------------
    bool Controls::IsConnected(const InputSystem& input, int device) {
        return device == 0 || input.GetGamepad(static_cast<u32>(device - 1)).IsConnected();
    }

    //----------------------------------------------------------------------------
    //! 機器の名前を返します。
    //----------------------------------------------------------------------------
    std::string Controls::DeviceName(int device) {
        return device == 0 ? "キーボード・マウス" : "コントローラー" + std::to_string(device);
    }

    //----------------------------------------------------------------------------
    //! 操作の名前を返します。
    //----------------------------------------------------------------------------
    const char* Controls::ActName(Act act) {
        constexpr const char* kNames[kActCount] = {"決める・サイコロ", "戻る", "上", "下", "左", "右", "前の旗・項目", "次の旗・項目", "世界を見渡す", "早送り・CPU の速さ"};
        return kNames[static_cast<std::size_t>(act)];
    }

    //----------------------------------------------------------------------------
    //! 操作の、先頭のボタンの名前を返します。
    //----------------------------------------------------------------------------
    std::string Controls::NameOf(const PlayerControls& player, Act act, bool pad) {
        return Tsukino::Input::GetBindingDisplayName(player.bindings[static_cast<std::size_t>(act)], pad ? InputDevice::Gamepad : InputDevice::KeyboardMouse);
    }

    //----------------------------------------------------------------------------
    //! 割り当てられたボタンの名前を、すべて並べて返します。
    //----------------------------------------------------------------------------
    std::string Controls::BindingText(int player, Act act) const {
        const PlayerControls& shown   = Player(player);
        const InputBinding&   binding = shown.bindings[static_cast<std::size_t>(act)];
        std::string           text;
        const auto            add = [&](const char* name) { text += (text.empty() ? "" : "・") + std::string(name); };
        if(shown.device == 0) {
            for(const KeyCode key : binding.keys) add(Tsukino::Input::GetKeyDisplayName(key));
        } else {
            for(const GamepadButton button : binding.buttons) add(Tsukino::Input::GetGamepadButtonDisplayName(button));
        }
        return text;
    }

    //----------------------------------------------------------------------------
    //! 記録する文字列にします。1行目は版、続く行はプレイヤーごとに、機器と、操作ごとのキーとボタンの番号です。
    //----------------------------------------------------------------------------
    std::string Controls::Write() const {
        std::ostringstream stream;
        stream << kVersion << '\n';
        for(const PlayerControls& player : m_players) {
            stream << player.device;
            for(const InputBinding& binding : player.bindings) {
                WriteList(stream, binding.keys);
                WriteList(stream, binding.buttons);
            }
            stream << '\n';
        }
        return stream.str();
    }

    //----------------------------------------------------------------------------
    //! 記録した文字列を読みます。
    //----------------------------------------------------------------------------
    bool Controls::Read(const std::string& text) {
        std::istringstream                   stream(text);
        std::array<PlayerControls, kPlayers> read;
        int                                  version = 0;
        bool                                 ok      = (stream >> version) && version == kVersion;
        for(PlayerControls& player : read) {
            ok = ok && (stream >> player.device) && player.device >= 0 && player.device < kDevices;
            for(InputBinding& binding : player.bindings) ok = ok && ReadList(stream, binding.keys) && ReadList(stream, binding.buttons);
        }
        if(ok)
            m_players = std::move(read);
        else
            m_players.fill(m_default);
        m_decided = ok;
        return ok;
    }

}    // namespace LostHeritage
