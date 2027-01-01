// Which SDL driver takes which pad on Windows, and that each pad is listed once and works (exit 0 on a pass).
// The answers XInput, Raw Input, DirectInput and Windows.Gaming.Input give are faked by patching this exe's import
// table, so SDL's own code runs as it does with the pad attached. The pads below are modelled on what each kind of
// driver reports, not recorded from the devices. Not covered: a pad attached later, rumble, a real driver.
#include "../src/kernel/pad/pad_devices_backend.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>

#include <cfgmgr32.h>
#include <dinput.h>
#include <objbase.h>
#include <roapi.h>
#include <windows.gaming.input.h>
#include <winstring.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Pad {
    const char* name;
    WORD vid, pid;        // the pad's own, which XInput and Windows.Gaming.Input report
    WORD hidVid, hidPid;  // its HID device's, which DirectInput and Raw Input report
    bool ig;              // an "IG_" HID device: an XInput pad
    bool xinputDead;      // XInput lists it but its state never changes
    bool xinputHid;       // XInput reports the HID device's VID/PID in place of the pad's own
};
std::vector<Pad> g_pads;
int g_down = -1;  // the pad whose A is held

std::string hidPath(size_t i) {
    const Pad& p = g_pads[i];
    char b[200];
    std::snprintf(b, sizeof b,
                  "\\\\?\\HID#VID_%04X&PID_%04X%s#%zu&2c203035&2&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}", p.hidVid,
                  p.hidPid, p.ig ? "&IG_00" : "", i);
    return b;
}

// The real entries, kept because a call from this file goes through the patched table too.
decltype(&GetProcAddress) g_realGetProc;
decltype(&CoCreateInstance) g_realCoCreate;

// ---- COM objects as bare vtables ----

struct Obj {
    void** vt;
    int pad;
    const void* kind;
};
HRESULT __stdcall notImpl() {
    return E_NOTIMPL;
}
ULONG __stdcall one(Obj*) {
    return 1;
}
struct Vtable {
    void* f[64];
    Vtable(std::initializer_list<std::pair<int, void*>> l) {
        for (void*& p : f)
            p = reinterpret_cast<void*>(&notImpl);
        f[1] = f[2] = reinterpret_cast<void*>(&one);
        for (const auto& [i, p] : l)
            f[i] = p;
    }
};
template <class F> void* fp(F f) {
    return reinterpret_cast<void*>(f);
}

// ---- XInput ----

int xinputPad(DWORD user) {
    for (size_t i = 0; i < g_pads.size(); ++i)
        if (g_pads[i].ig && user-- == 0)
            return static_cast<int>(i);
    return -1;
}
#pragma pack(push, 1)
struct Caps {
    BYTE type, subType;
    WORD flags;
    BYTE rest[16];
    WORD vid, pid, version, unk1;
    DWORD unk2;
};
struct XState {
    DWORD packet;
    WORD buttons;
    BYTE lt, rt;
    SHORT axes[4];
};
#pragma pack(pop)
DWORD WINAPI xGetCaps(DWORD user, DWORD, void* out) {
    if (xinputPad(user) < 0)
        return ERROR_DEVICE_NOT_CONNECTED;
    std::memset(out, 0, 20);
    static_cast<BYTE*>(out)[0] = 1;
    static_cast<BYTE*>(out)[1] = 1;
    return ERROR_SUCCESS;
}
DWORD WINAPI xGetCapsEx(DWORD, DWORD user, DWORD, Caps* out) {
    const int i = xinputPad(user);
    if (i < 0)
        return ERROR_DEVICE_NOT_CONNECTED;
    *out = Caps{};
    out->type = out->subType = 1;
    out->vid = g_pads[i].xinputHid ? g_pads[i].hidVid : g_pads[i].vid;
    out->pid = g_pads[i].xinputHid ? g_pads[i].hidPid : g_pads[i].pid;
    return ERROR_SUCCESS;
}
DWORD WINAPI xGetState(DWORD user, XState* out) {
    static DWORD s_packet = 0;
    const int i = xinputPad(user);
    if (i < 0)
        return ERROR_DEVICE_NOT_CONNECTED;
    *out = XState{};
    out->packet = g_pads[i].xinputDead ? 1 : ++s_packet;
    out->buttons = !g_pads[i].xinputDead && g_down == i ? 0x1000 : 0;
    return ERROR_SUCCESS;
}
DWORD WINAPI xSetState(DWORD user, void*) {
    return xinputPad(user) < 0 ? ERROR_DEVICE_NOT_CONNECTED : ERROR_SUCCESS;
}
DWORD WINAPI xBattery(DWORD, BYTE, void*) {
    return ERROR_DEVICE_NOT_CONNECTED;
}

