#pragma once

// entity_avatar_pinata_produce, native: what the produce's files call that has no native version yet, or whose native
// header cannot sit beside the scene's headers. Declared only, with the guest symbol each stands for. The pinata
// avatar's functions and the live session tests come from entity_avatar_pinata_produce_common.h (scene side); the net
// sync files take theirs from entity_avatar_pinata_produce_net.h (entity_avatar_pending.h) and the net part below.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in
// game/avatar/avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// meOnImpact_4(avatar, other, pos, dir, b, force, threshold) (sub_82347648, native in
// entity_avatar_pinata_paving/entity_avatar_pinata_paving.h): the pinata impact handler (a jump), typed as the juice's
// onImpact; the produce juice's two impact calls.
void meOnImpact_4(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);

}  // namespace detip::native::entity

namespace detip::native::entity::vegetable {

// ReturnOne(avatar) (sub_8237ACF8, the vegetable's, defined in entity_avatar_pinata_vegetable.cpp): answers 1; the
// produce juices take it as their place here call.
uint32_t ReturnOne(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::vegetable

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

struct glModelTexOverride_s;  // a texture of a model replaced

// glModelTexOverrideAlloc(model, name) (sub_822241E0) and glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328). (As in entity_avatar_pinata_houseblock_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveMsg_s;      // a received live message
struct netPackInst_s;  // a pack instance (laid out in game/avatar/avatar_pending.h)

// The live message and pack calls the produce's message handler makes for live message 214 (its mode from another
// box). (As in game/avatar/avatar_pending.h.)
using live::meLiveMsgsInstReleaseDataBuffer;
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);

// The produce's packs in the pinata net workspace: the live create's (0x83DBD9D4, its mode first and its owner flag),
// version 1's (0x83DBD974) and version 2's (0x83DBD9A4), each the mode and the owner flag. Read inline.
netPackInst_s* netPackPinataGetProducePack();
netPackInst_s* netPackPinataGetProduceDOV1Pack();
netPackInst_s* netPackPinataGetProduceDOV2Pack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataObjIsDecoy(object) (sub_8258D258, native in support_pinata_msg.h, which cannot sit beside the support
// avatar headers).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);

// The produce's create params sizes (native in support_pinata_sweet.h, which takes no parameters):
// _entityAvatarPinataProduceNetSyncGetCreateParamsSize (sub_82352150) and _entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize
// (sub_82351F50), stage 1 support_pinata_avatar_sweet's.
uint32_t _entityAvatarPinataProduceNetSyncGetCreateParamsSize();
uint32_t _entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize();

}  // namespace detip::native::support
