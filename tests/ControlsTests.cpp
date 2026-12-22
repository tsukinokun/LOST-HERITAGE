//----------------------------------------------------------------------------
//! @file   ControlsTests.cpp
//! @brief  操作の割り当てのテスト（コントローラーは SDL の仮想の物を使う）
//----------------------------------------------------------------------------
#include "App/Controls.hpp"

#include <Tsukino/Core/Testing/UnitTest.hpp>

#include <SDL3/SDL.h>

using LostHeritage::Act;
using LostHeritage::Controls;
using Tsukino::Input::GamepadButton;
using Tsukino::Input::InputSystem;
using Tsukino::Input::KeyCode;

namespace {
    //! 1フレーム進めてから、キーを押した状態にします。
    void Press(InputSystem& input, KeyCode key) {
        input.ClearAllKeys();
        input.Update();
        input.SetKeyState(key, true);
    }
}    // namespace

TEST(ControlsReadOnlyTheOwnersDevice) {
    InputSystem input;
    Controls    controls;
    controls.SetDevice(1, 2);

    Press(input, KeyCode::Space);
    controls.SetOwner(0, false);
    CHECK(controls.UsesKeyboard() && controls.IsPressed(input, Act::Decide) && controls.IsTapped(input) && !controls.IsPressed(input, Act::Back));
    controls.SetOwner(1, false);
    CHECK(!controls.UsesKeyboard() && !controls.IsPressed(input, Act::Decide) && !controls.IsHeld(input));
    controls.SetOwner(1, true);
    CHECK(controls.UsesKeyboard() && controls.IsPressed(input, Act::Decide));

    // マウスも、キーボードの人の番だけ
    Press(input, KeyCode::RButton);
    controls.SetOwner(0, false);
    CHECK(controls.IsPressed(input, Act::Back));
    controls.SetOwner(1, false);
    CHECK(!controls.IsPressed(input, Act::Back));

    // 一休みは、だれの番でも
    Press(input, KeyCode::Escape);
    CHECK(Controls::IsPausePressed(input));
}

TEST(ControlsReadTheAssignedGamepad) {
    InputSystem input;
    input.PollGamepads(2.0f, true);
    if(input.IsAnyGamepadConnected()) {
        std::printf("  skipped: a real gamepad is connected\n");
        return;
    }
    const auto attach = [] {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type     = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes    = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        return SDL_AttachVirtualJoystick(&desc);
    };
    const SDL_JoystickID ids[2] = {attach(), attach()};
    SDL_PumpEvents();
    input.PollGamepads(2.0f, true);
    CHECK(Controls::IsConnected(input, 1) && Controls::IsConnected(input, 2) && !Controls::IsConnected(input, 3));

    // 初めは、2人目から順にコントローラーを持つ。足りなければキーボード
    Controls controls;
    controls.AssignDevices(input);
    CHECK(controls.Player(0).device == 0 && controls.Player(1).device == 1 && controls.Player(2).device == 2 && controls.Player(3).device == 0);

    SDL_Joystick* second = SDL_OpenJoystick(ids[1]);
    SDL_SetJoystickVirtualButton(second, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    input.PollGamepads(0.1f, true);
    controls.SetOwner(1, false);
    controls.Refresh(input);
    CHECK(!controls.IsPressed(input, Act::Decide) && controls.ShowsPad() && controls.Name(Act::Decide) == "A");
    controls.SetOwner(2, false);
    CHECK(controls.IsPressed(input, Act::Decide) && controls.IsHeld(input));
    controls.SetOwner(0, false);
    controls.Refresh(input);
    CHECK(!controls.IsPressed(input, Act::Decide) && !controls.ShowsPad());

    // 割り当てを変えると、そのボタンで動く
    CHECK(controls.Rebind(2, Act::Back, GamepadButton::A));
    controls.SetOwner(2, false);
    CHECK(controls.IsPressed(input, Act::Back) && !controls.IsPressed(input, Act::Decide));

    SDL_CloseJoystick(second);
    for(const SDL_JoystickID id : ids) SDL_DetachVirtualJoystick(id);
    input.PollGamepads(2.0f, true);
}

TEST(ControlsSwapOverlappingKeys) {
    Controls controls;
    CHECK(controls.BindingText(0, Act::Decide) == "SPACE・ENTER");
    // Q は前の旗に使っているので、入れ替わる
    CHECK(controls.Rebind(0, Act::Decide, KeyCode::Q));
    CHECK(controls.BindingText(0, Act::Decide) == "Q" && controls.BindingText(0, Act::Prev) == "SPACE");
    // 2つあるうちの1つを取っても、もう1つが残る
    CHECK(controls.Rebind(0, Act::Speed, KeyCode::W));
    CHECK(controls.BindingText(0, Act::Speed) == "W" && controls.Player(0).bindings[static_cast<std::size_t>(Act::Up)].keys.size() == 1);
    // ほかの人の割り当ては変わらない
    CHECK(controls.BindingText(1, Act::Decide) == "SPACE・ENTER");

    CHECK(!controls.Rebind(0, Act::Decide, KeyCode::Escape) && !controls.Rebind(0, Act::Decide, KeyCode::D1) && !controls.Rebind(0, Act::Decide, KeyCode::LButton));
    CHECK(!controls.Rebind(0, Act::Decide, GamepadButton::Start));
    controls.Reset(0);
    CHECK(controls.BindingText(0, Act::Decide) == "SPACE・ENTER" && controls.BindingText(0, Act::Speed) == "F");
}

TEST(ControlsSurviveSaving) {
    Controls controls;
    controls.SetDevice(1, 3);
    controls.Rebind(1, Act::Decide, GamepadButton::X);
    controls.Rebind(0, Act::Back, KeyCode::Z);
    const std::string text = controls.Write();

    Controls loaded;
    CHECK(loaded.Read(text) && loaded.Write() == text);
    CHECK(loaded.Player(1).device == 3 && loaded.BindingText(1, Act::Decide) == "X" && loaded.BindingText(0, Act::Back) == "Z");
    // 人が決めた割り当ては、つなぎ方で変えない
    InputSystem input;
    loaded.AssignDevices(input);
    CHECK(loaded.Player(1).device == 3);

    // 壊れていれば、すべて最初の割り当てに戻る
    const std::string first = Controls().Write();
    for(const std::string& broken : {std::string(), std::string("broken"), text.substr(0, text.size() / 2), "9" + text.substr(1), "1\n7" + text.substr(3)}) {
        Controls other;
        other.SetDevice(0, 2);
        CHECK(!other.Read(broken) && other.Write() == first);
    }
}
