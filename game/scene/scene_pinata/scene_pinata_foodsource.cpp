// scene_pinata_foodsource, native: the food sources of the pinata garden (104 byte blocks of two page lists, one for the
// drinks of type 9 and one for the rest): inserting one, keeping its partition entry where its avatar is, eating from
// it and removing it, and saving and loading them. The fields other modules read inline are at the end.

#include <bit>
#include <cstdint>

#include "game/avatar/avatar_message_support.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The messages a source sends: the scene told a source goes (its address at +4), and what the source feeds told an
// avatar starts eating it or ate it (the avatar's mouth at +4).
constexpr uint32_t kMsgFoodSourceRemoved = 322;
constexpr uint32_t kMsgStartEating = 262;
constexpr uint32_t kMsgEaten = 263;

struct FoodSourceRemovedMsg {
  obj::objMsg_s head;
  Ptr<scenePinataFoodSource_s> source;
};

struct EatMsg {
  obj::objMsg_s head;
  ml::mlVec mouth;
};

// The mouth locator's id, and the partition shape of a source: a cylinder 3 high and 3 wide at its position.
constexpr uint32_t kLocatorMouth = 5;
constexpr uint8_t kShapeSize = 32;
constexpr uint8_t kShapeValid = 1;

// The flags a new source gets besides its type and flag: valid, enabled and in the partition.
constexpr uint32_t kFlagsKeptFromBlank = 0x001FFFFFu & ~(kFoodSourceTagIsOnAvatar | kFoodSourceExists);
constexpr uint32_t kFlagsOfNew = kFoodSourceValid | kFoodSourceEnabled | kFoodSourceExists;
constexpr uint32_t kFlagsTypeAndTag = 0xFFF80000u;

// The serialised source: the structure type of a drink in the workspace's loop (scenePinataFoodSource_s, -26530 as the
// guest passes it), and the background class that holds the garden's ground.
constexpr uint32_t kNodeFoodSource = 39006;
constexpr int32_t kDefIdPinataBg = 23;

// The removal message (322) sent to the scene with the source valid while it goes out.
void SendRemoved(app::appScene_s* scene, scenePinataFoodSource_s* source) {
  FoodSourceRemovedMsg msg{};
  obj::objMsgInit(&msg.head, kMsgFoodSourceRemoved);
  msg.source = source;
  sceneObjMsgSendToAllInScene(scene, &msg.head);
}

// The eat message (id) with the avatar's mouth sent to what the source feeds.
void SendEatMsg(scenePinataFoodSource_s* source, avatar::avatarInst_s* avatar, uint32_t id) {
  ml::mlVec mouth;
  scenePinataFoodSource_meGetMouth(avatar, &mouth);
  avatar::avatarInst_s* const target = source->owner;
  EatMsg msg{};
  obj::objMsgInit(&msg.head, id);
  msg.mouth = mouth;
  obj::objInstSendMsg(avatar::AsObj(target), &msg.head);
}

// One bit field of the flags (bits wide from shift) through serialiseStreamRW_BitsX, the value it gives back put in.
void SerialiseFlagBits(serialise::serialiseStream_s* stream, scenePinataFoodSource_s* source, uint32_t shift, uint32_t bits, const char* name) {
  const uint32_t mask = ((1u << bits) - 1u) << shift;
  const uint32_t value = serialise::serialiseStreamRW_BitsX(stream, (source->flags & mask) >> shift, bits, name);
  source->flags = (source->flags & ~mask) | ((value << shift) & mask);
}

