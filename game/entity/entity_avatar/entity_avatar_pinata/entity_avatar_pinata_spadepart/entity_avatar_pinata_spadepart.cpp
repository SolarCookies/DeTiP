// entity_avatar_pinata_spadepart, native: the spade's parts (head, handle, extra) as avatars of their own: their class,
// their modes and animations, the sound the extra part plays near a hidden item, and their save.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;

constexpr float kRestChance = std::bit_cast<float>(0x3F7FBE77u);  // 0x821618F8: 0.999, a random draw above it rests

// The part's sound (0x8212E900, 31 bytes with its end) in a cue id of 128 bytes, and the slider it drives
// (0x8212E920).
constexpr char kCueName[] = "XACT_CUE_SHAREDSTUFF_BRENTTEST";
constexpr uint32_t kCueIdBytes = 128;
constexpr char kSliderName[] = "BrentTest";

// The pose buffers a model keeps (glModel_s.pose[2]).
constexpr uint32_t kPoseBuffers = 2;

// The tick slot: the part's tick (a void tick of the avatar).
void Tick(avatarInst_s* part) {
  entityAvatarPinataSpadePart_meInstTick(part);
}

// The message slot: the pinata avatar's handler (j__pinataavatarMessageHandler on the guest).
uint32_t PassOn(avatarInst_s* part, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(part, msg);
}

// The avatar whose pose a part shares: its attach's wanted parent, or (without one) the avatar its tick tree node
// hangs under. The original takes the node's parent less the node's offset without testing it; a part with no parent
// node has no such avatar natively.
avatarInst_s* LinkedAvatar(avatarInst_s* part, const avatar::avatarAttach_s* attach) {
  if (attach->wantedParent.get() != nullptr) {
    return attach->wantedParent;
  }
  ds::dsTreeNode_s* parent = part->tickTreeNode.parentPtr;
  if (parent == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(parent) - offsetof(avatarInst_s, tickTreeNode));
}

// The part's sound: while a hidden item is near (its nearness above 0) its cue (made the first time, at full volume)
// follows the part, its slider and volume at the nearness; else the cue is stopped.
void TickSound(avatarInst_s* avatar) {
  entityAvatarPinataSpadePartInst_s* part = SpadePartOf(avatar);
  if (part->hiddenItemNearness <= 0.0f) {
    if (part->cue != 0) {
      audio::audioCueStop(part->cue, 0u);
      part->cue = 0;
    }
    return;
  }
  if (part->cue == 0) {
    char cueId[kCueIdBytes];
    std::memcpy(cueId, kCueName, sizeof(kCueName));
    std::memset(cueId + sizeof(kCueName), 0, kCueIdBytes - sizeof(kCueName));
    const uint32_t token = audio::audioCueIdGetToken(cueId);
    uint32_t cue = audio::audioPrepare2d(token, 0u);
    if (cue != 0) {
      audio::audioCueSetVolume(cue, 1.0f);
      cue = audio::audioCuePlayPrepared(cue);
    }
    part->cue = cue;
  }
  if (part->cue == 0) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  audio::audioCueSetPosition(part->cue, &pos);
  audio::audioCueSetSliderValue(part->cue, kSliderName, part->hiddenItemNearness);
  audio::audioCueSetVolume(part->cue, part->hiddenItemNearness);
}

}  // namespace

// The part's sizes: a pinata avatar and the part's own fields (3800 and 616 bytes on the guest, through the store's
// getSize). Native only, unmarked.
void entityAvatarPinataSpadePart_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataSpadePartInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataSpadePartClassFuncGet(): the spade part's function table, the pinata avatar's with the part's own
// constructor, destructor and tick over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataSpadePartClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataSpadePartInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataSpadePart_meGetSize;  // the shared sub_8236E7F0 on the guest
    objFuncs.constructor = ConstructSlot<entityAvatarPinataSpadePart_meInstConstruct>;
    objFuncs.destructor = DestructSlot<entityAvatarPinataSpadePart_meInstDestruct>;
    objFuncs.message = MessageSlot<PassOn>;  // j__pinataavatarMessageHandler
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw
  });
}
DETIP_NATIVE(sub_8236E2E8, entityAvatarPinataSpadePartClassFuncGet);

