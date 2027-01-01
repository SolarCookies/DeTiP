// scene_lookat, native: the points avatars look at: on a model locator, on a joint, or at an offset in an avatar's
// space; inserting and removing them, keeping their positions, finding the closest one, and their serialisers. Also,
// placed after them by the linker, the kiosk demo's screen saver blend.

#include "game/app/app.h"
#include "game/scene/scene_control.h"

#include <bit>
#include <cstddef>

#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kFarthest = std::bit_cast<float>(0x7F7FFFFFu);      // 0x82161304, FLT_MAX
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};                   // mlVecConstOrigin, 0x820EB760

// The serialise tree's node types of a look at's parts.
constexpr uint32_t kNodeLinkedListNode = 1003;
constexpr uint32_t kNodeJoint = 11009;
constexpr uint32_t kNodeLocator = 11010;
constexpr uint32_t kNodeOffset = 11011;

// The joint of an offset look at with none: the offset is in the avatar's space.
constexpr int32_t kNoJoint = -1;

// The look at a node of the avatar's look at list belongs to.
sceneLookAt_s* LookAtOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneLookAt_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneLookAt_s, node));
}

}  // namespace

// sceneLookAtInsertOffset(lookAtWorkspace, avatar, jointId, localOffset): a new offset look at at localOffset (the
// origin without), on no joint, placed. The retail build inserts it on no avatar: avatar and jointId are not read.
sceneLookAt_s* sceneLookAtInsertOffset(sceneLookAtWorkspace_s* lookAtWorkspace, [[maybe_unused]] avatar::avatarInst_s* avatar, int32_t jointId, const ml::mlVec* localOffset) {
  const ml::mlVec origin = kOrigin;
  const ml::mlVec* const offset = localOffset != nullptr ? localOffset : &origin;
  sceneLookAt_s* const lookAt = meInsertLookAt(lookAtWorkspace, nullptr, kSceneLookAtOffset);
  lookAt->unit.offset.localOffset = *offset;
  lookAt->unit.offset.jointId = kNoJoint;
  sceneLookAtChangeOffset(lookAt, jointId, localOffset);
  return lookAt;
}
DETIP_NATIVE(sub_8225FB60, sceneLookAtInsertOffset);

// sceneLookAtInsertBlank(lookAtWorkspace): a new offset look at on no avatar, at the origin.
sceneLookAt_s* sceneLookAtInsertBlank(sceneLookAtWorkspace_s* lookAtWorkspace) {
  sceneLookAt_s* const lookAt = static_cast<sceneLookAt_s*>(ds::dsPageListInsert(&lookAtWorkspace->lookAtList));
  lookAt->avatar = nullptr;
  lookAt->type = kSceneLookAtOffset;
  lookAt->node.prevPtr = nullptr;
  lookAt->node.nextPtr = nullptr;
  lookAt->position.x = 0.0f;
  lookAt->position.y = 0.0f;
  lookAt->position.z = 0.0f;
  return lookAt;
}
DETIP_NATIVE(sub_8225FBE8, sceneLookAtInsertBlank);

// sceneLookAtRemove(lookat, scene): everyone in the scene told the look at goes, the look at unlinked from its avatar
// and given back to the scene's page list (its type set to removed and straight to free, which marks the block unused,
// as the original does).
void sceneLookAtRemove(sceneLookAt_s* lookat, app::appScene_s* scene) {
  sceneMsgLookAt_s msg;
  obj::objMsgInit(&msg.header, kMsgSceneLookAtRemoved);
  msg.lookAt = lookat;
  sceneObjMsgSendToAllInScene(scene, &msg.header);
  SceneListUnlink(&lookat->node);
  lookat->type = kSceneLookAtRemoved;
  ds::dsPageList_s& list = scene->lookat.lookAtList;
  ++list.numFreeBlocks;
  lookat->type = kSceneLookAtFree;
  ds::dsLinkedQueueNode_s* const freeNode = ds::PageListFreeNode(lookat);
  ds::dsLinkedQueueSentinel_s& free = list.freeListSentinel;
  if (free.last == nullptr) {
    free.last = freeNode;
  }
  freeNode->next = free.first;
  free.first = freeNode;
}
DETIP_NATIVE(sub_8225FC38, sceneLookAtRemove);

