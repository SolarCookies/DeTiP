#pragma once

// entity scenecontrol pinata show, native: what the competition show and the credits (stage 1
// entity_scenecontrol_pinata_competitionshow.cpp and entity_scenecontrol_pinata_credits.cpp) call that has no native
// version yet, beyond entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get
// their definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the XUI scenes of the competition and
// the credits, the cursor, the garden, the live sessions, the competitors, the cutscene, the stats records) and guest
// globals other modules own are declared as accessors with the offset or address the original uses. XUI is our own ui
// (ui), so its calls are under ui:: with names of our own (the guest's in the comments). Functions native
// elsewhere whose own headers clash with the avatar types (scene_sfx.h, scene_region.h, scene_pinata.h) are declared
// here word for word as those headers have them.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_mind_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_pincam_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/gl/gl_model_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cam {

struct camVirt_s;

}  // namespace detip::native::cam

namespace detip::native::cursor {

struct cursorTarget_s;

struct cursorInst_s;        // a player's cursor
struct cursorControl_s;     // what a cursor drives (its +216; its first word the actor)
struct cursorTargetInfo_s;  // a cursor's target (its +220)

}  // namespace detip::native::cursor

namespace detip::native::cutscene {

struct cutsceneStackNode_s;       // a playing cutscene
struct cutsceneMainWorkspace_s;  // the scene's cutscenes (+3144 of the scene)

}  // namespace detip::native::cutscene

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

// A camera point of the garden (a raw record of the garden's camera asset, its native loader fills it from the
// installed json): its position (+8), its target angles (+20) and its id (+44).
struct gardenCameraPoint_s {
  uint8_t unknown_00[8];
  ml::mlVec pos;
  ml::mlVec target;
  uint8_t unknown_20[12];
  uint16_t id;
  uint8_t unknown_2E[2];
};

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveUser_s;           // a signed in user of the user groups (+80 of a group's 72 bytes)
struct liveSession_s;        // a live session (g_liveSessions +24 the running one)
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
struct liveMsgAddress_s;     // a member's address
struct liveMsg_s;            // a live message
struct liveNetworkAddress_s; // a member's address as game/live has it
struct liveSessionUser_s;    // a message's sender
struct liveMsgsStorage_s;    // an outbox storage
struct netPackInst_s;        // a net pack

// The handler a message range is registered with (liveMsgsInboxRegisterHandler): the sender, the message, the bit its
// data starts at, the sender's address and the context. As game/live/live_types.h has it.
using liveMsgsInboxHandlerFunc = uint32_t (*)(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;

// Message 653 to a player: the value of its stat for a tag (+4 the stat, +8 the tag, +12 the answer).
struct playerMsgQueryStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  int32_t tag;
  uint32_t value;
};

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneStreamStack_s;

struct sceneRegion_s;           // a region of the scene (64 bytes in retail)
struct sceneRegionWorkspace_s;  // the scene's regions (+2824 of the scene)
struct sceneSfxUnit_s;
struct sceneSfxWorkspace_s;     // the scene's sound units (+3504 of the scene)
struct sceneStreamWorkspace_s;  // the scene's streams and tunes (+3832 of the scene)

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::stats {

struct statsCommon_s;
struct statsManagerUnit_s;

}  // namespace detip::native::stats


