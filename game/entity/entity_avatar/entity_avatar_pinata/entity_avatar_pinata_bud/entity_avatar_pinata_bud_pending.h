#pragma once

// entity_avatar_pinata_bud, native: what the bud's scene side files call that has no native version yet, or whose native
// header cannot sit beside the scene's headers. Declared only, with the guest symbol each stands for. The pinata
// avatar's functions, the juice's calls and the live session tests come from entity_avatar_pinata_produce_common.h; the
// net sync files use entity_avatar_pinata_bud_net.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // an avatar's model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in game/avatar/avatar_pending.h.)
appScene_s* appSceneGetActiveScene();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in
// game/avatar/avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// The water meter (+4008) and its colour display's target reason (+4160, stage 1's water level) of the plant or tree a bud
// grows on, read inline (stage 1 reads them at the tree's offsets whatever the parent is).
bif::bifWatermeter_s* entityAvatarPinataBudParentGetWatermeter(avatar::avatarInst_s* parent);
int32_t entityAvatarPinataBudParentGetColourTarget(const avatar::avatarInst_s* parent);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameIdPatchupCancelTask(task) (sub_82221C28): a patch up task dropped. (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// The garden's played seconds (+19964). (As in generator2_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// entity_avatar_pinata_egg_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::net {

// netPackPinataCompressXUIDFrom(buffer, xuid, bit): an eight byte value (an asset id read as one) read; the bits it took.
// (As in entity_scenecontrol_pinata_netsync_pending.h.)
uint32_t netPackPinataCompressXUIDFrom(const uint8_t* buffer, uint64_t* xuid, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveMsg_s;      // a received live message
struct netPackInst_s;  // a net pack instance (game/avatar/avatar_pending.h lays it out)

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0), the live message data
// buffers (meLiveMsgsInstGetDataBuffer, sub_8222ED40, and its release, inlined), netPackInstCompressFrom(pack, buffer,
// data, index, extraOffset) (sub_8224EAE0) and the pinata pack workspace's pack at an offset. (As in
// game/avatar/avatar_pending.h and entity_avatar_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
using live::meLiveMsgsInstReleaseDataBuffer;
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);
netPackInst_s* netPackPinataGetPack(uint32_t offset);

}  // namespace detip::native::platform::online

namespace detip::native::support {

// The pinata messages the bud sends, native in support_pinata_msg.h, which cannot sit beside the support avatar
// headers: supportPinataObjIsDecoy(object) (sub_8258D258), supportPinataMsg_Send_IsHappy(avatar) (sub_82587820) and
// supportPinataMsg_Send_BifPartBudFinishedSprouting(part, a, b) (sub_825877C0).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);
int32_t supportPinataMsg_Send_IsHappy(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_BifPartBudFinishedSprouting(bif::bifPartInst_s* part, uint32_t a, uint32_t b);

// supportFxNextGenIfMadeThenSetEmitterQuick(scene, time) (sub_8228C448): the emitter last made, if one was, made quick.
// (As in actor_body_pending.h.)
int32_t supportFxNextGenIfMadeThenSetEmitterQuick(app::appScene_s* scene, float time);

}  // namespace detip::native::support
