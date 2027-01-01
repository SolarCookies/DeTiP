#pragma once

// app, native: what the scene stack (stage 1 game/app/app_scene.cpp, app_scene/app_scene_pinata.cpp and
// app_ticker.cpp) and the accessors of app_access.cpp call that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Where another pending header
// already declares one, the declaration here is the same, word for word. What app_pending.h declares is not repeated
// (include it).
//
// Some are not guest functions but globals or fields the original reads inline from structures with no native layout
// yet; they are declared as accessors with the address each stands for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/game/game_profile_types.h"
#include "game/game_live/game_live_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::rendermanager {

// rendermanagerSystemPinataPurgeJobsOnSceneDestruct(scene) (sub_82534428): the render jobs of the scene dropped. (As in
// scene_main_pending.h.)
void rendermanagerSystemPinataPurgeJobsOnSceneDestruct(app::appScene_s* scene);

}  // namespace detip::native::rendermanager

namespace detip::native::draw {

// The 2.5D sprite count (g_draw25dSpriteCount, the word at 0x82C3A578), cleared after the drawn scene's post draw.
// Written inline. (As in scene_main_pending.h.)
uint32_t* draw25dGetSpriteCount();

}  // namespace detip::native::draw

namespace detip::native::video {

struct videoParams_s;  // the video settings (stage 1 game/video)

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while something waits. (As in
// asset_pending.h.)
void videoMainUpdateUILoadingScreen();

// meVideoInit(params) (sub_8229BA80) and videoSafeAreaUpdateFromParams(params) (sub_8229C020): the video set up again
// from its settings, and the safe area worked out from them.
void meVideoInit(videoParams_s* params);
void videoSafeAreaUpdateFromParams(videoParams_s* params);

// The video settings (videoParams_s at 0x83A56158) and the word that asks for them to be applied before the next scene
// loads (0x83A5617C, nonzero while a reset waits). Read and written inline.
videoParams_s* videoMainGetParams();
int32_t* videoMainGetResetPending();

}  // namespace detip::native::video

namespace detip::native::net {

// netMainInit() (sub_8224D240): the net pack tables set up.
void netMainInit();

}  // namespace detip::native::net

namespace detip::native::cam {

// camMainReset() (sub_821F0570). (As in cam_pending.h.)
void camMainReset();

}  // namespace detip::native::cam


namespace detip::native::live {

struct liveSessionInst_s;       // a live session
struct liveSessionUser_s;       // a session's user (a message's sender)
struct liveMsg_s;               // a received live message
struct liveMsgAddress_s;        // where a live message came from
struct liveMsgsInboxHandler_s;  // a handler registered with the live messages' inbox

// liveSessionInstIsActive(session) (sub_82239F10). (As in player_pending.h and
// entity_scenecontrol_pinata_competition_pending.h.)
int32_t liveSessionInstIsActive(uint32_t session);

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// The current session (g_liveSessions +20, 0x82C4A4EC; read inline). (As in entity_strategy_pending_id01.h.)
liveSessionInst_s* liveSessionsGetCurrent();

// A session's member count (+460: its members at +176, their count at +280 of them). (As in asset_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);

// liveMainTick(tickEnabled) (sub_8222DD88) and liveMainTickPostScene(a) (sub_8222DE48, which keeps its argument in the
// live workspace): the live systems ticked, before and after the scenes.
int32_t liveMainTick(int32_t canTick);
int32_t liveMainTickPostScene(int32_t canTick);

}  // namespace detip::native::live

namespace detip::native::ui {

// The scene the ui belongs to (MeUiSystemInst +0x38, 0x83DBD4F8), which the ui's uiSystemInst_s keeps as a word
// (unknown_38) for now. Read and written inline.
app::appScene_s* uiSystemInstGetScene();
void uiSystemInstSetScene(app::appScene_s* scene);

// The hook a scene push calls (app_scene.cpp keeps it, dword_83DBD37C on the guest).
using uiGameSceneChangeHookFunc = void (*)();

}  // namespace detip::native::ui

namespace detip::native::pad {

// The end of scene flag of each of the pad manager's three units (g_padManager_Me 0x83DBCC90 + 16 * unit + 12), raised
// while appSceneTickSceneChanges unloads scenes. Written inline.
inline constexpr uint32_t kPadManagerUnits = 3;
uint32_t* padManagerGetEndOfScene(uint32_t unit);

}  // namespace detip::native::pad

namespace detip::native::libcmt {

// strstr(haystack, needle) (sub_82ADEBD8): the guest CRT's own. (As in bif_pending.h.)
const char* strstr(const char* haystack, const char* needle);

}  // namespace detip::native::libcmt

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads: a 16 byte header, then its payload

// threadMsgCreate(msgId, destination, msgPtr) (sub_8228D690): a new message to the thread, its mailbox left locked. (As
// in imap_pending.h.)
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);

