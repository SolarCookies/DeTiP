// entity_avatar_pinata_crate_storage, native: what a crate stores (stage 1
// entity_avatar_pinata_crate/entity_avatar_pinata_crate_storage.cpp): a unit per avatar (the avatar, or the create
// params to make it from), adding and removing them, hiding them, making them, freeing the storage, and unpacking the
// crate.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/garden/garden_in_play.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace crate;

namespace {

using Unit_s = entityAvatarPinataCrateStorageUnit_s;

// A stored unit's hide steps: none (0), waiting its turn (1), gone to the party (2), a storage crate's avatar waiting
// for its selector (3), done (4).
constexpr int32_t kHideNone = 0;
constexpr int32_t kHideWaiting = 1;
constexpr int32_t kHideGone = 2;
constexpr int32_t kHideSelector = 3;
constexpr int32_t kHideDone = 4;

// The hide's turns (0x8210AA10, 0.3 seconds apart) and the timer below which a turn has come (0x8204A4A0, 0.001).
constexpr float kHideStep = std::bit_cast<float>(0x3E99999Au);
constexpr float kHideDoneTime = std::bit_cast<float>(0x3A83126Fu);

// The selector strategy a storage crate's avatar waits for, and the hide effect it goes to the party with.
constexpr int32_t kStrategyStored = 1190;
constexpr uint32_t kHideEffect = 1;

// The tag class of an egg (12), whose stats name the tag it stands for (statsAvatarEgg_s.produceDb).
constexpr int32_t kTagClassPlant = 12;

// The picker's tag class (11): a player's cursor avatar.
constexpr int32_t kTagClassPicker = 11;

// A juice owned by a player's cursor while carried (8).
constexpr int32_t kOwnerCarried = 8;

// The messages it sends: made (318), unpacked (319) and packed (321).
constexpr uint32_t kMsgMade = 318;
constexpr uint32_t kMsgUnpacked = 319;
constexpr uint32_t kMsgPacked = 321;

// The ability a cursor's player needs to pack an avatar (122), the reward for filling a storage crate (11).
constexpr uint32_t kAbilityPack = 122;
constexpr uint32_t kRewardCrateFilled = 11;

// How a unit is cleared: unpacked (1) or unmarked (2).
constexpr uint32_t kClearUnpacked = 1;
constexpr uint32_t kClearUnmarked = 2;

// The player stats of an unpacked avatar.
constexpr uint32_t kStatUnpackedFamous = 9215;
constexpr uint32_t kStatUnpackedAnimal = 9368;
constexpr uint32_t kStatUnpackedPest = 9373;
constexpr uint32_t kStatUnpackedWildcard = 9374;
constexpr uint32_t kStatUnpackedVariant = 9375;
constexpr uint32_t kStatUnpackedValue = 9377;

// A message about an avatar and its scene (318 adds the crate).
struct AvatarSceneMsg {
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  Ptr<app::appScene_s> scene;
  Ptr<avatarInst_s> crate;
};

// The units a crate of an avatar has: its juice's stats' trading word (+708 on the console). Retail quirk: without
// stats the original reads guest address 708; natively that is 0.
uint32_t JuiceStatsCrateSize(const avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
  if (juice == nullptr || juice->statsUnit.get() == nullptr) {
    return 0;
  }
  return static_cast<uint32_t>(juice->statsUnit->common.get()->trading);
}

// The actor part of a stored pinata (guest +0x960), as game/actor's ActorOf finds it.
actor::actorInst_s* ActorOf(avatarInst_s* avatar) {
  return avatar_support::AvatarPartOf<actor::actorInst_s>(avatar);
}

// Whether a stored avatar counts toward the crate's wildcards: a pinata of variant 0 whose (animal) body is a wildcard.
bool IsWildcard(avatarInst_s* avatar) {
  return avatar->_pinata.tagClass == 0 && EntityAnimalBodyOf(ActorOf(avatar)->body)->isWildcard != 0;
}

// An avatar made from stored params destroyed and freed again (the factory's count of instances lowered).
void DestroyMade(avatarInst_s* avatar) {
  obj::objInst_s* inst = avatar_support::AsObj(avatar);
  obj::objFactory_meCallDestructor(inst, inst->defId, nullptr);
  gl::glMemFree(avatar);
}

// A unit back to its empty values.
void ResetUnit(Unit_s* unit) {
  unit->timer = 0.0f;
  unit->params = nullptr;
  unit->target = nullptr;
  unit->mode = kHideNone;
  unit->verifyIndex = -1;
  unit->disintegrated = 0;
}

// The cursor a picking avatar works for (its cursor part's player, +3780), when the picker is a player's (tag class 11).
cursor::cursorInst_s* PickerCursor(avatarInst_s* picker) {
  if (picker == nullptr || static_cast<int32_t>(picker->_pinata.tagClass) != kTagClassPicker) {
    return nullptr;
  }
  return CursorAvatarOf(picker)->player;
}

}  // namespace