// sceneLookAtChangeOffset(lookAt, jointId, localOffset): the look at's position brought up to date: a locator's from
// its model, a joint's from the avatar's animation, an offset on a joint the same way, a bare offset through the
// avatar's matrix (the offset itself without an avatar). A locator look at without a locator is removed. The retail
// build reads the joint and offset from the look at: jointId and localOffset are not read.
void sceneLookAtChangeOffset(sceneLookAt_s* lookAt, [[maybe_unused]] int32_t jointId, [[maybe_unused]] const ml::mlVec* localOffset) {
  const int32_t type = lookAt->type;
  if (type == kSceneLookAtLocator) {
    const db::dbLocatorUnit_s* const locator = lookAt->unit.locator.locator;
    if (locator != nullptr) {
      avatar::avatarModelLocatorGetPosition(lookAt->avatar, locator, &lookAt->position);
      return;
    }
    sceneLookAtRemove(lookAt, avatar::avatarInstGetScene(lookAt->avatar));
    return;
  }
  if (type == kSceneLookAtJoint) {
    avatar::avatarAnimJointGetPositionOffset(lookAt->avatar, static_cast<uint32_t>(lookAt->unit.joint.id) & 0xFFFF, &kOrigin, &lookAt->position, 0);
    return;
  }
  if (type != kSceneLookAtOffset) {
    return;
  }
  avatar::avatarInst_s* const avatar = lookAt->avatar;
  const ml::mlVec& offset = lookAt->unit.offset.localOffset;
  if (avatar == nullptr) {
    lookAt->position = offset;
    return;
  }
  const int32_t joint = static_cast<int16_t>(static_cast<uint16_t>(lookAt->unit.offset.jointId));
  if (joint != kNoJoint) {
    avatar::avatarAnimJointGetPositionOffset(avatar, static_cast<uint32_t>(joint), &offset, &lookAt->position, 0);
    return;
  }
  lookAt->position = TransformPoint(offset, *avatar::avatarInstGetMtx(avatar));
}
DETIP_NATIVE(sub_8225FD00, sceneLookAtChangeOffset);

// sceneLookAtGetClosestLookAtOnAvatar(avatar, position): the avatar's look at closest to position, null without one.
sceneLookAt_s* sceneLookAtGetClosestLookAtOnAvatar(avatar::avatarInst_s* avatar, const ml::mlVec* position) {
  float best = kFarthest;
  sceneLookAt_s* closest = nullptr;
  ds::dsLinkedListNode_s* node = avatar::avatarInstGetLookAtSentinel(avatar)->nextPtr;
  if (node == nullptr) {
    return nullptr;
  }
  do {
    sceneLookAt_s* const lookAt = LookAtOfNode(node);
    const float distance = DistanceSq(lookAt->position, *position);
    if (closest == nullptr || distance < best) {
      closest = lookAt;
      best = distance;
    }
    node = node->nextPtr;
  } while (node != nullptr);
  return closest;
}
DETIP_NATIVE(sub_8225FE30, sceneLookAtGetClosestLookAtOnAvatar);

