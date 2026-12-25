#pragma once

namespace kernel {
namespace debug {

// Install the unhandled-exception filter. Call ONCE at the top of main().
void installCrashHandler();

// Windows, first thing on a fiber: the guarantee installCrashHandler asks for holds for the thread's own stack only, and
// without it the filter faults again on an overflowed fiber.
void fiberStackGuarantee();

void armWriteWatch(void* addr, const char* label);

}
}  // namespace kernel::debug
