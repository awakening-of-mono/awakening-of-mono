#pragma once

// Exact port of garbageNtoCallBack (PREVIEW MANAGER 0x4027F318)
// UPGRADED: mods -- garbageNtoCallBack is hookable
// a1 is the new block address (the delay slot of 0x4027F324 writes s0 only).
inline void garbageNtoCallBack(int32_t obj, int32_t newAddr) {
    AOM_MOD_HOOK(garbageNtoCallBack, obj, newAddr);
    ::kernel::isysMoveModuleObj(obj, newAddr);  // 4027f324
    const uint32_t desc = ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<uint32_t>(obj))->ntoHeader;
    const uint32_t work = ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(desc)->clutRecord;            // 4027f334
    ::kernel::ps2mem::ps2ptr<::manager::TexClutRecord>(work)->texObject = static_cast<uint32_t>(obj);  // 4027f338
}