namespace detip::native::ui {

using uiXuiHandle = uint32_t;  // as ui_xui_pending.h
struct uiXuiScene_s;
struct uiXuiScrollyList_s;

struct uiXuiSystem_s;              // the XUI system the ui draws its scenes with
struct uiXuiHandleManager_s;       // its handle manager (+84)
struct uiXuiInstance_s;            // an instance a scene handle gives (XuiSystem_c::GetInstance)
struct uiXuiObject_s;              // an XUI scene object
struct uiXuiButton_s;              // a button of the competition hud
struct uiScrollyList_s;            // a scroll list of the judge selection
struct uiJudgeSelection_s;         // the judge selection scene (101)
struct uiCompetitionBorder_s;      // the competition border scene
struct uiCreditsBorder_s;          // the credits border (CreditsBorder, ui_xui_ingame_creditsborder_types.h)
struct uiCompetitionHud_s;         // the competition hud (CompetitionHud, 106)
struct uiCompetitionLobby_s;       // the competition lobby scene (XuiCompetitionLobby)
struct uiCompetitionLobbySlot_s;   // a slot of the lobby (XuiCompetitionLobbySlot)
struct uiShowJudgeQueue_s;         // the judge queue (ShowJudgeQueue, 99)
struct uiShowJudge_s;              // the judge panel (ShowJudge, 100)
struct uiJudgeTalk_s;              // the scores' judge talk (JudgeTalk, 102)
struct uiGameShopUnlockablesManagerInst_s;  // a player's unlockables

// The callbacks the show hands its scenes.
using uiJudgeEventFunc = void (*)(void* context, uint32_t value, uint32_t event);
using uiJudgeStateFunc = void (*)(void* context, uint32_t judge, uint32_t state);
using uiButtonPromptFunc = void (*)(void* context, uint32_t prompt, uint32_t player);
using uiJudgeSelectionClosedFunc = void (*)(void* context, uiJudgeSelection_s* selection);
using uiResultsBorderFunc = void (*)(void* context);
using uiResultsClosedFunc = void (*)(void* context, uint32_t unused, uint64_t xuid);
using uiCardClosedFunc = void (*)(void* owner);

// The hud's callback block (the show's at +88 of its constructor's frame).
struct uiCompetitionHudCallbacks_s {
  uint32_t unknown_00;
  uint32_t unknown_04;
  uiButtonPromptFunc prompt;
};

// The judge selection's data (scene 101): its close callback, the show twice and the show's comment token.
struct uiJudgeSelectionData_s {
  uiJudgeSelectionClosedFunc closed;
  void* owner;
  void* context;
  uint32_t commentToken;
};

// The results scene's callbacks (scene 105) and its rows (24 bytes: the rank, the lobby slot's value and xuid).
struct uiCompetitionResultsCallbacks_s {
  uiResultsClosedFunc closed;
  uiResultsBorderFunc border;
  void* context;
  uint32_t unknown_0C;
  ds::dsList2_s* rows;
};

// A row of the results (the leaderboard's uiCompetitionLeaderboardEntry_s, which scene 105 reads): the rank, the
// player's name, its xuid and a score the show leaves unset.
struct uiCompetitionResultsRow_s {
  int32_t rank;
  Ptr<const char16_t> name;
  uint64_t xuid;
  float score;
};

// The animal card's data (scene 76): the card's time, the animal, the card's asset, the record's name and text, the
// close callback and its owner.
struct uiAnimalCardData_s {
  float time;
  avatar::avatarInst_s* avatar;
  uint8_t aid[8];
  const char* name;
  const uint8_t* text;
  uiCardClosedFunc closed;
  void* owner;
};

// The messages the credits and the show read: 664 (a line asked after: the line, whether it was had), 135 (a byte), 160
// and 316 (an avatar), 245 (asked to end, answered), 246 (the users asking, answered at +12) and 128 (a lobby slot's
// label: the slot, for a player).
struct uiMsgQueryLine_s {
  obj::objMsg_s header;
  uint32_t line;
  uint32_t had;
};

struct uiMsgByte_s {
  obj::objMsg_s header;
  uint8_t value;
};

struct uiMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

struct uiMsgEndAsked_s {
  obj::objMsg_s header;
  uint32_t asked;
  uint32_t answered;
};

struct uiMsgEndAskedByUser_s {
  obj::objMsg_s header;
  uint32_t users;
  uint32_t unknown_08;
  uint32_t answered;
};

struct uiMsgLobbyLabel_s {
  obj::objMsg_s header;
  uint8_t slot;
  uint8_t forPlayer;
};

// The hud's choice (295): the choice, three words, and the player at +16.
struct uiHudChoice_s {
  uint32_t choice;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t unknown_0C;
};

struct uiMsgHudChoice_s {
  obj::objMsg_s header;
  uiHudChoice_s* choice;
  uint64_t unknown_08;  // as wide as the pointer the receivers have there
  uint32_t unknown_0C;
  uint8_t player;
};

}  // namespace detip::native::ui

namespace detip::native::gl {

struct glModel_s;  // a model instance (stage 1 game/gl/gl_model)

}  // namespace detip::native::gl

namespace detip::native::entity::scenecontrol {

struct competitionShowSound_s;
struct entitySceneControlPinataCompetitionRace2Inst_s;  // the race (entity_scenecontrol_pinata_competitionrace2)

}  // namespace detip::native::entity::scenecontrol

// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::app {

// The scene's sound units (+3504), streams and tunes (+3832) and cutscenes (+3144). Read inline.
scene::sceneSfxWorkspace_s* appSceneGetSfxWorkspace(appScene_s* scene);
scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene);
cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene);

// The scene's region workspace (+2824). (As in actor_pending.h.)
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);

// g_appMainPauseWorkspace +4 (0x83D26F60), which the credits raise by 3 when the happy meter stays frozen and set to 1
// when it already was. Written inline.
uint32_t* appMainPauseGetHappyMeterHold();

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueGetPlayingStatus(cue) (sub_82A49DE8): nonzero while the cue plays.
int32_t audioCueGetPlayingStatus(uint32_t cue);

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name.
uint32_t audioCueIdGetToken(const char* name);

// audioWorkspaceSetDistanceScalar(listener, scalar) (sub_82A49800).
void audioWorkspaceSetDistanceScalar(uint32_t listener, float scalar);

}  // namespace detip::native::audio

namespace detip::native::asset {

// assetIdGetNameCopy(dst, aid) (sub_82241B20): an asset id's name. (As in marker_pending.h.)
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::avatar {

// avatarEmitterReleaseFromRef(avatar, id) (sub_821E1A48), native in avatar_emitter.cpp; avatar.h clashes with the actor's
// pending headers. (As in pinataactor_accessory_pending.h.)
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the second cursor, or null.
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// cursorCameraWatchTargetWithDamping(control, damping) (sub_822C26D0).
void cursorCameraWatchTargetWithDamping(cursorCamera_s* camera);

// cursorInstOpenToolEx(cursor, toolClass, level, a, params, paramsSize) (sub_822C9CE0).
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size);

// meFillTargetInfoStructureEx(target, avatar, a, b, c) (sub_822E60A0).
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force);

