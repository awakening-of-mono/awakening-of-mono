// hide_hud and hud_size (PC upgrades, GsVramBackend::hideHud / hudSize): the gauges are the draws of the
// player's, the colossus's and the Time Attack timer's script objects, told apart by the running thread's
// entry, so the faithful bodies still run and step their state. What they draw from aom_coopDownHud
// (popups, markers, the down countdown) is not a gauge. Split screen: each half's pass is its own gauge.
namespace gamecore {
inline int aom_hudElementOfEntry(const void* e) {
    if (e == reinterpret_cast<const void*>(&hostEntry_playerlifebar_script) ||
        e == reinterpret_cast<const void*>(&hostEntry_spriteselweapon))
        return 0;
    if (e == reinterpret_cast<const void*>(&hostEntry_bosslifebar_script))
        return 1;
    if (e == reinterpret_cast<const void*>(&hostEntry_timeAttackTimeScript))
        return 2;
    return -1;
}
}  // namespace gamecore

extern "C" int aom_hudElementNow() {
    if (::kernel::GsVramBackend::hudExempt() != 0)
        return -1;
    const auto& th = ::kernel::platform::getKernelPlatform().threading;
    const int i = th.currentThread;
    if (i <= 0 || i >= ::kernel::platform::MAX_THREADS || !th.threads[i].active)
        return -1;
    const int e = ::gamecore::aom_hudElementOfEntry(th.threads[i].entry);
    return e < 0 ? -1 : e + (::kernel::platform::coop::view().otherView ? 3 : 0);
}
extern "C" bool aom_hudHiddenNow() {
    return ::kernel::getGsVramBackend().hideHud && aom_hudElementNow() >= 0;
}

// Photo mode's HUD (photo_view.h): the gauges' threads, the weapon sight and the caption tasks (hints and captions,
// ui/caption_display.h), whose draws gs_path1_backend.h keeps from each tick for the photo frames.
extern "C" bool aom_photoHudSourceNow() {
    const auto& th = ::kernel::platform::getKernelPlatform().threading;
    const int i = th.currentThread;
    if (i <= 0 || i >= ::kernel::platform::MAX_THREADS || !th.threads[i].active)
        return false;
    const void* const e = th.threads[i].entry;
    return ::gamecore::aom_hudElementOfEntry(e) >= 0 ||
           e == reinterpret_cast<const void*>(&::gamecore::hostEntry_spriteweaponsight) ||
           e == reinterpret_cast<const void*>(&::gamecore::aom_hostEntry_st_dispcaption) ||
           e == reinterpret_cast<const void*>(&::gamecore::aom_hostEntry_st_dispcaptiontable) ||
           e == reinterpret_cast<const void*>(&::gamecore::aom_hostEntry_waitSheetAndShowCaption);
}
