#pragma once

// ui_xui_pinata, native: what the game's xui system and the vision card code call that has no native version yet.
// Declared only, with the guest symbol each stands for. Fields the original reads inline out of structures of modules
// that are not native are declared as accessors, with the address or offset each stands for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "platform/platform_win32.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
uint32_t liveSessionInstIsHosting(uint32_t sessionKey);
uint32_t liveSessionInstIsClient(uint32_t sessionKey);
int32_t liveSessionInstIsMultiplayerGame(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::ui {

struct uiLocTextArgList_s;                  // the arguments a localised text is filled with
struct uiGameShopUnlockablesManagerInst_s;  // a player's unlockables

}  // namespace detip::native::ui

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::avatar {

struct avatarInst_s;

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// The item part a vision card sets up on a placed item (the avatar's +4840 to +4877: its reward, extra, counter and
// trigger). Written inline.
ui::uiVisionCardItem_s* avatarInstGetCardItem(avatarInst_s* item);

}  // namespace detip::native::avatar

namespace detip::native::audio {

// audioCueIdGetToken(cueId) (native, in game/audio/audio.h, which clashes with actor_body_pending.h that the actor
// support header brings in; repeated word for word).
uint32_t audioCueIdGetToken(const char* cueId);

}  // namespace detip::native::audio

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;

// cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in cursor_pending.h.)
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// The cursor a marker belongs to (+8). Read inline. (As in cursor_pending.h.)
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);

// cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30). (As in entity_scenecontrol_pinata_store_pending.h.)
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);

// The callback a marker tells before (before set, no item yet) and after it makes the item it places (+868 of the
// marker: item, tag, before, marker).
using cursorMarkerPlaceFunc = void (*)(avatar::avatarInst_s* item, int32_t tag, uint32_t before, cursorMarker_s* marker);

// cursorMarker_meLoadBundlesForPlacingItem(marker, owner, a, tag, b, c, d, e, f, callback) (sub_822DE4B0): the bundles
// of an item loaded for the marker to place it. The other declarations (entity_scenecontrol_pinata_slotmachine_pending.h)
// take the callback as a word.
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, cursorMarkerPlaceFunc callback);

// cursorMarker_meInitAccessory(marker, tag, amount, a, value) (sub_822DFD28): an accessory put on the marker.
void cursorMarker_meInitAccessory(cursorMarker_s* marker, int32_t tag, uint32_t amount, uint32_t a, int32_t value);

// A marker's busy word (+928), set while it may not let its cursor go. Read inline.
int32_t cursorMarkerGetBusy(const cursorMarker_s* marker);

// cursorInstCreateForJoiningPlayer(scene, user, box, key, kind, part, b, c, d, e) (sub_822C3CD8, name proposed by
// stage 1): a couch cursor spawned. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
cursorInst_s* cursorInstCreateForJoiningPlayer(app::appScene_s* scene, uint8_t user, uint8_t box, uint32_t key, uint32_t kind, uint32_t part, uint32_t b, uint32_t c, uint32_t d, uint32_t e);

// cursorCookieCutterRemoveSceneCursor(scene) (sub_822C3F80, native in cursor_cookiecutter.cpp, as cursor_cookiecutter.h
// declares it; stage 1 passes a second argument, 0, that the function does not take).
void cursorCookieCutterRemoveSceneCursor(app::appScene_s* scene);

}  // namespace detip::native::cursor

namespace detip::native::desc {

// The saved category volumes (0x82BF73EC, four floats: +0 sound effects, +4 speech, +8 music, +12 a fourth), owned by
// the audio volumes description (stage 1 game/desc/desc_execute/desc_execute_audiovolumes.cpp). Read and written inline.
float* descAudioVolumesGet();

}  // namespace detip::native::desc

