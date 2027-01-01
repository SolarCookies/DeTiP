#pragma once

// pinatajuice, native: what the native juice code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// Many are not guest functions but fields the original reads or writes inline in structures that have no native layout
// yet (the avatar and its body, the stats assets, the scene and its pinata workspace, the requirement records, the tag
// groups) or guest globals other modules own (the status table, the flagged pinatas, the cutscene count, the open
// avatar info screen). They are declared as accessors, with the offset or address the original uses. Declarations other
// pending headers already have are repeated here with the same signature.

#include <cstdint>

#include "game/anim/anim_pending.h"    // asset::assetManOpen_821D1CD0, meFindUnitByData, assetManCloseData
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/generator2/generator2_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_obj.h"
#include "game/stats/stats_pending.h"  // support::supportPinataTagClassify, asset::assetDbExists, asset::assetManOpen, game::gameAssetRefGetAidString, libcmt::sprintf_s
#include "ml/ml_types.h"
#include "core/native_ptr.h"
#include "game/stats/stats_members_read.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::anim {

struct animEvent_Common_Structure_s;

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarCallout_s;     // an avatar's callouts (+344)
struct avatarVolumeUnit_s;  // a volume of an avatar

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an actor's body (avatarInst_s +2416)
struct entityHappyMeter_s;   // a pinata body's happy meter (+1976)

}  // namespace detip::native::entity

namespace detip::native::model {

struct modelInst_s;  // an avatar's model

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

}  // namespace detip::native::ui

namespace detip::native::avatar {

// avatarInst_s fields read inline: its object def id (+4, objInst_s.defId), its game id (+20), its timer seconds
// (+124), tag (+132), type (+136, its supportPinataTagClass_e), scene (+248), model (+596) and matrix (+656).
int32_t avatarInstGetDefId(const avatarInst_s* avatar);
const game::gameIdComplete_s* avatarInstGetGameId(const avatarInst_s* avatar);
float avatarInstGetTimerSecs(const avatarInst_s* avatar);
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);

// The tag (+132), type (+136) and age (+140) the juice gives its avatar. Written inline.
void avatarInstSetTag(avatarInst_s* avatar, int32_t tag);
void avatarInstSetType(avatarInst_s* avatar, uint32_t type);
void avatarInstSetAge(avatarInst_s* avatar, float age);

// The avatar's juice (+120), the pinatajuiceInst_s a pinata avatar keeps at its +2420. Read inline. (Also in
// requirements_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// The avatar's net sync dirty flags (+88, _netsync.actualDirtyFlags), scale (+176), deflect mask (+368), whether its
// matrix is valid (+648) and the height of its extent (+524). Read and written inline.
uint32_t* avatarInstGetNetSyncDirtyFlags(avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);
uint32_t* avatarInstGetDeflectMask(avatarInst_s* avatar);
uint32_t* avatarInstGetMtxIsValid(avatarInst_s* avatar);
float avatarInstGetExtentHeight(const avatarInst_s* avatar);

// The avatar's draw tint: its colour (+444, four bytes red first), the three tint bytes (+448) and whether it is tinted
// (+452). Written inline.
ml::mlColour_s* avatarInstGetDrawColour(avatarInst_s* avatar);
uint8_t* avatarInstGetDrawTint(avatarInst_s* avatar);
uint32_t* avatarInstGetDrawTinted(avatarInst_s* avatar);

// The avatar's speech animations (the mouth at +2292, the expression at +2296) and whether it talks (+2308). Written
// inline.
uint32_t* avatarInstGetMouthAnim(avatarInst_s* avatar);
uint32_t* avatarInstGetExpressionAnim(avatarInst_s* avatar);
uint32_t* avatarInstGetTalking(avatarInst_s* avatar);

// The avatar's callouts (+344), its body (+2416), and the parent link of its attach node (+116; the link's +12, else
// the parent's child link at +2360). Read inline.
avatarCallout_s* avatarInstGetCallouts(avatarInst_s* avatar);
entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar);
avatarInst_s* avatarInstGetAttachParent(const avatarInst_s* avatar);

// avatarPosGet(avatar, pos) (sub_821EBC08) and avatarPosSet(avatar, pos) (sub_821EBE28).
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarPosSet(avatarInst_s* avatar, const ml::mlVec* pos);