// entityAvatarPinataCrateNetSyncHandleUnpack(inst, msg, offset) (name proposed): another box unpacked the crate: a
// surprise crate (kinds 1 to 3) takes the sender's key as the player who directed it and opens its surprise, else it
// finishes unpacking.
void entityAvatarPinataCrateNetSyncHandleUnpack(avatarInst_s* inst, platform::online::liveMsg_s* msg, uint32_t offset) {
  const uint8_t key = entityAvatarPinataCrateNetSyncReadUnpackKey(msg, offset);
  const int32_t state = CrateOf(inst)->surprise.surpriseType;
  if (state > 0 && state < 4) {
    Juice(inst)->lastDirectedBy = key;
    _entityAvatarPinataCrateInstSetMode(inst, kCrateModeSurprise);
    return;
  }
  entityAvatarPinataCrateInstFinishedUnpack(inst);
}
DETIP_NATIVE(sub_8232AAF8, entityAvatarPinataCrateNetSyncHandleUnpack);

// entityAvatarPinataCrate_meTellCursorMarkers(inst) (name proposed): the crate markers (type 13) of both players'
// cursors of the crate's scene told about it.
void entityAvatarPinataCrate_meTellCursorMarkers(avatarInst_s* inst) {
  if (inst == nullptr) {
    return;
  }
  app::appScene_s* scene = inst->scene;
  if (scene == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    cursor::cursorMain_s* workspace = cursor::cursorMainGetWorkspace(scene);
    cursor::cursorInst_s* cursor = cursor::cursorMainGetPlayerCursor(workspace, i);
    if (cursor == nullptr) {
      continue;
    }
    cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
    if (marker != nullptr && marker->mode == cursor::kMarkerModePackCrate) {
      cursor::cursorMarkerCrateShowTargetInfo(marker, inst);
    }
  }
}
DETIP_NATIVE(sub_8232ABC8, entityAvatarPinataCrate_meTellCursorMarkers);

// entityAvatarPinataCrateStorageSetupHideAnimals(inst): on the host, each stored avatar hides after its turn (0.3
// seconds apart); empty units are marked done. (Its callers pass a second word it never reads.)
void entityAvatarPinataCrateStorageSetupHideAnimals(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  if (IsClient() || part->storage.maxObj == 0) {
    return;
  }
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    Unit_s& unit = part->storage.units[i];
    if (unit.target.get() != nullptr) {
      unit.mode = kHideWaiting;
      const float turn = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(i))));
      unit.timer = turn * kHideStep;
    } else {
      unit.validTarget = 0;
      unit.mode = kHideDone;
    }
  }
}
DETIP_NATIVE(sub_8232AD58, entityAvatarPinataCrateStorageSetupHideAnimals);

// entityAvatarPinataCrateCreateAllThoseThatAreJustParams(inst): every unit that holds only params gets its avatar made
// (in the crate's scene) and shown. (Its callers pass a second word it never reads.)
void entityAvatarPinataCrateCreateAllThoseThatAreJustParams(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    Unit_s& unit = part->storage.units[i];
    if (unit.target.get() != nullptr || unit.params.get() == nullptr) {
      continue;
    }
    avatarInst_s* avatar = entityAvatarPinataCrateStorageCreate(inst, i, inst->scene, 1u);
    support::supportPinataAvatarHideRemove(avatar, 0xFFFFFFFFu);
    unit.validTarget = 0;
  }
}
DETIP_NATIVE(sub_8232AFD0, entityAvatarPinataCrateCreateAllThoseThatAreJustParams);

// entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams(inst): the avatars made from params that are
// shown destroyed and freed again. (Its callers pass a second word it never reads.)
void entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    Unit_s& unit = part->storage.units[i];
    avatarInst_s* avatar = unit.target;
    if (avatar == nullptr || unit.validTarget != 0) {
      continue;
    }
    DestroyMade(avatar);
    const uint32_t alive = obj::objFactoryInstanceCount();
    unit.target = nullptr;
    obj::objFactoryInstanceCount() = alive - 1u;
  }
}
DETIP_NATIVE(sub_8232B058, entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams);

// entityAvatarPinataCrateStorageGetUsed(inst) (name proposed): the stored units in use (the juice's meter).
uint32_t entityAvatarPinataCrateStorageGetUsed(avatarInst_s* inst) {
  return CrateOf(inst)->storage.numOfObj;
}
DETIP_NATIVE(sub_8232B1E8, entityAvatarPinataCrateStorageGetUsed);

// entityAvatarPinataCrateStorageRemoveLast(inst): the last stored avatar removed (unmarked); returns it, or null for
// none.
avatarInst_s* entityAvatarPinataCrateStorageRemoveLast(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  const uint32_t used = part->storage.numOfObj;
  if (used == 0) {
    return nullptr;
  }
  avatarInst_s* avatar = part->storage.units[used - 1].target;
  entityAvatarPinataCrateStorageRemove(inst, avatar, kClearUnmarked);
  return avatar;
}
DETIP_NATIVE(sub_8232B8E0, entityAvatarPinataCrateStorageRemoveLast);

