#pragma once

// debug, native: the crash handler, the debug hooks and the debug text on the TV (stage 1 game/debug), and the
// functions the linker placed beside them (dbFindChunk, the 2.5D sprite list's draw25dAddSprite and meCompare).

#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbModelVolume_s;
struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::debug {

// The debug hooks (debugHook, 0x83D28CF0 on the guest): a function per slot, called with one argument when set
// (retail sets none). 64 slots.
using debugHookFunc = void (*)(void* data);
inline constexpr uint32_t kDebugHookCount = 64;
Fn<debugHookFunc>* debugHookGetHooks();

// The crash filter that was installed before meErrorHandler (0x82C34FBC), which it calls on.
using debugExceptionFilter = int32_t (*)(void* exceptionPointers);
debugExceptionFilter* debugGetPreviousExceptionFilter();

// The engine's project path (0x82BF4DE0, starting as the retail build's own) and the word cleared when it changes
// (0x82C34FA4 +20): debug_project.cpp.
const char** debugGetProjectPath();
uint32_t* debugGetProjectPathChanged();

// The TV text state (g_debugTvTextBeginCount, 0x82C37050): how deeply debugTvTextBegin is nested, the print cursor in
// characters, the flag meDrawMessage raises after its first message, the text colour, and the buffer
// debugTvTextPrintf formats into.
struct debugTvTextState_s {
  int32_t beginCount;     // +0x00 debugTvTextEnd runs when it drops to 0
  uint8_t unknown_04[4];  // +0x04
  uint32_t x;             // +0x08 gDebugTestPosX
  uint32_t y;             // +0x0C gDebugTextPosY
  int32_t drawnOnce;      // +0x10
  uint32_t colour;        // +0x14 gDebugTextColor
  uint32_t alpha;         // +0x18 gDebugTextAlpha
  char text[256];         // +0x1C
};
debugTvTextState_s* debugTvTextGetState();

// debug_crash.cpp
const db::dbModelVolume_s* dbFindChunk(const void* chunk, uint32_t mask, uint32_t type, uint32_t id);
int32_t meErrorHandler(void* exceptionPointers);
int32_t debugHookCall(uint32_t id, void* scene);

// debug_tvtext.cpp
void debugTvTextBegin();
void debugTvTextEnd();
void mePrintf(const char* strPtr, int32_t centre);
void debugTvTextPrintf(const char* format, ...);

}  // namespace detip::native::debug

namespace detip::native::draw {

// One sprite of the 2.5D sprite list (48 bytes on the guest; docs/re/effects.md 6).
struct draw25dSprite_s {
  Ptr<db::dbTexture_s> texture;  // +0x00
  ml::mlVec position;            // +0x04
  ml::mlVec2 size;               // +0x10 half its width and height
  float angle;                   // +0x18 turned about the view axis, radians
  uint32_t colour;               // +0x1C red, green, blue, alpha from the top byte
  uint16_t frame;                // +0x20 the texture's frame, 0
  int16_t view;                  // +0x22 the view it draws in, -1 every view
  float distance;                // +0x24 its squared distance to the camera, which the sorted draw sorts by
  uint32_t additive;             // +0x28 destination blend ONE, 0
  uint32_t alphaSubtract;        // +0x2C the alpha channel's REVSUBTRACT, 1
};

// The 2.5D sprite list (g_draw25dSprites, 0x82C37178).
struct draw25dSprites_s {
  static constexpr int32_t kMaxSprites = 256;

  draw25dSprite_s sprites[kMaxSprites];        // +0x0000
  Ptr<draw25dSprite_s> sorted[kMaxSprites];    // +0x3000 g_draw25dSortList, the sprites far first
  int32_t count;                               // +0x3400 g_draw25dSpriteCount
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(draw25dSprite_s) == 0x30 && sizeof(draw25dSprites_s) == 0x3404);
#endif

draw25dSprites_s* draw25dGetSprites();
void draw25dAddSprite(db::dbTexture_s* texture, const ml::mlVec* position, const ml::mlVec2* size, float angle, uint32_t colour);
int32_t meCompare(const void* a, const void* b);

}  // namespace detip::native::draw
