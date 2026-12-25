// Forward declarations for MANAGER functions

extern int32_t playPssVideoControl(int32_t destBuf, int32_t bytesRequested);  // MANAGER 0x402E5468

// Forward declaration for windowCloseRequest
extern void windowCloseRequest(int32_t windowPtr);

// USB device callback list (PS2 global at 0x00006854)
static void* g_usbdevCallbackList = nullptr;

// Concept fragments (bodies land inside root_dynamics' namespace, exactly as before):
#include "../tex/texture_clut_record.h"  // sheet/sprite/particle/tex/geo-update/usb/vram/window stubs + small ports
#include "../collision/clip_finder_variable_keep.h"  // CheckDamageLetter + ClipCollision* ray/segment tests
#include "../geometry/create_layout_obj_variants.h"  // Create*Obj + work-size helpers