// entityAvatarPinataCrateStorageUndo(inst, index): the avatar stored at index taken back out: a plant's tag returns to
// the garden's budget, the avatar leaves the scene (unless it is on its way out already) and the unit is emptied.
void entityAvatarPinataCrateStorageUndo(avatarInst_s* inst, uint32_t index) {
  Unit_s& unit = CrateOf(inst)->storage.units[index];
  avatarInst_s* avatar = unit.target;
  if (static_cast<int32_t>(avatar->_pinata.tagClass) == kTagClassPlant) {
    stats::statsManagerUnit_s* stats = stats::meLoadStats(avatar->_pinata.tag);
    const int32_t tag = stats::StatsAs<stats::statsAvatarEgg_s>(stats->common.get())->produceDb;
    --stats->refCount;
    garden::gardenBudgetRemoveTag(tag, support::supportPinataTagClassify(tag));
  }
  RemoveFromScene(unit.target);
  unit.target = nullptr;
}
DETIP_NATIVE(sub_8232BAD8, entityAvatarPinataCrateStorageUndo);

// entityAvatarPinataCrateStorageGetTag(inst, index): the tag of what unit index holds: its avatar's, or its params'
// (of version 1 or 2, a pinata actor's or another's); 1 for none.
int32_t entityAvatarPinataCrateStorageGetTag(avatarInst_s* inst, uint32_t index) {
  if (CrateOf(inst)->storage.units.get() == nullptr) {
    return kTagNone;
  }
  const Unit_s* unit = Unit(inst, index);
  const avatarInst_s* avatar = unit->target;
  if (avatar != nullptr) {
    return avatar->_pinata.tag;
  }
  const obj::objNetSyncCreateParams_s* params = unit->params;
  if (params == nullptr) {
    return kTagNone;
  }
  const int32_t kind = static_cast<int32_t>(params->versionNumber);
  if (kind == 1) {
    return static_cast<int32_t>(ParamsWord(params, params->defId == kClassPinataActor ? 56u : 52u));
  }
  if (kind == 2) {
    return static_cast<int32_t>(ParamsWord(params, params->defId == kClassPinataActor ? 40u : 36u));
  }
  return kTagNone;
}
DETIP_NATIVE(sub_8232BB78, entityAvatarPinataCrateStorageGetTag);

// entityAvatarPinataCrateStorageTryUnpack(inst, parent, cashIn, empty, player): whether the crate may be unpacked: an
// item crate when the garden's budget has room for its tag (else the player is warned); a crate of avatars when it is
// empty (*empty set, its cash cashed in), when its pests unpacked (an emptied crate cashes in), or when there is room.
uint32_t entityAvatarPinataCrateStorageTryUnpack(avatarInst_s* inst, void* parent, uint32_t cashIn, uint32_t* empty, uint32_t player) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  if (empty != nullptr) {
    *empty = 0;
  }
  const int32_t tag = part->accessory.tag;
  if (tag != kTagCoins && tag != kTagNone) {
    const int32_t available = garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag));
    if (available == 0) {
      entityAvatarPinataCrateWarnPlayerOfLowSpace(inst, player);
    }
    return static_cast<uint32_t>(available);
  }
  if (part->storage.numOfObj == 0) {
    if (empty != nullptr) {
      *empty = 1;
    }
    if (cashIn != 0) {
      support::supportPinataCrateCashInCredits(inst, parent);
    }
    return 0;
  }
  if (meEntityAvatarPinataCrateStorageUnpackPests(inst, player) != 0) {
    if (part->storage.numOfObj == 0) {
      support::supportPinataCrateCashInCredits(inst, parent);
    }
    return 0;
  }
  return static_cast<uint32_t>(entityAvatarPinataCrateInstIsRoomToUnpack(inst, 1u, player));
}
DETIP_NATIVE(sub_8232BC00, entityAvatarPinataCrateStorageTryUnpack);

// entityAvatarPinataCrateStorageFxEffectDisintegrateCallback(inst, data): the disintegrate effect of a unit ended. The
// effect's data is the unit's index (a word on the guest, carried in the data pointer natively).
void entityAvatarPinataCrateStorageFxEffectDisintegrateCallback(avatarInst_s* inst, void* data) {
  const auto index = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
  Unit(inst, index)->disintegrated = 1;
}
DETIP_NATIVE(sub_8232BCF0, entityAvatarPinataCrateStorageFxEffectDisintegrateCallback);

// meEntityAvatarPinataCrateInstSetupStorage(inst): the units made, cleared, once (the juice's meter told how many);
// returns the first unit not in use.
Unit_s* meEntityAvatarPinataCrateInstSetupStorage(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  if (part->storage.units.get() == nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
    const uint32_t count = part->storage.maxObj;
    juice->display.meterMin = 0;
    juice->display.meterMax = static_cast<int32_t>(count);
    part->storage.units = static_cast<Unit_s*>(gl::glMemAllocCleared(part->storage.maxObj * static_cast<uint32_t>(sizeof(Unit_s))));
    for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
      Unit_s& unit = part->storage.units[i];
      if (unit.params.get() != nullptr) {
        gl::glMemFree(unit.params);
        unit.params = nullptr;
      }
      unit.mode = kHideNone;
      unit.params = nullptr;
      unit.timer = 0.0f;
      unit.verifyIndex = -1;
      unit.disintegrated = 0;
      unit.target = nullptr;
    }
  }
  return Unit(inst, part->storage.numOfObj);
}
DETIP_NATIVE(sub_8232C048, meEntityAvatarPinataCrateInstSetupStorage);