// A cursor's fields: whether it forwards to its partner (+1280), what it drives (+216) and that control's actor (its
// +0), its target (+220) and the avatar it targets (+1264), its lock flags (+3728 on, by index) and their count
// (+3832), its position (+3924) and last position (+3936), and the user of its ui (its +212's +8, that object's
// function at +260). Read and written inline.
int32_t cursorInstIsPartnered(const cursorInst_s* cursor);
cursorControl_s* cursorInstGetControl(cursorInst_s* cursor);
avatar::avatarInst_s* cursorControlGetActor(cursorControl_s* control);
cursorTargetInfo_s* cursorInstGetTargetInfo(cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTarget(cursorInst_s* cursor);  // native (cursor_access.h): the cursor's target, its +220
void cursorInstSetTarget(cursorInst_s* cursor, avatar::avatarInst_s* avatar);
uint32_t* cursorInstGetLock(cursorInst_s* cursor, uint32_t index);
uint32_t* cursorInstGetLockCount(cursorInst_s* cursor);
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);
ml::mlVec* cursorInstGetLastPos(cursorInst_s* cursor);
uint32_t cursorInstGetUiUser(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::cutscene {

// cutsceneInstCreate(ws, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988), cutsceneInstTick(cutscene,
// camera, step) (sub_821F7130) and cutsceneInstFree(cutInst, ws) (sub_821F6CC8).
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws);

// A cutscene's time (+48), its length (+56) and the avatar of an object (+72, 120 bytes each). Read inline. (Native in
// cutscene_access.cpp.)
float cutsceneInstGetTime(const cutsceneStackNode_s* cutInst);
float cutsceneInstGetLength(const cutsceneStackNode_s* cutInst);
avatar::avatarInst_s* cutsceneInstGetActor(const cutsceneStackNode_s* cutInst, int32_t index);

}  // namespace detip::native::cutscene

namespace detip::native::entity {

// The animal strategy's calls (native in entity_strategy, declared here word for word while that module is converted):
// entityStrategyPinataAnimalInterruptHandleMask (sub_824A7720), entityStrategyPinataAnimalControllerSet
// (sub_82436E60), entityStrategyPinataAnimalMoveTickX (sub_824ABFC8), entityStrategyPinataAnimalMoveMeanderToDestinationEx
// (sub_824AB8F0), entityStrategyPinataAnimalGardenGetPosInPerimeter (sub_8243B7D0) and entityStrategyPinataAnimalIdParamsGet
// (sub_82473850).
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out);
uint32_t entityStrategyPinataAnimalMoveMeanderToDestinationEx(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* dest, float speed, float deviation, float finalStep, uint32_t unused, uint32_t moveMask, uint32_t walkFlag);
uint32_t entityStrategyPinataAnimalGardenGetPosInPerimeter(avatar::avatarInst_s* actor, const ml::mlVec* pos, ml::mlVec* out, uint32_t narrowOnly);
const entityStrategyPinataAnimalIdParams_s* entityStrategyPinataAnimalIdParamsGet(entityStrategyPinataAnimalInst_s* strategy, uint32_t id);

// meMoveToPosition(context, pos) (sub_824AD620): the animal moved by the context to the position. (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);

// entityMindPinataAnimal_meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior)
// (sub_823966A0): the animal's A* surface costs. (Native in entity_mind_pinata_animal_inst.h.)
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// _entityBodyPincamPostAnimBuild(body) (sub_8238D7A8) and entityBodyPincamInstUpdateCamPosRot(body) (sub_8238E2E0).
void _entityBodyPincamPostAnimBuild(actor::actorBodyInst_s* body);
void entityBodyPincamInstUpdateCamPosRot(entityBodyPincamInst_s* body);

