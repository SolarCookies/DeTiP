// pinatajuice_relations, native: a pinata's relations (its eggs, babies, twins and parents): resolving them from their
// game ids, removing an avatar that left, the reactions each kind of removal sends, the counts and masks over the
// babies, and their serialisation.

#include <cstring>

#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::pinatajuice {

namespace {

// The pinata messages these send: the reaction (517, its reaction and priority), whether the avatar follows another
// (537, the avatar followed and the answer) and whether an egg hatched (628, the answer).
constexpr uint32_t kMsgReact = 517;
constexpr uint32_t kMsgIsFollowing = 537;
constexpr uint32_t kMsgIsHatched = 628;
constexpr uint32_t kReactionPriority = 32000;

// The follow query (537): the avatar followed, and the answer.
struct FollowMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> followed;
  uint32_t answer;
};

// The reactions.
constexpr uint32_t kReactParentRemoved = 22;
constexpr uint32_t kReactTwinRemoved = 23;
constexpr uint32_t kReactBabyRemoved = 24;
constexpr uint32_t kReactEggRemoved = 32;
constexpr uint32_t kReactBabyAdded = 33;
constexpr uint32_t kReactRomanceRemoved = 46;
constexpr uint32_t kReactFriendRemoved = 47;

constexpr uint32_t kEventBirth = 18;  // the requirements memory event of a birth

constexpr uint32_t kKindPinata = 0;  // avatarInst_s +136
constexpr uint32_t kReactionsFriendly = 256;
constexpr uint32_t kReactionsRomance = 5120;

// The removal reactions, by relation type (0x82BBBE44).
constexpr pinatajuiceRelationRemovedFunc kRemovalReactions[kRelationTypeCount] = {meEggRemoved, meBabyRemoved, meTwinRemoved, meParentRemoved};

// The reaction message to an avatar: the reaction at the default priority.
void SendReaction(avatar::avatarInst_s* avatar, uint32_t reaction) {
  pinatajuiceReactMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgReact);
  msg.reaction = reaction;
  msg.priority = kReactionPriority;
  obj::objInstSendMsg(AsObjInst(avatar), &msg.header);
}

// The first resolved relation of a list that names the avatar, as its relative or its owner; null when none does.
pinatajuiceRelationsUnit_s* FindUnitOf(ds::dsList_s* list, const avatar::avatarInst_s* avatar) {
  for (uint8_t* block = list->base; block < list->top; block += list->blockSize) {
    pinatajuiceRelationsUnit_s* unit = reinterpret_cast<pinatajuiceRelationsUnit_s*>(block);
    if (unit->relative == avatar || unit->owner == avatar) {
      return unit;
    }
  }
  return nullptr;
}

}  // namespace

// pinatajuice_meDropToGround(avatar) (name proposed): for the avatar types 13, 18, 19 and 24, its height set to 0 and
// its matrix rebuilt.
void pinatajuice_meDropToGround(avatar::avatarInst_s* avatar) {
  const uint32_t kind = avatar::avatarInstGetType(avatar) - 13u;
  if (kind > 11 || !(kind == 0 || kind == 5 || kind == 6 || kind == 11)) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  pos.y = 0.0f;
  avatar::avatarPosSet(avatar, &pos);
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_82521FB8, pinatajuice_meDropToGround);

// pinatajuiceRelationsResolveGameIdRelationsData(juice, relations): each saved relation whose game ids lead to an
// instance added to the resolved list as its type and instances, and the saved list emptied. A relation whose owner id
// is set counts even when its instance is not found; one with only its relative id counts when that instance is found.
void pinatajuiceRelationsResolveGameIdRelationsData([[maybe_unused]] pinatajuiceInst_s* juice, pinatajuiceRelations_s* relations) {
  ds::dsList_s* saved = relations->saveUnits;
  if (saved == nullptr) {
    return;
  }
  pinatajuiceRelationsUnit_s unit;
  const uint32_t count = saved->listSize;
  for (uint32_t index = 0; index < count; ++index) {
    const pinatajuiceRelationsSaveUnit_s* entry = reinterpret_cast<const pinatajuiceRelationsSaveUnit_s*>(saved->base + saved->blockSize * index);
    unit.relative = nullptr;
    unit.owner = nullptr;
    unit.type = entry->type;
    bool resolved = false;
    if (entry->ownerId.id != 0) {
      unit.owner = game::gameIdFindOwner(&entry->ownerId, 1, 1);
      resolved = true;
    } else {
      unit.owner = nullptr;
    }
    if (entry->relativeId.id != 0) {
      avatar::avatarInst_s* relative = game::gameIdFindOwner(&entry->relativeId, 1, 1);
      if (relative != nullptr) {
        unit.relative = relative;
        resolved = true;
      }
    } else {
      unit.relative = nullptr;
    }
    if (!resolved) {
      continue;
    }
    void* added = ds::dsListInsert(&relations->units);
    if (added != &unit) {
      std::memcpy(added, &unit, sizeof(unit));
    }
  }
  saved->listSize = 0;
  saved->top = saved->base;
}
DETIP_NATIVE(sub_82522058, pinatajuiceRelationsResolveGameIdRelationsData);