// avatarMtxBuild(avatar) (sub_821EA3D8): the avatar's matrices built.
void avatarMtxBuild(avatarInst_s* avatar);

// avatarRotGetPYR(avatar, rot) (sub_821EBFB0), avatarRotSetPYR(avatar, rot) (sub_821EC198) and
// avatarRotGetDirectionVectorXZ(avatar, dir) (sub_821EC0A8).
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotSetPYR(avatarInst_s* avatar, const ml::mlRot_s* rot);
void avatarRotGetDirectionVectorXZ(const avatarInst_s* avatar, ml::mlVec* dir);

// avatarExpressionStop(avatar, anim) (sub_821E2CE0): the expression animation stopped.
void avatarExpressionStop(avatarInst_s* avatar, uint32_t anim);

// avatarCalloutExec, avatarModelGetDbModelAid, avatarModelLocatorGetFirst, avatarModelLocatorGetPosition and
// avatarVolumeGetFirstVolumeUnitMatching are native in game/avatar/avatar.h; the next volume and a volume's sphere in
// game/avatar/avatar_volume_support.h.

// avatarAnimJointGetPositionFromRef(avatar, ref, pos, a) (sub_821DD038): nonzero with the joint's position.
int32_t avatarAnimJointGetPositionFromRef(avatarInst_s* avatar, uint32_t ref, ml::mlVec* pos, uint32_t a);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// The body's hit resolver disable count (+580, its hit block at +228 and the count at +352 of that), the flag byte at
// +1120 (set while the body is hidden), its stats (+104), its happy meter (+1976) and whether it was named as a newborn
// (+2104). Read and written inline.
uint32_t* entityBodyGetHitResolverDisableCount(entityBodyPinataInst_s* body);
uint8_t entityBodyGetHidden(const entityBodyPinataInst_s* body);
entityHappyMeter_s* entityBodyGetHappyMeter(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetNamedAsNewborn(entityBodyPinataInst_s* body);

// Either meter's events emptied (entity_body_pinata_fields.h).
void entityHappyMeterClearEvents(entityHappyMeter_s* meter);

// entityBodyPinataAddHappyMeterEvent(body, meter, event, amount) (sub_82386EC0) and meRecalcHappyMeterValue(stats,
// meter) (sub_82387310).
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityHappyMeter_s* meter, uint32_t event, uint32_t amount);
void meRecalcHappyMeterValue(const void* stats, entityHappyMeter_s* meter);

}  // namespace detip::native::entity

namespace detip::native::stats {

// The original reads the float icon heights and the speech pattern through a stats pointer that may be null (it then
// reads near guest address 0); these accessors take null as it comes.

// meLoadStats(tag) (sub_8254C750) is stats.h's; statsManagerClose, which the original inlines, is a use count drop.

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataSpeechPhrase_s;  // a speech phrase a pinata actor speaks (pinataactor_accessory.h)

// The pinata messages the juice sends through the support layer.
void supportPinataMsg_Send_ValueChanged(avatar::avatarInst_s* avatar);                                         // sub_8258C040
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* avatar, uint32_t a, uint32_t b);           // sub_8258A1C0
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);                                         // sub_8258A558
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* avatar);                                   // sub_8258A330
uint32_t supportPinataMsg_Send_GetDistressedMask(avatar::avatarInst_s* avatar);                                // sub_8258A500
int32_t supportPinataMsg_Send_ActionQuery(avatar::avatarInst_s* avatar, uint32_t group, uint32_t slot, uint32_t* action);  // sub_82588FB8
int32_t supportPinataMsg_Send_ActionModify(avatar::avatarInst_s* avatar, uint32_t group, uint32_t slot, const uint32_t* action);  // sub_82589018
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);      // sub_82588BF8
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);          // sub_8258ABE8
uint32_t supportPinataMsg_Send_SetCheered(avatar::avatarInst_s* avatar, float cheer, avatar::avatarInst_s* source);                  // sub_82589B90
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);                                    // sub_8258ADC8

// supportPinataAnimalGetVariantType(avatar) (sub_8255CEC0).
uint32_t supportPinataAnimalGetVariantType(avatar::avatarInst_s* avatar);

