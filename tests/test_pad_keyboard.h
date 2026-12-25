// The keyboard beside a pad on port 0, as Steam's desktop layout gives a Steam Deck's buttons: a key that comes with a
// pad button is the pad's press, and does not make the keyboard the shown device.
namespace pad_keyboard_test {

inline void run() {
    printf("\n=== Pad and keyboard on one port ===\n");
    namespace kb = ::kernel::bindings;
    namespace PB = ::kernel::PadButton;
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    TEST("a virtual pad opens");
    const bool init = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;
    const int index = init ? SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                                       SDL_CONTROLLER_BUTTON_MAX, 0)
                           : -1;
    SDL_GameController* const pad = index >= 0 ? SDL_GameControllerOpen(index) : nullptr;
    CHECK(pad != nullptr, SDL_GetError());
    if (pad == nullptr)
        return;
    SDL_Joystick* const joy = SDL_GameControllerGetJoystick(pad);
    Uint8* const keys = const_cast<Uint8*>(SDL_GetKeyboardState(nullptr));
    kernel::PadSystem sys;
    auto poll = [&](bool a, bool enter) {
        SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_A, a ? 1 : 0);
        SDL_GameControllerUpdate();
        keys[SDL_SCANCODE_RETURN] = enter ? 1 : 0;
        sys.pollSDL2(0, pad);
        return (sys.rawButtons(0) & PB::CROSS) == 0;  // 0 is pressed
    };
    poll(false, false);

    TEST("Enter alone shows the keyboard");
    kb::lastDeviceCell() = kb::kDevicePad;
    bool down = poll(false, true);
    CHECK(down && kb::lastDevice() == kb::kDeviceKeyboardMouse, "Cross up, or the pad still shown");

    TEST("A pressed over a held Enter shows the pad");
    down = poll(true, true);
    CHECK(down && kb::lastDevice() == kb::kDevicePad, "the keyboard is still shown");
    poll(false, false);

    TEST("A, then Enter a frame later: one press, pad shown");
    std::string seen;
    for (const auto& [a, enter] : {std::pair{true, false}, {true, true}, {true, true}, {false, true}, {false, false}}) {
        seen += poll(a, enter) ? '1' : '0';
        seen += kb::lastDevice() == kb::kDevicePad ? 'p' : 'k';
    }
    CHECK(seen == "1p1p1p1p0p", seen.c_str());

    TEST("Enter after the pad is let go shows the keyboard");
    poll(false, true);
    CHECK(kb::lastDevice() == kb::kDeviceKeyboardMouse, "the pad is still shown");
    poll(false, false);

    SDL_GameControllerClose(pad);
    SDL_JoystickDetachVirtual(index);
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

}  // namespace pad_keyboard_test
