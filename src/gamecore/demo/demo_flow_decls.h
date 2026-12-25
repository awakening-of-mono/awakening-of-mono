#pragma once
#include "demo_decls.h"

namespace gamecore {

// External functions used by demo_last_battle1

extern void fadeIn(float speed, int wait, int releaseGame);
extern int opflowChkTitleDemoStart();
extern int opflowChkAbort();

// External functions used by demo_end2
extern void* gStatGetHorseDemoISYSObj();

}  // namespace gamecore
