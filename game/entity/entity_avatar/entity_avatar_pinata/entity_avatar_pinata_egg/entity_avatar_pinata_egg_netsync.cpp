// entity_avatar_pinata_egg_netsync, native: the egg's net sync: its create message (packed, unpacked and executed), its
// mode, being attached to and detached from its stork, and the patch ups that find its stork and home on another box.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_core.h"

namespace detip::native::entity {

using namespace egg;

namespace {

// The pinata avatar's part of the live create params (_pinataavatarNetSyncGetCreateParamsSize, 82515310: 304 bytes,
// the scene state at +28); the guest's unpacked bytes, as it has no native layout yet.
constexpr uint32_t kPinataAvatarParamsSize = 304;
constexpr uint32_t kParamsSceneState = 28;

// The egg's live create params (364 bytes on the guest).
struct eggNetSyncCreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  int32_t mode;                                   // +0x130 entry 0
  int32_t prevMode;                               // +0x134 entry 1
  float timer;                                    // +0x138 entry 2
  obj::gameIdComplete_s homeId;                   // +0x13C
  obj::gameIdComplete_s storkId;                  // +0x142
  uint32_t hasHome;                               // +0x148
  uint32_t hasFoodSource;                         // +0x14C
  uint32_t foodSourceOn;                          // +0x150
  uint32_t still;                                 // +0x154
  uint32_t isWildcard;                            // +0x158
  int32_t wildcardId;                             // +0x15C entry 3
  uint32_t isTwin;                                // +0x160
  uint32_t isVariant;                             // +0x164
  int32_t variantIndex;                           // +0x168 entry 4
};

static_assert(sizeof(eggNetSyncCreateParams_s) == 364);

// The messages the egg sends and the object message a detach becomes.
constexpr uint32_t kMsgMode = 192;
constexpr uint32_t kMsgAttach = 210;
constexpr uint32_t kMsgDetach = 211;
constexpr uint32_t kChannelDefault = 6;
constexpr uint32_t kMsgDetached = 23;

// The modes a created egg casts no shadow in (stage 1 names 14 hatched; the egg's own modes call it on the stork).
constexpr int32_t kModeNoShadowA = kEggModeOnStork;
constexpr int32_t kModeNoShadowB = kEggModeLaid;

constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin (0x820EB760)

struct DetachedMsg {  // 23: the parent let go of at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> parent;
};

platform::online::netPackInst_s* Pack() {
  return platform::online::netPackPinataEggGetCreatePack();
}

int32_t SceneState(const eggNetSyncCreateParams_s* params) {
  int32_t state;
  std::memcpy(&state, params->pinataavatar + kParamsSceneState, sizeof(state));
  return state;
}

// A live message of two game ids, the egg's and `other`'s (an empty id without one: the original reads the guest's
// address 20), sent to every member of the running session.
void SendWithOther(avatarInst_s* egg, avatarInst_s* other, uint32_t messageId) {
  uint8_t* buffer = houseblock::GetDataBuffer(1u);
  houseblock::PackGameId(buffer, egg);
  uint32_t offset = kGameIdBits;
  PackAvatarId(buffer, other, &offset);
  houseblock::SendToSessionMembers(messageId, buffer, kGameIdBits * 2, kChannelDefault);
  houseblock::ReleaseDataBuffer(buffer);
}

}  // namespace

// _entityAvatarPinataEggNetSyncGetCreateSize(inst): the bits of the egg's create message: its pack and five flag bits,
// its home's id when it has one, its stork's while carried, and two more.
uint32_t _entityAvatarPinataEggNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const Egg* part = EggOf(avatar_support::AsAvatar(inst));
  uint32_t size = PackBits(Pack()) + 5u;
  if (part->targetHome.get() != nullptr) {
    size += kGameIdBits;
  }
  if (part->mode == kEggModeCarried) {
    size += kGameIdBits;
  }
  return size + 2u;
}
DETIP_NATIVE(sub_82333618, _entityAvatarPinataEggNetSyncGetCreateSize);

// _entityAvatarPinataEggNetSyncGetCreateParamsSize(params) (name proposed): the create params' size (364 bytes on the
// guest; the bud shares it there).
uint32_t _entityAvatarPinataEggNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(eggNetSyncCreateParams_s));
}
DETIP_NATIVE(sub_82333650, _entityAvatarPinataEggNetSyncGetCreateParamsSize);

// entityAvatarPinataEggNetSyncHandleAttach(parent, id, egg): the egg attached to parent, at its origin (a patch up
// callback).
void entityAvatarPinataEggNetSyncHandleAttach(avatarInst_s* parent, [[maybe_unused]] const obj::gameIdComplete_s* id, void* egg) {
  auto* avatar = static_cast<avatarInst_s*>(egg);
  avatar::avatarPosSet(avatar, &kOrigin);
  support::supportMsg_Send_AvatarAttach(avatar, parent);
}
DETIP_NATIVE(sub_82333F30, entityAvatarPinataEggNetSyncHandleAttach);

