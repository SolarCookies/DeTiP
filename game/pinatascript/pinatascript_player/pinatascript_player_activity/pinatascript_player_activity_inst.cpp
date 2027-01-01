// pinatascript_player_activity_inst, native: the player activities a script tracks.

#include "game/pinatascript/pinatascript_player/pinatascript_player_activity/pinatascript_player_activity_inst.h"

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::pinatascript {

namespace {

constexpr int32_t kActivityGrowth = 10;
constexpr int32_t kFirstActivity = 1;

}  // namespace

// pinatascriptPlayerActivityInstInit(): a new activity tracker: its list of 4 byte activities emptied, then activity 1
// pushed, which is also the current one.
pinatascriptPlayerActivityInst_s* pinatascriptPlayerActivityInstInit() {
  auto* inst = static_cast<pinatascriptPlayerActivityInst_s*>(gl::glMemAlloc(sizeof(pinatascriptPlayerActivityInst_s)));
  ds::dsList_s* list = ds::dsListAllocX(static_cast<int32_t>(sizeof(int32_t)), kActivityGrowth);
  inst->activities = list;
  inst->current = kFirstActivity;
  const int32_t first = kFirstActivity;
  list->top = list->base.get();
  list->listSize = 0;
  ds::dsListInsertAndSetBlock(&inst->activities, &first);
  return inst;
}
DETIP_NATIVE(sub_82529218, pinatascriptPlayerActivityInstInit);

}  // namespace detip::native::pinatascript
