#pragma once

// entity_avatar_pinata_fence, native: what the fence's files call that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated word for word (the source is named with each): the pinata avatar's from
// entity_avatar_pending.h, the avatar's and the live session's from game/avatar/avatar_pending.h, and so on. This
// header does not include those two, since game/avatar/avatar_pending.h clashes with the scene headers and with
// game/support/support_pinata_msg.h: the fence's main file includes the scene headers and this one, the net sync files
// entity_avatar_pending.h and this one, so every declaration here has to agree with those.
//
// Fields the original reads inline from structures of modules with no native layout there (the garden, a drawn
// model, the juice's object functions in its unknown bytes) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "ml/ml_types.h"

namespace detip::native::ds {

struct dsLinkedListNode_s;

}  // namespace detip::native::ds

namespace detip::native::scene {

struct sceneObjDrawParams_s;              // what an object is drawn with
struct scenePinataFencePanels_s;          // a garden's fence panels (scene_pinata_target_types.h)
struct scenePinataFencePosts_s;           // a garden's fence posts (scene_pinata_target_types.h)
struct scenePinataFenceGatesWorkspace_s;  // a garden's gates (scene_pinata_target_types.h)

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar whose subclass list node is node: the node just past avatarInst_s (+0x960), an actor's actorListNode in
// the scene's actor list or a background's in its background list. The original subtracts 2400. Read inline. (As in
// scene_misc_pending.h.)
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataStorkInst_s;  // the stork scene controller (entity_scenecontrol_pinata_stork_types.h)

// The stork controller while there is one (the guest word at 0x83DBE09C, which the fence reads too). (As defined in
// entity_scenecontrol_pinata_stork.h, native only.)
entitySceneControlPinataStorkInst_s*& entitySceneControlPinataStorkController();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

struct gardenMain_s;  // a garden (stage 1 game/garden)

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's fence (+19196): its panels at its +4, its posts at its +8 and its gates at its +12. Read inline. (As in
// entity_mind_pinata_animal_pending.h and support_pinata_world_pending.h.)
scene::scenePinataFencePanels_s* gardenMainGetFencePanels(const gardenMain_s* garden);
scene::scenePinataFencePosts_s* gardenMainGetFencePosts(const gardenMain_s* garden);
scene::scenePinataFenceGatesWorkspace_s* gardenMainGetFenceGates(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// A model's switch states (+212): two bits a switch. Written inline. (As in avatar_pending.h and bif_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

// A model's draw flags (+36): a double gate clears them, a single one sets 0x404. Written inline.
uint32_t* glModelGetDrawFlags(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.) liveSessionInstIsHosting(session) (sub_821C2158). (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinataavatar {

// pinataavatar_meGetSize(sizeInfo) (sub_82511DA0) and pinataavatarClassFuncInit(funcs) (sub_82511E18). (As in
// entity_avatar_pending.h.)
void pinataavatar_meGetSize(obj::objSizeInfo_s* sizeInfo);
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);

// _pinataavatarMessageHandler(avatar, msg) (sub_82513A08), pinataavatarInstTick(avatar) (sub_82516080) and
// pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in entity_avatar_pending.h.)
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

// The create executes of the live create (sub_825155E0), the version 1 (sub_82512390) and the version 2
// (sub_82512680) dynamic object creates. (As in entity_avatar_pending.h.)
obj::objInst_s* _pinataavatarNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// pinataavatarImpactDestroy(avatar) (sub_82512978). (As in entity_avatar_pending.h.)
void pinataavatarImpactDestroy(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// The juice's object functions the plant sets, which the native juice leaves as unknown bytes: the set XZ call
// (+0x1B4, whose native type takes guest words) and the occupancy call (+0x1B8). Written inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);
using pinatajuiceAdjustOccupancyFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t affect);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc func);
void pinatajuiceInstSetAdjustOccupancy(pinatajuiceInst_s* juice, pinatajuiceAdjustOccupancyFunc func);

// The juice's two impact handlers (+0x1AC, the native onImpact whose type does not match the handlers the classes
// install, and +0x1B0, in unknown bytes): supportPinataImpactHandleImpact or a class's own with its signature. Written
// inline.
using pinatajuiceImpactHandlerFunc = uint32_t (*)(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
void pinatajuiceInstSetImpactHandler(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func);
void pinatajuiceInstSetImpactHandlerSecond(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func);

}  // namespace detip::native::pinatajuice

namespace detip::native::support {

// supportPinataMsg_Send_Open(target, value) and supportPinataMsg_Send_Close(target): a gate told to open (outward when
// value is set) or to close. (As in support_pinata_msg.h, which is not included beside avatar_pending.h.)
uint32_t supportPinataMsg_Send_Open(avatar::avatarInst_s* target, uint32_t value);
uint32_t supportPinataMsg_Send_Close(avatar::avatarInst_s* target);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui

namespace detip::native::platform::online {

struct liveMsgAddress_s;     // where a live message came from
struct liveSessionInst_s;    // a live session
struct liveSessionMember_s;  // a session's member table
struct netPackInst_s;        // a net pack instance (game/avatar/avatar_pending.h lays it out)

// A session's member count (+460) and member list (+468), and liveSessionGroupGetAddress(members, member)
// (sub_8223A0F0): where a member's box is. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// A session's host address (+116) and meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, c,
// buffer, bits, d) (sub_822342A0). (As in support_pinata_avatar_pending.h.)
const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

// The fence's pack instances, set up by the game's live net code (stage 1 game_live_main.cpp's pack table): the live
// create's (0x83DBD810, version 0) and the version 1 dynamic object create's (0x83DBD7F0, version 1), each one entry,
// the fence's mode.
netPackInst_s* netPackGetFenceCreatePack(uint32_t version);

}  // namespace detip::native::platform::online
