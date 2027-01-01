#pragma once

// cursor, native: what the cursor's files share: whether this box owns a cursor, the scene's cursor block, the scene's
// step, and the floats the original loads from its constant pool.

#include <cstddef>
#include <cstdint>

#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"
#include "game/ds/ds_list.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::cursor::util {

using obj::IsLocal;

inline bool IsLocal(const cursorInst_s* cursor) {
  return IsLocal(&cursor->base.objInstance);
}

// The scene's cursor block and the cursor module's view of it: the same fields at the same places.
static_assert(sizeof(cursorMain_s) == sizeof(scene::scenePinataCursorTargets_s));
static_assert(offsetof(cursorMain_s, byKey) == offsetof(scene::scenePinataCursorTargets_s, cursorsByKey) && offsetof(cursorMain_s, main) == offsetof(scene::scenePinataCursorTargets_s, cursorShown));
static_assert(offsetof(cursorMain_s, couch) == offsetof(scene::scenePinataCursorTargets_s, cursorOther) && offsetof(cursorMain_s, ignoreLists) == offsetof(scene::scenePinataCursorTargets_s, targetLists));
static_assert(offsetof(cursorMain_s, pad) == offsetof(scene::scenePinataCursorTargets_s, pad) && offsetof(cursorMain_s, unknown_C8) == offsetof(scene::scenePinataCursorTargets_s, unknown_C8));

// The scene's cursor block (its pinata workspace's ui game block), null without a scene. The original adds the block's
// offset to the workspace pointer without testing it, so a scene always has its workspace here.
inline cursorMain_s* SceneCursors(app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<cursorMain_s*>(&scene->game->cursorTargets);
}

// The cursor's scene.
inline app::appScene_s* SceneOf(const cursorInst_s* cursor) {
  return cursor->base.scene;
}

// A pointer as the 32 bit word the native support messages still take in its place (they keep the guest's word fields;
// in 64 bit mode this keeps the low half until those messages are retyped).
inline uint32_t AddressWord(const void* pointer) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

// The app scene type of a scene (the type of the scene stack's unit holding it), 29 for no scene or one that is not
// among the units.
inline int32_t AppSceneType(const app::appScene_s* scene) {
  constexpr uint32_t kUnits = 5;
  if (scene == nullptr) {
    return 29;
  }
  for (uint32_t unit = 0; unit < kUnits; ++unit) {
    if (scene == app::appSceneWorkspaceGetUnitScene(unit)) {
      return app::appSceneWorkspaceGetUnitType(unit);
    }
  }
  return 29;
}

// The class type of each pinata tag class (ClassTypes, 0x820D36F0, constant data of the executable): 1 for the classes
// that keep away from the tools, 3 for the ones the star menu keeps the cursor on. 45 entries, then the words after the
// table that the original reads on into for class 45.
inline constexpr int32_t kTagClassTypes[] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0x12041406,
};

inline int32_t TagClassType(int32_t tagClass) {
  return kTagClassTypes[tagClass];
}

// An avatar added to the end of a hit test's ignore list, the list grown when full (inlined by the original).
inline void IgnoreInHitTest(scene::sceneObjHitWorkspace_s* test, avatar::avatarInst_s* avatar) {
  ds::dsList_s* list = test->ignoreList;
  if (list->top == list->max) {
    list = ds::meRealloc(list, list->allocSize);
    test->ignoreList = list;
  }
  uint8_t* slot = list->top;
  ++list->listSize;
  list->top = slot + list->blockSize;
  *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot) = avatar;
}

}  // namespace detip::native::cursor::util
