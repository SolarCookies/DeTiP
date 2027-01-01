// pinataavatar_inst, native: a pinata avatar's instance functions: its construct, destruct, draw and serialiser, its
// height offset from its volume, the occupancy its path object adds to the A star, its vertex path, placing it on the
// ground and moving it.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/garden/garden_access.h"
#include "game/garden/garden_types.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/pinataavatar/pinataavatar_pending.h"
#include "game/pinataavatar/pinataavatar_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_support.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::pinataavatar {

namespace {

constexpr uint32_t kDefaultHitPoints = 60;
constexpr uint32_t kDefaultDeflectPriority = 100;

// meGetActorAidFormat, inlined: the model's asset name pattern in the shared 2048 byte buffer (0x83E9ECB0).
constexpr char kAidOwnModel[] = "aid_model_pinata_%s_default*";      // 0x8213B354
constexpr char kAidByClass[] = "aid_model_pinata_%s_%s_%s_default*";  // 0x8213B374
constexpr char kPercentS[] = "%s";                                    // 0x8212E204, kept in the pattern for the version
constexpr char kClassUnknown[] = "Unknown";                          // 0x8213F5FC
constexpr int32_t kTagClassNone = 46;
constexpr int32_t kObjTypeActor = 1;
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kStatsNameSize = 288;

// The body volume the y offset is measured from, and the switch the search ignores.
constexpr uint32_t kVolumeLabelBody = 4;
constexpr uint32_t kAnySwitch = 0xFFFFFFFFu;

// The path object's flags the occupancy change sets, clears and keeps over the tick.
constexpr uint32_t kPathOccupies = 0x1;
constexpr uint32_t kPathKeptA = 0x8;
constexpr uint32_t kPathFree = 0x20;
constexpr uint32_t kPathKeptB = 0x40;

// The vertex path branch types that hold two vertices, and the list each is given.
constexpr int32_t kBranchTwoVertices[] = {2, 4, 12, 13};
constexpr int32_t kBranchVertices = 2;

// A food source not yet in the partition (scenePinataFoodSource_s.flags).
constexpr uint32_t kSourceInPartition = 0x200000;

// The pinatabg's class (the background a diggable surface belongs to), and the brush placing digs with.
constexpr uint32_t kClassPinataBg = 23;
constexpr uint32_t kBrushFlatten = 3;

// Node types of the serialised members.
constexpr uint32_t kTypeTrigger = static_cast<uint32_t>(-26520);
constexpr uint32_t kTypeTriggerActivator = static_cast<uint32_t>(-26519);
constexpr uint32_t kTypeJuice = static_cast<uint32_t>(-28532);
constexpr uint32_t kTypeImpact = static_cast<uint32_t>(-19498);
constexpr uint32_t kTypeAnim = 7001;

// The juice's can be placed call (0x8237ACF8): always 1.
uint32_t CanBePlaced([[maybe_unused]] avatar::avatarInst_s* avatar) {
  return 1;
}

// meGetActorAidFormat, inlined: "aid_model_pinata_%s_default*" when the stats use their own model, else the tag
// class's object type and name.
const char* ActorAidFormat(int32_t tag, int32_t useOwnModel) {
  char* buffer = stats::AidFormatBuffer();
  buffer[0] = 0;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (useOwnModel != 0) {
    std::snprintf(buffer, stats::kAidFormatBufferSize, kAidOwnModel, kPercentS);
    return buffer;
  }
  const char* className = tagClass != kTagClassNone ? support::supportPinataTagClassName(tagClass) : kClassUnknown;
  const char* objType = support::supportPinataTagClassifyGetClassObjType(tagClass);
  std::snprintf(buffer, stats::kAidFormatBufferSize, kAidByClass, objType, className, kPercentS);
  return buffer;
}

// A trigger the avatar points at, through its serialiser; a read stream that cannot begin it clears the pointer. The
// end's result is not checked.
template <typename T>
void SerialiseTrigger(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t type, int32_t (*serialiser)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, field->get(), name, type, 1) != 0) {
    serialiser(stream, field->get());
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    *field = nullptr;
  }
}

