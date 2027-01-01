#pragma once

// entity state pinata, native: what the concentrate, give drugs, help, hidden, human rocket, paralysed, perch, perform
// trick, squash and test anim states call that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (a garden trigger, the live
// sessions, the pinata net packs) are declared as accessors with the offset or address the original uses.
// Declarations other pending headers already have are repeated word for word.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::scene {

struct scenePinataTrigger_s;  // a garden trigger (scenePinataTriggerInit, 82549708)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::cutscene {

struct cutsceneMainWorkspace_s;  // a scene's cutscene workspace (appScene_s.cutscene, +0xC48 of the scene)
struct cutsceneStackNode_s;      // a cutscene playing (192 bytes on the guest)

}  // namespace detip::native::cutscene

namespace detip::native::avatar {

// The avatar functions with native versions that game/avatar/avatar.h declares; that header cannot be included
// beside actor_body_pending.h (they differ on two return types), so these are repeated word for word. avatarPosGet,
// the rotation, velocity and callout calls come from actor_body_pending.h.
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);
int32_t avatarAnimHasStreamJustPassedCycle(avatarInst_s* inst, uint32_t stream, float cycle);
uint32_t avatarAnimGetStreamPlayMode(avatarInst_s* inst);
float avatarAnimGetStreamDefaultCycleTime(avatarInst_s* inst);
int32_t avatarAnimTableGetAnimCount(avatarInst_s* inst, const char* label);
char* avatarAnimTableGetLabel(const char* label, int32_t number, const char* suffix, char* out);
void avatarScaleSetVec(avatarInst_s* inst, const ml::mlVec* scale);
void avatarMtxBuild(avatarInst_s* avatar);
void avatarExtentGetAnimatedCylinderRadiusAndPosition(avatarInst_s* inst, float* radius, ml::mlVec* pos);
void avatarHit_meInitialiseHits(avatarInst_s* inst);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);
int32_t avatarDrawAddToLists(avatarInst_s* inst, app::appScene_s* scene);
int32_t avatarDrawRemoveFromLists(avatarInst_s* inst, uint32_t view);
void animMixerSetStreamCycleTime(anim::animMixer_s* mixer, uint32_t stream, float duration);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glStringGetStaticBuffer's buffer (0x83E9ECB0, 2048 bytes): the scratch text other callers format into.
inline constexpr uint32_t kStaticBufferSize = 2048;
char* glStringGetStaticBuffer();

}  // namespace detip::native::gl

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else key unchanged. (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::cutscene {

// cutsceneInstCreate(workspace, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988): a cutscene started.
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);

// cutsceneInstTick(cutscene, camera, step) (sub_821F7130): nonzero once the cutscene has finished.
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);

// cutsceneInstFree(cutscene, workspace) (sub_821F6CC8).
void cutsceneInstFree(cutsceneStackNode_s* cutscene, cutsceneMainWorkspace_s* workspace);

// cutsceneInstPostSerialise(cutscene) (sub_821F8820): a cutscene read from a save picks up again.
void cutsceneInstPostSerialise(cutsceneStackNode_s* cutscene);

// cutsceneStackNode_Serialise(stream, node) (sub_821F9678).
int32_t cutsceneStackNode_Serialise(serialise::serialiseStream_s* stream, cutsceneStackNode_s* node);

// The frame's delta time (DeltaTick, the float at 0x83D30254).
float cutsceneGetDeltaTick();

}  // namespace detip::native::cutscene

namespace detip::native::live {

struct liveSessionInst_s;  // a live session
struct netPackInst_s;      // a net pack table

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session.
uint32_t liveSessionInstIsClient(uint32_t session);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state (+12), whether this box hosts it (+484), its member group (+176), member count (+460), the members'
// keys (+468, a byte each) and whether a member is connected (it has a player, whose bit 0 at +12 is set). (As in
// pinataactor_accessory_pending.h and asset_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none.
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28).
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and the buffer let go (inlined).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): an object's game id; the bits written.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998).
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);

// The pinata net packs (g_netPackPinataWorkspace, 0x83DBE370): the bool pack (+80) most messages send a flag with,
// and the bits its first entry takes (its netPackEntry_s, the word at +4, then that entry's +4).
live::netPackInst_s* netPackPinataGetBoolPack();
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

}  // namespace detip::native::net

namespace detip::native::scene {

struct scenePathObject_s;     // what an actor occupies the aStar grid with
struct sceneSfxWorkspace_s;   // a scene's sound units (appScene_s.sfx, +0xDB0 of the scene)
struct sceneSfxUnit_s;        // a sound the scene plays for an object

// The scene functions with native versions these states call. Their headers (scene_obj.h, scene_region.h,
// scene_sfx.h) bring in scene_types.h, which cannot be included beside the actor pending headers' forward names, so
// they are repeated here word for word.
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);
void scenePathObjectSetExtraCostZone(scenePathObject_s* pathObject);
void scenePathObjectClearExtraCostZone(scenePathObject_s* pathObject);
void sceneSfxUnitRelease(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);