// sceneLookAt_Serialise(stream, toBeSerialised): a look at: its type (its result not kept), its node in the avatar's
// look ats, the avatar, the unit as its type has it (a locator, a joint or an offset; none for any other type, which
// fails the stream and clears the unit on a read), its position and radius. Each member is cleared when a read of it
// fails. Always 1.
int32_t sceneLookAt_Serialise(serialise::serialiseStream_s* stream, sceneLookAt_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneLookAt_s));
  RWIntLeaveSuccess(stream, &toBeSerialised->type, "type");
  RWStructure(stream, &toBeSerialised->node, "avatarListNode", kNodeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &toBeSerialised->avatar, "avatar");
  sceneLookAtUnit_u* const unit = &toBeSerialised->unit;
  switch (toBeSerialised->type) {
    case kSceneLookAtLocator:
      RWStructure(stream, &unit->locator, "locator", kNodeLocator, 1, sceneLookAt_Locator_Serialise);
      break;
    case kSceneLookAtJoint:
      RWStructure(stream, &unit->joint, "joint", kNodeJoint, 1, sceneLookAt_Joint_Serialise);
      break;
    case kSceneLookAtOffset:
      RWStructure(stream, &unit->offset, "offset", kNodeOffset, 1, sceneLookAt_Offset_Serialise);
      break;
    default:
      serialiseStreamRW_Failed(stream, unit, sizeof(sceneLookAtUnit_u));
      break;
  }
  RWStructure(stream, &toBeSerialised->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &toBeSerialised->radius, "radius");
  return 1;
}
DETIP_NATIVE(sub_8225FED0, sceneLookAt_Serialise);

// sceneLookAt_Locator_Serialise(stream, toBeSerialised): the locator, a pointer (its result not kept). Always 1.
int32_t sceneLookAt_Locator_Serialise(serialise::serialiseStream_s* stream, sceneLookAtLocator_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneLookAtLocator_s));
  RWPointer(stream, &toBeSerialised->locator, "unit");
  return 1;
}
DETIP_NATIVE(sub_822601F8, sceneLookAt_Locator_Serialise);

// sceneLookAt_Joint_Serialise(stream, toBeSerialised): the joint id. Always 1.
int32_t sceneLookAt_Joint_Serialise(serialise::serialiseStream_s* stream, sceneLookAtJoint_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneLookAtJoint_s));
  RWInt(stream, &toBeSerialised->id, "id");
  return 1;
}
DETIP_NATIVE(sub_82260250, sceneLookAt_Joint_Serialise);

// sceneLookAt_Offset_Serialise(stream, toBeSerialised): the joint id and the local offset (cleared when a read of it
// fails). Always 1.
int32_t sceneLookAt_Offset_Serialise(serialise::serialiseStream_s* stream, sceneLookAtOffset_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneLookAtOffset_s));
  RWInt(stream, &toBeSerialised->jointId, "jointId");
  RWStructure(stream, &toBeSerialised->localOffset, "localOffset", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_822602E8, sceneLookAt_Offset_Serialise);

// meInsertLookAt(lookAtWorkspace, avatar, type): a new look at of type at the origin, linked at the front of the
// avatar's look ats, unlinked without an avatar.
sceneLookAt_s* meInsertLookAt(sceneLookAtWorkspace_s* lookAtWorkspace, avatar::avatarInst_s* avatar, int32_t type) {
  sceneLookAt_s* const lookAt = static_cast<sceneLookAt_s*>(ds::dsPageListInsert(&lookAtWorkspace->lookAtList));
  lookAt->avatar = avatar;
  lookAt->type = type;
  lookAt->position = {};
  if (avatar == nullptr) {
    lookAt->node.prevPtr = nullptr;
    lookAt->node.nextPtr = nullptr;
    return lookAt;
  }
  AppendForward(avatar::avatarInstGetLookAtSentinel(avatar), &lookAt->node);
  return lookAt;
}
DETIP_NATIVE(sub_82260400, meInsertLookAt);

namespace {

// Whether the game runs as the kiosk demo and the demo has been played.
bool DemoPlayed() {
  if (app::appMainGetDemoMode() == 0) {
    return false;
  }
  const app::demoLaunchData_s* const demo = app::appMainGetDemoLaunchData();
  return demo != nullptr && demo->state == app::kDemoStatePlayed;
}

}  // namespace

// The screen saver's blend (g_screenSaver, 0x82C4E860), made cleared on first use.
sceneScreenSaver_s* sceneMainGetScreenSaver() {
  static sceneScreenSaver_s* const screenSaver = New<sceneScreenSaver_s>();
  return screenSaver;
}