// meEntityAvatarPinataCrateClearUnit(crate, unit, how): a unit emptied: its params freed; its avatar unpacked (how 1),
// or unmarked (how 2: the packed flags cleared, told so, and the other boxes told unless this is a client of a running
// session); the unit back to its empty values. Returns the avatar it held.
avatarInst_s* meEntityAvatarPinataCrateClearUnit(avatarInst_s* crate, Unit_s* unit, uint32_t how) {
  avatarInst_s* held = unit->target;
  if (unit->params.get() != nullptr) {
    gl::glMemFree(unit->params);
    unit->params = nullptr;
  }
  avatarInst_s* avatar = unit->target;
  if (avatar != nullptr) {
    if (how == kClearUnpacked) {
      meEntityAvatarPinataCrateTellTargetItsUnpacked(crate, avatar);
    } else if (how == kClearUnmarked) {
      SetJuiceFlags(Juice(avatar), kJuicePackedMask, 0u);
      support::supportPinataMsg_Send_AvatarUnmarked(avatar);
      if (!ClientOfRunningSession()) {
        const uint32_t index = CrateOf(crate)->storage.numOfObj - 1u;
        const int32_t tag = index != 0 ? entityAvatarPinataCrateStorageGetTag(crate, 0u) : 0;
        entityAvatarPinataCrateNetSyncSendUnmarked(avatar, crate, tag, index);
      }
    }
  }
  ResetUnit(unit);
  return held;
}
DETIP_NATIVE(sub_8232BF38, meEntityAvatarPinataCrateClearUnit);

// entityAvatarPinataCrateStorageFree(crate, how): every unit cleared (its avatar taken out of the scene when the
// crate's contents go with it and it is not on its way out), the units freed, the counts reset, the group and variant
// let go (back to 1 and 46), and the juice's meter cleared.
void entityAvatarPinataCrateStorageFree(avatarInst_s* crate, uint32_t how) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  if (part->storage.units.get() != nullptr) {
    for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
      avatarInst_s* avatar = meEntityAvatarPinataCrateClearUnit(crate, &part->storage.units[i], how);
      if (avatar != nullptr && part->destroyContentsWhenComplete != 0) {
        RemoveFromScene(avatar);
      }
    }
    gl::glMemFree(part->storage.units);
    part->storage.units = nullptr;
  }
  uint32_t flags = part->properties;
  part->storage.numOfObj = 0;
  part->storage.maxObj = 0;
  if ((flags & kCratePropertyGroup) != 0) {
    part->storage.storedTag = 1;
    part->properties = flags & ~kCratePropertyGroup;
  }
  flags = part->properties;
  if ((flags & kCratePropertyVariant) != 0) {
    part->storage.storedTagClass = 46;
    part->properties = flags & ~kCratePropertyVariant;
  }
  pinatajuice::pinatajuiceInst_s* juice = Juice(crate);
  juice->display.meterMin = 0;
  juice->display.meterMax = 0;
}
DETIP_NATIVE(sub_8232AC50, entityAvatarPinataCrateStorageFree);

// entityAvatarPinataCrateStorageTickHideAnimals(crate): on the host, each stored avatar through its hide steps: its
// turn counting down (1) until it goes to the party (2, or 3 for a storage crate; taken out of the scene when the
// crate's contents go with it), then waiting to disintegrate (2 to 4), a storage crate's avatar until its selector does
// strategy 1190 (3 back to 2), and done (4). Returns whether every unit is done (0 on a client).
uint32_t entityAvatarPinataCrateStorageTickHideAnimals(avatarInst_s* crate) {
  if (IsClient()) {
    return 0;
  }
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  uint32_t done = 0;
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    Unit_s& unit = part->storage.units[i];
    switch (unit.mode) {
      case kHideWaiting: {
        if (std::bit_cast<uint32_t>(unit.timer) != 0) {
          const float left = unit.timer - unit.target->_timer.secs;
          unit.timer = std::max(left, 0.0f);
        }
        if (!(unit.timer < kHideDoneTime)) {
          break;
        }
        unit.disintegrated = 0;
        unit.mode = IsStoreCrate(crate) ? kHideSelector : kHideGone;
        avatarInst_s* avatar = unit.target;
        if (avatar == nullptr) {
          break;
        }
        support::supportPinataAvatarHideRemoveToParty(avatar, crate, kHideEffect, entityAvatarPinataCrateStorageFxEffectDisintegrateCallback, crate, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
        if (part->destroyContentsWhenComplete != 0) {
          scene::sceneAvatarRemoveInstX(unit.target);
          unit.target = nullptr;
        }
        break;
      }
      case kHideGone:
        if (unit.disintegrated != 0) {
          unit.mode = kHideDone;
        }
        break;
      case kHideSelector: {
        auto* strategy = reinterpret_cast<entityStrategyPinataAnimalInst_s*>(ActorOf(unit.target)->strategy.get());
        if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyStored, &strategy->_selector) != 0) {
          unit.mode = kHideGone;
        }
        break;
      }
      case kHideDone:
        ++done;
        break;
      default:
        break;
    }
  }
  return part->storage.maxObj == done ? 1u : 0u;
}
DETIP_NATIVE(sub_8232AE10, entityAvatarPinataCrateStorageTickHideAnimals);

