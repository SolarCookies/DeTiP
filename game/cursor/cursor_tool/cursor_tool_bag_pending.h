#pragma once

// cursor_tool_bag and cursor_tool_cursor, native: what the bag, camera and cursor tools call that has no native
// version yet. Declared only, with the guest symbol each stands for; they get their definitions when their modules go
// native. Signatures repeat the ones other pending headers already have where those exist.
//
// Fields the original reads or writes inline in structures of modules that are not native (the content file units,
// the marker, the cursor camera, the ui system's words, the save content record) are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_shop_types.h"
#include "ml/ml_isect.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::anim {

struct animPose_s;  // a model's pose (stage 1 game/anim)

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // a model drawn (stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::app {

struct appMainFileUnit_s;     // a content file being written (stage 1 game/app)
struct appMainFileSubUnit_s;  // a file opened on it

// A file unit's mode (+0x3B8, 29 when it failed), its close flag (+0x3C4) and its users (+0x3D4); a sub unit's mode
// (+0x0C; 38 done, 41 failed) and close flag (+0x430). Read and written inline. (As in support_pinata_shop_pending.h.)
int32_t appMainFileUnitGetMode(const appMainFileUnit_s* unit);
int32_t& appMainFileUnitFlagForClose(appMainFileUnit_s* unit);
uint32_t& appMainFileUnitCounter(appMainFileUnit_s* unit);
int32_t appMainFileSubUnitGetMode(const appMainFileSubUnit_s* subUnit);
int32_t& appMainFileSubUnitFlagForClose(appMainFileSubUnit_s* subUnit);

// A file unit's result (+0x394, the HRESULT it failed with), its device (+0x14) and the callback told when its pip is
// answered with its context (+0x40C, +0x410); a sub unit's data (+0x18, the photo's source for a photo). Read and
// written inline.
using appMainFileUnitDoneFunc = void (*)(uint32_t result, void* context);
int32_t appMainFileUnitGetResult(const appMainFileUnit_s* unit);
uint32_t appMainFileUnitGetDevice(const appMainFileUnit_s* unit);
void appMainFileUnitSetDoneCallback(appMainFileUnit_s* unit, appMainFileUnitDoneFunc callback, void* context);
const void* appMainFileSubUnitGetData(const appMainFileSubUnit_s* subUnit);

}  // namespace detip::native::app

namespace detip::native::cursor {

// The marker's word at +4, set to 1 beside its mode (+0) when it is made; the cursor tool takes the carrier (wedge 1)
// as the marker's target in its values 4, 13 and 14. Read inline.
int32_t cursorMarkerGetWantedMode(const cursorMarker_s* marker);

// The marker's shop state: the player (+304), the other words it sets and clears (+344 the fade, +836). (As in
// garden_pending.h.) The shop that sells the item (+308, a pointer the shop's word holds). Written inline.
uint32_t* cursorMarkerGetShopWord(cursorMarker_s* marker, uint32_t offset);
void cursorMarkerSetShopPlayer(cursorMarker_s* marker, player::playerInst_s* player);
void cursorMarkerSetShopOwner(cursorMarker_s* marker, void* owner);

// The placed counts (+332, +340) cleared (cursorMarkerResetPlacedCount, inlined). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
void cursorMarkerResetPlacedCount(cursorMarker_s* marker);

// The gift the marker places: the callout image's asset id (+896, copied when it differs), its size (+904), its look
// (+908, three words), the tag (+920) and one more word (+924). Written inline.
void cursorMarkerSetGift(cursorMarker_s* marker, const uint8_t* image, uint32_t imageSize, const uint32_t* look, int32_t tag, uint32_t extra);

// cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30). (As in entity_scenecontrol_pinata_store_pending.h.)
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);

// cursorMarkerNetSyncSendMarkerMode(marker) (sub_822D2470): the marker's mode sent to the other boxes.
void cursorMarkerNetSyncSendMarkerMode(cursorMarker_s* marker);

// cursorMarkerDeliverCrateFromPostOffice(marker, owner, player, extra) (sub_822DE9E8): a crate the post office sends
// delivered by the marker.
void cursorMarkerDeliverCrateFromPostOffice(cursorMarker_s* marker, void* owner, player::playerInst_s* player, uint32_t extra);