// The pinatabg's diggable surface of the scene the avatar's juice belongs to, null when it has none.
diggablesurface::diggablesurfaceInst_s* GroundOf(const pinatajuice::pinatajuiceInst_s* juice) {
  const garden::gardenMain_s* garden = juice->garden;
  if (garden == nullptr) {
    return nullptr;
  }
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden->scene);
  if (background == nullptr || background->objectInstance.defId != kClassPinataBg) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace

// TargetGroupOf(avatar): where the avatar keeps its target group's handle (+0x960).
support::supportPinataTargetHandle_s* TargetGroupOf(avatar::avatarInst_s* avatar) {
  return &PartOf(avatar)->targetGroup;
}

// The avatar's target group handle as its users read it inline (+0x960): where it is kept, and the handle itself, null
// for none. Native only, unmarked.
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar) {
  return TargetGroupOf(avatar);
}

ds::dsHandleUnit_s* pinataavatarGetTargetGroup(const avatar::avatarInst_s* avatar) {
  return *TargetGroupOf(const_cast<avatar::avatarInst_s*>(avatar));
}

Ptr<ds::dsHandleUnit_s> pinataavatarGetTargetGroup(avatar::avatarInst_s* home) {
  return *TargetGroupOf(home);
}

// _pinataavatarInstConstruct(avatar, params, isSerialising): the pinata's juice built into the avatar, 60 hit points,
// its model version from its stats' model asset (the extent reset with it unless serialising), its callouts and anim
// table, the juice's object functions, its deflection, A star occupancy and triggers by its stats, its vertex path,
// and its load unit loading its stats' bundles. Returns 1.
int32_t _pinataavatarInstConstruct(avatar::avatarInst_s* avatar, const obj::objParams_s* params, int32_t isSerialising) {
  pinataavatarInst_s* part = PartOf(avatar);
  pinatajuice::pinatajuiceInst_s* juice = &part->juice;
  avatar->_teamData = juice;
  pinatajuice::pinatajuiceInstConstruct(juice, params->scene, &entity::avatar_support::PinataAvatarParamsOf(params)->juice, avatar, static_cast<uint32_t>(isSerialising));
  const stats::statsCommon_s* stats = StatsOf(juice);

  // pinataavatarImpactInit, inlined.
  part->impact.hitPoints = kDefaultHitPoints;
  part->impact.successionTimer = 0.0f;

  if (stats != nullptr) {
    const char* format = ActorAidFormat(juice->tag, stats->useOwnModel);
    char aid[kAidTextSize];
    if (stats::statsCommonGetAid(stats, aid, format) != 0) {
      juice->modelVersionId = pinatajuice::pinatajuiceSetModelVersion(aid);
      // avatarExtentConstruct, inlined.
      avatar->_extent.animatedCylinder.cachedObjectSpace.isValid = 0;
      avatar->_extent.animatedCylinder.cachedObjectSpace.loadBalanceKey = 0;
      if (isSerialising == 0) {
        avatar::avatarExtentReset(avatar);
        avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, 0xFFFFFFFFu);
      }
    }
  }

  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (tagClass != kTagClassNone && support::supportPinataTagClassObjType(static_cast<uint32_t>(tagClass)) == kObjTypeActor) {
    support::supportPinataCallout_meRegisterActorCalloutAsset(avatar);
  } else {
    support::supportPinataCallout_meRegisterAvatarCalloutAsset(avatar);
  }

  // The anim table reference of the juice's tag, replacing (and closing) one the avatar opened itself.
  anim::animTable_s* reference = support::supportPinataAnimTableGetReference(juice->tag);
  if (reference != nullptr) {
    if (avatar->_anim.table != nullptr) {
      if (avatar->_anim.tableIsAsset != 0) {
        asset::assetManCloseData(avatar->_anim.table.get());
      }
      avatar->_anim.table = nullptr;
    }
    avatar->_anim.table = reference;
    avatar->_anim.tableIsAsset = 0;
  }

  pinatajuice::pinatajuiceInst_s* object = JuiceOf(avatar);
  if (object != nullptr) {
    pinatajuice::pinatajuiceInstSetObjectCanBePlaced(object, CanBePlaced);
    pinatajuice::pinatajuiceInstSetObjectPlaceHere(object, mePlaceHere);
    pinatajuice::pinatajuiceInstSetOnSetXZ(object, pinataavatarSetXZ);
    pinatajuice::pinatajuiceInstSetOnInsertFirst(object, pinataavatarAdjustOccupancyFromParams);
    object->onInsert = pinataavatarAdjustOccupancyFromParams;
  }

  if (isSerialising == 0 && support::supportPinataObjIsDecoy(avatar) == 0) {
    support::supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(avatar);
    avatar->_deflect.priority = kDefaultDeflectPriority;
  }

  app::appScene_s* scene = params->scene;
  part->canHaveAStarOccupancy = (stats != nullptr && stats->hasAStarOccupancy != 0) ? 1u : 0u;
  if (stats != nullptr && stats->hasTrigger != 0) {
    part->trigger = scene::scenePinataTriggerInit(garden::gardenMainGetTriggers(scene->game->garden), avatar, stats->triggerRange);
  } else {
    part->trigger = nullptr;
  }
  if (stats != nullptr && stats->activateTriggers != 0) {
    // The activator is a trigger avatar; pinataavatarInst_s types the field as a trigger (listed for consolidation).
    scene::scenePinataTriggerAvatar_s* activator = scene::scenePinataTriggerRegisterAvatar(garden::gardenMainGetTriggers(scene->game->garden), avatar, stats->activateTriggerRange);
    part->triggerActivator = reinterpret_cast<scene::scenePinataTrigger_s*>(activator);
  } else {
    part->triggerActivator = nullptr;
  }
  if (isSerialising == 0) {
    pinataavatarSetupVertexPath(avatar);
  }

  part->velocity = {0.0f, 0.0f, 0.0f};
  part->visible = 1;
  part->yOffset = 0.0f;
  part->lastCallout = 0xFFFFFFFFu;

  // The bundles of the stats the avatar's tag names, loaded through its load unit.
  char statsName[kStatsNameSize];
  uint8_t statsAid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(avatar->_pinata.tag, statsName);
  asset::statsCommonGetStatsAidFromTag(statsName, statsAid);
  asset::assetDbPackageManagerInitLoadUnit(&part->loadUnit.unit);
  asset::assetDbPackageManagerLoadBundlesX(statsAid, &part->loadUnit.unit, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_82512DC0, _pinataavatarInstConstruct);