// threadMsgSend(msg), inlined by the original: the destination mailbox's nested lock released and its event set. (As
// in imap_pending.h.)
void threadMsgSend(threadMsg_s* msg);

}  // namespace detip::native::thread

namespace detip::native::game {

// gameLiveMainInit() (sub_824CC4A0) and gameLiveMainTick() (sub_824CD740): the game's live session layer.
void gameLiveMainInit();
void gameLiveMainTick();

// gameProfileInit() (sub_824D91D8), gameProfileTick() (sub_824D92A0), gameSessionTick() (sub_824DABA8) and
// gameDigitalObjectsTick() (sub_824C8680).
void gameProfileInit();
void gameProfileTick();
void gameSessionTick();
void gameDigitalObjectsTick();

// meGameProfileSetOnlineStatsMode(mode) (sub_824D9060). (As in scene_pinata_saving_pending.h.)
int32_t meGameProfileSetOnlineStatsMode(uint32_t mode);

// The count of digital objects added (the word at 0x83A58FB4). Read and written inline. (As in
// entity_scenecontrol_misc_pending.h.)
int32_t* gameDigitalObjectsGetAddedCount();

// The digital objects' second list (the dsList2_s at 0x83A58FB8, after the crate table and the count) and the bytes of
// one of its blocks (544 on the guest). Written inline.
ds::dsList2_s* gameDigitalObjectsGetList();
uint32_t gameDigitalObjectsListBlockSize();

gameProfileOnlineStats_s* gameProfileGetOnlineStats();

// The game session block (0x83A5A880). (As in entity_scenecontrol_pinata_frontend_pending.h.)
gameSession_s* gameSessionGetWorkspace();

}  // namespace detip::native::game

namespace detip::native::support {

// The crate table (g_pinataCrateTable, the dsList2_s at 0x83A58FA0) and the bytes of one crate (688 on the guest), which
// meAppInitCallback makes the table with. Written inline.
ds::dsList2_s* supportPinataCrateGetTable();
uint32_t supportPinataCrateSize();

}  // namespace detip::native::support

namespace detip::native::traps {

// trapsManagerInit() (sub_825AB070) and trapsManagerTick() (sub_825AB1E8).
void trapsManagerInit();
void trapsManagerTick();

}  // namespace detip::native::traps

namespace detip::native::asset {

struct assetMiscRecord_s;  // game/asset/asset_misc_types.h

}  // namespace detip::native::asset

namespace detip::native::pinatajuice {

// Whether the pinata juice status parameters are loaded (the word at 0x83DBEC58), and the parameters taken from their
// asset. (As in pinatajuice.h.)
int32_t* pinatajuiceStatusGetParamsLoaded();
void pinatajuiceStatusSetParams(const asset::assetMiscRecord_s& record);

}  // namespace detip::native::pinatajuice

namespace detip::native::avatar {

// The avatar whose subclass list node is node: the node just past avatarInst_s (+0x960), an actor's actorListNode in
// the scene's actor list or a background's in the background list. The original subtracts 2400. (As in
// entity_avatar_pinata_fence_pending.h.)
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

}  // namespace detip::native::avatar

namespace detip::native::game {

// Native in game/game/game_asset/game_asset_ref.cpp.
// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game
