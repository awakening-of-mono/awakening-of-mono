#pragma once
// Force-included into test_kernel: the game headers it compiles carry hook lines whose ids it does not have. The hook
// tests in test_kernel.cpp undefine this and use functions of their own.
#define AOM_MOD_HOOK(name, ...)