// pinataavatarInst_Serialise(stream, avatar): the target group, the occupancy flags, both triggers, the juice, the
// impact, the hit points byte, the velocity, the y offset and the anim. Always 1.
int32_t pinataavatarInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* avatar) {
  pinataavatarInst_s* part = PartOf(avatar);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, entity::avatar_support::PinataAvatarInstanceSize());
  scene::scenePinataTargetGroupSerialiseX(stream, TargetGroupOf(avatar), avatar->scene, "targetGroup");
  serialise::RWBool(stream, &part->canHaveAStarOccupancy, "canHaveAStarOccupancy");
  serialise::RWBool(stream, &part->isOccupyingVirtualSpace, "isOccupyingVirtualSpace");
  SerialiseTrigger(stream, &part->trigger, "trigger", kTypeTrigger, scene::scenePinataTrigger_Serialise);
  auto* activator = reinterpret_cast<Ptr<scene::scenePinataTriggerAvatar_s>*>(&part->triggerActivator);
  SerialiseTrigger(stream, activator, "triggerActivator", kTypeTriggerActivator, scene::scenePinataTriggerAvatar_Serialise);
  serialise::RWStructure(stream, &part->juice, "juice", kTypeJuice, 1, pinatajuice::pinatajuiceInst_Serialise);
  serialise::RWStructure(stream, &part->impact, "impact", kTypeImpact, 1, pinataavatarImpact_Serialise);
  serialise::RWByte(stream, &part->hitPoints, "hitPoints");
  serialise::RWStructure(stream, &part->velocity, "velocity", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &part->yOffset, "yOffset");
  serialise::RWStructure(stream, &avatar->_anim, "_anim", kTypeAnim, 1, avatar::avatarAnim_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82513618, pinataavatarInst_Serialise);