// The garden's diggable ground of a scene: the garden's scene's first background, a pinatabg holding the surface. Null
// when the garden or its surface is missing.
diggablesurface::diggablesurfaceInst_s* GardenSurface(const app::appScene_s* scene) {
  const garden::gardenMain_s* const garden = scene->game->garden;
  if (garden == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background == nullptr || avatar::avatarInstGetDefId(background) != kDefIdPinataBg) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace

// scenePinataFoodSourceUpdate(source, pos, scene): the source's partition shape (a cylinder: kind 4, 32, valid, at the
// position, 3 high and 3 wide) set at pos (the avatar's position without one) and its occupancy updated. The shape's
// fourth byte is left as the entry has it (the original copies its frame's byte there, never written).
void scenePinataFoodSourceUpdate(scenePinataFoodSource_s* source, const ml::mlVec* pos, app::appScene_s* scene) {
  ml::mlVec at;
  if (pos != nullptr) {
    at = *pos;
  } else {
    avatar::avatarPosGet(source->avatar, &at);
  }
  prim::PrimCylinder_s& shape = source->partition.cylinder;
  shape.base = at;
  shape.axis = {0.0f, 3.0f, 0.0f};
  shape.head.type = prim::kPrimTypeCylinder;
  shape.radius = 3.0f;
  shape.head.size = kShapeSize;
  shape.head.valid = kShapeValid;
  _scenePartitionCubeUpdateOccupancy(&scene->partition, &source->partition);
}
DETIP_NATIVE(sub_82540538, scenePinataFoodSourceUpdate);

// scenePinataFoodSourceInsert(manager, target, avatar, pos, type, flag): a new source of the type for the avatar,
// feeding target, placed at pos (the avatar's position without one): its flags hold the type, the flag (tagIsOnAvatar),
// valid, enabled and exists, and its reference count of 0 kept from the blank.
scenePinataFoodSource_s* scenePinataFoodSourceInsert(scenePinataFoodSourceWorkspace_s* manager, avatar::avatarInst_s* target, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t type, uint32_t flag) {
  app::appScene_s* const scene = manager->scene;
  scenePinataFoodSource_s* const source = scenePinataFoodSourceInsertBlankX(manager, static_cast<int32_t>(type));
  const uint32_t packed = std::rotl((type << 9) | (flag & 1u), 19) & kFlagsTypeAndTag;
  const uint32_t old = source->flags;
  source->owner = target;
  source->avatar = avatar;
  source->claimedBy = nullptr;
  source->flags = packed | (old & kFlagsKeptFromBlank) | kFlagsOfNew;
  ml::mlVec at;
  if (pos != nullptr) {
    at = *pos;
  } else {
    avatar::avatarPosGet(avatar, &at);
  }
  scenePinataFoodSourceUpdate(source, &at, scene);
  return source;
}
DETIP_NATIVE(sub_82540620, scenePinataFoodSourceInsert);

// scenePinataFoodSourceInsertBlankX(manager, type): a cleared source from the manager's list for the type (the drinks
// have their own), owned by the manager, its partition entry initialised and its list mask (128 or 64) set.
scenePinataFoodSource_s* scenePinataFoodSourceInsertBlankX(scenePinataFoodSourceWorkspace_s* manager, int32_t type) {
  const bool drink = type == kFoodSourceTypeDrink;
  ds::dsPageList_s* const list = drink ? &manager->specialList : &manager->list;
  auto* const source = static_cast<scenePinataFoodSource_s*>(ds::dsPageListInsert(list));
  gl::glMemClear1(source, 0, sizeof(scenePinataFoodSource_s));
  source->manager = manager;
  scenePartitionInstInitialise(&source->partition, source);
  const uint32_t mask = drink ? kFoodSourceDrinkListMask : kFoodSourceListMask;
  source->partition.listMask |= mask;
  return source;
}
DETIP_NATIVE(sub_825406D8, scenePinataFoodSourceInsertBlankX);

// scenePinataFoodSource_meRemove(source): a source someone eats tells the scene it goes (message 322, valid
// meanwhile); it leaves the partition and goes back to its list's free queue (dsPageListRemove, inlined).
void scenePinataFoodSource_meRemove(scenePinataFoodSource_s* source) {
  scenePinataFoodSourceWorkspace_s* const manager = source->manager;
  const avatar::avatarInst_s* const eater = source->claimedBy;
  app::appScene_s* const scene = manager->scene;
  if (eater != nullptr) {
    source->flags |= kFoodSourceValid;
    SendRemoved(scene, source);
    source->flags &= ~kFoodSourceValid;
  }
  scenePartitionInst_s* const partition = &source->partition;
  _scenePartitionCubeRemoveOccupancy(&scene->partition, partition, &partition->occupiedMin, &partition->occupiedMax);
  source->flags &= ~kFoodSourceExists;
  const bool drink = (source->flags >> kFoodSourceTypeShift) == static_cast<uint32_t>(kFoodSourceTypeDrink);
  ds::dsPageList_s* const list = drink ? &manager->specialList : &manager->list;
  ++list->numFreeBlocks;
  source->manager = nullptr;
  ds::dsLinkedQueueNode_s* const node = ds::PageListFreeNode(source);
  ds::dsLinkedQueueSentinel_s& free = list->freeListSentinel;
  if (free.last == nullptr) {
    free.last = node;
  }
  node->next = free.first;
  free.first = node;
}
DETIP_NATIVE(sub_82540740, scenePinataFoodSource_meRemove);

// meTryRemove(source): the source removed when it is neither valid nor referenced; whether it was.
int32_t meTryRemove(scenePinataFoodSource_s* source) {
  const uint32_t flags = source->flags;
  if ((flags & kFoodSourceValid) != 0 || (flags & kFoodSourceRefCount) != 0) {
    return 0;
  }
  scenePinataFoodSource_meRemove(source);
  return 1;
}
DETIP_NATIVE(sub_82540820, meTryRemove);

// scenePinataFoodSourceGetValid(source): 0 only for a valid, enabled source nobody eats whose avatar's juice has no
// owner (+0x1C); 1 otherwise (and for no source or no juice).
int32_t scenePinataFoodSourceGetValid(scenePinataFoodSource_s* source) {
  if (source == nullptr) {
    return 1;
  }
  const uint32_t flags = source->flags;
  if ((flags & kFoodSourceValid) == 0 || (flags & kFoodSourceEnabled) == 0 || source->claimedBy != nullptr) {
    return 1;
  }
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(source->avatar);
  if (juice == nullptr) {
    return 1;
  }
  return juice->owner == 0 ? 0 : 1;
}
DETIP_NATIVE(sub_82540878, scenePinataFoodSourceGetValid);

// scenePinataFoodSource_meGetMouth(avatar, pos): pos set to the avatar's mouth (its first locator of kind 5, posed by
// its model when it has one), or to the avatar's position without a mouth.
void scenePinataFoodSource_meGetMouth(avatar::avatarInst_s* avatar, ml::mlVec* pos) {
  const db::dbLocatorUnit_s* const locator = avatar::avatarModelLocatorGetFirst(avatar, kLocatorMouth);
  if (locator == nullptr) {
    avatar::avatarPosGet(avatar, pos);
    return;
  }
  model::modelInst_s* const model = avatar::avatarInstGetModel(avatar);
  const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  db::dbLocatorGetPosition(locator, avatar::avatarInstGetMtx(avatar), pose, pos);
}
DETIP_NATIVE(sub_825408D0, scenePinataFoodSource_meGetMouth);

// scenePinataFoodSourceStartEating(source, avatar): what the source feeds told the avatar starts eating (message 262
// with its mouth), and the eat sent over the network unless a running session this box does not host handles it.
void scenePinataFoodSourceStartEating(scenePinataFoodSource_s* source, avatar::avatarInst_s* avatar) {
  SendEatMsg(source, avatar, kMsgStartEating);
  const live::liveSessionInst_s* const session = live::liveSessionsGetGroupZero();
  if (session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0) {
    return;
  }
  support::supportPinataAvatarEatNetSyncSendEat(avatar, source->owner);
}
DETIP_NATIVE(sub_82540968, scenePinataFoodSourceStartEating);

// scenePinataFoodSourceSetEaten(source, avatar): what the source feeds told it was eaten (message 263 with the mouth);
// nobody eats it and it is no longer enabled.
void scenePinataFoodSourceSetEaten(scenePinataFoodSource_s* source, avatar::avatarInst_s* avatar) {
  SendEatMsg(source, avatar, kMsgEaten);
  const uint32_t flags = source->flags;
  source->claimedBy = nullptr;
  source->flags = flags & ~kFoodSourceEnabled;
}
DETIP_NATIVE(sub_82540A08, scenePinataFoodSourceSetEaten);

// scenePinataFoodSourceRemove(source): the source made invalid and removed when nothing references it; else the
// scene is told it goes (message 322, valid meanwhile) and it is removed if it can be.
void scenePinataFoodSourceRemove(scenePinataFoodSource_s* source) {
  const uint32_t flags = source->flags & ~kFoodSourceValid;
  source->flags = flags;
  if ((flags & kFoodSourceValid) == 0 && (flags & kFoodSourceRefCount) == 0) {
    scenePinataFoodSource_meRemove(source);
    return;
  }
  app::appScene_s* const scene = source->manager->scene;
  source->flags = flags | kFoodSourceValid;
  SendRemoved(scene, source);
  source->flags &= ~kFoodSourceValid;
  meTryRemove(source);
}
DETIP_NATIVE(sub_82540A98, scenePinataFoodSourceRemove);

// scenePinataFoodSourceCloseRef(source): one reference dropped (the count wraps in its five bits); a source left
// invalid and unreferenced is removed. Returns 0.
int32_t scenePinataFoodSourceCloseRef(scenePinataFoodSource_s* source) {
  const uint32_t old = source->flags;
  const uint32_t count = (old >> kFoodSourceRefCountShift) - 1u;
  const uint32_t flags = (old & ~kFoodSourceRefCount) | ((count << kFoodSourceRefCountShift) & kFoodSourceRefCount);
  source->flags = flags;
  if ((flags & kFoodSourceValid) == 0 && (flags & kFoodSourceRefCount) == 0) {
    scenePinataFoodSource_meRemove(source);
  }
  return 0;
}
DETIP_NATIVE(sub_82540B38, scenePinataFoodSourceCloseRef);

// scenePinataFoodSourceWorkspace_Serialise(stream, workspace): every drink source of the garden's surface grid saved
// or loaded as a structure, inside a serialising loop; 0 without a scene, else 1.
int32_t scenePinataFoodSourceWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataFoodSourceWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(scenePinataFoodSourceWorkspace_s)));
  const app::appScene_s* const scene = workspace->scene;
  if (scene == nullptr) {
    return 0;
  }
  const diggablesurface::diggablesurfaceInst_s* const surface = GardenSurface(scene);
  if (surface == nullptr) {
    return 1;
  }
  const int32_t size = surface->maxNumAstarUnitsPerSide;
  const Ptr<scenePinataFoodSource_s>* const grid = surface->drinkSources;
  if (grid == nullptr) {
    return 1;
  }
  const int32_t count = static_cast<int32_t>(static_cast<uint32_t>(size) * static_cast<uint32_t>(size));
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t i = 0; i < count; ++i) {
    scenePinataFoodSource_s* const source = grid[i];
    if (serialise::serialiseStreamRW_BeginStructureX(stream, source, "drinkSourcesList", kNodeFoodSource, 1) != 0) {
      scenePinataFoodSource_Serialise(stream, source);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_82540B88, scenePinataFoodSourceWorkspace_Serialise);

// scenePinataFoodSource_Serialise(stream, source): a food source saved or loaded: its three pointers (cleared first on
// a read), its flag bit fields and its position; a loaded source is put back in the partition where it is. Returns 1.
int32_t scenePinataFoodSource_Serialise(serialise::serialiseStream_s* stream, scenePinataFoodSource_s* source) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(scenePinataFoodSource_s)));
  if (stream->streamType == serialise::kStreamRead) {
    source->owner = nullptr;
    source->avatar = nullptr;
    source->claimedBy = nullptr;
  }
  serialise::RWPointer(stream, &source->owner, "ownerObject");
  serialise::RWPointer(stream, &source->avatar, "onAvatar");
  serialise::RWPointer(stream, &source->claimedBy, "claimedBy");
  SerialiseFlagBits(stream, source, kFoodSourceTypeShift, kFoodSourceTypeBits, "type");
  SerialiseFlagBits(stream, source, kFoodSourceRefCountShift, kFoodSourceRefCountBits, "refCount");
  SerialiseFlagBits(stream, source, 22, 1, "valid");
  SerialiseFlagBits(stream, source, 21, 1, "enabled");
  SerialiseFlagBits(stream, source, 20, 1, "bad");
  SerialiseFlagBits(stream, source, 19, 1, "tagIsOnAvatar");
  SerialiseFlagBits(stream, source, 18, 1, "exists");
  serialise::RWStructure(stream, &source->partition.cylinder.base, "base", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  if (stream->streamType == serialise::kStreamRead) {
    scenePinataFoodSourceUpdate(source, &source->partition.cylinder.base, source->manager->scene);
  }
  return 1;
}
DETIP_NATIVE(sub_82540CB8, scenePinataFoodSource_Serialise);

