// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Shared by the codegen cases.  Each case file defines operations in `#if CG_IS(name)` blocks;
// codegen.py compiles the file once per operation with -DCG_SEL_<name>=1, so each object holds
// exactly the code one operation needs, and an operation that does not compile against an
// older ntd fails alone.

#pragma once

#include <cstddef>

#define CG_PLACEHOLDER_1             0,
#define CG_SECOND(ignored, val, ...) val
#define CG_IS(name)                  CG_IS_(CG_SEL_##name)
#define CG_IS_(x)                    CG_IS__(x)
#define CG_IS__(x)                   CG_IS___(CG_PLACEHOLDER_##x)
#define CG_IS___(arg)                CG_SECOND(arg 1, 0, 0)

#define OP extern "C" __attribute__((noinline, used))

// Work done on an element, opaque to the compiler.
extern "C" void service(void *);