namespace detip::native::entity {

struct entitySceneControlPinataRuffianLists_s;  // the garden's ruffian lists (gardenMain +19368)

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataWeatherControllerInst_s;  // the weather controller

// entitySceneControlPinataWeatherController_meSetWeatherField(inst, field, value) (sub_824135E8). (Native, in
// entity_scenecontrol_pinata_weathercontroller.h, whose types header brings in pending headers that clash with the
// ones this file includes; repeated word for word, as garden_pending.h does.)
void entitySceneControlPinataWeatherController_meSetWeatherField(entitySceneControlPinataWeatherControllerInst_s* inst, uint32_t field, float value);

// meAddRuffianToBeCreated(lists, tag, kind) (sub_823F8748) and meSendKindOneRuffiansAway(lists, withPester)
// (sub_823FB720): native, in entity_scenecontrol_pinata_ruffians.cpp.
void meAddRuffianToBeCreated(entity::entitySceneControlPinataRuffianLists_s* lists, int32_t tag, int32_t kind);
void meSendKindOneRuffiansAway(entity::entitySceneControlPinataRuffianLists_s* lists, uint32_t withPester);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameEventSendCharacterFromTableArgList(character, line, avatar, ingame, subject, args, keepOpen) (sub_824CB508): a
// character's line with its arguments; the alert's handle. (As in game_event_send.h.)
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen);

}  // namespace detip::native::game

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the tag's localised name. (As in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::platform::online {

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16, as in
// entity_avatar_pinata_slotmachine_pending.h) and its gamertag (+28, a wide string). Read inline.
uint32_t liveUserGroupGetMember(uint32_t user);
const char16_t* liveUserGroupGetGamertag(uint32_t user);

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;

// The player pinata's variant (g_player_pinata_variant, the byte at 0x83DBECB5). Written inline. (As in
// actor_body_pending.h.)
uint8_t* playerGetPlayerPinataVariant();

}  // namespace detip::native::player

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::support {

struct visionWorkspace_s;

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8): a player's stat asked for. (As in
// support_pinata_msg_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// The vision global is native (game/vision/vision.h).

}  // namespace detip::native::support

