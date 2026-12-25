#pragma once
#include <float.h>
#include <math.h>

// LLVM 22 libc++ can hide the SDK's infinity macros when float.h has already been included.
#ifndef INFINITY
#define INFINITY (__builtin_inff())
#endif
#ifndef NAN
#define NAN (__builtin_nanf(""))
#endif