// meUnrelatedRemoved(juice, avatar): a pinata that saw another pinata (not a decoy) leave reacts to it: friendly when
// it had a friendly reaction to it, romantic when either had a romance reaction to the other.
void meUnrelatedRemoved(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* owner = juice->avatar;
  if (owner == avatar || support::supportPinataObjIsDecoy(avatar) != 0) {
    return;
  }
  if (avatar::avatarInstGetType(owner) != kKindPinata || avatar::avatarInstGetType(avatar) != kKindPinata) {
    return;
  }
  if (support::supportPinataObjHasReactionTo(owner, avatar, kReactionsFriendly) != 0) {
    SendReaction(owner, kReactFriendRemoved);
    return;
  }
  if (support::supportPinataObjHasReactionTo(avatar, owner, kReactionsRomance) != 0 || support::supportPinataObjHasReactionTo(owner, avatar, kReactionsRomance) != 0) {
    SendReaction(owner, kReactRomanceRemoved);
  }
}
DETIP_NATIVE(sub_82522600, meUnrelatedRemoved);

// pinatajuiceRelationsAvatarRemoved(juice, relations, avatar, react): every relation naming the avatar removed from the
// resolved list, each with its type's removal reaction first when react is set (the unrelated reaction for a type
// without one, and for an avatar the juice has no relation to).
void pinatajuiceRelationsAvatarRemoved(pinatajuiceInst_s* juice, pinatajuiceRelations_s* relations, avatar::avatarInst_s* avatar, uint32_t react) {
  pinatajuiceRelationsUnit_s* unit = FindUnitOf(relations->units, avatar);
  if (unit == nullptr) {
    if (react != 0) {
      meUnrelatedRemoved(juice, avatar);
    }
    return;
  }
  while (unit != nullptr) {
    if (react != 0) {
      const pinatajuiceRelationRemovedFunc reaction = unit->type < kRelationTypeCount ? kRemovalReactions[unit->type] : nullptr;
      if (reaction != nullptr) {
        reaction(juice, unit, avatar);
      } else {
        meUnrelatedRemoved(juice, avatar);
      }
    }
    ds::dsListRemoveBlock(relations->units, unit);
    unit = FindUnitOf(relations->units, avatar);
  }
}
DETIP_NATIVE(sub_82522180, pinatajuiceRelationsAvatarRemoved);

// meCountById(unit, query): a dsListIterateAll callback: the query's count raised by one when the unit's type is the
// one it asks for.
void meCountById(void* block, void* data) {
  const pinatajuiceRelationsUnit_s* unit = static_cast<const pinatajuiceRelationsUnit_s*>(block);
  pinatajuiceRelationQuery_s* query = static_cast<pinatajuiceRelationQuery_s*>(data);
  query->result = (query->type == unit->type ? 1u : 0u) + query->result;
}
DETIP_NATIVE(sub_825222D0, meCountById);

// meGetDistressedMaskForAllBabies(unit, query): a dsListIterateAll callback: for a relation of the type the query asks
// for whose relative is in a scene, the relative's distressed mask added to the query's.
void meGetDistressedMaskForAllBabies(void* block, void* data) {
  const pinatajuiceRelationsUnit_s* unit = static_cast<const pinatajuiceRelationsUnit_s*>(block);
  pinatajuiceRelationQuery_s* query = static_cast<pinatajuiceRelationQuery_s*>(data);
  if (unit->type != query->type) {
    return;
  }
  avatar::avatarInst_s* baby = unit->relative;
  if (avatar::avatarInstGetScene(baby) == nullptr) {
    return;
  }
  const uint32_t distressed = support::supportPinataMsg_Send_GetDistressedMask(baby);
  query->result |= distressed;
}
DETIP_NATIVE(sub_825222F8, meGetDistressedMaskForAllBabies);

// meCountFollowingBabies(unit, query): a dsListIterateAll callback: for a relation of the type the query asks for, the
// query's count raised by one when the relative follows the query's juice's avatar.
void meCountFollowingBabies(void* block, void* data) {
  const pinatajuiceRelationsUnit_s* unit = static_cast<const pinatajuiceRelationsUnit_s*>(block);
  pinatajuiceRelationQuery_s* query = static_cast<pinatajuiceRelationQuery_s*>(data);
  if (unit->type != query->type) {
    return;
  }
  FollowMsg msg;
  avatar::avatarInst_s* baby = unit->relative;
  avatar::avatarInst_s* parent = query->juice->avatar;
  obj::objMsgInit(&msg.header, kMsgIsFollowing);
  msg.followed = parent;
  obj::objInstSendMsg(AsObjInst(baby), &msg.header);
  if (msg.answer != 0) {
    ++query->result;
  }
}
DETIP_NATIVE(sub_82522350, meCountFollowingBabies);

// meEggRemoved(juice, unit, egg): when the egg left without hatching, the pinata reacts to it.
void meEggRemoved(pinatajuiceInst_s* juice, [[maybe_unused]] pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* egg) {
  pinatajuiceMsg1_s msg;
  obj::objMsgInit(&msg.header, kMsgIsHatched);
  msg.arg = 0;
  obj::objInstSendMsg(AsObjInst(egg), &msg.header);
  if (msg.arg == 0) {
    SendReaction(juice->avatar, kReactEggRemoved);
  }
}
DETIP_NATIVE(sub_825223C8, meEggRemoved);