// supportPinataAvatarGetInteractPosAndRadius(avatar, pos, radius, a) (sub_8256FCF8) and
// supportPinataAvatarGetInteractOffsetAndRadius(avatar, offset, radius, a) (sub_8256FF50): nonzero with the avatar's
// interaction point and radius. supportPinataAvatarSetPosAndApplyInteractOffset(avatar, pos) (sub_825700C0).
int32_t supportPinataAvatarGetInteractPosAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* pos, float* radius, uint32_t a);
int32_t supportPinataAvatarGetInteractOffsetAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* offset, float* radius, uint32_t a);
void supportPinataAvatarSetPosAndApplyInteractOffset(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

// supportPinataObjIsDecoy(avatar) (sub_8258D258) and supportPinataObjHasReactionTo(avatar, other, mask) (sub_8258D2E0).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);
uint32_t supportPinataObjHasReactionTo(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t mask);

// supportPinataTagIsUsable(tag) (sub_825A2168) and supportPinataTag_meIsDefaultName(tag) (sub_825A1E80).
int32_t supportPinataTagIsUsable(int32_t tag);
uint32_t supportPinataTag_meIsDefaultName(int32_t tag);

// The object type of a tag class: the word for tagClass in the guest table at 0x820D36F0, 1 for an actor.
int32_t supportPinataTagClassObjType(uint32_t tagClass);

// supportPinataTagGroupOpenAssetEx(aid, a) (sub_825A1428): the tag group the aid names, opened once more.
supportPinataTagGroup_Unit_s* supportPinataTagGroupOpenAssetEx(const uint8_t* aid, uint32_t a);

// A tag group's use count (+8), its tag list (+12, a tag at +4 of each entry), the entry size (+24, a half word), the
// entry count (+28, a half word) and its current entry (+52). Read and written inline.
uint32_t* supportPinataTagGroupGetUses(supportPinataTagGroup_Unit_s* group);
const uint8_t* supportPinataTagGroupGetTags(const supportPinataTagGroup_Unit_s* group);
uint16_t supportPinataTagGroupGetTagSize(const supportPinataTagGroup_Unit_s* group);
uint16_t supportPinataTagGroupGetTagCount(const supportPinataTagGroup_Unit_s* group);
int32_t supportPinataTagGroupGetCurrent(const supportPinataTagGroup_Unit_s* group);

// supportPinataLabelClearTextureOverrides(juice) (sub_82580898).
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice);

// supportPinataSpeechphraseListInit(tag, pattern) (sub_8259E208) and supportPinataSpeechphraseListRelease(tag)
// (sub_8259E308).
void supportPinataSpeechphraseListInit(int32_t tag, const char* pattern);
void supportPinataSpeechphraseListRelease(int32_t tag);

// supportPinataTag_meModifyLinkedTagActions(avatar, cursor, enable) (sub_825A59B8).
void supportPinataTag_meModifyLinkedTagActions(avatar::avatarInst_s* avatar, cursor::cursorInst_s* cursor, uint32_t enable);

// supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(other) (sub_8257E2E8).
uint32_t supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(avatar::avatarInst_s* other);

// supportPinataCutsceneAvatarShouldBeHidden(avatar) (sub_82576970).
int32_t supportPinataCutsceneAvatarShouldBeHidden(avatar::avatarInst_s* avatar);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0) and supportSceneIsThisTheMainGardenScene(scene)
// (sub_8228D090).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);
int32_t supportSceneIsThisTheMainGardenScene(const app::appScene_s* scene);

// supportAnimGetTotalMoveData(move, aid) (sub_82286728): how far the animation an aid text names moves, x to z.
int32_t supportAnimGetTotalMoveData(ml::mlVec4* move, const char* aid);

// The flagged pinatas: the dsList2_s of avatars at 0x82BA16B4 (0x82BA1618 + 156) and its changed flag at 0x82BA17E4
// (+460).
ds::dsList2_s* supportPinataGetFlaggedList();
uint32_t* supportPinataGetFlaggedChanged();

}  // namespace detip::native::support

