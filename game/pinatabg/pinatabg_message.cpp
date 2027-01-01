// pinatabg_message, native: the pinata background object's messages. The juice sees every message first; a few are
// handled here (the scene insert that builds the diggable surface, the stats aid request, the targets and the surface
// monitoring of the scene's avatars) and every one goes on to the background handler.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/background/background.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_rest.h"
#include "game/ds/ds_list.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatabg/pinatabg_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::pinatabg {

namespace {

// The messages handled here.
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgGetStatsAid = 48;
constexpr uint32_t kMsgTargetsAdd = 163;
constexpr uint32_t kMsgTargetsRemove = 167;
constexpr uint32_t kMsgMonitorAvatars = 174;

constexpr int32_t kDrinkCapacity = 10;   // the free vertices each vertex path branch is given
constexpr int32_t kTargetGroupBackground = 1;
constexpr uint32_t kStatsNameSize = 288;
constexpr float kBoundsDrop = 32.0f;    // 0x8210A9EC: how far the triangle box's floor is lowered

// 48: the aid of the stats asset, answered at +8.
struct pinatabgMsgStatsAid_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint8_t aid[obj::kAidSize];
};

// The scene insert: the scene's triangle box floor lowered by 32 (marked valid), the diggable surface built from the
// garden's setup when it has one, each vertex path branch given 10 free vertices with its list made, and the drink
// sources generated.
void HandleSceneInsert(avatar::avatarInst_s* inst) {
  pinatabgInst_s* part = PinataBgOf(inst);
  app::appScene_s* scene = inst->scene;
  scene::sceneExtentBounds_s& bounds = scene->extent.bgBound;
  garden::gardenMain_s* garden = scene->game->garden;
  bounds.hitsValid = 1;
  bounds.hitsMin.y -= kBoundsDrop;
  if (garden == nullptr) {
    part->surface = nullptr;
  } else if (garden->haveDiggableSurface != 0) {
    if (static_cast<float>(garden->gardenMaxWidth) > 0.0f) {
      part->surface = static_cast<diggablesurface::diggablesurfaceInst_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(diggablesurface::diggablesurfaceInst_s))));
      diggablesurface::diggableSurfaceInstInit(part->surface, &part->surfaceParams, garden);
    }
  }
  const int32_t count = inst->_vertexPath.maxBranchId;
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarVertexPathBranch_s& branch = inst->_vertexPath.branch.get()[i];
    const int32_t previous = branch.maxFreeCount;
    branch.maxFreeCount = kDrinkCapacity;
    branch.freeCount += kDrinkCapacity - previous;
    if (branch.occupiedList == nullptr) {
      branch.occupiedList = ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), kDrinkCapacity);
    }
  }
  support::supportPinataAvatarDrinkGenerateDrinkSources(inst);
}

// The scene's avatars that are not on their way out (in the delete list) and are monitored, handed to the diggable
// surface to monitor.
void MonitorAvatars(avatar::avatarInst_s* inst, diggablesurface::diggablesurfaceInst_s* surface) {
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(inst->scene); node != nullptr; node = node->nextPtr) {
    auto* avatar = reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatar::avatarInst_s, avatarListNode));
    if (avatar->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    if (avatar->isMonitored != 0) {
      diggablesurface::diggableSurfaceMonitorAvatar(surface, avatar, 1);
    }
  }
}

}  // namespace

// _pinatabgMessageHandler(inst, msg): the message given to the juice, handled, and passed to the background handler,
// whose answer is returned (0 after the scene insert, where the original leaves the drink sources' r3).
uint32_t _pinatabgMessageHandler(avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  pinatabgInst_s* part = PinataBgOf(inst);
  if (inst->_teamData != nullptr) {
    pinatajuice::pinatajuiceInstMessageHandler(&part->juice, msg);
  }
  switch (msg->id) {
    case kMsgSceneInsert:
      background::_backgroundMessageHandler(inst, msg);
      HandleSceneInsert(inst);
      return 0;
    case kMsgGetStatsAid: {
      char name[kStatsNameSize];
      stats::statsCommonGetStatsAidFromTag(inst->_pinata.tag, name);
      asset::statsCommonGetStatsAidFromTag(name, reinterpret_cast<pinatabgMsgStatsAid_s*>(msg)->aid);
      break;
    }
    case kMsgTargetsAdd:
      support::supportPinataTargetAddAll(inst->scene, inst, kTargetGroupBackground, &part->targetGroup);
      break;
    case kMsgTargetsRemove:
      support::supportPinataTargetRemoveAll(&inst->scene->game->targets, &part->targetGroup);
      break;
    case kMsgMonitorAvatars:
      if (part->surface != nullptr) {
        MonitorAvatars(inst, part->surface);
      }
      break;
    default:
      break;
  }
  return background::_backgroundMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_82516BF0, _pinatabgMessageHandler);

}  // namespace detip::native::pinatabg