// meBabyAdded(juice, unit, baby, owner): the requirements remember the birth and the pinata reacts to it.
void meBabyAdded(pinatajuiceInst_s* juice, [[maybe_unused]] pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* baby, [[maybe_unused]] avatar::avatarInst_s* owner) {
  requirements::requirementsMemoryRememberEvent(kEventBirth, juice->avatar, baby, 1);
  SendReaction(juice->avatar, kReactBabyAdded);
}
DETIP_NATIVE(sub_82522470, meBabyAdded);

// meBabyRemoved(juice): the pinata reacts to losing a baby.
void meBabyRemoved(pinatajuiceInst_s* juice, [[maybe_unused]] pinatajuiceRelationsUnit_s* unit, [[maybe_unused]] avatar::avatarInst_s* avatar) {
  SendReaction(juice->avatar, kReactBabyRemoved);
}
DETIP_NATIVE(sub_825224E0, meBabyRemoved);

// meTwinRemoved(juice): the pinata reacts to losing a twin.
void meTwinRemoved(pinatajuiceInst_s* juice, [[maybe_unused]] pinatajuiceRelationsUnit_s* unit, [[maybe_unused]] avatar::avatarInst_s* avatar) {
  SendReaction(juice->avatar, kReactTwinRemoved);
}
DETIP_NATIVE(sub_82522540, meTwinRemoved);

// meParentRemoved(juice): the pinata reacts to losing a parent.
void meParentRemoved(pinatajuiceInst_s* juice, [[maybe_unused]] pinatajuiceRelationsUnit_s* unit, [[maybe_unused]] avatar::avatarInst_s* avatar) {
  SendReaction(juice->avatar, kReactParentRemoved);
}
DETIP_NATIVE(sub_825225A0, meParentRemoved);

namespace {

// The node types a relation's game ids and saved units are written under.
constexpr uint32_t kNodeGameId = 6001;                                  // gameIdComplete_s
constexpr uint32_t kNodeSaveUnit = static_cast<uint32_t>(-28530);       // pinatajuiceRelationsSaveUnit_s

}  // namespace

// pinatajuiceRelationsSaveUnit_Serialise(stream, unit): the type (named "id", its result not kept) and the two game ids,
// each a registered structure. Returns 1.
int32_t pinatajuiceRelationsSaveUnit_Serialise(serialise::serialiseStream_s* stream, pinatajuiceRelationsSaveUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceRelationsSaveUnit_s));
  RWIntLeaveSuccess(stream, &unit->type, "id");
  // The unit keeps its ids as the juice's own 6 byte record (game::gameIdComplete_s); the serialiser takes the object
  // module's.
  RWStructure(stream, reinterpret_cast<obj::gameIdComplete_s*>(&unit->relativeId), "actorGameId", kNodeGameId, 1, game::gameIdComplete_Serialise);
  RWStructure(stream, reinterpret_cast<obj::gameIdComplete_s*>(&unit->ownerId), "avatarGameId", kNodeGameId, 1, game::gameIdComplete_Serialise);
  return 1;
}
DETIP_NATIVE(sub_825228C0, pinatajuiceRelationsSaveUnit_Serialise);

// pinatajuiceRelations_Serialise(stream, relations): the resolved relations (the type and the two instance pointers)
// and the saved ones (each a pinatajuiceRelationsSaveUnit_s structure). Returns 1.
int32_t pinatajuiceRelations_Serialise(serialise::serialiseStream_s* stream, pinatajuiceRelations_s* relations) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceRelations_s));
  for (uint8_t* block = ds::dsListSerialiseInitX(stream, &relations->units, static_cast<int32_t>(sizeof(pinatajuiceRelationsUnit_s)), "relationList", 0); block != nullptr; block = ds::dsListSerialiseLoopX(stream, relations->units, block)) {
    pinatajuiceRelationsUnit_s* const unit = reinterpret_cast<pinatajuiceRelationsUnit_s*>(block);
    RWIntLeaveSuccess(stream, &unit->type, "id");
    RWPointer(stream, &unit->relative, "actor");
    RWPointer(stream, &unit->owner, "avatar");
  }
  for (uint8_t* block = ds::dsListSerialiseInitX(stream, &relations->saveUnits, static_cast<int32_t>(sizeof(pinatajuiceRelationsSaveUnit_s)), "gameIdRelationList", 0); block != nullptr; block = ds::dsListSerialiseLoopX(stream, relations->saveUnits, block)) {
    RWStructure(stream, reinterpret_cast<pinatajuiceRelationsSaveUnit_s*>(block), "saveUnit", kNodeSaveUnit, 1, pinatajuiceRelationsSaveUnit_Serialise);
  }
  return 1;
}
DETIP_NATIVE(sub_82522700, pinatajuiceRelations_Serialise);

}  // namespace detip::native::pinatajuice
