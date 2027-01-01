// debug project, native: the engine's project path and the word cleared when it changes (debug.h). The pinata game's
// debugHookProjectInit compares the path with its own and sets it when they differ.

#include <cstdint>

#include "game/debug/debug.h"

namespace detip::native::debug {

namespace {

// The path the retail build starts with (0x82BF4DB8, which the path word at 0x82BF4DE0 points at).
constexpr const char* kInitialProjectPath = "\\Ghoulies\\Game\\Xenon_ReleaseOptimised";

const char* g_projectPath = kInitialProjectPath;  // 0x82BF4DE0
uint32_t g_projectPathChanged = 0;                // 0x82C34FA4 +20

}  // namespace

const char** debugGetProjectPath() {
  return &g_projectPath;
}

uint32_t* debugGetProjectPathChanged() {
  return &g_projectPathChanged;
}

}  // namespace detip::native::debug