// _pinataavatarInstDestruct(avatar): its anim table reference, drink sources and triggers released, and the bundles
// its load unit holds freed.
void _pinataavatarInstDestruct(avatar::avatarInst_s* avatar) {
  pinataavatarInst_s* part = PartOf(avatar);
  support::supportPinataAnimTableDiscardReference(part->juice.tag);
  support::supportPinataAvatarDrinkRemoveDrinkSources(avatar);
  if (part->trigger != nullptr) {
    scene::scenePinataTriggerFree(part->trigger);
    part->trigger = nullptr;
  }
  if (part->triggerActivator != nullptr) {
    scene::scenePinataTriggerUnregisterAvatar(reinterpret_cast<scene::scenePinataTriggerAvatar_s*>(part->triggerActivator.get()));
    part->triggerActivator = nullptr;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
}
DETIP_NATIVE(sub_82513138, _pinataavatarInstDestruct);

// pinataavatarInstDraw(avatar, params): the avatar drawn, unless a cutscene runs that hides it (0 then).
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params) {
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (app::appGetAllocatedCutscenes() != 0 && support::supportPinataCutsceneAvatarShouldBeHidden(juice->avatar) != 0) {
    return 0;
  }
  return avatar::meDrawInst(avatar, params);
}
DETIP_NATIVE(sub_825131B0, pinataavatarInstDraw);

// pinataavatarAdjustOccupancyFromParams(avatar, visible) (name proposed): pinataAvatarAdjustOccupancy with the stats'
// occupancy model (+696), 0 without stats.
void pinataavatarAdjustOccupancyFromParams(avatar::avatarInst_s* avatar, uint32_t visible) {
  const stats::statsCommon_s* stats = StatsOf(JuiceOf(avatar));
  pinataAvatarAdjustOccupancy(avatar, visible, stats != nullptr ? static_cast<uint32_t>(stats->canConstrainAStarFreeSpace) : 0u);
}
DETIP_NATIVE(sub_82513460, pinataavatarAdjustOccupancyFromParams);

// pinataavatarSetYOffset(avatar): the height of the avatar's body volume above its position, 0 without one.
void pinataavatarSetYOffset(avatar::avatarInst_s* avatar) {
  pinataavatarInst_s* part = PartOf(avatar);
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kVolumeLabelBody, 0, kAnySwitch, 1);
  if (volume == nullptr) {
    part->yOffset = 0.0f;
    return;
  }
  model::modelInst_s* model = avatar->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec centre;
  avatar::avatarVolumeUnitSphereTransform(volume, &avatar->_mtx.basis, pose, &centre);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  part->yOffset = centre.y - pos.y;
}
DETIP_NATIVE(sub_82513568, pinataavatarSetYOffset);

// pinataAvatarAdjustOccupancy(avatar, on, occupancy): the path object marked occupying (or free) and ticked with its
// 0x8 and 0x40 flags off, which come back afterwards when they were set. The occupancy model passed is not read.
void pinataAvatarAdjustOccupancy(avatar::avatarInst_s* avatar, uint32_t on, [[maybe_unused]] uint32_t occupancy) {
  scene::scenePathObject_s* pathObject = avatar->_pathObject.pathObject;
  if (pathObject == nullptr) {
    return;
  }
  if (on != 0) {
    pathObject->flags = (pathObject->flags | kPathOccupies) & ~kPathFree;
  } else {
    pathObject->flags = (pathObject->flags & ~kPathOccupies) | kPathFree;
  }
  const uint32_t kept = pathObject->flags;
  pathObject->flags = kept & ~kPathKeptA & ~kPathKeptB;
  avatar::avatarPathObjectTick(avatar);
  if ((kept & kPathKeptA) != 0) {
    pathObject->flags |= kPathKeptA;
  }
  if ((kept & kPathKeptB) != 0) {
    pathObject->flags |= kPathKeptB;
  }
}
DETIP_NATIVE(sub_8255E6F0, pinataAvatarAdjustOccupancy);

