namespace gamecore {
// ScrSpriteParamEnd's frame[3] (0x401A71AC `jalr v0`, a0 = its second argument): the completion
// callback _SCRStartSpriteMenuAnim stored from its a2.  The only non-zero producer is
// title_loadfile's 0x401B1B60.
inline void scrSpriteParamEndCb_linkimpl(uint32_t word, uint32_t arg) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(word)) {
    case fn::gamecore::titleLoadFileDone:  // title_loadfile's SPRITE_LOAD end callback
        ::titleLoadFileDone(static_cast<intptr_t>(static_cast<int32_t>(arg)));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("sprite-menu param-end callback", word);
}

inline void gameoverPadEventGameOverLayer(std::uintptr_t, std::uint32_t*, std::uint64_t eventFlags,
                                          std::intptr_t selectedItem);  // GAMECORE 0x4014ED00
inline void gameoverPadEventGameEndAlertLayer(std::uintptr_t, std::uint32_t*, std::uint64_t eventFlags,
                                              std::intptr_t selectedItem);  // GAMECORE 0x4014ED48

inline void chooseLangMenuCallback(uintptr_t obj, uint32_t* running, uint64_t flags,
                                   intptr_t idx);  // RETAIL GAMECORE 0x40141660, boot/boot_scripts.h
inline void title_newfile();                       // GAMECORE 0x401B1A88
inline void title_loadfile();                      // GAMECORE 0x401B1AE8
inline void title_options(std::uint64_t menuObj);  // RETAIL GAMECORE 0x401CA168, ui/title_menu_items.h
inline void title_newfile_hard();                  // GAMECORE 0x401B1AB8

inline void progressiveAlertMenuCallback(uintptr_t obj, uint32_t* work, uint64_t flags,
                                         intptr_t idx);  // RETAIL GAMECORE 0x40193A18, boot/boot_scripts.h
inline void ntscPalMenuCallback(uintptr_t obj, uint32_t* work, uint64_t flags,
                                intptr_t idx);  // RETAIL GAMECORE 0x40140F70, boot/boot_scripts.h
inline void titleMenuPadEvent(std::uintptr_t selfIn, std::uint32_t* work, std::uint64_t flags,
                              std::intptr_t idx);  // RETAIL GAMECORE 0x401C8DF8, ui/titlemenu.h
inline void pauseMenuPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                              std::intptr_t idx);  // RETAIL GAMECORE 0x40173B28, ui/pause_menu.h
inline void optionMenuPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                               std::intptr_t idx);  // RETAIL GAMECORE 0x40171FA0, ui/option.h
inline void endMessagePadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                               std::intptr_t idx);  // RETAIL GAMECORE 0x40150FF8, demo/end_message_script.h
inline void replayPauseMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                                  std::intptr_t idx);  // RETAIL GAMECORE 0x401C5980, gameflow/replay_scripts.h
inline void replayRetryMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                                  std::intptr_t idx);  // RETAIL GAMECORE 0x401C7998, gameflow/replay_scripts.h
inline void replayEndMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                                std::intptr_t idx);  // RETAIL GAMECORE 0x401C7A78, gameflow/replay_scripts.h
inline void replayInMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                               std::intptr_t idx);  // RETAIL GAMECORE 0x401C7890, gameflow/replay_scripts.h
inline void replayOverMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                                 std::intptr_t idx);  // RETAIL GAMECORE 0x401C7B68, gameflow/replay_scripts.h

inline void title_bonus(std::uintptr_t ctx);      // RETAIL GAMECORE 0x401C8CC8, ui/title_menu_items.h
inline void title_gallery(std::uintptr_t ctx);    // RETAIL GAMECORE 0x401C8928
inline void title_making(std::uint64_t menuObj);  // RETAIL GAMECORE 0x401CA228
inline void title_traler(std::uint64_t menuObj);  // RETAIL GAMECORE 0x401CA300