// ---- Raw Input and the device tree ----

UINT WINAPI rawList(PRAWINPUTDEVICELIST list, PUINT count, UINT) {
    const UINT n = static_cast<UINT>(g_pads.size());
    if (list == nullptr) {
        *count = n;
        return 0;
    }
    for (UINT i = 0; i < n; ++i)
        list[i] = {reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(i + 1)), RIM_TYPEHID};
    return n;
}
UINT WINAPI rawInfo(HANDLE dev, UINT what, LPVOID data, PUINT size) {
    const size_t i = reinterpret_cast<ULONG_PTR>(dev) - 1;
    if (i >= g_pads.size())
        return static_cast<UINT>(-1);
    if (what == RIDI_DEVICENAME) {
        const std::string s = hidPath(i);
        if (data != nullptr)
            std::memcpy(data, s.c_str(), s.size() + 1);
        *size = static_cast<UINT>(s.size() + 1);
        return *size;
    }
    if (what != RIDI_DEVICEINFO)
        return static_cast<UINT>(-1);
    RID_DEVICE_INFO* const r = static_cast<RID_DEVICE_INFO*>(data);
    r->dwType = RIM_TYPEHID;
    r->hid = {g_pads[i].hidVid, g_pads[i].hidPid, 0, 1, 5};
    return sizeof(RID_DEVICE_INFO);
}
// A device node is the pad's index + 1, its parent (the USB device, with the pad's own VID/PID) + 101.
CONFIGRET WINAPI cmLocate(PDEVINST out, DEVINSTID_A id, ULONG) {
    for (size_t i = 0; i < g_pads.size(); ++i) {
        const std::string tail = "\\" + std::to_string(i) + "&2c203035";
        if (std::strstr(id, tail.c_str()) != nullptr) {
            *out = static_cast<DEVINST>(i + 1);
            return CR_SUCCESS;
        }
    }
    return CR_NO_SUCH_DEVNODE;
}
CONFIGRET WINAPI cmParent(PDEVINST out, DEVINST dev, ULONG) {
    if (dev > 100)
        return CR_NO_SUCH_DEVNODE;
    *out = dev + 100;
    return CR_SUCCESS;
}
CONFIGRET WINAPI cmId(DEVINST dev, PSTR out, ULONG len, ULONG) {
    const Pad& p = g_pads[dev - 101];
    std::snprintf(out, len, "USB\\VID_%04X&PID_%04X\\5&1", p.vid, p.pid);
    return CR_SUCCESS;
}

// ---- DirectInput ----

HRESULT __stdcall diProperty(Obj* o, REFGUID prop, DIPROPHEADER* h) {
    const ULONG_PTR which = reinterpret_cast<ULONG_PTR>(&prop);
    if (which == 12) {  // DIPROP_GUIDANDPATH
        const std::string s = hidPath(o->pad);
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, reinterpret_cast<DIPROPGUIDANDPATH*>(h)->wszPath, MAX_PATH);
        return DI_OK;
    }
    if (which == 14) {  // DIPROP_PRODUCTNAME
        MultiByteToWideChar(CP_UTF8, 0, g_pads[o->pad].name, -1, reinterpret_cast<DIPROPSTRING*>(h)->wsz, MAX_PATH);
        return DI_OK;
    }
    if (which == 24) {  // DIPROP_VIDPID
        reinterpret_cast<DIPROPDWORD*>(h)->dwData = MAKELONG(g_pads[o->pad].hidVid, g_pads[o->pad].hidPid);
        return DI_OK;
    }
    return E_NOTIMPL;
}
Vtable g_diDeviceVt{{5, fp(&diProperty)}};
Obj g_diDevice[8];
HRESULT __stdcall diCreate(Obj*, REFGUID guid, void** out, void*) {
    if (guid.Data1 >= g_pads.size())
        return E_FAIL;
    g_diDevice[guid.Data1] = {g_diDeviceVt.f, static_cast<int>(guid.Data1), nullptr};
    *out = &g_diDevice[guid.Data1];
    return DI_OK;
}
HRESULT __stdcall diEnum(Obj*, DWORD, BOOL(CALLBACK* cb)(const void*, void*), void* ctx, DWORD) {
    for (size_t i = 0; i < g_pads.size(); ++i) {
        DIDEVICEINSTANCEW d{};
        d.dwSize = sizeof d;
        d.guidInstance.Data1 = static_cast<unsigned long>(i);
        d.dwDevType = DIDEVTYPE_HID | DI8DEVTYPE_GAMEPAD;
        if (cb(&d, ctx) == DIENUM_STOP)
            break;
    }
    return DI_OK;
}
HRESULT __stdcall ok() {
    return S_OK;
}
Vtable g_diVt{{3, fp(&diCreate)}, {4, fp(&diEnum)}, {7, fp(&ok)}};
Obj g_di{g_diVt.f, 0, nullptr};
HRESULT WINAPI coCreate(REFCLSID cls, IUnknown* outer, DWORD ctx, REFIID iid, void** out) {
    if (IsEqualGUID(cls, CLSID_DirectInput8)) {
        *out = &g_di;
        return S_OK;
    }
    return g_realCoCreate(cls, outer, ctx, iid, out);
}