// entityAvatarPinataCrateSendingAvatars(crate): on the host, each stored avatar loses its packed flags and, in a scene,
// the scene's objects, its controllers, the UI and its effects hear message 321 (the avatar and its scene).
void entityAvatarPinataCrateSendingAvatars(avatarInst_s* crate) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  if (IsClient() || part->storage.units.get() == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    avatarInst_s* avatar = part->storage.units[i].target;
    if (avatar == nullptr) {
      continue;
    }
    SetJuiceFlags(Juice(avatar), kJuicePackedMask, 0u);
    if (avatar->scene.get() == nullptr) {
      continue;
    }
    AvatarSceneMsg msg;
    obj::objMsgInit(&msg.head, kMsgPacked);
    app::appScene_s* scene = avatar->scene;
    msg.avatar = avatar;
    msg.scene = scene;
    scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
    for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
      auto* listener = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
      link = link->nextPtr;
      listener->objInstance.func->message(&listener->objInstance, &msg.head);
    }
    ui::uiSystemMessageHandler(&msg);
    scene::sceneEffectsBroadcastMessage(&scene->effect, &msg.head);
  }
}
DETIP_NATIVE(sub_8232B0F0, entityAvatarPinataCrateSendingAvatars);

// entityAvatarPinataCrateStorageCanAdd(crate, avatar, params, cursor): whether the avatar may go in: of the crate's
// storage group and variant when it is held to them, the host's player allowed ability 122 when a cursor packs it,
// and room: a client checks only the group and the unit count (a crate without units by the avatar's crate size), the
// host also that a plain crate is of its group and the avatar is not stored already.
uint32_t entityAvatarPinataCrateStorageCanAdd(avatarInst_s* crate, avatarInst_s* avatar, [[maybe_unused]] const obj::objNetSyncCreateParams_s* params, cursor::cursorInst_s* cursor) {
  if (avatar == nullptr) {
    return 1;
  }
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  const uint32_t flags = part->properties;
  if ((flags & kCratePropertyGroup) != 0 && part->storage.storedTag != support::supportPinataAnimalGetBaseTag(avatar->_pinata.tag)) {
    return 0;
  }
  if ((flags & kCratePropertyVariant) != 0 && part->storage.storedTagClass != static_cast<int32_t>(avatar->_pinata.tagClass)) {
    return 0;
  }
  if (cursor != nullptr && support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityPack, 0u, player::playerMainGetHost()) == 0) {
    return 0;
  }
  if (IsClient()) {
    const uint32_t used = part->storage.numOfObj;
    if (used == 0) {
      return JuiceStatsCrateSize(avatar) != 0 ? 1u : 0u;
    }
    if (part->storage.storedTag != support::supportPinataAnimalGetBaseTag(avatar->_pinata.tag)) {
      return 0;
    }
    return used < part->storage.maxObj ? 1u : 0u;
  }
  if (part->storage.units.get() == nullptr) {
    return JuiceStatsCrateSize(avatar) != 0 ? 1u : 0u;
  }
  if (!IsStoreCrate(crate) && part->storage.storedTag != support::supportPinataAnimalGetBaseTag(avatar->_pinata.tag)) {
    return 0;
  }
  const uint32_t count = part->storage.maxObj;
  for (uint32_t i = 0; i < count; ++i) {
    if (part->storage.units[i].target.get() == avatar) {
      return 0;
    }
  }
  return part->storage.numOfObj < count ? 1u : 0u;
}
DETIP_NATIVE(sub_8232B500, entityAvatarPinataCrateStorageCanAdd);