// The competitor avatar's calls: entityAvatarPinataCompetitor_meCheer (sub_82327258), _meDisappoint (sub_823272D8),
// _mePlayRandomCheer (sub_823270D8), _mePlayRandomDisappointment (sub_82327198) and _meKillEffect (sub_82326C60).
void entityAvatarPinataCompetitor_meCheer(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meDisappoint(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_mePlayRandomCheer(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meKillEffect(avatar::avatarInst_s* inst, uint32_t slot);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// meSetRaceMode(race, mode) (sub_823B4A60), and the race's looping sounds (+6632, three), its hud (+6444), its results
// scene (+6440) and its scene. Read inline. (Native in entity_scenecontrol_pinata_competitionrace2.cpp.)
void meSetRaceMode(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t mode);
competitionShowSound_s* entitySceneControlPinataCompetitionRace2GetSounds(entitySceneControlPinataCompetitionRace2Inst_s* race);
ui::uiCompetitionHud_s* entitySceneControlPinataCompetitionRace2GetHud(entitySceneControlPinataCompetitionRace2Inst_s* race);
ui::uiXuiObject_s* entitySceneControlPinataCompetitionRace2GetResults(entitySceneControlPinataCompetitionRace2Inst_s* race);
app::appScene_s* entitySceneControlPinataCompetitionRace2GetScene(entitySceneControlPinataCompetitionRace2Inst_s* race);

// The show's scene pass at +0xB4 of its class table (sub_823B8698) is
// entitySceneControlPinataCompetitionShow_meInstPreTilingDraw, native in entity_scenecontrol_pinata_competitionshow_lighting.cpp.

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// The callback a pip line calls when it closes.
using gameEventPipCallback = void (*)(void* user, uint32_t result, uint32_t value);

// gameEventSendCharacterFromTablePipCallback(character, line, a, data, b, callback, user, c) (sub_824CB4A0): a
// character's line shown as a pip, the callback called with the user, the pip's result and its value when it closes;
// returns the pip's handle (as game_event_send.h).
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, uint32_t a, void* data, uint32_t b, gameEventPipCallback callback, void* user, uint32_t c);

// g_gameProfileWorkspace's first word (0x83A5A820): nonzero while the game profile runs. Read inline.
int32_t gameProfileIsActive();

// meGameProfileSetMode(mode) (sub_824DA050).
void meGameProfileSetMode(uint32_t mode);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's scene (+0). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270). (As in generator2_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionClipOffset(garden, kind, pos, inset) (sub_824E7DF8) and gardenRegionContainsPositionMutuallyExclusive(garden,
// region, pos) (sub_824E7EF0).
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);

// The garden's camera points: their count (+196) and the point of an index (the table at +200, 32 bytes an entry, its
// first word the record). Read inline.
int32_t gardenMainGetCameraPointCount(const gardenMain_s* garden);
const gardenCameraPoint_s* gardenMainGetCameraPoint(const gardenMain_s* garden, int32_t index);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in asset_pending.h and
// scene_sfx_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// The model's scenegraph instance at +324. Read inline. (As in scene_sfx_pending.h.)
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

// glStringUnicodePrintf(dst, size, format, ...) (sub_82226F90).
int32_t glStringUnicodePrintf(char16_t* dst, uint32_t size, const char16_t* format, ...);

}  // namespace detip::native::gl

namespace detip::native::live {

// The users and sessions: a player's user (+80 of its 72 byte group) and its xuid (+16), the running session
// (g_liveSessions +24), its type (+0), state (+12), local user key (+508), its members (+176, 68 bytes each, a member's
// connection at +4 connected when its +12 has bit 0), their count (+460) and their order (a byte each from +468). Read
// inline.
liveUser_s* liveUserGroupGetUser(uint32_t player);
uint64_t liveUserGetXuid(const liveUser_s* user);
liveSession_s* liveSessionsGetShow();
int32_t liveSessionGetType(const liveSession_s* session);
int32_t liveSessionGetState(const liveSession_s* session);
uint32_t liveSessionGetLocalUserKey(const liveSession_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionGetMembers(liveSession_s* session);
int32_t liveSessionGetMemberCount(const liveSession_s* session);
uint8_t liveSessionGetMemberSlot(const liveSession_s* session, uint32_t index);
int32_t liveSessionGroupIsConnected(const liveSessionGroup_s* group, int32_t member);

// liveSessionGroupGetAddress(members, member) (sub_82235540). (As in avatar_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// liveMsgsOutboxSendEx(storagePtr, from, channel, msgId, properties, data, extra, extraBits, address, a, lock, terminate,
// d) (sub_82230E28) and liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId, properties, data, extra,
// extraBits) (sub_822340F8). Native in game/live, as live.h declares them.
uint32_t liveMsgsOutboxSendEx(Ptr<liveMsgsStorage_s>* storagePtr, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveNetworkAddress_s* address, uint32_t a, int32_t lock, int32_t terminate, uint32_t d);
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits);

// liveSessionGroupUserIsSet(session, key) (sub_8223A208) and liveSessionGroupUserGetId(session, key) (sub_8223A2D8): the
// user's xuid.
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
uint64_t liveSessionGroupUserGetId(uint32_t session, uint32_t key);

// liveMsgsInboxRegisterHandler(handler, min, max, iAmWhiteNoise, context) (sub_8222EF98), its handle back, and
// liveMsgsInboxUnregisterHandler(handle) (sub_8222F038). Native in game/live, as live.h declares them.
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context);
void liveMsgsInboxUnregisterHandler(uint32_t id);

// g_liveMsgsInstNetpack (0x83D3C9B8), netPackInstCompressFrom(pack, buffer, data, index, extraOffset) (sub_8224EAE0) and
// liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra, extraBitsPtr, bitOffset) (sub_822308F0, native in
// game/live).
netPackInst_s* liveMsgsGetNetPack();
void netPackInstCompressFrom(netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// The XAM thunk (sub_82AFC888) the credits call with (user, 51, 0, 0) when no animal is left: XUserAwardGamerPicture
// (live_online_pending.h) with no async, the gamer picture for finishing.
uint32_t ShowAchievementUi(uint32_t user, uint32_t id, uint32_t a, uint32_t b);

}  // namespace detip::native::platform::online

