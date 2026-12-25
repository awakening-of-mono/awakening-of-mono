#pragma once
// AOM_VERSION_STRING: "Awakening of Mono v0.1.0" on a release build, "Awakening of Mono
// v0.1.0-dev.<N>+<commit>" otherwise; CMakeLists.txt writes it into aom_version.h at configure time. A
// compile outside CMake (probe_compile.bat) has no such header and gets the bare name. AOM_VERSION_TAG
// is the newest v* tag the build descends from (v0.0.0 without one), AOM_VERSION_COMMITS the N commits
// since it, AOM_VERSION_COMMIT the short commit. AOM_TITLE_CREDIT is the title menu's bottom line:
// "Awakening of Mono v0.1.0 by Cylfox | (c) 2005 SCEI" on a release build, "AOM v0.1.0-dev.<N>+<commit> by Cylfox |
// (c) 2005 SCEI" otherwise, with the copyright sign in UTF-8.
#if __has_include("aom_version.h")
#include "aom_version.h"
#else
#define AOM_VERSION_STRING "Awakening of Mono"
#define AOM_VERSION_TAG "v0.0.0"
#define AOM_VERSION_COMMITS 0
#define AOM_VERSION_COMMIT "unknown"
#define AOM_TITLE_CREDIT "Awakening of Mono by Cylfox | \xC2\xA9 2005 SCEI"
#endif