// entityAvatarPinataEggNetSyncPatchUpStorkCallback(stork, id, egg): the egg's stork found: the egg hangs on it.
void entityAvatarPinataEggNetSyncPatchUpStorkCallback(avatarInst_s* stork, [[maybe_unused]] const obj::gameIdComplete_s* id, void* egg) {
  auto* avatar = static_cast<avatarInst_s*>(egg);
  avatar::avatarPosSet(avatar, &kOrigin);
  EggOf(avatar)->stork = stork;
  support::supportMsg_Send_AvatarAttach(avatar, stork);
}
DETIP_NATIVE(sub_82334280, entityAvatarPinataEggNetSyncPatchUpStorkCallback);

// entityAvatarPinataEggNetSyncPatchUpTargetHomeCallback(home, id, egg): the egg's home found.
void entityAvatarPinataEggNetSyncPatchUpTargetHomeCallback(avatarInst_s* home, [[maybe_unused]] const obj::gameIdComplete_s* id, void* egg) {
  EggOf(static_cast<avatarInst_s*>(egg))->targetHome = home;
}
DETIP_NATIVE(sub_823342D0, entityAvatarPinataEggNetSyncPatchUpTargetHomeCallback);

// entityAvatarPinataEggNetSyncSendMode(egg, mode): the egg's game id and its mode (through its create pack's first
// entry) sent to every member of the running session.
void entityAvatarPinataEggNetSyncSendMode(avatarInst_s* egg, uint32_t mode) {
  uint32_t saved = mode;
  uint8_t* buffer = houseblock::GetDataBuffer(1u);
  houseblock::PackGameId(buffer, egg);
  platform::online::netPackInstCompressTo(Pack(), buffer, &saved, 0u, kGameIdBits);
  houseblock::SendToSessionMembers(kMsgMode, buffer, platform::online::netPackInstGetFirstEntryBits(Pack()) + kGameIdBits, kChannelDefault);
  houseblock::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82333C58, entityAvatarPinataEggNetSyncSendMode);

// entityAvatarPinataEggNetSyncSendAttach(egg, parent): the egg attached to parent, sent with both game ids.
void entityAvatarPinataEggNetSyncSendAttach(avatarInst_s* egg, avatarInst_s* parent) {
  SendWithOther(egg, parent, kMsgAttach);
}
DETIP_NATIVE(sub_82333DD0, entityAvatarPinataEggNetSyncSendAttach);

// entityAvatarPinataEggNetSyncSendDetach(egg): the egg detached, sent with its game id and its home's.
void entityAvatarPinataEggNetSyncSendDetach(avatarInst_s* egg) {
  SendWithOther(egg, EggOf(egg)->targetHome, kMsgDetach);
}
DETIP_NATIVE(sub_82333F78, entityAvatarPinataEggNetSyncSendDetach);

// _entityAvatarPinataEggNetSyncPackCreate(egg, buffer, offset): its mode, previous mode, timer, wildcard id and variant
// index; whether it is a wildcard, a twin, a variant and still; its stork while carried; its home when it has one; its
// food source.
void _entityAvatarPinataEggNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  Egg* part = EggOf(avatar_support::AsAvatar(inst));
  uint32_t local = 0;
  void* const fields[] = {&part->mode, &part->prevMode, &part->timer, &part->wildcardId, &part->variantIndex};
  PackFields(Pack(), buffer, fields, offset);
  PackFlag(buffer, &local, part->isWildcard != 0 ? 1u : 0u, offset);
  PackFlag(buffer, &local, part->isTwin != 0 ? 1u : 0u, offset);
  PackFlag(buffer, &local, part->isVariant != 0 ? 1u : 0u, offset);
  PackFlag(buffer, &local, part->still != 0 ? 1u : 0u, offset);
  if (part->mode == kEggModeCarried) {
    PackAvatarId(buffer, part->stork, offset);
  }
  PackFlag(buffer, &local, part->targetHome.get() != nullptr ? 1u : 0u, offset);
  if (part->targetHome.get() != nullptr) {
    PackAvatarId(buffer, part->targetHome, offset);
  }
  scene::scenePinataFoodSource_s* source = part->foodSource;
  const uint32_t enabled = source != nullptr ? FoodSourceEnabled(source) : 0u;
  scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, source != nullptr ? 1u : 0u, enabled);
}
DETIP_NATIVE(sub_82333658, _entityAvatarPinataEggNetSyncPackCreate);

// _entityAvatarPinataEggNetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataEggNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<eggNetSyncCreateParams_s*>(params);
  void* const fields[] = {&create->mode, &create->prevMode, &create->timer, &create->wildcardId, &create->variantIndex};
  UnpackFields(Pack(), buffer, fields, offset);
  for (uint32_t* flag : {&create->isWildcard, &create->isTwin, &create->isVariant, &create->still}) {
    UnpackFlag(buffer, flag, offset);
  }
  if (create->mode == kEggModeCarried) {
    UnpackAvatarId(buffer, &create->storkId, offset);
  }
  UnpackFlag(buffer, &create->hasHome, offset);
  if (create->hasHome != 0) {
    UnpackAvatarId(buffer, &create->homeId, offset);
  }
  UnpackFlag(buffer, &create->hasFoodSource, offset);
  UnpackFlag(buffer, &create->foodSourceOn, offset);
}
DETIP_NATIVE(sub_823338C0, _entityAvatarPinataEggNetSyncUnpackCreate);

// _entityAvatarPinataEggNetSyncCreateExecute(obj, params): the pinata avatar made and given the params' fields; a
// carried egg waits for its stork and an egg with a home for its home; with a food source it gets one in the params'
// scene, disabled unless it was enabled. A laid egg or one on its stork is kept off the A star when inserted; the egg
// leaves the diggable surface, and a still egg without a home marks it again. Returns the egg, or null.
obj::objInst_s* _entityAvatarPinataEggNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<eggNetSyncCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* egg = avatar_support::AsAvatar(made);
  Egg* part = EggOf(egg);
  SetMode(egg, create->mode, 0u);
  part->prevMode = create->prevMode;
  part->timer = create->timer;
  part->isWildcard = create->isWildcard;
  part->wildcardId = create->wildcardId;
  part->isTwin = create->isTwin;
  part->isVariant = create->isVariant;
  part->variantIndex = create->variantIndex;
  if (create->mode == kEggModeCarried) {
    CopyGameId(&part->storkId, &create->storkId);
    game::gameIdPatchupAddTask(&part->storkId, &part->stork, entityAvatarPinataEggNetSyncPatchUpStorkCallback, egg);
  }
  if (create->hasHome != 0) {
    CopyGameId(&part->homeId, &create->homeId);
    game::gameIdPatchupAddTask(&part->homeId, &part->targetHome, entityAvatarPinataEggNetSyncPatchUpTargetHomeCallback, egg);
  }
  if (create->hasFoodSource != 0) {
    RestoreFoodSource(egg, app::appSceneGetSceneInState(SceneState(create)), create->foodSourceOn);
  }
  const int32_t mode = create->mode;
  if (mode == kModeNoShadowA || mode == kModeNoShadowB) {
    Juice(egg)->dontAffectAStarUponInsert = 1;
  }
  pinatajuice::pinatajuiceAffectDiggableSurface(Juice(egg), egg, 0u);
  if (create->still != 0 && create->hasHome == 0) {
    pinatajuice::pinatajuiceAffectDiggableSurface(Juice(egg), egg, 1u);
  }
  return made;
}
DETIP_NATIVE(sub_82333A70, _entityAvatarPinataEggNetSyncCreateExecute);

// entityAvatarPinataEggNetSyncHandleDetach(egg, msg, offset): the egg let go by its stork on another box. With a home
// (found by the sent id) it takes it and is told its stork let go (message 23 through its handler); without one it
// explodes into parts (when its model has any) and leaves the scene. An egg without a scene ignores it. Returns the
// handler's answer, else 0 (the original returns the last call's r3, or the egg).
uint32_t entityAvatarPinataEggNetSyncHandleDetach(avatarInst_s* egg, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (egg->scene.get() == nullptr) {
    return 0;
  }
  Egg* part = EggOf(egg);
  uint8_t* buffer = houseblock::UnpackLiveMsg(msg, offset);
  obj::gameIdComplete_s id{};
  net::netPackCommonAvatarFrom(buffer, &id, kGameIdBits, 1u);
  avatarInst_s* home = game::gameIdFindOwner(&id, 1u, 1u);
  uint32_t result = 0;
  avatarInst_s* stork = part->stork;
  if (stork != nullptr) {
    if (home != nullptr) {
      part->targetHome = home;
      DetachedMsg detached{};
      obj::objMsgInit(&detached.head, kMsgDetached);
      detached.parent = stork;
      result = SendMsg(egg, &detached.head);
    } else {
      MakeExplodeParts(egg);
      scene::sceneAvatarRemoveInstX(egg);
    }
  }
  houseblock::ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_823340D8, entityAvatarPinataEggNetSyncHandleDetach);

}  // namespace detip::native::entity