namespace detip::native::player {

// playerInstReset_82593398() (sub_82593398), playerTickPresenceOfActivePlayer() (sub_82533178) and
// playerInstSendMessage(player, msg) (sub_8252C6B8). (The last as in pinataactor_body_pending.h.)
void playerInstReset_82593398();
void playerTickPresenceOfActivePlayer();
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// The player's unlockables manager (its +7792's +724). Read inline.
ui::uiGameShopUnlockablesManagerInst_s* playerInstGetUnlockables(playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::post {

// postSetDarknessTint(r, g, b, desaturation, gain, instant) (sub_822065B0). (As in scene_sfx_pending.h.)
void postSetDarknessTint(float r, float g, float b, float desaturation, float gain, uint32_t instant);

}  // namespace detip::native::post

namespace detip::native::scene {

// scene_sfx.cpp (native; scene_sfx.h clashes with the avatar types): sceneSfxUnitRequestHash (sub_8226CFB8),
// sceneSfxUnitRelease (sub_8226D228) and sceneSfxOneShotHash (sub_8226CA28).
void sceneSfxUnitRequestHash(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit, uint32_t listId, avatar::avatarInst_s* avatar, const uint32_t* token, uint32_t channel, const ml::mlVec* pos, uint32_t unused, float volume);
void sceneSfxUnitRelease(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

// The tunes of the scene's streams (native in scene_sfx.cpp): sceneStreamStackPushTune (sub_8226E530) and
// mePopRefAtHeadOfStack (sub_8226E958); the tune stack's count (+644 of the streams, +4476 of the scene) and the stack
// (+612), read inline (native in scene_stream.cpp).
int32_t sceneStreamStackPushTune(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteAmbient);
int32_t mePopRefAtHeadOfStack(sceneStreamWorkspace_s* streams, sceneStreamStack_s* stack);
uint32_t sceneStreamGetTuneCount(const sceneStreamWorkspace_s* streams);
sceneStreamStack_s* sceneStreamGetTuneStack(sceneStreamWorkspace_s* streams);

// sceneMainPinataStallUntilGraphicsThreadIdle(scene) (sub_8253B5E8), native in scene_main_pinata.cpp.
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene);

// scene_pinata_access.cpp (native): a cursor of the ui game block (+0x8E8): slot 0 the one at its +20, slot 1 the one
// at its +24.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// sceneRegionGetRandomPosInRegion(regions, region, excludeRegion, out) (sub_8226A1F0), native in scene_region.cpp; and
// the workspace's regions (its regionList of 64 byte blocks) and a region's id, read inline.
int32_t sceneRegionGetRandomPosInRegion(sceneRegionWorkspace_s* regions, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out);
uint32_t sceneRegionWorkspaceGetCount(const sceneRegionWorkspace_s* regions);
sceneRegion_s* sceneRegionWorkspaceGetRegion(sceneRegionWorkspace_s* regions, uint32_t index);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);  // scene_access.h

// scene_pinata_search.cpp (native): meMatchPinataClass (sub_825472B8), meFindClose (sub_82547110) and
// scenePinataSearchGroupFindAnimalsInRange (sub_82546318), as scene_pinata_foodsource.h has them.
int32_t meMatchPinataClass(const void* context, int32_t candidateTag);
avatar::avatarInst_s* meFindClose(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t typeOne, scenePinataSearchMatchFunc match, const void* matchValue, const scenePinataSearchFlags_s* flags, uint32_t unused, float radius, float* distance, uint32_t closest, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list);
int32_t scenePinataSearchGroupFindAnimalsInRange(app::appScene_s* scene, uint32_t unused1, uint32_t unused2, uint32_t unused3, uint32_t unused4, uint32_t unused5, ds::dsList2_s* list);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataCompetitionFillParams(index, params) (sub_82573EF8) and supportPinataCompetitionGetRandomNumberSeeds(a, b)
// (sub_825744F8).
void supportPinataCompetitionFillParams(uint32_t slot, obj::objParams_s* params);
void supportPinataCompetitionGetRandomNumberSeeds(uint32_t member, uint32_t* seeds);

// g_happy_meter_events_frozen_flag (0x83DC25EC) and the count after it: which 0 or 1. Written inline.
uint32_t* supportPinataHappyMeterGetFrozenCount(uint32_t which);

// supportPinataCreateSpecificPinata(scene, tag, a, b, c, d, e) (sub_82575DB8). (As in requirements_pending.h.)
avatar::avatarInst_s* supportPinataCreateSpecificPinata(app::appScene_s* scene, int32_t tag, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e);

// supportPinataAStarIsWpSafeForActorX(actor, pos, a) (sub_8255FC70).
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* pos, uint32_t a);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, minRadius, maxRadius, a .. f) (sub_82556550)
// with every argument the credits pass: r6 to r10 and a stack word (stage 1 leaves r7 as it was; natively 0).
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// The actor calls: supportPinataActorExplodeBegin(actor, params, a) (sub_8254E6E0), supportPinataActorExplodeReformWaitForEnd
// (sub_8254E790), supportPinataActorMindGoalAdd_ReformAtPositionX (sub_825501B8) and supportPinataActorPosWarp
// (sub_82558B28).
void supportPinataActorExplodeBegin(avatar::avatarInst_s* actor, const char* sfx, uint32_t pause);
void supportPinataActorExplodeReformWaitForEnd(avatar::avatarInst_s* actor);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_ReformAtPositionX(actor::actorMindInst_s* mind, const ml::mlVec* pos);
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);