// entityAvatarPinataSpadePart_meInstConstruct(part, params, fromStream): no cue, no hidden item near, and mode 2 (with
// an animation table) or 0. Returns 1.
uint32_t entityAvatarPinataSpadePart_meInstConstruct(avatarInst_s* avatar, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityAvatarPinataSpadePartInst_s* part = SpadePartOf(avatar);
  part->cue = 0;
  part->hiddenItemNearness = 0.0f;
  const bool hasTable = avatar->_anim.table.get() != nullptr;
  part->hiddenItemPos = {};
  entityAvatarPinataSpadePart_meSetSpadePartMode(avatar, hasTable ? kSpadePartModeWake : kSpadePartModeNone);
  return 1;
}
DETIP_NATIVE(sub_8236E380, entityAvatarPinataSpadePart_meInstConstruct);

// entityAvatarPinataSpadePart_meInstDestruct(part): its sound cue stopped.
void entityAvatarPinataSpadePart_meInstDestruct(avatarInst_s* avatar) {
  entityAvatarPinataSpadePartInst_s* part = SpadePartOf(avatar);
  if (part->cue != 0) {
    audio::audioCueStop(part->cue, 0u);
    part->cue = 0;
  }
}
DETIP_NATIVE(sub_8236E3D8, entityAvatarPinataSpadePart_meInstDestruct);

// entityAvatarPinataSpadePart_meSetSpadePartMode(part, mode): the part's mode and its animation: 1 stands, 2 wakes and
// 3 rests (each standing instead when the animation is missing).
void entityAvatarPinataSpadePart_meSetSpadePartMode(avatarInst_s* avatar, int32_t mode) {
  entityAvatarPinataSpadePartInst_s* part = SpadePartOf(avatar);
  part->mode = mode;
  if (mode == kSpadePartModeStand) {
    avatar::PlayAnim(avatar, "stand");
    return;
  }
  if (mode != kSpadePartModeWake && mode != kSpadePartModeRest) {
    return;
  }
  if (avatar::PlayAnim(avatar, mode == kSpadePartModeWake ? "wake" : "rest")) {
    return;
  }
  part->mode = kSpadePartModeStand;
  avatar::PlayAnim(avatar, "stand");
}
DETIP_NATIVE(sub_8236E6A0, entityAvatarPinataSpadePart_meSetSpadePartMode);

// entityAvatarPinataSpadePart_meInstTick(part): a standing part rests (mode 3) on a random draw above 0.999; a waking
// or resting one stands once its animation ends. Then its sound, its pose shared from the avatar its attach names when
// the attach follows its parent's basis (mode 1), and its tick as a pinata avatar.
void entityAvatarPinataSpadePart_meInstTick(avatarInst_s* avatar) {
  entityAvatarPinataSpadePartInst_s* part = SpadePartOf(avatar);
  const int32_t mode = part->mode;
  if (mode == kSpadePartModeStand) {
    uint32_t* seed = ml::mlRndGetGlobalPtr();
    const uint32_t next = *seed * 1664525u + 1013904223u;
    *seed = next;
    const float draw = std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
    if (draw > kRestChance) {
      entityAvatarPinataSpadePart_meSetSpadePartMode(avatar, kSpadePartModeRest);
    }
  } else if (mode == kSpadePartModeWake || mode == kSpadePartModeRest) {
    if (avatar::avatarAnimIsStreamAtEnd(avatar, 0u) != 0) {
      part->mode = kSpadePartModeStand;
      avatar::PlayAnim(avatar, "stand");
    }
  }
  TickSound(avatar);
  const avatar::avatarAttach_s* attach = avatar->_attach;
  if (attach != nullptr) {
    avatarInst_s* linked = LinkedAvatar(avatar, attach);
    if (linked != nullptr && attach->mode == avatar::kAttachModeParentBasis) {
      model::modelInst_s* model = linked->_model.draw;
      anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
      model::modelInst_s* own = avatar->_model.draw;
      for (uint32_t buffer = 0; buffer < kPoseBuffers; ++buffer) {
        gl::glModelSetPoseOverride(own, buffer, pose);
      }
    }
  }
  pinataavatar::pinataavatarInstTick(avatar);
}
DETIP_NATIVE(sub_8236E420, entityAvatarPinataSpadePart_meInstTick);

// entityAvatarPinataSpadePartInst_Serialise(stream, part): a spade part (3800 bytes on the guest): mode.
int32_t entityAvatarPinataSpadePartInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* avatar) {
  using namespace serialise;
  entityAvatarPinataSpadePartInst_s* part = SpadePartOf(avatar);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataSpadePartInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_8236E768, entityAvatarPinataSpadePartInst_Serialise);

}  // namespace detip::native::entity