// ---- Windows.Gaming.Input ----

enum Iid { kRaw, kRaw2, kGame };
extern Obj g_wgi[3][8];
HRESULT __stdcall wgiQuery(Obj* o, REFIID iid, void** out) {
    const DWORD d = iid.Data1;  // the interfaces of a raw controller, by the first field of their ids
    const int k = d == 0x7CAD6D91 ? kRaw : d == 0x43C0C035 ? kRaw2 : d == 0x1BAF6522 ? kGame : -1;
    *out = k < 0 ? nullptr : &g_wgi[k][o->pad];
    return k < 0 ? E_NOINTERFACE : S_OK;
}
HRESULT __stdcall wgiAxes(Obj*, INT32* n) {
    *n = 6;
    return S_OK;
}
HRESULT __stdcall wgiButtons(Obj*, INT32* n) {
    *n = 14;
    return S_OK;
}
HRESULT __stdcall wgiHats(Obj*, INT32* n) {
    *n = 0;
    return S_OK;
}
HRESULT __stdcall wgiPid(Obj* o, UINT16* v) {
    *v = g_pads[o->pad].pid;
    return S_OK;
}
HRESULT __stdcall wgiVid(Obj* o, UINT16* v) {
    *v = g_pads[o->pad].vid;
    return S_OK;
}
HRESULT __stdcall wgiReading(Obj* o, UINT32 nb, boolean* b, UINT32, void*, UINT32 na, DOUBLE* a, UINT64* time) {
    static UINT64 s_time = 0;
    for (UINT32 i = 0; i < nb; ++i)
        b[i] = i == 0 && g_down == o->pad;
    for (UINT32 i = 0; i < na; ++i)
        a[i] = i < 4 ? 0.5 : 0.0;
    *time = ++s_time;
    return S_OK;
}
HRESULT __stdcall wgiName(Obj* o, HSTRING* out) {
    wchar_t w[128];
    const int n = MultiByteToWideChar(CP_UTF8, 0, g_pads[o->pad].name, -1, w, 128);
    return WindowsCreateString(w, static_cast<UINT32>(n - 1), out);
}
HRESULT __stdcall wgiWireless(Obj*, boolean* v) {
    *v = 0;
    return S_OK;
}
Vtable g_rawVt{{0, fp(&wgiQuery)}, {6, fp(&wgiAxes)},  {7, fp(&wgiButtons)}, {9, fp(&wgiPid)},
               {10, fp(&wgiVid)},  {11, fp(&wgiHats)}, {13, fp(&wgiReading)}};
Vtable g_raw2Vt{{0, fp(&wgiQuery)}, {8, fp(&wgiName)}};
Vtable g_gameVt{{0, fp(&wgiQuery)}, {13, fp(&wgiWireless)}};
Obj g_wgi[3][8];