// supportFxNextGenQuickPos(scene, aid, pos) (sub_8228C2D8) and supportFxNextGenQuickPosRotScale(scene, aid, pos, rot,
// scale) (sub_8228C390).
void supportFxNextGenQuickPos(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos);
int32_t supportFxNextGenQuickPosRotScale(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale);

// supportPinataSaveGameAutoSaveToDefaultSpot(a, b, c, d) (sub_825914D0).
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t a, uint32_t b, uint32_t c, uint32_t d);

}  // namespace detip::native::support

namespace detip::native::ui {

// The ui system instance (MeUiSystemInst, 0x83DBD4C0): its XUI system (+40) and signed in user (+44) (as in
// scene_pinata_pending.h), how the credits ended (+20772) and the counter it took at boot (-2112, the low word of the
// QueryPerformanceCounter it seeds from). Read and written inline.
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();
void uiSystemInstSetCreditsExit(uint32_t how);

// uiSystemGetDefaultUserSessionKey(a) (sub_8228E318).
uint32_t uiSystemGetDefaultUserSessionKey(uint32_t a);

// The XUI system's active scene (+96, -1 for none). Read inline.
int32_t uiXuiSystemGetActiveScene(const uiXuiSystem_s* system);

// The XUI system's handle manager (+84) and root (+8); XuiSystem_c::OpenScene (sub_82299FF8, as in
// scene_pinata_pending.h), XuiSystem_c::CreateScene (sub_82299D58), XuiSystem_c::GetInstance (sub_82297D28),
// XuiSystem_c::meGetSceneWorkspace (sub_8229A530) and XuiSceneNavigateFirst (sub_826B35A8); the object of a handle (the
// handle manager's lookup through meGetNode, sub_82297810, which the original inlines; 0 for none).
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(uiXuiSystem_s* system);
uint32_t uiXuiSystemGetRoot(uiXuiSystem_s* system);
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const void* init, uint32_t a, uint32_t b);
uiXuiInstance_s* uiXuiSystemGetXuiInstance(uiXuiHandleManager_s* manager, uint32_t handle);
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);
void uiXuiSceneNavigateFirst(uint32_t root, uint32_t scene, uint32_t user);
uint32_t uiXuiSystemHandleToObject(uiXuiSystem_s* system, uint32_t handle);

// The handle manager's lists of scene ids the borders are found in (+432 the competition border's, +568 the credits
// border's; its +8 list's first id, -1 for none) and XuiHandleManager_c_GetObj(manager, id) (sub_82297CC8).
uint32_t uiXuiHandleManagerGetCompetitionBorderId(uiXuiHandleManager_s* manager);
int32_t uiXuiHandleManagerHasCreditsBorderList(const uiXuiHandleManager_s* manager);
uint32_t uiXuiHandleManagerGetCreditsBorderId(uiXuiHandleManager_s* manager);
uint32_t uiXuiHandleManagerGetObject(uiXuiHandleManager_s* manager, uint32_t id);

// An XUI object of a class: the class and its base looked up by name on the first call (XuiFindClass, sub_826A7A08),
// then the object of the handle (XuiObjectFromHandle, sub_826A9758). Null when the handle is not one. Defined in
// ui/ui_objects.cpp and declared in ui_xui_pending.h as well; repeated here because that header clashes with
// other pending declarations this module includes.
uiXuiObject_s* uiXuiObjectFromHandleOfClass(uint32_t handle, const char16_t* className, const char16_t* baseClassName);

// A message sent to an XUI object through its own handler (its table's +104), a scene closed through its table's +136,
// XuiClass_Scene___MeCloseFromHandle (sub_822933B8), the scene's own object (XuiHandleManager_c_GetObj of its system's
// handle manager and its handle +376), XuiSceneInterruptTransitions (sub_826B36E0) and XuiDestroyObject (sub_826A9990).
void uiXuiObjectSendMessage(uiXuiObject_s* object, obj::objMsg_s* msg);
void uiXuiSceneClose(uiXuiObject_s* scene, uint32_t a);
void XuiClass_Scene___MeCloseFromHandle(uiXuiScene_s* self);
uint32_t uiXuiObjectGetSceneObject(uiXuiObject_s* scene);
void uiXuiSceneInterruptTransitions(uint32_t object);
void uiXuiDestroyObject(uint32_t object);