namespace detip::native::app {

// The scene's pinata workspace at +18944 and its first background (pinatabgInst_s: its node at +1644 is 2400 into it;
// null when there is none).
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The scene a scene slot in the state holds (the five slots from 0x83D26F70 + 144, 504 bytes apart, their state at +16
// and scene at +4), null when none is; the active scene is in state 1. Inlined by the original.
appScene_s* appSceneGetSceneInState(int32_t state);

// The current player entry's scene: the scene workspace's current player entry (the word at 0x83D27BD0) and its +4,
// null when there is no entry.
appScene_s* appSceneWorkspaceGetCurrentScene();

// appSceneGetIsTheDrawnScene(scene) (sub_821C9908).
int32_t appSceneGetIsTheDrawnScene(appScene_s* scene);

// The cutscenes allocated (the guest word at 0x83D28CE4): no float icons are drawn while it is nonzero.
uint32_t appGetAllocatedCutscenes();

}  // namespace detip::native::app

namespace detip::native::scene {

// The pinata workspace's garden main (+2276), visitor generator (+2488), and the cursors of its ui game workspace
// (+2280: the display shown through slot 0 at +20, the other at +24).
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);
generator2::generator2Generator_s* scenePinataGetGenerator(const scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetUiGameCursor(const scenePinata_s* pinata, uint32_t slot);

// The scene's hit workspaces (+1816). Read inline. Locking one, its ignore list, the avatars a test found, the volume
// tests and the unlock are native in game/scene/scene_obj.h.
sceneObjHitWorkspaceMain_s* appSceneGetObjHit(app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::garden {

// The garden's scene (+0). Read inline.
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenMainGetGarden() (sub_824E10D8) and gardenMainGetTopMostGardenScene() (sub_824E1158).
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetTopMostGardenScene();

// gardenBudgetAddTag(tag, tagClass) (sub_824DCCA8) and gardenBudgetRemoveTag(tag, tagClass) (sub_824DCEE8).
void gardenBudgetAddTag(int32_t tag, int32_t tagClass);
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::diggablesurface {

// The flag marker block of a diggable surface (diggablesurface_types.h): where the flag of a flagged pinata stands.
struct diggablesurfaceFlagMarker_s;

// The surface's flag marker (+0x10BB54). Read inline; native in diggablesurface_inst.cpp.
diggablesurfaceFlagMarker_s* diggablesurfaceGetFlagMarker(diggablesurfaceInst_s* surface);

// A background's diggable surface (pinatabgInst_s +3712). Read inline.
diggablesurfaceInst_s* pinatabgInstGetDiggableSurface(const avatar::avatarInst_s* background);

}  // namespace detip::native::diggablesurface

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else key unchanged. It reads the Xbox Live sessions' users, so it waits for the live module. (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none.
avatar::avatarInst_s* gameIdFindOwner(const gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false.
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158), liveSessionInstIsClient(session) (sub_821C21A8) and
// liveSessionInstIsUserLocal(session, key) (sub_821C2210).
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::cursor {

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720): the cursor carrying the avatar, null for none.
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);

// The avatar a cursor's marker holds the juice of (the cursor's marker at +224, the marker's avatar at +36), and the
// avatar the cursor's info display shows (its display at +220, the display's avatar at +12; null without a display).
// Read inline.
avatar::avatarInst_s* cursorInstGetMarkerAvatar(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetDisplayAvatar(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::ui {

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78).
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameAvatarShowDisplay(cursor, avatar) (sub_825ADA88) and uiGameAvatarCloseDisplay(cursor, avatar, a) (sub_825ADF50).
void uiGameAvatarShowDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void uiGameAvatarCloseDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

// uiGameGetImageFromTag(tag, image) (sub_825B4698).
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

// Whether the tutorial is frozen (the guest word at 0x83DC25EC).
uint32_t uiTutorialGetFrozen();

// The cheer a rename gives (the float at 0x83D1E058 the rename screen keeps).
float uiGetRenameCheer();

// XuiHandleManager_c::IterateAllAssets(manager, meDestroyScenesOfIdCallback, avatar) (sub_82297EB0 with the callback
// sub_8229A0F0 and the handle manager at +84 of the XUI system at 0x83DBD4E8): every XUI scene of the avatar destroyed.
void uiDestroyScenesOfAvatar(avatar::avatarInst_s* avatar);

}  // namespace detip::native::ui

namespace detip::native::player {

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the original.
playerInst_s* playerInstGetCurrentPlayer();

// playerInstSendMessage(player, msg) (sub_8252C6B8).
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::draw {

// draw25dAddSprite(texture, pos, size, angle, colour) (sub_82200B40): a sprite in the 2.5D list. The float takes the
// fourth argument's register, so the colour is the fifth (r7). (Native in game/debug/debug_tvtext.cpp, as debug.h.)
void draw25dAddSprite(db::dbTexture_s* texture, const ml::mlVec* position, const ml::mlVec2* size, float angle, uint32_t colour);

}  // namespace detip::native::draw

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340), wcsncpy_s(dst, size, src, count) (sub_82ADE758), strstr
// (sub_82ADEBD8), atol (sub_82ADE670) and wcscoll (sub_82AE0770): the guest C runtime's.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
const char* strstr(const char* haystack, const char* needle);
int32_t atol(const char* text);
int32_t wcscoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null.
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::gl {

// glStringSearchForLastString(text, find) (sub_82227730): the last place find starts in text, null for none.
const char* glStringSearchForLastString(const char* text, const char* find);

// glModelGetPose(model) (sub_82225890).
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::xnet {

// XNetRandom(buffer, size) (sub_82938670): size random bytes.
void XNetRandom(uint8_t* buffer, uint32_t size);

}  // namespace detip::native::xnet

namespace detip::native::pinatajuice {

// The status table meAppInitCallback fills (0x83DBEC58): four entries of 16 bytes from its +16, each with the value
// ratio the next status starts at in its +8.
struct pinatajuiceStatusEntry_s {
  uint8_t unknown_00[8];
  float nextStatusRatio;
  uint8_t unknown_0C[4];
};

pinatajuiceStatusEntry_s* pinatajuiceStatusGetEntries();

// pinatajuiceGetPickedUp(juice) (sub_82519E50, decompiled with the animal strategy): the carrier, found from its game id
// the first time.
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

// The net sync sends of the juice, which pack network bits (pinatajuice_netsync.cpp): pinatajuiceNetSyncSendProperty
// (sub_82521588) and pinatajuiceNetSyncSendExtraValues (sub_82521B78).
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);
void pinatajuiceNetSyncSendExtraValues(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

// What the serialisers call (pinatajuiceInst_Serialise and the relations).

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::game {

// gameIdComplete_Serialise(stream, id) (sub_822224D8): a game id read or written.
int32_t gameIdComplete_Serialise(serialise::serialiseStream_s* stream, obj::gameIdComplete_s* id);

}  // namespace detip::native::game

namespace detip::native::scene {

struct scenePinataFoodSource_s;   // a food source, 104 bytes from one of the manager's page lists

// The pinata workspace's food source manager (+2172). Read inline.
scenePinataFoodSources_s* scenePinataGetFoodSources(scenePinata_s* pinata);

// scenePinataFoodSourceInsertBlankX(manager, type) (sub_825406D8): a cleared source from the manager's list for the
// type (type 9, a drink, has its own), owned by the manager, its partition entry initialised and its list kind set.
// The juice's drink sources inline it for type 9.
scenePinataFoodSource_s* scenePinataFoodSourceInsertBlankX(scenePinataFoodSources_s* manager, int32_t type);

// scenePinataFoodSource_Serialise(stream, source) (sub_82540CB8): a food source read or written.
int32_t scenePinataFoodSource_Serialise(serialise::serialiseStream_s* stream, scenePinataFoodSource_s* source);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataLabelRawData_Serialise(stream, data) (sub_82580C70): a label's raw data (10 bytes) read or written.
int32_t supportPinataLabelRawData_Serialise(serialise::serialiseStream_s* stream, supportPinataLabelRawData_s* data);

}  // namespace detip::native::support

namespace detip::native::action {

// actionAbilities_Serialise(stream, abilities) (sub_822A9D40) and actionInterface_Serialise(stream, actions)
// (sub_822A9250): the juice's ability and action tables as structures, for a stream that does not take them as blocks.
int32_t actionAbilities_Serialise(serialise::serialiseStream_s* stream, uint32_t* abilities);
int32_t actionInterface_Serialise(serialise::serialiseStream_s* stream, uint8_t* actions);

}  // namespace detip::native::action
