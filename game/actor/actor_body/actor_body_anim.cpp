// actor_body_anim, native: a body's animations: setting them through the avatar's anim table (with the body's
// postfix), and keeping the avatars synced to it in step.

#include "game/actor/actor_body/actor_body_support.h"
#include "game/entity/entity_body_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/table/table.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The message telling a synced avatar the body's cycle (objMsg_e 52): the avatar, the table entry of its mixer's first
// stream (null without one), a word and the cycle.
constexpr uint32_t kMsgSyncCycle = 52;

struct actorBodyMsgSyncCycle_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<const anim::animTableEntry_s> entry;
  uint32_t unknown_0C;
  float cycle;
};

constexpr float kSyncedCycleTime = 10000.0f;  // 0x82161140

// The bit of a perch state's flags set while the anim cannot use the perch.
constexpr uint8_t kPerchFlagCannotUse = 0x01;

// The postfix the body's anims are looked up with, or null for none.
const char* Postfix(const actorBodyInst_s* body) {
  return body->_anim.animPostfixSet != 0 ? body->_anim.animPostfix : nullptr;
}

}  // namespace

// actorBodyAnimGetAnimTableEntry(body, name): the avatar's anim table entry of name with the body's postfix, or
// without it when there is none.
const anim::animTableEntry_s* actorBodyAnimGetAnimTableEntry(actorBodyInst_s* body, const char* name) {
  const char* postfix = Postfix(body);
  avatar::avatarInst_s* avatar = body->actor;
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(avatar, name, postfix);
  if (entry == nullptr && postfix != nullptr) {
    return avatar::avatarAnimTableGetAnimTableEntry(avatar, name, nullptr);
  }
  return entry;
}
DETIP_NATIVE(sub_821A1140, actorBodyAnimGetAnimTableEntry);

// actorBodyAnimSetAnim(body, name): the anim set (with the body's postfix), the synced avatars told, the perch flag
// updated; what avatarAnimTableSetAnim returned (the entry set, null for none).
const anim::animTableEntry_s* actorBodyAnimSetAnim(actorBodyInst_s* body, const char* name) {
  const char* postfix = Postfix(body);
  const anim::animTableEntry_s* result = avatar::avatarAnimTableSetAnim(body->actor, name, postfix);
  actorBodyAnimUpdateSyncAvatar(body);
  actorBodyAnim_meDecideIfPerchable(body, name);
  return result;
}
DETIP_NATIVE(sub_821A11A0, actorBodyAnimSetAnim);

// actorBodyAnimSetAnimSafe(body, name): as actorBodyAnimSetAnim through avatarAnimTableSetAnimSafe, the synced avatars
// and the perch flag only updated when the anim was set.
const anim::animTableEntry_s* actorBodyAnimSetAnimSafe(actorBodyInst_s* body, const char* name) {
  const char* postfix = Postfix(body);
  const anim::animTableEntry_s* result = avatar::avatarAnimTableSetAnimSafe(body->actor, name, postfix);
  if (result != nullptr) {
    actorBodyAnimUpdateSyncAvatar(body);
    actorBodyAnim_meDecideIfPerchable(body, name);
  }
  return result;
}
DETIP_NATIVE(sub_821A11F8, actorBodyAnimSetAnimSafe);

// actorBodyAnimSetAnimFromTableEntry(body, entry): the anim of an extern table entry set, then as actorBodyAnimSetAnim
// (the entry's label, which starts it, is the anim the perch table is asked about).
void actorBodyAnimSetAnimFromTableEntry(actorBodyInst_s* body, const anim::animTableEntry_s* entry) {
  avatar::avatarInst_s* avatar = body->actor;
  avatar::avatarAnimTableSetAnimFromExternTableEntry(avatar, avatar::avatarInstGetAnimTable(avatar), entry);
  actorBodyAnimUpdateSyncAvatar(body);
  actorBodyAnim_meDecideIfPerchable(body, entry->label);
}
DETIP_NATIVE(sub_821A1258, actorBodyAnimSetAnimFromTableEntry);