// The sound units of a scene (+0xDB0), read inline.
sceneSfxWorkspace_s* appSceneGetSfxWorkspace(app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataActorStateGetWorkspace(body, pad, workspace) (sub_82553C60): the stick workspace of the pad's current
// entry; returns the body's under water word.
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* pad, entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateCheckForStand(state, workspace, stand) (sub_82555878): nonzero when the workspace matches the
// stand.
uint32_t supportPinataActorStateCheckForStand(actor::actorStateInst_s* state, const entity::supportPinataActorStateWorkspace_s* workspace, const entity::supportPinataActorStateStand_s* stand);

// supportPinataActorStateGetTransitionFromDb(name) (sub_82553BF0): the supportPinataActorStateTransition_e a transition
// name stands for.
uint32_t supportPinataActorStateGetTransitionFromDb(const char* name);

// supportPinataActorStateWalkGenerateVelocity(body, pad, angle, magnitude, scale) (sub_82553B38): the walk velocity
// from the pad; nonzero when the stick walks the body (angle then holds the yaw).
uint32_t supportPinataActorStateWalkGenerateVelocity(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* magnitude, float scale);

// supportPinataActorStateAnimRandomGetNew(count, cursor, zeroBased) (sub_82552B68): a new anim number out of count.
int32_t supportPinataActorStateAnimRandomGetNew(int32_t count, int32_t* cursor, int32_t zeroBased);

// supportPinataActorStateSfxStartLoopingSound(actor, name, handle) (sub_82553980): the species' looping cue for name.
int32_t supportPinataActorStateSfxStartLoopingSound(avatar::avatarInst_s* actor, const char* name, int32_t* handle);

// supportPinataActorStatePathProcessGetButtonsMsg(state, msg, buttons) (sub_82553830) and
// supportPinataActorStatePathGetStateId(body, query) (sub_82553688): a path transition's buttons and state.
uint32_t supportPinataActorStatePathProcessGetButtonsMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg, uint32_t buttons);
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t query);

// supportPinataActorPathGetTargetPerchPosRot(body, pos, pyr) (sub_82552388): nonzero with the position and rotation
// of the perch the body's path leads to. (Also in actor_pending.h.)
int32_t supportPinataActorPathGetTargetPerchPosRot(actor::actorBodyInst_s* body, ml::mlVec* pos, ml::mlRot_s* pyr);

// supportPinataActorMoveSetAddVelocityToPosition(body, x, y, z) (sub_82551078) and
// supportPinataActorMoveSetMoveDataScale(body, scale) (sub_82551000): the move controller's settings.
void supportPinataActorMoveSetAddVelocityToPosition(actor::actorBodyInst_s* body, uint32_t x, uint32_t y, uint32_t z);
void supportPinataActorMoveSetMoveDataScale(actor::actorBodyInst_s* body, float scale);

// supportActorBodyInputGetStickMainPolar(body, pad, angle, magnitude) (sub_82285AB8): the main stick in polar form.
void supportActorBodyInputGetStickMainPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* magnitude);

// supportPinataActorBodyTestForInWater(actor, body) (sub_8254E620). (Also in pinataactor_pending.h.)
void supportPinataActorBodyTestForInWater(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body);

// supportPinataCutsceneGetFlags(aid) (sub_825768F8): the flags of a cutscene, 0 for one not in the table.
uint32_t supportPinataCutsceneGetFlags(const uint8_t* aid);

// supportAvatarVolumeAreSolidOvershadowingOtherAvatar(avatar, other, margin) (sub_8228A5A8).
uint32_t supportAvatarVolumeAreSolidOvershadowingOtherAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, float margin);

// supportFxNextGenQuickPos(scene, aid, pos) (sub_8228C2D8): an effect asset played once at pos. (Also in
// fx_pending.h.)
void supportFxNextGenQuickPos(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos);

// The state pieces' serialisers: supportPinataActorStateButtonTransition_Serialise (sub_82555E68),
// supportPinataActorStateStand_Serialise (sub_82555B60), supportPinataActorStateWalk_Serialise (sub_82555A70) and
// supportPinataActorStateLocation_Serialise (sub_82555D38).
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateButtonTransition_s* transition);
int32_t supportPinataActorStateStand_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateStand_s* stand);
int32_t supportPinataActorStateWalk_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateWalk_s* walk);
int32_t supportPinataActorStateLocation_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateLocation_s* location);

}  // namespace detip::native::support

namespace detip::native::entity {

struct entityBodyPinataInst_s;

// Entity functions converted alongside (other entity parts of this pass; their own headers replace these).

// entityStatePinataAnim2StandClassFuncInit(funcs) (sub_824167C0): the anim to stand state's table, which the human
// rocket and perform trick states start from.
void entityStatePinataAnim2StandClassFuncInit(actor::actorStateFunc_s* funcs);

// entityBodyPinataUpdateTurningCircleRadius(body, movement, style, turnStyle, scale) (sub_8238BFF0).
void entityBodyPinataUpdateTurningCircleRadius(entityBodyPinataInst_s* body, uint32_t movement, uint32_t style, uint32_t turnStyle, float scale);

// entityBodyPinataDeflectSetPriorityFromLogicalSize(body) (sub_823859F0).
void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body);

// entityBodyPinataPathSetOccupied(actor, body, occupied) (sub_82388D60), entityBodyPinataPathExchangeAvatar(body,
// avatar, other) (sub_82389088) and entityBodyPinataPathMovementAddAvoidNode(body, node) (sub_82388FB0).
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);
void entityBodyPinataPathExchangeAvatar(entityBodyPinataInst_s* body, avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);
void entityBodyPinataPathMovementAddAvoidNode(entityBodyPinataInst_s* body, int32_t node);

// entityBodyPinataAnimalTricks_meCheerNearbyAnimals(actor) (sub_823827E0).
void entityBodyPinataAnimalTricks_meCheerNearbyAnimals(avatar::avatarInst_s* actor);

}  // namespace detip::native::entity

namespace detip::native::game {

// Native in game/game/game_asset/game_asset_ref.cpp.
// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes). (Also in scene_region_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game