HRESULT __stdcall viewAt(Obj*, unsigned i, void** out) {
    *out = &g_wgi[kRaw][i];
    return S_OK;
}
HRESULT __stdcall viewSize(Obj*, unsigned* n) {
    *n = static_cast<unsigned>(g_pads.size());
    return S_OK;
}
Vtable g_viewVt{{6, fp(&viewAt)}, {7, fp(&viewSize)}};
Obj g_view{g_viewVt.f, 0, nullptr};
HRESULT __stdcall staticsList(Obj*, void** out) {
    *out = &g_view;
    return S_OK;
}
HRESULT __stdcall staticsToken(Obj*, void*, EventRegistrationToken* t) {
    t->value = 1;
    return S_OK;
}
Vtable g_staticsVt{{6, fp(&staticsToken)}, {7, fp(&ok)}, {8, fp(&staticsToken)}, {9, fp(&ok)}, {10, fp(&staticsList)}};
Obj g_statics{g_staticsVt.f, 0, nullptr};
Vtable g_padVt{{12, fp(&ok)}};
Obj g_gamepad{g_padVt.f, 0, nullptr};
HRESULT __stdcall gamepadOf(Obj*, Obj* controller, void** out) {
    *out = g_pads[controller->pad].ig ? &g_gamepad : nullptr;
    return *out != nullptr ? S_OK : E_FAIL;
}
HRESULT __stdcall gamepadStaticsQuery(Obj* o, REFIID, void** out) {
    *out = o;
    return S_OK;
}
Vtable g_gamepadStaticsVt{{0, fp(&gamepadStaticsQuery)}, {6, fp(&gamepadOf)}};
Obj g_gamepadStatics{g_gamepadStaticsVt.f, 0, nullptr};
HRESULT WINAPI roFactory(HSTRING cls, REFIID, void** out) {
    const std::wstring name = WindowsGetStringRawBuffer(cls, nullptr);
    *out = name == L"Windows.Gaming.Input.RawGameController" ? &g_statics
           : name == L"Windows.Gaming.Input.Gamepad"         ? &g_gamepadStatics
                                                             : nullptr;
    return *out != nullptr ? S_OK : REGDB_E_CLASSNOTREG;
}

// ---- the import table ----

FARPROC WINAPI getProc(HMODULE m, LPCSTR name) {
    if (reinterpret_cast<ULONG_PTR>(name) == 100)
        return reinterpret_cast<FARPROC>(&xGetState);
    if (reinterpret_cast<ULONG_PTR>(name) == 108)
        return reinterpret_cast<FARPROC>(&xGetCapsEx);
    if (reinterpret_cast<ULONG_PTR>(name) > 0xFFFF) {
        const struct {
            const char* name;
            void* f;
        } kFakes[] = {{"XInputGetState", fp(&xGetState)},
                      {"XInputSetState", fp(&xSetState)},
                      {"XInputGetCapabilities", fp(&xGetCaps)},
                      {"XInputGetBatteryInformation", fp(&xBattery)},
                      {"RoGetActivationFactory", fp(&roFactory)}};
        for (const auto& f : kFakes)
            if (std::strcmp(f.name, name) == 0)
                return reinterpret_cast<FARPROC>(f.f);
    }
    return g_realGetProc(m, name);
}

int patchImports() {
    const struct {
        const char* name;
        void* f;
    } kFakes[] = {{"GetProcAddress", fp(&getProc)},        {"CoCreateInstance", fp(&coCreate)},
                  {"GetRawInputDeviceList", fp(&rawList)}, {"GetRawInputDeviceInfoA", fp(&rawInfo)},
                  {"CM_Locate_DevNodeA", fp(&cmLocate)},   {"CM_Get_Parent", fp(&cmParent)},
                  {"CM_Get_Device_IDA", fp(&cmId)}};
    g_realGetProc = &GetProcAddress;
    g_realCoCreate = &CoCreateInstance;
    int n = 0;
    BYTE* const base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(
        base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name != 0; ++d) {
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        auto* addrs = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData != 0; ++names, ++addrs) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                continue;
            const char* const name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name;
            for (const auto& f : kFakes) {
                if (std::strcmp(name, f.name) != 0)
                    continue;
                DWORD was = 0;
                VirtualProtect(&addrs->u1.Function, sizeof(void*), PAGE_READWRITE, &was);
                addrs->u1.Function = reinterpret_cast<ULONG_PTR>(f.f);
                VirtualProtect(&addrs->u1.Function, sizeof(void*), was, &was);
                ++n;
            }
        }
    }
    return n;
}

int g_fail = 0;

