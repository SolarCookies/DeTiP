// entity_avatar_pinata_sweet_toy_netsync, native: the toy over the network (stage 1 keeps it in
// entity_avatar_pinata_sweet.cpp): its create message (whether it has parts, its mode and its parts), its mode and parts
// messages, its parts packed and unpacked, and the host's net correction of every toy.

#include <cstdint>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_toy_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap.h"
#include "game/obj/obj.h"
#include "lib/anim/anim.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using avatar::avatarInst_s;
using ml::mlVec;
using namespace toy;

namespace {

constexpr uint32_t kMsgToyAllParts = 79;
constexpr uint32_t kMsgToyMode = 235;
constexpr uint32_t kMsgToyParts = 236;
constexpr uint32_t kChannelParts = 2;
constexpr uint32_t kChannelAllParts = 6;
constexpr uint32_t kLampBits = 66;      // the parts' fixed bits besides their packs
constexpr uint32_t kCreateBits = 64;    // the create message's fixed bits besides its packs
constexpr uint32_t kSendToAll = 2;      // a host's send flags; a client's are 0
constexpr int32_t kActiveSceneState = 1;
constexpr uint32_t kNetSyncNoForcedUpdate = obj::kNetSyncNoForcedUpdate;

// The anims a train's parts name by number, by the wildcards its playing anim's name matches.
constexpr const char* kAnimWildcards[] = {"*move*", "*turnleft*", "*turnright*", "*turntablespin*"};  // 0x8212E934 to 0x8212E954

netPackInst_s* KindPack() {
  return platform::online::netPackPinataToyGetKindPack();
}

netPackInst_s* LampPack() {
  return platform::online::netPackPinataToyGetLampPack();
}

// The scene a toy's positions are packed against: its own, or the active one for a toy without (or no toy).
const app::appScene_s* PackScene(const avatarInst_s* toy) {
  app::appScene_s* scene = toy != nullptr ? toy->scene.get() : nullptr;
  return scene != nullptr ? scene : app::appSceneGetSceneInState(kActiveSceneState);
}

// Whether the avatar's mixer has a first controller with its pause count raised.
bool MixerPaused(const avatarInst_s* avatar) {
  const anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer == nullptr) {
    return false;
  }
  const anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
  return ctrl != nullptr && ctrl->paused != 0;
}

}  // namespace

// entityAvatarPinataToyNetSyncGetCreateSize(toy): the flag and the kind's pack; a toy with lamps (by its tag) also its
// lamps' and yaw packs, the fixed bits of its parts and a game id when it is on a paving.
uint32_t entityAvatarPinataToyNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatarInst_s* toy = avatar_support::AsAvatar(inst);
  const uint32_t bits = PackBits(KindPack()) + 1u;
  if (support::supportPinataTagGetNumberOfLamps(toy->_pinata.tag) == 0) {
    return bits;
  }
  uint32_t lamps = PackBits(platform::online::netPackGetToyYawPack()) + PackBits(LampPack()) + kLampBits;
  if (ToyOf(toy)->data.train.paving != nullptr) {
    lamps += kGameIdBits;
  }
  return lamps + bits + kCreateBits;
}
DETIP_NATIVE(sub_8236FA00, entityAvatarPinataToyNetSyncGetCreateSize);

// entityAvatarPinataToyNetSyncGetCreateParamsSize(params) (name proposed): the toy's create params (368 bytes on the
// guest, a pointer among them).
uint32_t entityAvatarPinataToyNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataToyCreateParams_s));
}
DETIP_NATIVE(sub_8236FA88, entityAvatarPinataToyNetSyncGetCreateParamsSize);

// entityAvatarPinataToyNetSyncPackCreate(toy, buffer, offset): whether it has parts, its mode, then its parts.
void entityAvatarPinataToyNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* toy = avatar_support::AsAvatar(inst);
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  PackFlag(buffer, part->train != nullptr ? 1u : 0u, *offset);
  *offset += FirstEntryBits(FlagPack());
  platform::online::netPackInstCompressTo(KindPack(), buffer, &part->mode, 0u, *offset);
  *offset += PackBits(KindPack());
  if (part->train != nullptr) {
    entityAvatarPinataToyNetSyncPackParts(toy, buffer, offset);
  }
}
DETIP_NATIVE(sub_8236FA90, entityAvatarPinataToyNetSyncPackCreate);