namespace detip::native::ui {

// The parent group's files (ui_xui_system.cpp, ui_xui_class_pinata_htmltext.cpp and the class registration files of
// the base, frontend and ingame groups), declared here with their stage 1 names until ui_xui.h has them.

// XuiSystem_c::XuiSystem_c(this) (sub_82298160): the system constructed. Returns this.
uiXuiSystem_s* XuiSystem_c__XuiSystem_c(uiXuiSystem_s* self);

// The slots XuiSystemPinata keeps of XuiSystem_c's and CXuiModule's vtable: the deleting destructor (sub_822982B8),
// Uninit (sub_8229AA70), the frame step given the milliseconds (CXuiModule::RunFrameSeconds, sub_8229AA30), the frame
// (CXuiModule::RunFrame, sub_8229A9A8), the input step (CXuiModule::ProcessInput, sub_8229A968, the XDK's own, not in
// stage 1), Render (sub_8229A888), PreRender (sub_8229A768), the class registration (sub_82298AD8, sub_82298B28) and
// the main canvas (sub_8229A630).
uiXuiSystem_s* XuiSystem_c__scalar_deleting_dtor(uiXuiSystem_s* self, uint32_t flags);
void CXuiModule__Uninit(uiXuiSystem_s* self);
int32_t CXuiModule__RunFrameSeconds(uiXuiSystem_s* self, float seconds);
void CXuiModule__RunFrame(uiXuiSystem_s* self);
int32_t CXuiModule__ProcessInput(uiXuiSystem_s* self, float seconds);
int32_t CXuiModule__Render(uiXuiSystem_s* self);
int32_t CXuiModule__PreRender(uiXuiSystem_s* self);
int32_t XuiSystem_c__RegisterXuiClasses(uiXuiSystem_s* self);
int32_t XuiSystem_c__UnregisterXuiClasses(uiXuiSystem_s* self);
int32_t CXuiModule__CreateMainCanvas(uiXuiSystem_s* self);

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// the other pending headers.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiHTMLText::_MeInitGlyphSubs() (sub_825BDDA8): the html text's glyph substitutions set up.
void XuiHTMLText___MeInitGlyphSubs();

// The html text's icon list (g_uiTextIconList, a dsList2_s at 0x83DC25FC) and its ready flag (0x83DC25F4). Read and
// written inline.
ds::dsList2_s* uiTextIconListGet();
uint32_t* uiTextIconListGetReady();

// The game's class registrations: the pinata base classes (uiXuiClassPinataRegisterBaseClasses, sub_825C4958, and its
// unregister, sub_825C51C0), the frontend's (sub_825CDD78, sub_825CE0C0) and the ingame's (sub_82645168, sub_82646EB8).
void uiXuiClassPinataRegisterBaseClasses();
int32_t uiXuiClassPinataUnRegisterBaseClasses();
void uiXuiFrontendRegisterClasses();
void uiXuiFrontendUnRegisterClasses();
void uiXuiIngameRegisterClasses();
void uiXuiIngameUnRegisterClasses();

// The ui system (MeUiSystemInst, 0x83DBD4C0): its hold count (+0) and its signed in user (+44, as in
// entity_avatar_pinata_signpost_pending.h). Read and written inline.
uint32_t* uiSystemInstGetHoldCount();
uint32_t uiSystemInstGetUserIndex();

// uiGameGetIngameAllsObj() (sub_825B4C30): the in game ui's object. (As in entity_scenecontrol_pinata_store_pending.h.)
void* uiGameGetIngameAllsObj();

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert was seen. (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in entity_avatar_pinata_egg_pending.h and the others.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameShowCutsceneRemoteCamera (sub_825B3E80) and uiGameShowMateRemoteCamera (sub_825B3FA0): the cutscene and the
// mate remote cameras (scene 35 for the mates) shown; their scenes' handles. (As in ui_game.h.)
using uiCutsceneDoneFunc = void (*)(void* context);
uint32_t uiGameShowCutsceneRemoteCamera(app::appScene_s* scene, void* owner, const uint8_t* cutscene, const char* cue, float volume, uint32_t canLeave, uiCutsceneDoneFunc done, void* context, uint32_t binoculars, uint32_t unused, const char16_t* text, uint32_t closes, int32_t castTag, uint32_t tagKind);
uint32_t uiGameShowMateRemoteCamera(void* owner, avatar::avatarInst_s* mateA, avatar::avatarInst_s* mateB, int32_t tag, uint32_t canLeave, uint32_t unused8, uint32_t unused9, uint32_t closes, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone);

// uiGameGetFirstSightingCutscene(tag, cutscene) (sub_825B4A60): the 8 byte cutscene bundle of a first sighting; 0
// when the tag has none (entity_scenecontrol_pinata_store_pending.h declares it void).
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene);

// uiGameCanDoCursorAction(a) (sub_825AF3F0). (As in support_pinata_label_pending.h.)
uint32_t uiGameCanDoCursorAction(uint32_t a);

// The ui game's can do sets (0x83DC23E8, 248 bytes a set): the set in use (+496, as in
// entity_scenecontrol_pinata_frontend_pending.h) and a set's open menu count (+16). Read inline.
int32_t uiGameCanDoGetCurrentSet();
int32_t uiGameCanDoGetMenuCount(int32_t set);

// uiGameShopUnlockablesManagerInstUnlockSpecies(manager, line) (sub_825B2590, as in
// entity_scenecontrol_pinata_show_pending.h) and uiGameShopUnlockablesManagerInstCheckTrigger(manager, trigger, tag,
// kind) (sub_825B26C0).
void uiGameShopUnlockablesManagerInstUnlockSpecies(uiGameShopUnlockablesManagerInst_s* manager, uint32_t line);
void uiGameShopUnlockablesManagerInstCheckTrigger(uiGameShopUnlockablesManagerInst_s* manager, uint32_t trigger, int32_t tag, uint32_t kind);

// uiGameShopUnlockablesManagerInstHasUnlockedEntry(manager, tag) (native only, the scan of the player's unlocked list
// the original inlines; as in ui_game_shop.h).
int32_t uiGameShopUnlockablesManagerInstHasUnlockedEntry(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag);

// uiGameAvatarRenameNewResident(avatar) (sub_825AE8F8): a new resident's rename asked for.
uint32_t uiGameAvatarRenameNewResident(avatar::avatarInst_s* avatar);

// uiSystemPinataShowJournalEntryForTag(scene, a, tag, page) (sub_825B6350): the journal opened on a tag's entry.
void uiSystemPinataShowJournalEntryForTag(app::appScene_s* scene, uint32_t a, int32_t tag, uint32_t page);

// uiGameIsHeld() (sub_825B47B0) and uiGameHold(take) (sub_825B4748): the in game ui's hold.
uint32_t uiGameIsHeld();
void uiGameHold(uint32_t take);

// The shop's special offer the vision cards set: the tag on offer (0x83DBDC94, 1 for all), its rate (0x82BD43C4), the
// class rate (0x82BD43C8) and the class on offer (0x82BD43CC, 46 for none). Read and written inline. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
int32_t* uiGameShopGetOfferTag();
float* uiGameShopGetOfferRate();
float* uiGameShopGetOfferClassRate();
int32_t* uiGameShopGetOfferClass();

}  // namespace detip::native::ui