// actorBodyAnimUpdateSyncAvatar(body): the synced avatars sent the body's cycle (message 52: the avatar, the table entry
// of the mixer's first stream when it has one, and the cycle).
void actorBodyAnimUpdateSyncAvatar(actorBodyInst_s* body) {
  avatar::avatarInst_s* sync = body->_anim.syncAvatar;
  avatar::avatarInst_s* sync2 = body->_anim.syncAvatar2;
  if (sync == nullptr && sync2 == nullptr) {
    return;
  }
  avatar::avatarInst_s* avatar = body->actor;
  const float cycle = avatar::avatarAnimGetStreamCycle(avatar);
  actorBodyMsgSyncCycle_s msg;
  obj::objMsgInit(&msg.head, kMsgSyncCycle);
  msg.avatar = avatar;
  const anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(body->actor);
  const anim::animTableEntry_s* entry = nullptr;
  if (mixer != nullptr) {
    const anim::animMixerStreamUnit_s* streams = mixer->streamUnits;
    if (streams[0].anCtrl != nullptr) {
      entry = streams[0].dataPtr;
    }
  }
  msg.cycle = cycle;
  msg.entry = entry;
  msg.unknown_0C = 0;
  if (sync != nullptr) {
    SendMsg(sync, &msg.head);
  }
  if (sync2 != nullptr) {
    SendMsg(sync2, &msg.head);
  }
}
DETIP_NATIVE(sub_821A12B0, actorBodyAnimUpdateSyncAvatar);

// actorBodyAnimSyncAvatarSyncCycle(body): the synced avatars' mixers set to the body's cycle, their first stream's time
// to 10000. The second avatar's time is set on the first one's mixer, as in the original; when there is no first
// avatar the original reads its mixer from guest address 0x110, which natively is no mixer.
void actorBodyAnimSyncAvatarSyncCycle(actorBodyInst_s* body) {
  avatar::avatarInst_s* sync = body->_anim.syncAvatar;
  avatar::avatarInst_s* sync2 = body->_anim.syncAvatar2;
  avatar::avatarInst_s* avatar = body->actor;
  if (sync == nullptr && sync2 == nullptr) {
    return;
  }
  const float cycle = avatar::avatarAnimGetStreamCycle(avatar);
  auto mixerOf = [](const avatar::avatarInst_s* inst) -> anim::animMixer_s* { return inst != nullptr ? avatar::avatarInstGetAnimMixer(inst) : nullptr; };
  if (sync != nullptr) {
    if (mixerOf(sync) != nullptr) {
      avatar::animMixerSetStreamCycle(mixerOf(sync), 0, cycle);
    }
    if (mixerOf(sync) != nullptr) {
      avatar::animMixerSetStreamCycleTime(mixerOf(sync), 0, kSyncedCycleTime);
    }
  }
  if (sync2 != nullptr) {
    if (mixerOf(sync2) != nullptr) {
      avatar::animMixerSetStreamCycle(mixerOf(sync2), 0, cycle);
    }
    if (mixerOf(sync) != nullptr) {
      avatar::animMixerSetStreamCycleTime(mixerOf(sync), 0, kSyncedCycleTime);
    }
  }
}
DETIP_NATIVE(sub_821A1388, actorBodyAnimSyncAvatarSyncCycle);

// actorBodyAnim_meDecideIfPerchable(body, anim): for an avatar in a scene whose perch table knows the anim, the perch
// flag (bit 0 of the disable mask of the body's target group, the entity pinata body's +0x938) set when the anim cannot
// use a perch and cleared when it can, so others do not perch on it meanwhile. Only an entity pinata body has a target
// group there.
void actorBodyAnim_meDecideIfPerchable(actorBodyInst_s* body, const char* anim) {
  uint32_t found = 0;
  const avatar::avatarInst_s* avatar = body->actor;
  const app::appScene_s* scene = avatar::avatarInstGetScene(avatar);
  if (scene == nullptr) {
    return;
  }
  const table::tableAnimPerches_s* tables = app::appSceneGetAnimPerches(scene);
  const int32_t index = support::supportPinataAnimalGetBaseTag(avatar::avatarInstGetTag(avatar));
  const uint32_t canUse = table::tableAnimPerchesGetCanUsePerch(tables, index, anim, &found);
  if (found == 0) {
    return;
  }
  const ds::dsHandleUnit_s* handle = reinterpret_cast<const entity::entityBodyPinataInst_s*>(body)->targetGroup;
  if (handle == nullptr) {
    return;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
  if (group == nullptr) {
    return;
  }
  uint8_t& flags = group->disableMask;
  flags = canUse == 0 ? static_cast<uint8_t>(flags | kPerchFlagCannotUse) : static_cast<uint8_t>(flags & 0xFE);
}
DETIP_NATIVE(sub_821A1460, actorBodyAnim_meDecideIfPerchable);

}  // namespace detip::native::actor