// entityAvatarPinataToyNetSyncUnpackCreate(obj, params, buffer, offset): whether it has parts, its mode, then its parts
// (into the params).
void entityAvatarPinataToyNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataToyCreateParams_s*>(params);
  uint32_t hasParts = 0;
  entityAvatarPinataToyParts_s parts{};
  *offset += UnpackBool(buffer, &hasParts, *offset);
  platform::online::netPackInstCompressFrom(KindPack(), buffer, &create->mode, 0u, *offset);
  *offset += PackBits(KindPack());
  if (hasParts == 0) {
    return;
  }
  entityAvatarPinataToyNetSyncUnpackParts(avatar_support::AsAvatar(inst), &parts, buffer, offset);
  create->parts = parts.block;
}
DETIP_NATIVE(sub_8236FB38, entityAvatarPinataToyNetSyncUnpackCreate);

// entityAvatarPinataToyNetSyncCreateExecute(obj, params): the toy made from its create params takes its mode; one
// without parts is marked for no forced net updates as far as it can sync; one with parts takes them. Returns the toy.
obj::objInst_s* entityAvatarPinataToyNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataToyCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* toy = avatar_support::AsAvatar(made);
  entityAvatarPinataToySetMode(toy, create->mode);
  if (ToyOf(toy)->train == nullptr) {
    made->_netsync.properties |= kNetSyncNoForcedUpdate;
    made->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(made);
  } else {
    entityAvatarPinataToyParts_s parts{};
    parts.block = create->parts;
    entityAvatarPinataToySetParts(toy, &parts);
  }
  return made;
}
DETIP_NATIVE(sub_8236FC00, entityAvatarPinataToyNetSyncCreateExecute);

// entityAvatarPinataToyNetSyncSendMode(toy, mode) (name proposed): the session told the toy's new mode (message 235;
// from the host to everyone, flags 2; from a client, 0).
void entityAvatarPinataToyNetSyncSendMode(avatarInst_s* toy, uint32_t mode) {
  const uint32_t modeArg = mode;
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, toy);
  platform::online::netPackInstCompressTo(KindPack(), buffer, &modeArg, 0u, kGameIdBits);
  const uint32_t bits = PackBits(KindPack()) + kGameIdBits;
  const uint32_t flags = live::liveSessionInstIsClient(0u) == 0 ? kSendToAll : 0u;
  platform::online::liveSessionGroupSendMessage(platform::online::liveSessionsGetByKey(0u), flags, 0xFFFFFFFFu, 1u, kMsgToyMode, 6u, 0u, buffer, bits, 0u);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82370648, entityAvatarPinataToyNetSyncSendMode);

// entityAvatarPinataToyNetSyncHandleMode(toy, msg, offset) (name proposed): the toy takes the mode it is sent unless it
// has it already (its actions set first for modes 3 and 4).
void entityAvatarPinataToyNetSyncHandleMode(avatarInst_s* toy, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t mode = 0;
  platform::online::netPackInstCompressFrom(KindPack(), buffer, &mode, 0u, kGameIdBits);
  if (mode != static_cast<uint32_t>(ToyOf(toy)->mode)) {
    if (mode == 3) {
      entityAvatarPinataToySetActions(toy, 0u);
    } else if (mode == 4) {
      entityAvatarPinataToySetActions(toy, 1u);
    }
    entityAvatarPinataToySetMode(toy, mode);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82370748, entityAvatarPinataToyNetSyncHandleMode);

// entityAvatarPinataToyNetSyncSendParts(toy) (name proposed): the toy's parts sent to each connected member of the
// session (message 236, channel 2) after a clear flag.
void entityAvatarPinataToyNetSyncSendParts(avatarInst_s* toy) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, toy);
  uint32_t offset = 0u;
  platform::online::netPackInstCompressTo(FlagPack(), buffer, &offset, 0u, kGameIdBits);
  offset = FirstEntryBits(FlagPack()) + kGameIdBits;
  entityAvatarPinataToyNetSyncPackParts(toy, buffer, &offset);
  SendToSessionMembers(kMsgToyParts, buffer, offset, kChannelParts);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82370828, entityAvatarPinataToyNetSyncSendParts);