// The button menu's home (+604) and its SetPosition (its table's +156), native in ui_xui_ingame_buttonmenu.cpp; an
// instance's element (+4); XuiElementSetPosition (sub_826B42E8), XuiControlSetEnable (sub_82368730),
// XuiElementSetShow::SetShow (sub_825C4018), uiSetText (sub_82294B28, as in scene_pinata_pending.h),
// XuiControlPlayVisualRangeEx (sub_826B3030) and XuiImageElementSetImagePath (sub_826B5A18).
struct uiButtonMenu_s;
ml::mlVec* ButtonMenuGetHome(uiButtonMenu_s* self);
int32_t ButtonMenu__SetPosition(uiButtonMenu_s* self, const ml::mlVec* position);
uint32_t uiXuiInstanceGetElement(const uiXuiInstance_s* instance);
void uiXuiElementSetPosition(uint32_t element, const ml::mlVec* pos);
void uiXuiControlSetEnable(uint32_t handle, uint32_t enable);
void uiXuiElementSetShow(uint32_t handle, uint32_t show);
int32_t uiSetText(uiXuiHandle object, const char16_t* text);
int32_t uiXuiControlPlayVisualRangeEx(uiXuiHandle control, const char16_t* start, const char16_t* initial, const char16_t* end, uint32_t recurse);
void uiXuiImageElementSetImagePath(uint32_t handle, const char16_t* path);

// A texture's "dbtexture://<address>#" url (ui_xui.h), the whole address on 64 bit where the original printed %X.
void uiXuiTextureUrlWrite(char16_t* dst, uint32_t size, const void* texture);