// entityAvatarPinataCrateStorageAdd(crate, avatar, params, cursor): when it may go in, the first avatar sets the
// crate's group (or variant, for a storage crate; the cursor's crate marker shows the group) and unit count; the avatar
// takes the next unit with a copy of its params, is marked packed (the scene and the other boxes told), and counts
// toward the wildcards. A full storage crate makes the cursor's marker recoil and pick a new target, sends the
// challenges its factory crate when it is theirs, and rewards a remote cursor. Returns whether it went in.
uint32_t entityAvatarPinataCrateStorageAdd(avatarInst_s* crate, avatarInst_s* avatar, const obj::objNetSyncCreateParams_s* params, cursor::cursorInst_s* cursor) {
  const uint32_t ok = entityAvatarPinataCrateStorageCanAdd(crate, avatar, params, cursor);
  if (ok == 0) {
    return ok;
  }
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  if (part->storage.maxObj == 0) {
    if (!IsStoreCrate(crate)) {
      const int32_t group = support::supportPinataAnimalGetBaseTag(avatar->_pinata.tag);
      const uint32_t flags = part->properties;
      part->storage.storedTag = group;
      part->properties = flags | kCratePropertyGroup;
      if (cursor != nullptr && cursor::cursorInstGetMarker(cursor)->mode == cursor::kMarkerModePackCrate) {
        cursor::cursorDisplaySetCrateGroup(cursor::cursorInstGetDisplay(cursor), group);
      }
    } else {
      const uint32_t flags = part->properties;
      part->storage.storedTagClass = 0;
      part->properties = flags | kCratePropertyVariant;
    }
    part->storage.maxObj = JuiceStatsCrateSize(avatar);
  }
  Unit_s* unit = meEntityAvatarPinataCrateInstSetupStorage(crate);
  unit->target = avatar;
  unit->validTarget = 1;
  unit->params = nullptr;
  if (params != nullptr) {
    auto* copy = static_cast<obj::objNetSyncCreateParams_s*>(gl::glMemAlloc(params->size));
    unit->params = copy;
    const uint32_t size = params->size;
    if (size != 0 && copy != params) {
      std::memcpy(copy, params, size);
    }
  }
  ++part->storage.numOfObj;
  avatarInst_s* stored = unit->target;
  if (stored != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = Juice(stored);
    if (stored->scene.get() != nullptr) {
      support::supportPinataMsg_BroadcastToScene_AvatarPacked(stored, crate);
    }
    SetJuiceFlags(juice, 0u, kJuicePacked);
    if (!ClientOfRunningSession()) {
      const uint32_t used = part->storage.numOfObj;
      const int32_t tag = used != 0 ? entityAvatarPinataCrateStorageGetTag(crate, 0u) : 0;
      entityAvatarPinataCrateNetSyncSendAvatarPacked(crate, stored, tag, used);
    }
    if (IsWildcard(avatar)) {
      const int32_t wildcards = part->numWildcards + 1;
      part->numWildcards = wildcards;
      if (wildcards == 1) {
        entityAvatarPinataCrateNetSyncSendStorageFlag(crate, 1u);
      }
    }
  }
  if (!IsStoreCrate(crate) || part->storage.numOfObj != part->storage.maxObj || cursor == nullptr) {
    return ok;
  }
  cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
  avatarInst_s* picked = pinatajuice::pinatajuiceGetPickedUp(Juice(marker->tokens[cursor::kMarkerTokenFirst]));
  const obj::gameIdComplete_s* id = cursor::cursorInstGetGameId(cursor);
  if (picked != crate && picked != avatar && static_cast<int8_t>(obj::objIdIsLocal(id->key, id->save)) == -1) {
    return ok;
  }
  cursor::cursorMarkerRecoil(marker, 0u, 0u);
  cursor::cursorMarkerNetSyncSendRecoil(marker, 0u);
  // The original passes a sixth word (0) the function does not take.
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, cursor::cursorMarkerGetActiveToken(marker), nullptr, 3u, 1u);
  if (garden::gardenMainGetGarden() != nullptr) {
    void* challenges = garden::gardenMainChallenges(crate->scene->game->garden).get();
    auto* runtime = static_cast<scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(challenges);
    if (crate == runtime->crate.get()) {
      scenecontrol::entitySceneControlPinataChallengesSendFactoryCrate(runtime);
    }
  }
  if (cursor::cursorInstGetRemote(cursor) != 0) {
    support::supportPinataRewardPlayerForAction(kRewardCrateFilled, cursor::cursorInstGetKey(cursor), cursor, crate, 0u);
  }
  return ok;
}
DETIP_NATIVE(sub_8232B1F0, entityAvatarPinataCrateStorageAdd);