// entityAvatarPinataToyNetSyncHandleParts(toy, msg, offset) (name proposed): a toy's parts message: with its flag set
// the train's next turn, else its parts unpacked and taken.
void entityAvatarPinataToyNetSyncHandleParts(avatarInst_s* toy, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t flag = 0;
  uint32_t bits = UnpackBool(buffer, &flag, kGameIdBits) + kGameIdBits;
  if (flag != 0) {
    UnpackBool(buffer, &ToyOf(toy)->data.train.nextTurnRight, bits);
  } else {
    entityAvatarPinataToyParts_s parts{};
    entityAvatarPinataToyNetSyncUnpackParts(nullptr, &parts, buffer, &bits);
    entityAvatarPinataToySetParts(toy, &parts);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823709B8, entityAvatarPinataToyNetSyncHandleParts);

// entityAvatarPinataToyNetSyncHandleTargetedParts(msg, offset) (name proposed): a parts message for several toys: a
// count, then per toy its game id and its parts, which the toy (when this box has it) takes.
void entityAvatarPinataToyNetSyncHandleTargetedParts(platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t count = 0;
  platform::online::netPackInstCompressFrom(CountPack(), buffer, &count, 0u, 0u);
  uint32_t at = PackBits(CountPack());
  for (; count != 0; --count) {
    obj::gameIdComplete_s id{};
    UnpackId(buffer, &id, at);
    avatarInst_s* toy = FindOwner(&id);
    uint32_t next = at + kGameIdBits;
    entityAvatarPinataToyParts_s parts{};
    entityAvatarPinataToyNetSyncUnpackParts(toy, &parts, buffer, &next);
    if (toy != nullptr) {
      entityAvatarPinataToySetParts(toy, &parts);
    }
    at = next;
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82370D90, entityAvatarPinataToyNetSyncHandleTargetedParts);

// entityAvatarPinataToyNetSyncPackParts(toy, buffer, offset) (name proposed): the toy's parts packed: its kind's six
// entries (train mode, track mode, the anim it plays by name, the anim's cycle, speed, next turn), its position (less
// its anim's root motion, turned by its yaw, unless it moves by anim 1), its yaw snapped to a quarter turn, whether its
// anim is paused, the paving it is on, and its stored waypoint.
void entityAvatarPinataToyNetSyncPackParts(avatarInst_s* toy, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataToyTrain_s& train = ToyOf(toy)->data.train;
  mlVec pos;
  avatar::avatarPosGet(toy, &pos);
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(toy, &rot);
  const char* name = avatar::avatarAnimGetAnimationNameForStream(toy, 0u);
  float cycle = avatar::avatarAnimGetStreamCycle(toy);
  uint32_t kind = 0;
  uint32_t anim = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    if (gl::glStringCompareWithExtendedWildcards(name, kAnimWildcards[i]) == 0) {
      kind = i + 1;
      anim = kind;
      break;
    }
  }
  mlVec delta = {0.0f, 0.0f, 0.0f};
  ml::mlRot_s rotDelta = {0.0f, 0.0f, 0.0f};
  // The original passes a fourth argument (1), which the native definition does not take.
  avatar::avatarAnimGetMoveDataDeltaTranslationBase(toy, 0u, &delta);
  anim::animMixer_s* mixer = toy->_anim.mixer;
  if (mixer != nullptr && anim::animMixerIsStreamRotDataPresent(mixer, 0u) != 0) {
    anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
    // The original passes the controller's anim state (its +8) whether or not there is a controller.
    anim::animGetMoveDataRotationAbsolute(ctrl != nullptr ? &ctrl->state.header : nullptr, &rotDelta.p, &rotDelta.y, &rotDelta.r);
  }
  uint32_t snapped = 0;  // the original's frame slot the snap reports into
  const float yaw = entityAvatarPinataToySnapYaw(rot.y - rotDelta.y, &snapped);
  // The original turns the root motion into the rotation's slot of its frame and takes that off the position.
  mlVec turned;
  ml::mlVecRotateYaw(&turned, &delta, yaw);
  if (kind != 1) {
    pos -= turned;
  }
  platform::online::netPackInstCompressTo(LampPack(), buffer, &train.trainmode, 0u, *offset);
  platform::online::netPackInstCompressTo(LampPack(), buffer, &train.trackmode, 1u, *offset);
  platform::online::netPackInstCompressTo(LampPack(), buffer, &anim, 2u, *offset);
  platform::online::netPackInstCompressTo(LampPack(), buffer, &cycle, 3u, *offset);
  platform::online::netPackInstCompressTo(LampPack(), buffer, &train.trainSpeed, 4u, *offset);
  platform::online::netPackInstCompressTo(LampPack(), buffer, &train.nextTurnRight, 5u, *offset);
  *offset += PackBits(LampPack());
  const app::appScene_s* scene = PackScene(toy);
  *offset += ml::mlNetPosXZCompressTo(buffer, &pos, *offset, scene, 1);
  *offset += ml::mlNetRotCompressYawTo(buffer, yaw, *offset);
  uint32_t flag = MixerPaused(toy) ? 1u : 0u;
  platform::online::netPackInstCompressTo(FlagPack(), buffer, &flag, 0u, *offset);
  *offset += FirstEntryBits(FlagPack());
  flag = train.paving != nullptr ? 1u : 0u;
  platform::online::netPackInstCompressTo(FlagPack(), buffer, &flag, 0u, *offset);
  *offset += FirstEntryBits(FlagPack());
  avatarInst_s* paving = train.paving;
  if (paving != nullptr) {
    PackId(buffer, &paving->objectInstance._id.complete, *offset);
    *offset += kGameIdBits;
  }
  *offset += ml::mlNetPosXZCompressTo(buffer, &train.storedPrevWp, *offset, scene, 1);
}
DETIP_NATIVE(sub_8236FCB8, entityAvatarPinataToyNetSyncPackParts);

// entityAvatarPinataToyNetSyncUnpackParts(toy, parts, buffer, offset) (name proposed): the parts read back into
// `parts` (positions against the toy's scene, or the active one), the paving it is on found by its game id.
void entityAvatarPinataToyNetSyncUnpackParts(avatarInst_s* toy, entityAvatarPinataToyParts_s* parts, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataToyPartsBlock_s& block = parts->block;
  uint32_t flag = 0;
  platform::online::netPackInstCompressFrom(LampPack(), buffer, &block.trainMode, 0u, *offset);
  platform::online::netPackInstCompressFrom(LampPack(), buffer, &block.trackMode, 1u, *offset);
  platform::online::netPackInstCompressFrom(LampPack(), buffer, &block.anim, 2u, *offset);
  platform::online::netPackInstCompressFrom(LampPack(), buffer, &block.cycle, 3u, *offset);
  platform::online::netPackInstCompressFrom(LampPack(), buffer, &block.speed, 4u, *offset);
  platform::online::netPackInstCompressFrom(LampPack(), buffer, &block.nextTurnRight, 5u, *offset);
  *offset += PackBits(LampPack());
  const app::appScene_s* scene = PackScene(toy);
  *offset += ml::mlNetPosXZCompressFrom(buffer, &block.pos, *offset, scene, 1);
  netPackInst_s* yawPack = platform::online::netPackGetToyYawPack();
  platform::online::netPackInstCompressFrom(yawPack, buffer, &block.yaw, 0u, *offset);
  *offset += PackBits(yawPack);
  *offset += UnpackBool(buffer, &block.paused, *offset);
  block.paving = nullptr;
  *offset += UnpackBool(buffer, &flag, *offset);
  if (flag != 0) {
    obj::gameIdComplete_s id{};
    UnpackId(buffer, &id, *offset);
    block.paving = FindOwner(&id);
    *offset += kGameIdBits;
  }
  *offset += ml::mlNetPosXZCompressFrom(buffer, &block.storedWp, *offset, scene, 1);
}
DETIP_NATIVE(sub_823700D8, entityAvatarPinataToyNetSyncUnpackParts);

// entityAvatarPinataToyNetSyncSendAllParts() (name proposed): the host's net correction: the parts of every toy of the
// active scene that is no decoy and is not carried by a cursor, each after its game id, sent with their count to each
// connected member (message 79).
void entityAvatarPinataToyNetSyncSendAllParts() {
  app::appScene_s* scene = app::appSceneGetSceneInState(kActiveSceneState);
  ds::dsList2_s* list = entityAvatarPinataToyGetToyList();
  uint8_t* top = list->top;
  if (scene == nullptr || top == list->base.get()) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(1u);
  uint32_t bits = PackBits(CountPack());
  uint32_t count = 0;
  for (uint8_t* entry = list->base; entry < top; entry += sizeof(Ptr<avatarInst_s>)) {
    avatarInst_s* toy = *reinterpret_cast<Ptr<avatarInst_s>*>(entry);
    if (support::supportPinataObjIsDecoy(toy) != 0 || toy->scene.get() != scene || cursor::cursorMainGetCursorCarryingAvatar(toy) != nullptr) {
      continue;
    }
    PackId(buffer, &toy->objectInstance._id.complete, bits);
    uint32_t local = bits + kGameIdBits;
    entityAvatarPinataToyNetSyncPackParts(toy, buffer, &local);
    ++count;
    bits = local;
  }
  if (count != 0) {
    platform::online::netPackInstCompressTo(CountPack(), buffer, &count, 0u, 0u);
    SendToSessionMembers(kMsgToyAllParts, buffer, bits, kChannelAllParts);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82370B60, entityAvatarPinataToyNetSyncSendAllParts);

}  // namespace detip::native::entity
