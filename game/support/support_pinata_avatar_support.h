#pragma once

// support, native: what the pinata avatar support files share: an avatar's juice, actor part, body, strategy and
// stats; the random draws, timers, model pose and diggable surface the original inlines; the messages they send and
// receive; and the live session sends of the net sync files. The helpers live in support::pinata_avatar so they
// cannot collide with another support group's.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::support::pinata_avatar {

// The float constants of the pinata code's constant pool most files share.

// The game ids the net sync messages pack take 21 bits each.
inline constexpr uint32_t kGameIdBits = 21;

using pinatajuice::JuiceOf;

// The stats data of a juice's stats unit (its +48, the data at its +0), null when either is missing.
inline stats::statsCommon_s* StatsOfJuice(const pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common.get();
}

inline stats::statsCommon_s* StatsOf(const avatar::avatarInst_s* avatar) {
  return StatsOfJuice(JuiceOf(avatar));
}

// The actor's own part of an actor (guest +0x960): its strategy (+0x968), mind (+0x96C) and body (+0x970).
inline actor::actorInst_s* ActorPartOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + entity::avatar_support::AvatarPartOffset<actor::actorInst_s>());
}

inline avatar::avatarInst_s* AvatarOfActorPart(actor::actorInst_s* part) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(part) - entity::avatar_support::AvatarPartOffset<actor::actorInst_s>());
}

// A field of an entity class's own part (guest +3776 on) by the guest offset the original reads it at, until the
// entity classes the pinata avatars are have their parts laid out.
template <typename T>
inline T* ClassField(avatar::avatarInst_s* avatar, uint32_t offset) {
  return static_cast<T*>(entity::entityAvatarPinataGetClassField(avatar, offset));
}

inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return ActorPartOf(actor)->body.get();
}

inline actor::actorStrategyInst_s* StrategyOf(avatar::avatarInst_s* actor) {
  return ActorPartOf(actor)->strategy.get();
}

// A pinata body's flag bytes (its _flag, body +1040).
inline uint8_t* BodyFlags(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags;
}

using avatar::AsObj;
using avatar::SendMsg;

// The room a message is built in: past any message the table sizes, so objMsgInit's clear stays inside.
struct MsgStorage {
  alignas(16) uint8_t bytes[256];
};

// A message of type Msg (an objMsg_s head and its own fields) built in storage with objMsgInit.
template <typename Msg>
inline Msg* NewMsg(MsgStorage& storage, uint32_t id) {
  Msg* msg = reinterpret_cast<Msg*>(storage.bytes);
  obj::objMsgInit(&msg->head, id);
  return msg;
}

// The messages these files send and answer, each an objMsg_s head and its own fields.
struct MsgEmpty_s {
  obj::objMsg_s head;
};

struct MsgWord_s {
  obj::objMsg_s head;
  uint32_t value;
};

struct MsgFloat_s {
  obj::objMsg_s head;
  float value;
};

struct MsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

using avatar::IsLocal;
using live::IsClient;

using live::IsHosting;
using ml::NextRandomSeed;

// The float in [1, 2) a seed's low 23 bits make, and the one in [0, 1) less one.
inline float OneToTwoOf(uint32_t seed) {
  return std::bit_cast<float>((seed & ml::rnd::kMantissa) | ml::rnd::kOneExponent);
}

using ml::RandomUnit;

// A timer counted down by a step and held at 0 (fsel on its negation, so a NaN stays as it is). True when it reached 0.
inline bool CountDown(float* timer, float step) {
  const float left = *timer - step;
  *timer = std::max(left, 0.0f);
  return *timer == 0.0f;
}

