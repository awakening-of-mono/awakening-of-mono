#pragma once

#if AOM_DEBUG_TOOLS
inline bool aom_opflowWatchdog(const char* loopName, unsigned long& iter) {
    static long limit = -2;  // -2 = unread; -1 = disabled
    if (limit == -2) {
        const char* e = AOM_DBG_PARAM("AOM_OPFLOW_WATCHDOG");
        limit = (e && e[0]) ? std::atol(e) : -1;
    }
    ++iter;
    if (limit <= 0)
        return false;  // disabled -> never break (faithful)
    if (iter == 1 || (iter % 60u) == 0u)
        SDL_Log("[st_opflow][watchdog] '%s' waiting: iter=%lu (bit not yet raised by child scriptDef)", loopName, iter);
    if (static_cast<long>(iter) >= limit) {
        SDL_Log("[st_opflow][watchdog] '%s' DEADLOCK after %lu iters (limit=%ld) -> breaking (child scriptDef "
                "did NOT raise the event bit; the title NICO scriptDef is not resident/dispatched)",
                loopName, iter, limit);
        return true;
    }
    return false;
}
#else
inline bool aom_opflowWatchdog(const char*, unsigned long&) {
    return false;
}
#endif
