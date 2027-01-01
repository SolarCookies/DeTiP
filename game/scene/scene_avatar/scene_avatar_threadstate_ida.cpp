// scene_avatar_threadstate_ida, native: every avatar of a scene captures what its tick threads read into the scene's
// thread state buffer, double buffered by the tick's parity. Retail 0x8225D6D0, never decompiled in stage 1
// game/scene/scene_avatar/scene_avatar_threadstate.cpp, so converted straight from the IDB.
//
// The buffer (scene +0x42D4, made cleared on first use) is two halves, each 0x20000 bytes of states and the word after
// them counting the bytes used. Each avatar's states go after the ones before it in the half of this tick, and its
// thread state container points at them.

#include "game/scene/scene_avatar/scene_avatar_threadstate_ida.h"

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_types.h"

namespace detip::native::scene {

namespace {

// A half's states and its used count after them, and the whole buffer. Natively the count has 16 bytes of room: the
// guest's halves are 0x20004 bytes apart, which put every state of the second half 4 bytes off the 8 byte alignment of
// the pointers it holds (found by --pointer-debug scan).
constexpr uint32_t kHalfStates = 0x20000;
constexpr uint32_t kHalfSize = kHalfStates + 16;
constexpr uint32_t kBufferSize = 2 * kHalfSize;

uint32_t& Used(uint8_t* half) {
  return *reinterpret_cast<uint32_t*>(half + kHalfStates);
}

}  // namespace

// sceneAvatarThreadStateCapture(scene): the buffer made (both used counts cleared) when there is none, this tick's half
// emptied, and every avatar in the scene's avatar list captured into it in turn, its container pointed at its states.
void sceneAvatarThreadStateCapture(app::appScene_s* scene) {
  const uint32_t parity = app::appGetTickCount() & 1u;
  if (scene->unknown_42D4 == nullptr) {
    auto* buffer = static_cast<uint8_t*>(gl::glMemAllocCleared(kBufferSize));
    scene->unknown_42D4 = buffer;
    Used(buffer) = 0;
    Used(static_cast<uint8_t*>(scene->unknown_42D4.get()) + kHalfSize) = 0;
  }
  uint8_t* half = static_cast<uint8_t*>(scene->unknown_42D4.get()) + parity * kHalfSize;
  Used(half) = 0;
  for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromListNode(node);
    const auto* funcs = reinterpret_cast<const avatar::avatarFunc_s*>(avatar->objectInstance.func.get());
    half = static_cast<uint8_t*>(scene->unknown_42D4.get()) + parity * kHalfSize;
    auto* state = reinterpret_cast<avatar::avatarThreadState_s*>(half + Used(half));
    funcs->threadStateCapture(avatar, state);
    uint32_t& used = Used(static_cast<uint8_t*>(scene->unknown_42D4.get()) + parity * kHalfSize);
    used += static_cast<uint32_t>(funcs->threadStateSize());
    avatar->_threadStateContainer.state = state;
  }
}
DETIP_NATIVE(sub_8225D6D0, sceneAvatarThreadStateCapture);

}  // namespace detip::native::scene