// The bytes of a food source: the block size of the workspace's page lists.
uint32_t scenePinataFoodSourceSize() {
  return static_cast<uint32_t>(sizeof(scenePinataFoodSource_s));
}

// The fields other modules read and write inline.
app::appScene_s* scenePinataFoodSourceWorkspaceGetScene(const scenePinataFoodSourceWorkspace_s* manager) {
  return manager->scene;
}

scenePinataFoodSourceWorkspace_s* scenePinataFoodSourceGetManager(const scenePinataFoodSource_s* source) {
  return source->manager;
}

Ptr<avatar::avatarInst_s>* scenePinataFoodSourceGetOwner(scenePinataFoodSource_s* source) {
  return &source->owner;
}

Ptr<avatar::avatarInst_s>* scenePinataFoodSourceGetAvatar(scenePinataFoodSource_s* source) {
  return &source->avatar;
}

uint32_t* scenePinataFoodSourceGetFlags(scenePinataFoodSource_s* source) {
  return &source->flags;
}

scenePartitionInst_s* scenePinataFoodSourceGetPartition(scenePinataFoodSource_s* source) {
  return &source->partition;
}

ml::mlIntVec_s* scenePinataFoodSourceGetOccupancyA(scenePinataFoodSource_s* source) {
  return &source->partition.occupiedMin;
}

ml::mlIntVec_s* scenePinataFoodSourceGetOccupancyB(scenePinataFoodSource_s* source) {
  return &source->partition.occupiedMax;
}

}  // namespace detip::native::scene