// sceneMainTickScreenSaver(): in the kiosk demo, the blend's clock runs (except while the blend runs) and the pads are
// read. Any activity marks a waiting demo (state 1) as played (state 2). A timed out blend calls
// sceneMainScreenSaverTimedOut when there is launch data. A waiting blend restarts its wait on activity; with cutscenes
// blending in and a played demo it starts the blend (state 2). Once the clock (as read first) reaches the end time the
// blend times out (state 3): an idle one first restarts its wait, a running one of a played demo ends after the
// blend's length.
void sceneMainTickScreenSaver() {
  if (app::appMainGetDemoMode() == 0) {
    return;
  }
  sceneScreenSaver_s* const screenSaver = sceneMainGetScreenSaver();
  if (screenSaver->state != kSceneScreenSaverRunning) {
    screenSaver->clock += app::appGetDeltaTick();
  }
  sceneMainScreenSaverReadPads();
  app::demoLaunchData_s* demo = app::appMainGetDemoLaunchData();
  bool active = false;
  for (const int32_t activity : screenSaver->activity) {
    active = active || activity != 0;
  }
  if (demo != nullptr && demo->state == app::kDemoStateWaiting && active) {
    demo->state = app::kDemoStatePlayed;
    demo = app::appMainGetDemoLaunchData();
  }
  int32_t state = screenSaver->state;
  if (state != kSceneScreenSaverWaiting) {
    if (state == kSceneScreenSaverTimedOut && demo != nullptr) {
      sceneMainScreenSaverTimedOut();
    }
    return;
  }
  float clock = screenSaver->clock;
  float wait = screenSaver->wait;
  const float clockBefore = clock;
  float end;
  if (active) {
    end = wait + clock;
    screenSaver->start = clock;
    screenSaver->end = end;
    screenSaver->state = kSceneScreenSaverWaiting;
    state = kSceneScreenSaverWaiting;
  } else {
    end = screenSaver->end;
  }
  if (cutscene::cutsceneMainGetBlendCount() > 0 && demo != nullptr && demo->state == app::kDemoStatePlayed) {
    sceneCutsceneSetBlendState(kSceneScreenSaverRunning);
    clock = screenSaver->clock;
    state = screenSaver->state;
    end = screenSaver->end;
    wait = screenSaver->wait;
  }
  if (!(end > 0.0f) || clockBefore < end) {
    return;
  }
  if (state == kSceneScreenSaverIdle) {
    screenSaver->start = clock;
    screenSaver->end = wait + clock;
  } else if (state == kSceneScreenSaverRunning && demo != nullptr && demo->state == app::kDemoStatePlayed) {
    screenSaver->end = screenSaver->length + clock;
  }
  screenSaver->state = kSceneScreenSaverTimedOut;
}
DETIP_NATIVE(sub_822604B0, sceneMainTickScreenSaver);

// sceneCutsceneBlendIn() (name proposed): in a played kiosk demo, a waiting blend (state 1) started (state 2).
void sceneCutsceneBlendIn() {
  if (!DemoPlayed()) {
    return;
  }
  if (sceneMainGetScreenSaver()->state != kSceneScreenSaverWaiting) {
    return;
  }
  sceneCutsceneSetBlendState(kSceneScreenSaverRunning);
}
DETIP_NATIVE(sub_82260678, sceneCutsceneBlendIn);

// sceneCutsceneBlendOut() (name proposed): in a played kiosk demo, a running blend (state 2) set to end its length
// after the clock, and back to waiting (state 1).
void sceneCutsceneBlendOut() {
  if (!DemoPlayed()) {
    return;
  }
  sceneScreenSaver_s* const screenSaver = sceneMainGetScreenSaver();
  if (screenSaver->state != kSceneScreenSaverRunning) {
    return;
  }
  screenSaver->end = screenSaver->clock + screenSaver->length;
  screenSaver->state = kSceneScreenSaverWaiting;
}
DETIP_NATIVE(sub_822606C0, sceneCutsceneBlendOut);

}  // namespace detip::native::scene
