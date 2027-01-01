#pragma once

// entity_avatar_pinata_biftree, native: what the tree's files call that has no native version yet, or whose native
// header cannot sit beside the plant's pending header (entity_avatar_pinata_bifplant_pending.h, which every tree file
// includes through the plant's support or create header). Declared only, with the guest symbol each stands for.
// Declarations other headers already have are repeated word for word, the native definition's where there is one;
// where the plant's pending header declares a native function with other parameters, the native one is declared here
// as well (a second overload) so the tree calls the definition.
//
// The tree's files include either the scene's headers (the scene side: the class, inst, tick, message and climb path
// files) or the plant's net headers (the net sync files and the bif part manager); this header needs neither.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::platform::online {

struct liveMsg_s;       // a received live message
struct netPackEntry_s;  // one of a pack's entries
struct netPackInst_s;   // a net pack instance

// The tree's own pack entries, constant data of the original (netPackEntry_s, 52 bytes each, the live create's 12 at
// 0x82BD8C58, version 1's 14 at 0x82BD9320, version 2's 15 at 0x82BD8FE0).
enum class netPackBifTreeEntries : uint32_t {
  kCreate,
  kDOV1Create,
  kDOV2Create,
};

netPackEntry_s* netPackGetBifTreeEntries(netPackBifTreeEntries table);

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

// playerMainGetHost() (sub_8252ECD0): the hosting box's player. (As in entity_avatar_pinata_bag_pending.h.)
playerInst_s* playerMainGetHost();

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::app {

// The pinata game's garden (the scene's +0x4A00, its +0x8E4). (As in scene_access.h, which needs the scene's headers.)
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::entity {

// The seed's shouldNotifyAnimalsOnRest (+5276), which the tree's seed drop clears inline. The native seed
// (entity_avatar_pinata_seed_types.h) has the field; its header cannot sit beside the plant's pending header.
uint32_t* entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(avatar::avatarInst_s* seed);

}  // namespace detip::native::entity

namespace detip::native::garden {

// Half the garden's largest size (+36). Read inline. (As in diggablesurface_pending.h.)
int32_t gardenMainGetMaxHalfSize(const gardenMain_s* garden);

// The garden's Seedos controller at +19224 (0x4B18), null when it has none. Read inline. (As in generator_pending.h,
// with the controller's own name for the type scene_control_types.h aliases as sceneControl_s.)
scene::sceneControlObjInst_s* gardenMainGetSeedosController(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// A model's model asset (+8) and the poses of a pose buffer: its standard pose, then its override (the 8 byte entry per
// buffer from +16). Read inline. (As in avatar_pending.h.)
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
anim::animPose_s* glModelGetPoseStandard(model::modelInst_s* model, uint32_t buffer);
anim::animPose_s* glModelGetPoseOverride(model::modelInst_s* model, uint32_t buffer);

// The model's explode flags (its byte +219; the top two bits set while it is in bits). Written inline. (As in
// support_avatar_pending.h.)
uint8_t* glModelGetExplodeFlags(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::model {

// The drawn model's blend shape weights (the floats from +340 of the model), by absolute index. Written inline. (As in
// entity_body_pinata_pending.h.)
float* modelInstGetBlendShapeWeights(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::support {

// The pinata messages the tree sends that the plant's pending header lacks or declares with other parameters, as
// support_pinata_msg.h defines them (that header cannot sit beside the plant's pending header).
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* target);                       // sub_8258AB30
void supportPinataMsg_Send_LoudNoise(const ml::mlVec* pos, app::appScene_s* scene);                           // sub_8258A650
uint32_t supportPinataMsg_Send_KnockProduceOff(avatar::avatarInst_s* target, uint32_t a, uint32_t b);         // sub_82588168
uint32_t supportPinataMsg_Send_WaterMeterInDangerLevels(avatar::avatarInst_s* target, uint32_t value);        // sub_82588098
uint32_t supportPinataMsg_Send_GetNumProdPoints(avatar::avatarInst_s* target, uint32_t* points, uint32_t* other);  // sub_82587F30
uint32_t supportPinataMsg_Send_Wilt(avatar::avatarInst_s* target, float amount);                              // sub_82587B80
uint32_t supportPinataMsg_Send_IsPastGrowthSpurt(avatar::avatarInst_s* target, uint32_t value);               // sub_82587FB8
uint32_t supportPinataMsg_Send_Catalyst(avatar::avatarInst_s* target, uint32_t catalyst, uint32_t a, app::appScene_s* scene, int32_t stage);  // sub_82587C70
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);                                        // sub_8258AC58
void supportPinataMsg_Send_IncDecAutoPlayerStat(uint32_t stat, int32_t tag, int32_t increment);               // sub_8258AD48
void supportPinataMsg_Send_ProjectileHit(avatar::avatarInst_s* target, avatar::avatarInst_s* projectile, uint32_t damages, const ml::mlVec* position, const ml::mlVec* normal, uint32_t strength);  // sub_82589EC8
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* target, uint32_t ability, uint32_t a, player::playerInst_s* player);  // sub_82588B98
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* target, uint32_t cause, float delay);                 // sub_82587BF0
uint32_t supportPinataMsg_Send_BifPartBudFinishedSprouting(bif::bifPartInst_s* part, uint32_t a, uint32_t b);  // sub_825877C0

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of a tag, and
// supportPinataImpactNetSyncSendExplode(avatar, pos) (sub_8257E4F8): an explosion sent on. (As support's
// headers define them.)
int32_t supportPinataTagClassify(int32_t tag);
void supportPinataImpactNetSyncSendExplode(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

}  // namespace detip::native::support