// cursorMarker_meLoadBundlesForPlacingItem(marker, owner, a, tag, b, c, d, e, f, g) (sub_822DE4B0). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h; a is the player there as a word.)
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);

// The cursor camera's zoom (+36). Read inline.
float cursorCameraGetZoom(const cursorCamera_s* camera);

// The camera tool's init (sub_822E7DF0) and kill (sub_822E82C0), still generated code in stage 1, and the packet tool's
// target change (sub_822ED988, cursor_tool_packet.cpp, converted beside these files), which the camera's table uses.
void cursorToolCameraInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolCameraKill(cursorTool_s* tool, uint32_t explode);
uint32_t cursorToolPacketTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);

}  // namespace detip::native::cursor

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. Native in game/audio (audio.h, which clashes with
// actor_body_pending.h's audioCueIdPrintf); its signature copied here.
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::entity {

// The plant's and the tree's fields the camera reads (entityAvatarPinataBifPlantInst_s and
// entityAvatarPinataBifTreeInst_s; native in entity_avatar_pinata_class_fields.cpp): whether it is happy for good (plant +0xF08, tree +0xEFC), its catalysts added (plant
// +0x1094, tree +0x10B0), its maturity (plant +0x1098, tree +0x10B4) and the tree's mode (+0xEEC). Read inline.
uint32_t entityAvatarPinataBifPlantGetIsPermanentlyHappy(const avatar::avatarInst_s* plant);
int32_t entityAvatarPinataBifPlantGetNumCatalystsAdded(const avatar::avatarInst_s* plant);
int32_t entityAvatarPinataBifPlantGetMaturity(const avatar::avatarInst_s* plant);
uint32_t entityAvatarPinataBifTreeGetIsPermanentlyHappy(const avatar::avatarInst_s* tree);
int32_t entityAvatarPinataBifTreeGetNumCatalystsAdded(const avatar::avatarInst_s* tree);
int32_t entityAvatarPinataBifTreeGetMaturity(const avatar::avatarInst_s* tree);
int32_t entityAvatarPinataBifTreeGetMode(const avatar::avatarInst_s* tree);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::player {

// The player workspace at 0x83DBED4C: the local player (+4) and the just for fun flag (+52); the player the pinata
// code talks to (the tutorial's player while the tutorial or just for fun mode runs and it has one, else the local
// player, inlined). (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
int32_t playerInstGetJustForFunFlag();
playerInst_s* playerInstGetCurrentPlayer();

// playerInstSendMessage(player, msg) (sub_8252C6B8). (As in award_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::support {

// supportFrustumConstructClippingFrustum(fovY, aspect, nearDist, farDist, camToWorld, out)
// (rex_supportFrustumConstructClippingFrustum_8228BE08). (As in cam_pending.h.)
void supportFrustumConstructClippingFrustum(float fovY, float aspect, float nearDist, float farDist, const ml::mlMtx44* camToWorld, ml::mlFrustum_s* out);

// The content record's words past its slot (0x82BA4C30): the value to open, a device for a photo (+60), and the open
// slot in use (+64). (The second as in support_pinata_shop_pending.h.) Read and written inline.
uint32_t& supportPinataSaveGameContentOpenValue();
Ptr<supportPinataContentOpenSlot_s>& supportPinataSaveGameContentCurrentOpen();

}  // namespace detip::native::support

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::traps {

// trapsManagerCanTrapBeBaited(trap) (sub_825AB618). (As in support_pinata_garden_pending.h.)
uint32_t trapsManagerCanTrapBeBaited(avatar::avatarInst_s* trap);

}  // namespace detip::native::traps

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::ui {

struct uiBagDisplay_s;         // the BagDisplay XUI scene a bag shows its items on
struct uiLocTextArgList_s;     // the arguments of a localised text
struct uiXuiClass_s;           // an XUI class
struct uiXuiHandleManager_s;   // an XUI system's handle manager
struct uiXuiObject_s;          // a C++ instance of an XUI scene or element the ui made
struct uiXuiSystem_s;          // the XUI system

// The ui system instance's XUI system (MeUiSystemInst +0x28) and the index of its signed in user (+0x2C). (As in
// support_pinata_shop_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// The ui system instance's word the shutter sets (+0x3C, 0x83DBD4FC) and the word that has a finished photo write's
// buffers released at once instead of kept by the camera (+0x14C, 0x83DBD60C). Read and written inline.
int32_t* uiSystemInstGetPhotoTaken();
int32_t* uiSystemInstGetDropPhotoWrites();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8) and
// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530). (As in support_pinata_shop_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// An XUI system's handle manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_avatar_pinata_bag_pending.h.)
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiHandleManager_c_GetObj (sub_82297CC8) on the XUI system's handle manager, XuiSceneInterruptTransitions(scene)
// (sub_826B36E0) and XuiScenePlayBackFromTransition(scene) (sub_826B5820). (As in support_pinata_shop_pending.h.)
uiXuiObject_s* uiXuiSystemGetObj(uiXuiSystem_s* system, uint32_t handle);
void XuiSceneInterruptTransitions(uiXuiObject_s* scene);
void XuiScenePlayBackFromTransition(uiXuiObject_s* scene);

// XuiFindClass(name) (sub_826A7A08; as in entity_avatar_pinata_bag_pending.h) and XuiObjectFromHandle(handle, object)
// (sub_826A9758; native in ui, as support_pinata_shop_pending.h has it).
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);


// An XUI object shown and hidden (its vtable +116 and +120, which take only the object).
void uiXuiObjectShow(uiXuiObject_s* object);
void uiXuiObjectHide(uiXuiObject_s* object);

// BagDisplay::RefreshItem(display, index) (sub_825E14F0). (As in ui_xui_ingame_bag_display.h.)
void BagDisplay__RefreshItem(uiBagDisplay_s* self, uint32_t index);

// The open PhotosSlideshow (the word at 0x83E9A1D8, read inline) and PhotosSlideshow::MeOnDevicesChanged(slideshow)
// (sub_82629298).
uiXuiObject_s* uiGetOpenPhotosSlideshow();
void uiPhotosSlideshowOnDevicesChanged(uiXuiObject_s* slideshow);

// uiGameIsHeldForTopGarden() (sub_825B0598): whether the top garden is held (the camera's reticule shows only then).
uint32_t uiGameIsHeldForTopGarden();

// uiGameCanDoReleaseForScene28(scene) (sub_825AEFE0): the hold the camera took on the scene's set given back.
void uiGameCanDoReleaseForScene28(app::appScene_s* scene);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset`. Read and written inline. (As in
// entity_scenecontrol_pinata_mate_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// uiGameShowSaving(owner) (sub_825B4118) and uiGameCloseSaving(handle) (sub_825B4170). (As in
// support_pinata_shop_pending.h.)
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);

// uiGameShowPipEx(allsObj, scene, a, b, aid, args, closeCallback, context, c, d, e, f, g) (sub_825B4268): a picture in
// picture shown; its handle. The callback is told the context when the pip closes. (As in support_pinata_shop_pending.h.)
using uiGamePipClosedFunc = void (*)(void* context);
uint32_t uiGameShowPipEx(void* allsObj, uint32_t scene, uint32_t a, uint32_t b, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closeCallback, void* context, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);

// The localised text arguments: uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length)
// (sub_825B5128) and uiLocTextArgListRelease(list) (sub_825B4F78). (As in support_pinata_shop_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// The ui's wide text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 characters). (As in entity_avatar_pinata_crate_pending.h.)
char16_t* uiGetTextBuffer();

struct uiVisionCard_s;  // a vision card as the ui lays it out (game/ui/ui_xui/ui_xui_pinata_types.h)

// meVisionFreeCards() (sub_8264DC48) and meVisionNewCard() (sub_8264DCB8): the vision cards dropped, and a new one of
// kind 1. Native in game/ui/ui_xui/ui_xui_pinata.cpp; signatures copied (its header is not included beside the support
// shop types, which give the same card the camera's view, supportPinataPhotoCard_s).
void meVisionFreeCards();
uiVisionCard_s* meVisionNewCard();

}  // namespace detip::native::ui