// pinataavatarSetupVertexPath(avatar): every vertex path branch of type 2, 4, 12 or 13 set to two free vertices (its
// free count moved by the change) and given an occupied list (pointer sized blocks, growing by 2) when it has none.
void pinataavatarSetupVertexPath(avatar::avatarInst_s* avatar) {
  const int32_t count = avatar->_vertexPath.maxBranchId;
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarVertexPathBranch_s& branch = avatar->_vertexPath.branch.get()[i];
    bool twoVertices = false;
    for (const int32_t type : kBranchTwoVertices) {
      twoVertices = twoVertices || branch.type == type;
    }
    if (!twoVertices) {
      continue;
    }
    const int32_t previous = branch.maxFreeCount;
    branch.maxFreeCount = kBranchVertices;
    branch.freeCount += kBranchVertices - previous;
    if (branch.occupiedList == nullptr) {
      branch.occupiedList = ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 2);
    }
  }
}
DETIP_NATIVE(sub_82513498, pinataavatarSetupVertexPath);

// pinataavatarSetXZ(avatar, pos, pyr): the avatar moved to pos (moved by its interact offset when its juice has one)
// and turned to pyr, each when given; with either, a juice with an interact offset disables its drink sources, else
// the drink sources follow the avatar (each placed at its model's origin locator, and put into the partition when it
// is not in it yet). The avatar's matrix is rebuilt.
void pinataavatarSetXZ(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr) {
  // The interact offset: the carrier's id half word the juice keeps at +552 (pickup.pickedUpBy.id), set while it has one.
  const auto interactOffset = [avatar] {
    uint16_t half = 0;
    std::memcpy(&half, &JuiceOf(avatar)->pickup.pickedUpBy.id, sizeof(half));
    return half != 0;
  };
  ml::mlVec where;
  if (pos != nullptr) {
    where = *pos;
    if (interactOffset()) {
      support::supportPinataAvatarApplyInteractOffsetToPos(avatar, &where);
    }
    avatar::avatarPosSet(avatar, &where);
  }
  if (pyr != nullptr) {
    avatar::avatarRotSetPYR(avatar, pyr);
  }
  if (pos != nullptr || pyr != nullptr) {
    if (interactOffset()) {
      support::supportPinataAvatarDrinkDisableDrinkSources(avatar);
      avatar::avatarMtxBuild(avatar);
      return;
    }
    ds::dsList_s* sources = JuiceOf(avatar)->drinkSourceList;
    if (sources != nullptr) {
      const uint8_t* end = sources->top;
      for (uint8_t* entry = sources->base; entry < end; entry += sources->blockSize) {
        scene::scenePinataFoodSource_s* source = *reinterpret_cast<Ptr<scene::scenePinataFoodSource_s>*>(entry);
        if (source == nullptr) {
          continue;
        }
        model::modelInst_s* model = avatar->_model.draw;
        const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
        db::dbLocatorGetPosition(nullptr, &avatar->_mtx.basis, pose, &where);
        scene::scenePinataFoodSourceUpdate(source, &where, source->manager->scene);
        if ((source->flags & kSourceInPartition) == 0) {
          source->flags |= kSourceInPartition;
          scene::_scenePartitionCubeUpdateOccupancy(&source->manager->scene->partition, &source->partition);
        }
      }
    }
  }
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_82513220, pinataavatarSetXZ);

// mePlaceHere(avatar, pos): with a diggable surface in the garden the avatar's juice belongs to, the ground at pos
// flattened under the avatar (the local brush of kind 3 with its interact radius), then the avatar set down at y 0,
// its matrix rebuilt and its path level brought to the surface. Returns 1.
uint32_t mePlaceHere(avatar::avatarInst_s* avatar, const ml::mlVec* pos) {
  diggablesurface::diggablesurfaceInst_s* surface = GroundOf(JuiceOf(avatar));
  if (surface == nullptr) {
    return 1;
  }
  ml::mlVec where;
  float radius = 0.0f;
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &where, &radius, 1);
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, pos, radius, 0.0f, 0.0f, kBrushFlatten, 1, 0, 0, 1, 1);
  avatar::avatarPosGet(avatar, &where);
  where.y = 0.0f;
  avatar::avatarPosSet(avatar, &where);
  avatar::avatarMtxBuild(avatar);
  support::supportPinataAvatarPathLevelDiggableSurface(avatar);
  return 1;
}
DETIP_NATIVE(sub_82513380, mePlaceHere);

}  // namespace detip::native::pinataavatar
