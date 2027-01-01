#pragma once

// DeTiP native: the stage 2 versions of decompiled functions (docs/detip_native.md).
//
// A native version does what its decompiled function does, but on host data: little endian structs in host memory with
// real types (float, int32_t, pointers to other native structs), plain C++ calls, no guest addresses, no registers and
// no byte swapping. The module tree mirrors stage 1's (game/ml/ml_vec.cpp here is the native side of stage 1's
// game/ml/ml_vec.cpp), but the native program (CMakeLists.txt) is a project of its own that shares no file,
// header or library with the old game, so stage 1 code is never affected.
//
// Every native function is marked once, after its definition, with the guest symbol of the function it stands for:
//
//   Vec3 Normalize(const Vec3& v) { ... }
//   DETIP_NATIVE(sub_8224F2A0, Normalize);
//
// tools/detip/detip_status.py reads the markers, and the tracker draws those functions native blue (#0000ff). A native
// version is scaffolding until its island is wired in and checked against the decompiled one: it may be discarded or
// fixed later.

#include <cstdint>

// Marks `function` as the native version of the guest function `symbol` (sub_XXXXXXXX or its config name). Expands to a
// declaration that does nothing, so it can follow a definition at namespace scope.
#define DETIP_NATIVE(symbol, function) static_assert(true, #symbol " " #function)