// partRec+0x5C: the per-part decide callback. RETAIL passes the menu object in a0 (0x40294C58); the
// PREVIEW engine set no a0 (0x4028BCF4), and its callees read none.
inline bool titleCharacterNewGame(std::uint32_t obj, bool hard);  // ui/title_character_backend.h
inline bool titleCoopDecide(std::uint32_t obj);                   // ui/title_coop_backend.h
inline bool titleRecordsDecide(std::uint32_t obj);                // ui/title_records_backend.h
inline bool titleAlbumDecide(std::uint32_t obj);                  // ui/title_records_backend.h
inline void spriteMenuPartDecideCb_linkimpl(uint32_t word, uint32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    if (titleCoopDecide(obj))  // the title list's Co-op row: its decide is the first row's
        return;
    switch (::kernel::name_registry::functionOf(word)) {
    case fn::gamecore::title_newfile:
        if (!titleCharacterNewGame(obj, false))
            title_newfile();
        return;
    case fn::gamecore::title_loadfile:
        title_loadfile();
        return;
    case fn::gamecore::title_options:
        title_options(obj);
        return;
    case fn::gamecore::title_newfile_hard:
        if (!titleCharacterNewGame(obj, true))
            title_newfile_hard();
        return;  // US_TITLE_LAYOUT2 item
    case fn::gamecore::title_bonus:
        title_bonus(obj);
        return;
    case fn::gamecore::title_gallery:
        if (!titleRecordsDecide(obj) && !titleAlbumDecide(obj))  // host rows share Gallery's decide; photo_album
            title_gallery(obj);
        return;
    case fn::gamecore::title_making:
        title_making(obj);
        return;
    case fn::gamecore::title_traler:
        title_traler(obj);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("sprite-menu part-decide callback", word);
}

// slot+0x48 / cls+0x24: the 4-argument pad-event callback
// (a0=obj, a1=cls+0x20 work, a2=cls+0x10 mask, a3=slot+0x60 menu id).
inline void spriteMenuPadEventCb_linkimpl(uint32_t word, uint32_t obj, uint32_t work, uint32_t mask, uint32_t menuId) {
    // lw sign-extends: reproduce the 64-bit views the callees receive in a2/a3.
    const uint64_t m64 = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(mask)));
    const intptr_t id = static_cast<intptr_t>(static_cast<int32_t>(menuId));
    uint32_t* w = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(work));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(word)) {
    case fn::gamecore::setEventTargetState:
        ::setEventTargetState(obj, w, m64, id);
        return;
    case fn::gamecore::timeAttackPauseMenuSelect:  // timeAttackPauseScript's a2 (RETAIL 0x401C42E8)
        ::timeAttackPauseMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::timeAttackRetryMenuSelect:
        ::timeAttackRetryMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::timeAttackEndMenuSelect:
        ::timeAttackEndMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::timeAttackOverMenuSelect:
        ::timeAttackOverMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::gameoverPadEventGameOverLayer:
        gameoverPadEventGameOverLayer(obj, w, m64, id);
        return;  // gameover, GAME_OVER layer
    case fn::gamecore::gameoverPadEventGameEndAlertLayer:
        gameoverPadEventGameEndAlertLayer(obj, w, m64, id);
        return;                                 // gameover, GAME_END_ALERT layer
    case fn::gamecore::chooseLangMenuCallback:  // chooseLangScript's a2 (0x40140EAC)
        chooseLangMenuCallback(obj, w, m64, id);
        return;
    case fn::gamecore::progressiveAlertMenuCallback:  // progressive_check_script's a2
        progressiveAlertMenuCallback(obj, w, m64, id);
        return;
    case fn::gamecore::ntscPalMenuCallback:  // chooseNTSCorPALScript's a2
        ntscPalMenuCallback(obj, w, m64, id);
        return;
    case fn::gamecore::titleMenuPadEvent:  // titlemenu's a2 in the bonus states
        titleMenuPadEvent(obj, w, m64, id);
        return;
    case fn::gamecore::pauseMenuPadEvent:  // pauseMenuScript's a2
        pauseMenuPadEvent(obj, w, m64, id);
        return;
    case fn::gamecore::optionMenuPadEvent:  // optionMenuScript's a2
        optionMenuPadEvent(obj, w, m64, id);
        return;
    case fn::gamecore::endMessagePadEvent:  // EndMessageScript's a2
        endMessagePadEvent(obj, w, m64, id);
        return;
    case fn::gamecore::replayPauseMenuSelect:  // ReplayPauseScript's a2
        replayPauseMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::replayRetryMenuSelect:  // ReplayRetryScript's a2
        replayRetryMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::replayEndMenuSelect:  // ReplayEndScript's a2
        replayEndMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::replayInMenuSelect:  // ReplayInScript's a2
        replayInMenuSelect(obj, w, m64, id);
        return;
    case fn::gamecore::replayOverMenuSelect:  // ReplayOverAlertScript's a2
        replayOverMenuSelect(obj, w, m64, id);
        return;
    default:
        ::kernel::name_registry::missingFunction("sprite-menu pad-event callback", word);
        return;
    }
}

// slot+0x4C: the 5-argument sub-menu pad-event callback
// (a0=obj, a1=cls+0x20 work, a2=cls+0x10 mask, a3=slot+0x60 menu id, t0=value/item index).
inline void spriteSubMenuPadEventCb_linkimpl(uint32_t word, uint32_t obj, uint32_t work, uint32_t mask, uint32_t menuId,
                                             uint32_t value) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(word)) {
    case fn::gamecore::nicoEntityStateDispatcher:
        nicoEntityStateDispatcher(static_cast<uint64_t>(obj), reinterpret_cast<int*>(static_cast<uintptr_t>(work)),
                                  static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(mask))),
                                  static_cast<int64_t>(static_cast<int32_t>(menuId)), value);
        return;
    default:
        ::kernel::name_registry::missingFunction("sprite-menu sub-menu callback", word);
        return;
    }
}

// initCameraSystemAndManager (GAMECORE 0x40109e68) is not defined here: gamecore/camera/camera.h is not in main.cpp's TU.

// ============================================================================
// LEG-7a: gamecore-scope forwarders for SCRSimpleExecCharaGeometry's local externs, to the manager bodies.

// ViewIntervalClip (0x4028ff60): the gamecore extern's third word is the float clip input.
float ViewIntervalClip(unsigned int charObj, long long targetObj, unsigned int v) {  // 0x4028ff60
    float fv;
    std::memcpy(&fv, &v, sizeof(float));
    return ::manager::ViewIntervalClip(charObj, static_cast<int32_t>(targetObj), fv);
}

}  // namespace gamecore