// The competition border: its sub state (+572) and CompetitionBorder::_MeSetSubState (sub_825E8F08). (Native in
// ui_xui_ingame_competition_border.cpp.)
int32_t CompetitionBorderGetSubState(const uiCompetitionBorder_s* self);
void CompetitionBorder___MeSetSubState(uiCompetitionBorder_s* self, uint32_t state);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8): the current player (+496) and its two counts (+76 and +244
// of its 248 bytes). Read and written inline.
uint32_t uiGameCanDoSetsGetPlayer();
int32_t* uiGameCanDoSetsGetCount(uint32_t player, uint32_t which);

// The competition lobby (its data, +1040, is ui_xui_ingame_competition_lobby_data.h's): CompetitionLobby_meSlotLabelTexture
// (sub_825FB6E8) and CompetitionLobby___MeIsCharacterUnavailable (sub_825FB990); its slots (+508) and a slot's player key
// (+160, -1 for none), user (+161), pinata (+164), record (the words from +268), player name (its name html text's
// source), xuid (+152) (native in ui_xui_ingame_competition_lobby_slot.cpp) and XuiCompetitionLobbySlot__ApplyAvatarData
// (sub_825EE340).
const void* CompetitionLobby_meSlotLabelTexture(uiCompetitionLobby_s* self, int32_t slot);
int32_t CompetitionLobby___MeIsCharacterUnavailable(uiCompetitionLobby_s* lobby, uint32_t character);
uiCompetitionLobbySlot_s* CompetitionLobbyGetSlot(uiCompetitionLobby_s* lobby, uint32_t index);
int8_t CompetitionLobbySlotGetPlayer(const uiCompetitionLobbySlot_s* slot);
uint8_t CompetitionLobbySlotGetUser(const uiCompetitionLobbySlot_s* slot);
avatar::avatarInst_s* CompetitionLobbySlotGetAvatar(const uiCompetitionLobbySlot_s* slot);
const uint32_t* CompetitionLobbySlotGetRecord(const uiCompetitionLobbySlot_s* slot);
const char16_t* CompetitionLobbySlotGetPlayerName(const uiCompetitionLobbySlot_s* slot);
uint64_t CompetitionLobbySlotGetXuid(const uiCompetitionLobbySlot_s* slot);
void XuiCompetitionLobbySlot__ApplyAvatarData(uiCompetitionLobbySlot_s* slot, avatar::avatarInst_s* avatar);

// The competition hud (native in ui_xui_ingame_competition_hud.cpp): a slot's A prompt button (+580), its visual (+596)
// and its meter (+676); CompetitionHud_SetSlotPrompts (sub_825EA450), CompetitionHud__SetButtonPrompt (sub_825EA318),
// CompetitionHud__ResetButtonPrompts (sub_825EA530), CompetitionHud___MeSetVisual (sub_825EA298),
// CompetitionHud__SetStartMessage (sub_825EA178) and CXuiSlider__SetValue (sub_825E0BC8); a slider's value (its object
// through XuiDynamicCast, sub_826AA200, and XuiObjectFromHandle, its +24; -1 when it has none).
uiXuiButton_s* CompetitionHudSlotButton(uiCompetitionHud_s* hud, uint32_t slot);
uint32_t* CompetitionHudSlotVisual(uiCompetitionHud_s* hud, uint32_t slot);
uint32_t* CompetitionHudSlotMeter(uiCompetitionHud_s* hud, uint32_t slot);
void CompetitionHud_SetSlotPrompts(uiCompetitionHud_s* self, uint32_t slot, uint32_t key, uint32_t showSecond, uint32_t showReview, uint32_t label);
void CompetitionHud__SetButtonPrompt(uiCompetitionHud_s* self, uiXuiButton_s* button, uint32_t* element, uint32_t show, uint32_t key, uint32_t label);
void CompetitionHud__ResetButtonPrompts(uiCompetitionHud_s* hud);
void CompetitionHud___MeSetVisual(uiCompetitionHud_s* self, uiXuiHandle* element, const char16_t* visual);
void CompetitionHud__SetStartMessage(uiCompetitionHud_s* hud, uint32_t message, char16_t* buffer, uint32_t size);
int32_t CXuiSlider__SetValue(const uiXuiHandle* slider, int32_t value);
uint32_t uiXuiSliderValueOf(uint32_t handle);

// A hud button: its press key (+520), its player's button (+600) and its handle (+4); XuiClass_Button_c__SetPressKey
// (sub_8228EF90).
uint32_t uiXuiButtonGetPressKey(const uiXuiButton_s* button);
uint32_t uiXuiButtonGetPlayerButton(const uiXuiButton_s* button);
uint32_t uiXuiButtonGetHandle(const uiXuiButton_s* button);
void XuiClass_Button_c__SetPressKey(uiXuiButton_s* button, uint32_t key);

// The judge queue: its state (+480), its judge (+548, -1 for none), its control (+4), its panel (+476), its five
// characters (+524), portraits (+504) and images (+484), its event callback (+556) and ShowJudgeQueue::MeNextJudge
// (sub_825FDAE0). (As in ui_xui_ingame_cookiecutter.h, which defines the accessors.)
int32_t uiShowJudgeQueueGetState(const uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetState(uiShowJudgeQueue_s* queue, int32_t state);
int32_t uiShowJudgeQueueGetJudge(const uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetJudge(uiShowJudgeQueue_s* queue, int32_t judge);
uint32_t uiShowJudgeQueueGetControl(const uiShowJudgeQueue_s* queue);
uiShowJudge_s* uiShowJudgeQueueGetPanel(uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetPanel(uiShowJudgeQueue_s* queue, uiShowJudge_s* panel);
uint32_t* uiShowJudgeQueueGetCharacters(uiShowJudgeQueue_s* queue);
Ptr<void>* uiShowJudgeQueueGetPortraits(uiShowJudgeQueue_s* queue);
uint32_t* uiShowJudgeQueueGetImages(uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetEventCallback(uiShowJudgeQueue_s* queue, uiJudgeEventFunc callback);
void ShowJudgeQueue__MeNextJudge(uiShowJudgeQueue_s* self);

// The judge panel: its queue (+476), its state (+480), its event (+528) and state (+524) callbacks;
// ShowJudge::SetJudge (sub_825FE610), ShowJudge::MeIsStateEven (sub_825FE7F0) and ShowJudge::SetState (sub_825FE850).
void uiShowJudgeSetQueue(uiShowJudge_s* panel, uiShowJudgeQueue_s* queue);
int32_t uiShowJudgeGetState(const uiShowJudge_s* panel);
void uiShowJudgeSetEventCallback(uiShowJudge_s* panel, uiJudgeEventFunc callback);
void uiShowJudgeSetStateCallback(uiShowJudge_s* panel, uiJudgeStateFunc callback);
void ShowJudge__SetJudge(uiShowJudge_s* self, uint32_t judge);
uint32_t ShowJudge__MeIsStateEven(const uiShowJudge_s* self);
void ShowJudge__SetState(uiShowJudge_s* self, uint32_t state);

// JudgeTalk::SetText (sub_825ECEA8). (As in ui_xui_ingame_competition.h.)
void JudgeTalk__SetText(uiJudgeTalk_s* self, uint32_t tag, uint32_t kind);

// The judge selection: a player's final judge (+508, 64 bytes a player, -1 for none) and its judge list (+476), native
// in ui_xui_ingame_competition_judgeselection.cpp; XuiClassPinataScrollyList__SelectPressed (sub_825C27B0).
int32_t JudgeSelectionGetFinalJudge(const uiJudgeSelection_s* self, uint32_t player);
uiXuiScrollyList_s* JudgeSelectionGetList(uiJudgeSelection_s* self, uint32_t player);
uint32_t XuiClassPinataScrollyList__SelectPressed(uiXuiScrollyList_s* self);

// XuiClass_Scene_Pinata__GetCurrentPlayer() (sub_825C59E0) and uiGameShopUnlockablesManagerInstUnlockSpecies(manager,
// line) (sub_825B2590).
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer();
void uiGameShopUnlockablesManagerInstUnlockSpecies(uiGameShopUnlockablesManagerInst_s* manager, uint32_t line);

// The credits' gamer picture award (the XAM thunk, platform::online::ShowAchievementUi).
inline uint32_t uiAchievementShow(uint32_t user, uint32_t id, uint32_t a, uint32_t b) {
  return platform::online::ShowAchievementUi(user, id, a, b);
}

}  // namespace detip::native::ui

namespace detip::native::weather {


}  // namespace detip::native::weather

namespace detip::native::game {

// The session properties' mode (the word at 0x83A59068, 0 while no session properties run), which the show's cutscenes
// wait on. (Native in game_live_workspace.cpp.)
int32_t* gameLiveSessionPropertiesMode();

}  // namespace detip::native::game
