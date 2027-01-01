// entity_mind_pinata_basic_releasegoal, native: the end of a basic pinata mind's goal: the handles it held closed and
// its take off runway's exclusion line taken back.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_releasegoal.h"

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::entity {

namespace {

constexpr float kExclusionZoneRemoved = -5.0f;  // 0x821611B4: the cost the line's nodes give back
constexpr uint32_t kExclusionZoneFlags = 33;

// A handle field of a goal released through its workspace (dsHandleCompare), and cleared.
void ReleaseHandle(ds::dsHandleWorkspace_s* workspace, Ptr<ds::dsHandleUnit_s>* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleCompare(workspace, &handle);
  *field = handle;
}

}  // namespace

// _entityMindPinataBasicReleaseGoal(mind, goal): a generate land target goal closes its target group handle, a set path
// goal its handle (dsHandleCompare), and a take off goal whose runway is held takes its line's cost back and frees its
// node list (the actor mind's release does nothing here).
void _entityMindPinataBasicReleaseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  const int32_t id = static_cast<int32_t>(goal->id);
  if (id == static_cast<int32_t>(actor::actorMindGoalId_GenerateLandTarget)) {
    app::appScene_s* scene = mind->actor->scene;
    ReleaseHandle(scene::scenePinataGetTargetHandles(app::appSceneGetPinata(scene)), &basic::GoalAs<actor::actorMindGoal_GenerateLandTarget_s>(goal)->extra.handle);
  } else if (id == static_cast<int32_t>(actor::actorMindGoalId_SetPath)) {
    app::appScene_s* scene = mind->actor->scene;
    ReleaseHandle(app::appSceneGetHandles(scene), &basic::GoalAs<actor::actorMindGoal_SetPath_s>(goal)->extra.handle);
  } else if (id == static_cast<int32_t>(actor::actorMindGoalId_TakeOff)) {
    actor::actorMindGoal_TakeOff_Runtime_s& runtime = basic::GoalAs<actor::actorMindGoal_TakeOff_s>(goal)->runtime;
    if (runtime.runwayOccupied == 0) {
      return;
    }
    app::appScene_s* scene = mind->actor->scene;
    astar::aStarNodeList_s* nodes = runtime.storedExclusionLine;
    if (nodes != nullptr) {
      // The words 1 and 33 the original passes in r5 and r6 are never read.
      support::supportPinataAStarDoExclusionZoneLine(scene, nodes, 1u, kExclusionZoneFlags, 0u, kExclusionZoneRemoved);
      astar::aStarNodeList_s* list = runtime.storedExclusionLine;
      ds::dsList2Destruct(&list->nodeList);
      gl::glMemFree(list);
      runtime.storedExclusionLine = nullptr;
    }
  }
}
DETIP_NATIVE(sub_8239C180, _entityMindPinataBasicReleaseGoal);

}  // namespace detip::native::entity