// entityAvatarPinataCrateStorageRemove(crate, avatar, how): the avatar's unit cleared (a carried avatar's carrying
// marker recoils, or counts one placed less), the units after it moved down and the last emptied, the wildcards
// counted down; an emptied plain crate shows the empty group on its picker's display and frees its storage. Returns
// whether the avatar was stored.
uint32_t entityAvatarPinataCrateStorageRemove(avatarInst_s* crate, avatarInst_s* avatar, uint32_t how) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  uint32_t removed = 0;
  if (part->storage.units.get() != nullptr && part->storage.maxObj != 0) {
    Unit_s* unit = part->storage.units;
    uint32_t index = 0;
    while (unit->target.get() != avatar) {
      ++index;
      ++unit;
      if (!(index < part->storage.maxObj)) {
        unit = nullptr;
        break;
      }
    }
    if (unit != nullptr) {
      const pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
      if (juice != nullptr && juice->owner == kOwnerCarried) {
        cursor::cursorInst_s* cursor = PickerCursor(pinatajuice::pinatajuiceGetPickingUp(Juice(crate)));
        if (cursor != nullptr) {
          cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
          if (marker->mode == cursor::kMarkerModeUnpackCrate) {
            if (cursor::cursorMarkerGetPickedUp(marker) == avatar) {
              cursor::cursorMarkerRecoil(marker, 1u, 0u);
            } else {
              marker->shopCount -= 1u;
            }
          }
        }
      }
      meEntityAvatarPinataCrateClearUnit(crate, unit, how);
      --part->storage.numOfObj;
      if (IsWildcard(avatar)) {
        const int32_t wildcards = part->numWildcards - 1;
        part->numWildcards = wildcards;
        if (wildcards == 0) {
          entityAvatarPinataCrateNetSyncSendStorageFlag(crate, 0u);
        }
      }
      const uint32_t count = part->storage.maxObj;
      if (count - 1u > index) {
        std::memmove(static_cast<void*>(unit), static_cast<const void*>(unit + 1), (count - index - 1u) * sizeof(Unit_s));
      }
      ResetUnit(&part->storage.units[part->storage.maxObj - 1u]);
      removed = 1;
    }
  }
  if (IsStoreCrate(crate) || part->storage.numOfObj != 0) {
    return removed;
  }
  cursor::cursorInst_s* cursor = PickerCursor(pinatajuice::pinatajuiceGetPickingUp(Juice(crate)));
  if (cursor != nullptr) {
    cursor::cursorDisplaySetCrateGroup(cursor::cursorInstGetDisplay(cursor), support::supportPinataAnimalGetBaseTag(kTagNone));
  }
  entityAvatarPinataCrateStorageFree(crate, 0u);
  return removed;
}
DETIP_NATIVE(sub_8232B6D0, entityAvatarPinataCrateStorageRemove);

// entityAvatarPinataCrateStorageCreate(crate, index, scene, mark): the avatar of a unit made from its params (marked
// with property 256 first when asked; version 2 params only when the garden's budget has room for their tag), placed
// at the crate and told it was made (message 318); it is marked unpacked, which the host sends on. Returns it, or null.
avatarInst_s* entityAvatarPinataCrateStorageCreate(avatarInst_s* crate, uint32_t index, app::appScene_s* scene, uint32_t mark) {
  constexpr uint32_t kPropertyMarked = 256;
  Unit_s* unit = Unit(crate, index);
  if (mark != 0) {
    unit->params->properties |= kPropertyMarked;
  }
  obj::objNetSyncCreateParams_s* params = unit->params;
  const int32_t kind = static_cast<int32_t>(params->versionNumber);
  obj::objInst_s* made = nullptr;
  bool create = false;
  if (kind == 1) {
    made = obj::objNetSyncExecuteDOV1CreateSLAVEParams(params);
    create = true;
  } else if (kind == 2) {
    const uint32_t classId = params->defId;
    int32_t tag = 0;
    if (classId == kClassPinataActor) {
      tag = static_cast<int32_t>(ParamsWord(params, 40u));
    } else if (obj::objDefGetUnit(static_cast<int32_t>(classId))->parentId == static_cast<int32_t>(kClassPinataAvatar) || classId == kClassPinataAvatar) {
      tag = static_cast<int32_t>(ParamsWord(params, 36u));
    }
    if (garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag)) != 0) {
      made = obj::objNetSyncExecuteDOV2CreateParams(unit->params);
      create = true;
    }
  }
  if (create) {
    unit->target = avatar_support::AsAvatar(made);
    unit->validTarget = 1;
  }
  if (unit->target.get() == nullptr) {
    return nullptr;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(crate, &pos);
  avatar::avatarPosSet(unit->target, &pos);
  avatar::avatarMtxBuild(unit->target);
  avatarInst_s* target = unit->target;
  pinatajuice::pinatajuiceInst_s* juice = Juice(target);
  AvatarSceneMsg msg;
  obj::objMsgInit(&msg.head, kMsgMade);
  msg.avatar = target;
  msg.scene = scene;
  msg.crate = crate;
  SendMsg(target, &msg.head);
  const uint32_t flags = juice->props;
  const uint32_t unpacked = flags | kJuiceUnpacked;
  if (unpacked != flags) {
    juice->props = unpacked;
    if (IsHosting()) {
      avatarInst_s* owner = juice->avatar;
      if (owner->scene.get() != nullptr) {
        pinatajuice::pinatajuiceNetSyncSendProperty(owner, unpacked);
      }
    }
  }
  return unit->target;
}
DETIP_NATIVE(sub_8232B950, entityAvatarPinataCrateStorageCreate);