// The bits of a float as the original tests them: a timer whose word is 0 is not stepped (a -0.0 is).
inline bool HasBits(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// The pose the model of an avatar draws with, null without a model.
inline anim::animPose_s* ModelPose(const avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar->_model.draw.get();
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

// The diggable surface of a garden: its scene's diggable surface control (the scene's +1644, 2400 bytes into the
// control) when that is a scene control of type 23, and the control's surface (+3712); null otherwise.
inline constexpr uint32_t kDiggableSurfaceControl = 23;

inline const avatar::avatarInst_s* DiggableSurfaceControlOf(const app::appScene_s* scene) {
  const avatar::avatarInst_s* control = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  if (control == nullptr || control->objectInstance.defId != kDiggableSurfaceControl) {
    return nullptr;
  }
  return control;
}

inline diggablesurface::diggablesurfaceInst_s* DiggableSurfaceOfScene(const app::appScene_s* scene) {
  const avatar::avatarInst_s* control = DiggableSurfaceControlOf(scene);
  return control != nullptr ? avatar::avatarInstGetDiggableSurface(control) : nullptr;
}

inline diggablesurface::diggablesurfaceInst_s* DiggableSurfaceOfGarden(const garden::gardenMain_s* garden) {
  return DiggableSurfaceOfScene(garden::gardenMainGetScene(garden));
}

// The first volume unit of a model's volume list and the next one (each keeps the bytes to the next at +1, 0 for the
// last); null when the model has no volume list.
inline const avatar::avatarVolumeUnit_s* FirstVolumeUnit(const db::dbModel_s* model) {
  const db::dbModelVolumeList_s* list = db::dbModelGetVolumeList(model);
  return list != nullptr ? reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::dbModelVolumeListGetFirst(list)) : nullptr;
}

inline const avatar::avatarVolumeUnit_s* NextVolumeUnit(const avatar::avatarVolumeUnit_s* unit) {
  return unit->size != 0 ? reinterpret_cast<const avatar::avatarVolumeUnit_s*>(reinterpret_cast<const uint8_t*>(unit) + unit->size) : nullptr;
}

// The locator of a model with the id (the first of its locators), null when it has none.
inline const db::dbLocatorUnit_s* FindLocator(const db::dbModel_s* model, uint32_t id) {
  const db::dbLocator_s* locators = db::dbModelGetLocators(model);
  const uint32_t count = db::dbLocatorGetNumUnits(locators);
  for (uint32_t i = 0; i < count; ++i) {
    const db::dbLocatorUnit_s* unit = db::dbLocatorGetUnit(locators, i);
    if (db::dbLocatorUnitGetId(unit) == (id & 0xFFFFu)) {
      return unit;
    }
  }
  return nullptr;
}

// A live message as the platform layer's network code takes it: the same guest message under the name the avatar's
// pending declarations use until the live module is native.
inline const platform::online::liveMsg_s* AsOnlineMsg(const live::liveMsg_s* msg) {
  return reinterpret_cast<const platform::online::liveMsg_s*>(msg);
}

// A message's send buffer (cleared) and receive buffer (the message unpacked from its bit offset into it), and either
// let go.
inline uint8_t* GetSendBuffer() {
  return static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
}

inline uint8_t* UnpackLiveMsg(const live::liveMsg_s* msg, uint32_t offset) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  platform::online::liveMsgsInstUnpackUsingStaticBufferForEx(AsOnlineMsg(msg), nullptr, buffer, 0, offset);
  return buffer;
}

using live::ReleaseDataBuffer;

// An avatar's game id packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, const avatar::avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
}

// The running session's states (2 to 4) and the channels the pinata messages go on.
inline constexpr uint32_t kChannelReliable = 6;
inline constexpr uint32_t kChannelUnreliable = 2;
inline constexpr uint32_t kSessionKeyCurrent = 101;

inline bool SessionIsRunning(const platform::online::liveSessionInst_s* session) {
  const int32_t state = platform::online::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

using live::SendToSessionMembers;
using live::SendToHost;

// The bits the first entry of a pack takes.
inline uint32_t FirstEntryBits(const platform::online::netPackInst_s* pack) {
  return pack->firstEntry->sizeInBits;
}

// The volume units, the avatar's view of a model volume record (db's dbModelVolume_s): a unit's sphere in world space
// (its radius returned, its centre written), and the next unit after one of the avatar's volumes with a surface in mask
// (any switch), null for none.
inline float SphereTransform(const avatar::avatarVolumeUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* centre) {
  return db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(unit), mtx, pose, centre);
}

inline const avatar::avatarVolumeUnit_s* NextVolumeMatching(const avatar::avatarInst_s* avatar, const avatar::avatarVolumeUnit_s* unit, uint32_t mask) {
  return reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::avatarVolumeFindUnit(avatar, unit, mask, 0, 0xFFFFFFFFu));
}

// The pinata net packs (g_netPackPinataWorkspace) by their offset: the bool pack most messages send a flag with (+80),
// the 32 bit value pack (+432), the model switch (+464) and the callout (+624).
inline constexpr uint32_t kPackBool = 80;
inline constexpr uint32_t kPackValue = 432;
inline constexpr uint32_t kPackSwitch = 464;
inline constexpr uint32_t kPackCallout = 624;

inline platform::online::netPackInst_s* PinataPack(uint32_t offset) {
  return platform::online::netPackPinataGetPack(offset);
}

// A word packed with a pack's first entry at extraOffset, and one unpacked; the bits all the pack's entries take.
inline void PackWord(platform::online::netPackInst_s* pack, uint8_t* buffer, uint32_t value, uint32_t extraOffset) {
  platform::online::netPackInstCompressTo(pack, buffer, &value, 0, extraOffset);
}

inline uint32_t UnpackWord(platform::online::netPackInst_s* pack, const uint8_t* buffer, uint32_t extraOffset) {
  uint32_t value = 0;
  platform::online::netPackInstCompressFrom(pack, buffer, &value, 0, extraOffset);
  return value;
}

inline uint32_t PackBits(const platform::online::netPackInst_s* pack) {
  return pack->sizeInBits;
}

// sceneObjHitLock on an avatar's scene, with the avatar (and any others) added to the list of avatars the tests skip.
inline scene::sceneObjHitWorkspace_s* LockHits(avatar::avatarInst_s* avatar) {
  return scene::sceneObjHitLock(app::appSceneGetObjHits(avatar->scene));
}

inline void IgnoreInHits(scene::sceneObjHitWorkspace_s* hits, avatar::avatarInst_s* avatar) {
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList)) = avatar;
}

}  // namespace detip::native::support::pinata_avatar