// Every pad listed once as a game controller, by the driver it should have, and its A read there (not for DirectInput,
// whose devices the fake does not open).
void scenario(const char* title, std::vector<Pad> pads, const std::string& drivers) {
    g_pads = std::move(pads);
    g_down = -1;
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < 8; ++i)
            g_wgi[k][i] = {k == kRaw ? g_rawVt.f : k == kRaw2 ? g_raw2Vt.f : g_gameVt.f, i, nullptr};
    std::printf("%s\n", title);
    if (SDL_Init(SDL_INIT_GAMECONTROLLER) != 0) {
        std::printf("  FAIL SDL_Init: %s\n", SDL_GetError());
        ++g_fail;
        return;
    }
    std::vector<SDL_GameController*> open;
    std::string got;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        std::printf("  %s\n", kernel::pad_devices::text(i).c_str());
        if (!SDL_IsGameController(i))
            continue;
        const char letter = static_cast<char>(SDL_JoystickGetDeviceGUID(i).data[14]);
        got += letter != 0 ? letter : 'd';
        open.push_back(SDL_GameControllerOpen(i));
    }
    std::string pressed;
    for (size_t p = 0; p < g_pads.size(); ++p) {
        g_down = static_cast<int>(p);
        SDL_GameControllerUpdate();
        int n = 0;
        for (SDL_GameController* c : open)
            n += c != nullptr && SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_A) != 0;
        pressed += std::to_string(n);
    }
    for (SDL_GameController* c : open)
        if (c != nullptr)
            SDL_GameControllerClose(c);
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);  // SDL_Quit would clear the hints
    std::string a = got, b = drivers;
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    const bool ok = a == b && (drivers == "d" || pressed == std::string(g_pads.size(), '1'));
    std::printf("  %s: drivers '%s' (want '%s'), controllers that see each pad's A: %s\n", ok ? "ok" : "FAIL",
                got.c_str(), drivers.c_str(), pressed.c_str());
    g_fail += !ok;
}

// Android's GUIDs, as issue reports give them: which devices count as a pad there.
void androidGuid(const char* name, const char* guid, bool want) {
    const bool got = kernel::pad_devices::androidPad(SDL_JoystickGetGUIDFromString(guid));
    std::printf("%s  Android %s: %s\n", got == want ? "ok  " : "FAIL", name, got ? "a pad" : "no pad");
    g_fail += got != want;
}

}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SDL_SetMainReady();
    std::printf("%d imports faked\n", patchImports());
    kernel::pad_devices::setHints();
    if (argc > 1 && std::strcmp(argv[1], "--hints-1.0.0") == 0)
        SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");  // real devices: only the faked ones count
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint("SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD", "1");

    const Pad ally{"ROG Ally", 0x0B05, 0x1ABE, 0x0B05, 0x1ABE, true, false, false};
    const Pad x360{"Xbox 360 class pad", 0x3537, 0x1099, 0x3537, 0x1099, true, false, false};
    const Pad steam{"Steam virtual gamepad", 0x28DE, 0x11FF, 0x28DE, 0x11FF, true, false, false};
    const Pad powerA{"PowerA Xbox Series", 0x20D6, 0x2005, 0x045E, 0x02FF, true, true, false};
    const Pad gipByHidId{"Xbox One pad known only as 02FF", 0x045E, 0x02FF, 0x045E, 0x02FF, true, false, false};
    const Pad gipInXInput{"Xbox Series, 02FF in XInput only", 0x045E, 0x0B12, 0x045E, 0x02FF, true, false, true};
    const Pad bluetooth{"Xbox Wireless, Bluetooth", 0x045E, 0x0B13, 0x045E, 0x0B13, true, false, false};
    const Pad wireless360{"Xbox 360 wireless", 0x045E, 0x0000, 0x045E, 0x02A1, true, false, false};
    const Pad dinput{"8BitDo in its own mode", 0x2DC8, 0x3011, 0x2DC8, 0x3011, false, false, false};
    scenario("ROG Ally", {ally}, "x");
    scenario("GameSir, 8BitDo and others in XInput mode", {x360}, "x");
    scenario("Steam's virtual gamepad", {steam}, "x");
    scenario("Xbox over Bluetooth", {bluetooth}, "x");
    scenario("Xbox 360 wireless receiver", {wireless360}, "x");
    scenario("PowerA 20D6:2005, dead in XInput", {powerA}, "w");
    scenario("Xbox One pad by its HID identity", {gipByHidId}, "w");
    scenario("Xbox Series pad XInput names 02FF", {gipInXInput}, "w");
    scenario("Plain HID pad SDL has a DirectInput mapping for", {dinput}, "d");
    scenario("Ally and PowerA", {ally, powerA}, "xw");
    scenario("Two alike and a PowerA", {x360, x360, powerA}, "xxw");
    androidGuid("fingerprint sensor, a lone A", "0500dc75660600008808000001000000", false);
    androidGuid("accelerometer", "05007e98416e64726f69642000000300", true);
    androidGuid("Xbox Wireless Controller", "0500a0192220000002300000ffff3f00", true);
    androidGuid("pad with a d-pad only", "0500a01922200000023000000f780000", true);
    androidGuid("HIDAPI pad", "0500a0195e040000130b000000006800", true);
    std::printf("%s: %d failed\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}