// meEntityAvatarPinataCrateTellTargetItsUnpacked(crate, avatar): the avatar loses its packed flags (a famous one
// sets stat 9215, which the achievement Famous Pinata counts), hears it was unpacked (message 319, with its scene) and digs into the ground unless its juice
// affects the ground already; outside a running session as a client its interaction is sent. Then the player's stats:
// an animal counts 9368 (and 9373 for a pest, 9374 for a wildcard, 9375 for a variant) and adds its value to 9377;
// otherwise its variant counts 9370 (5), 9369 (6), 9372 (12) or 9371 (28).
void meEntityAvatarPinataCrateTellTargetItsUnpacked([[maybe_unused]] avatarInst_s* crate, avatarInst_s* avatar) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
  SetJuiceFlags(juice, kJuicePackedMask, 0u);
  if ((juice->props & pinatajuice::kJuiceFamous) != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatUnpackedFamous, 1u);
  }
  AvatarSceneMsg msg;
  obj::objMsgInit(&msg.head, kMsgUnpacked);
  msg.avatar = avatar;
  msg.scene = avatar->scene;
  SendMsg(avatar, &msg.head);
  if (juice->isAffectingDiggableSurface == 0) {
    pinatajuice::pinatajuiceAffectDiggableSurface(juice, avatar, 1u);
  }
  if (!ClientOfRunningSession()) {
    pinatajuice::pinatajuiceNetSyncSendInteraction(avatar);
  }
  const int32_t tag = avatar->_pinata.tag;
  const int32_t variant = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (support::supportPinataTagClassify(tag) == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatUnpackedAnimal);
    if (support::supportPinataTagIsPest(tag) != 0) {
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatUnpackedPest);
    }
    if (IsWildcard(avatar)) {
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatUnpackedWildcard);
    }
    if (support::supportPinataAnimalIsVariant(avatar) != 0 && modding::variants::VariantWornBy(avatar) == nullptr) {  // native only: the stat is of the game's variants
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatUnpackedVariant);
    }
    support::supportPinataMsg_RaisePlayerStat(kStatUnpackedValue, static_cast<uint32_t>(support::supportPinataMsg_Send_CalculateValue(avatar, 0u, 0u)));
    return;
  }
  uint32_t stat = 0;
  switch (variant) {
    case 5:
      stat = 9370;
      break;
    case 6:
      stat = 9369;
      break;
    case 12:
      stat = 9372;
      break;
    case 28:
      stat = 9371;
      break;
    default:
      return;
  }
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
}
DETIP_NATIVE(sub_8232BD08, meEntityAvatarPinataCrateTellTargetItsUnpacked);

// meEntityAvatarPinataCrateStorageUnpackPests(crate, player): when the crate holds a pest's params, every unit's avatar
// made at the crate while the garden's budget has room for it; when it ran out the avatars made are destroyed again
// and the player warned of low space, else every unit is removed (unpacked). Returns whether there was a pest.
uint32_t meEntityAvatarPinataCrateStorageUnpackPests(avatarInst_s* crate, uint32_t player) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  if (part->storage.numOfObj == 0) {
    return 0;
  }
  uint32_t pest = 0;
  for (uint32_t i = 0; i < part->storage.numOfObj;) {
    const obj::objNetSyncCreateParams_s* params = part->storage.units[i].params;
    if (params != nullptr && params->defId == kClassPinataActor) {
      const int32_t kind = static_cast<int32_t>(params->versionNumber);
      if (kind == 1) {
        pest = pinataactor::pinataActorDOV1NetSyncIsPest(reinterpret_cast<const pinataactor::pinataactorDOV1CreateParams_s*>(params));
      } else if (kind == 2) {
        pest = pinataactor::pinataActorDOV2NetSyncIsPest(reinterpret_cast<const pinataactor::pinataactorDOV2CreateParams_s*>(params));
      }
    }
    ++i;
    if (pest != 0) {
      break;
    }
  }
  if (pest == 0) {
    return pest;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(crate, &pos);
  const uint32_t count = part->storage.numOfObj;
  int32_t room = 1;
  for (uint32_t i = 0; i < count; ++i) {
    const int32_t tag = entityAvatarPinataCrateStorageGetTag(crate, i);
    room = garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag));
    if (room == 0) {
      break;
    }
    entityAvatarPinataCrateStorageCreate(crate, i, crate->scene != nullptr ? crate->scene.get() : garden::gardenMainGetSceneInPlay(), 0u);  // native only: a picture's crate is in no scene
    avatar::avatarPosSet(part->storage.units[i].target, &pos);
  }
  if (room != 0) {
    while (part->storage.numOfObj != 0) {
      entityAvatarPinataCrateStorageRemove(crate, part->storage.units[0].target, kClearUnpacked);
    }
    return pest;
  }
  for (uint32_t i = 0; i < count; ++i) {
    Unit_s& unit = part->storage.units[i];
    avatarInst_s* avatar = unit.target;
    if (avatar == nullptr) {
      continue;
    }
    DestroyMade(avatar);
    const uint32_t alive = obj::objFactoryInstanceCount();
    unit.target = nullptr;
    obj::objFactoryInstanceCount() = alive - 1u;
  }
  entityAvatarPinataCrateWarnPlayerOfLowSpace(crate, player);
  return pest;
}
DETIP_NATIVE(sub_8232C118, meEntityAvatarPinataCrateStorageUnpackPests);

}  // namespace detip::native::entity
