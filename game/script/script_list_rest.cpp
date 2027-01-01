// script_list_rest, native: a scene's list of running scripts (stage 1 game/script/script_list.cpp), a stack of entries
// ticked from the top. Each op is offered to the registered op handlers in turn: a handler that takes it answers 2 (go
// on to the next op), 1 (the script ended), 4 (wait) or another value; 3 passes it to the next handler. A script is its
// op records in one block, the End op last (script_types.h), so the next op is the next record.

#include "game/script/script_list_rest.h"

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::script {

namespace {

constexpr uint32_t kResultEnded = 1;
constexpr uint32_t kResultNext = 2;
constexpr uint32_t kResultPass = 3;
constexpr uint32_t kResultWait = 4;

Fn<scriptOpHandlerFunc> g_opHandlers[kScriptOpHandlers];
int32_t g_opHandlerCount = 0;

// The top entry of a script stack.
scriptListEntry_s* TopEntry(const ds::dsList_s* list) {
  return reinterpret_cast<scriptListEntry_s*>(list->top.get() - sizeof(scriptListEntry_s));
}

scriptListEntry_s* BottomEntry(const ds::dsList_s* list) {
  return reinterpret_cast<scriptListEntry_s*>(list->base.get());
}

// The entry's current op stepped over: the next record (the console steps by the op's length in its op size table,
// 0x82BF75C0, which lands on the same next op).
void NextOp(scriptListEntry_s* entry) {
  entry->op = entry->op.get() + 1;
}

}  // namespace

Fn<scriptOpHandlerFunc>* scriptListGetOpHandlers() {
  return g_opHandlers;
}

int32_t* scriptListGetOpHandlerCount() {
  return &g_opHandlerCount;
}

// scriptListTick(scene): the top script's ops run while the handlers answer next; an ended script is popped (its asset
// closed) and the script under it steps on to its next op. 0 without a script stack, else the last answer (4 for a
// script that waits, 2 otherwise).
int32_t scriptListTick(app::appScene_s* scene) {
  const ds::dsList_s* const list = scene->scriptList;
  if (list == nullptr) {
    return 0;
  }
  uint32_t result = kResultNext;
  scriptListEntry_s* top = TopEntry(list);
  scriptListEntry_s* bottom = BottomEntry(list);
  if (top < bottom) {
    return static_cast<int32_t>(result);
  }
  while (result == kResultNext) {
    for (;;) {
      if (g_opHandlerCount > 0) {
        bool passed = true;
        for (int32_t i = 0; i < g_opHandlerCount; ++i) {
          result = g_opHandlers[i](top, scene, 0, 0);
          if (result != kResultPass) {
            passed = false;
            break;
          }
        }
        if (passed) {
          result = kResultNext;
        }
      } else if (result == kResultPass) {
        result = kResultNext;
      }
      if (result != kResultNext) {
        break;
      }
      NextOp(top);
    }
    const scriptOp_s* const asset = top->script;
    if (result == kResultEnded) {
      ds::dsList_s* const stack = scene->scriptList;
      uint8_t* const end = stack->top.get() - stack->blockSize;
      if (reinterpret_cast<uint8_t*>(top) < end) {
        std::memmove(top, reinterpret_cast<uint8_t*>(top) + stack->blockSize, static_cast<size_t>(end - reinterpret_cast<uint8_t*>(top)));
      }
      --stack->listSize;
      stack->top = stack->top.get() - stack->blockSize;
      top = TopEntry(scene->scriptList);
      bottom = BottomEntry(scene->scriptList);
      asset::assetManCloseUnitX(asset::meFindUnitByData(asset));
      if (top >= bottom) {
        NextOp(top);
      }
      result = kResultNext;
    } else {
      top = TopEntry(scene->scriptList);
      bottom = BottomEntry(scene->scriptList);
      if (result != kResultWait) {
        result = kResultNext;
      }
    }
    if (top < bottom) {
      break;
    }
  }
  return static_cast<int32_t>(result);
}
DETIP_NATIVE(sub_8227B6A0, scriptListTick);

}  // namespace detip::native::script
