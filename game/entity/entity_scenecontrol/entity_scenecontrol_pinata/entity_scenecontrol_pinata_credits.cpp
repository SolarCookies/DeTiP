// entity_scenecontrol_pinata_credits, native: the pinata credits scene controller (the garden's credits: the camera,
// the music, the credits animals and their cards and the end of the credits), and the helpers of the competition show
// the original keeps in the same file (its results prompt, its textures, its lobby values and the border's state).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_show_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_show_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_competition.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_creditsborder_types.h"
#include "math/math_euler.h"
#include "ml/ml_rnd.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_log.h"

namespace detip::native::entity::scenecontrol {

namespace fpu = ml::fpu;

namespace {

using Credits = entitySceneControlPinataCreditsInst_s;
using Animal = entitySceneControlPinataCreditsAnimal_s;
using Show = entitySceneControlPinataCompetitionShowInst_s;

constexpr uint32_t kStrategyCredits = 1141;
constexpr uint32_t kMsgQueryLine = 664;

// The ways of a credits animal, as creditsAnimalSetWay starts them.
constexpr int32_t kWayFirst = 1;
constexpr int32_t kWayWatched = 2;
constexpr int32_t kWayReturn = 3;
constexpr int32_t kWayReact = 4;
constexpr int32_t kWayWander = 5;
constexpr int32_t kWayExplode = 6;
constexpr int32_t kWayReform = 7;
constexpr int32_t kWayReformed = 8;
constexpr int32_t kWayLeave = 9;
constexpr int32_t kWayStartCredits = 10;
constexpr int32_t kWayFlee = 11;

// The cursor locks the credits hold (by their order from +0xE90 of the cursor).
constexpr uint32_t kLockCursor = 0;     // +0xE90
constexpr uint32_t kLockWatching = 1;   // +0xE94
constexpr uint32_t kLockCamera = 2;     // +0xE98
constexpr uint32_t kLockMenu = 3;       // +0xE9C
constexpr uint32_t kLockReform = 4;     // +0xEA0
constexpr uint32_t kLockEnd = 5;        // +0xEA4

// The goals the credits give an animal.
constexpr uint32_t kGoalMove = actor::actorMindGoalId_GetStanding;                // 35, as the move goal
constexpr uint32_t kGoalTransition = actor::actorMindGoalId_GoToStateUsingButtons;  // 38
constexpr uint32_t kGoalWalkTo = actor::actorMindGoalId_TurnToFacePoint;            // 83
constexpr uint32_t kGoalWait = actor::actorMindGoalId_Wait;                        // 85
constexpr uint32_t kGoalFlag = actor::actorMindGoalId_WaitForFlag;                 // 86

// The state transitions and the body flag the goals name (0x820D6048 + 128 a row, g_actorBodyFlagIdNames[50]).
constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";
constexpr const char* kTransitionScared = "supportPinataActorStateTransition_Scared";
constexpr const char* kFlagIsStanding = "actorBodyFlagId_IsStanding";

// The reactions creditsAnimalReact picks from (0x820E726C, the transitions 5, 22, 31, 106 and 86).
constexpr const char* kReactions[5] = {"supportPinataActorStateTransition_Cheer", "supportPinataActorStateTransition_Disappoint", "supportPinataActorStateTransition_Flirt", "supportPinataActorStateTransition_Taunt", kTransitionScared};

// The bubble line's kind and style.
constexpr const char* kNamePip = "pip";
constexpr const char* kNameSummary = "summary";
constexpr const char* kNameSceneController = "scenecontroller";

void SetCreditsMode(Credits* inst, uint32_t mode) {
  meSetCreditsMode(inst, mode);
}

// The garden of a scene.
garden::gardenMain_s* GardenOf(const app::appScene_s* scene) {
  return SceneGarden(scene);
}

// The scene's regions of a garden (the garden's scene, its region workspace at +2824).
scene::sceneRegionWorkspace_s* GardenRegions(garden::gardenMain_s* garden) {
  return app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
}

// The first region of the workspace whose id is `kind` (64 byte blocks walked from the first), null without one.
scene::sceneRegion_s* FindRegion(scene::sceneRegionWorkspace_s* regions, uint32_t kind) {
  const uint32_t count = scene::sceneRegionWorkspaceGetCount(regions);
  for (uint32_t i = 0; i < count; ++i) {
    scene::sceneRegion_s* const region = scene::sceneRegionWorkspaceGetRegion(regions, i);
    if (static_cast<int32_t>(scene::sceneRegionGetRegionId(region)) == static_cast<int32_t>(kind)) {
      return region;
    }
  }
  return nullptr;
}

// A cursor's lock set (or cleared) when it is not yet, its count of set locks kept.
void SetCursorLock(cursor::cursorInst_s* cursor, uint32_t lock) {
  uint32_t* const flag = cursor::cursorInstGetLock(cursor, lock);
  if (*flag == 0) {
    uint32_t* const count = cursor::cursorInstGetLockCount(cursor);
    const uint32_t counted = *count;
    *flag = 1;
    *count = counted + 1;
  }
}

void ClearCursorLock(cursor::cursorInst_s* cursor, uint32_t lock) {
  uint32_t* const flag = cursor::cursorInstGetLock(cursor, lock);
  if (*flag != 0) {
    uint32_t* const count = cursor::cursorInstGetLockCount(cursor);
    const uint32_t counted = *count;
    *flag = 0;
    *count = counted - 1;
  }
}

// The garden's second cursor (the ui game block's second), null for none.
cursor::cursorInst_s* SecondCursor(Credits* inst) {
  app::appScene_s* const scene = inst->base.scene;
  if (scene == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 1);
}

// The cursor the credits drive: the garden cursor, or its partner when it forwards (+1280).
cursor::cursorInst_s* DrivingCursor(Credits* inst) {
  cursor::cursorInst_s* const cursor = inst->cursor;
  return cursor::cursorInstIsPartnered(cursor) != 0 ? cursor::cursorInstGetPartnerCursor(cursor) : cursor;
}

// The pincam body of a cursor's actor (its control's actor, its body).
entity::entityBodyPincamInst_s* CursorPincamBody(cursor::cursorInst_s* cursor) {
  avatar::avatarInst_s* const actor = cursor::cursorControlGetActor(cursor::cursorInstGetControl(cursor));
  return reinterpret_cast<entity::entityBodyPincamInst_s*>(actor::ActorOf(actor)->body.get());
}

// Whether a credits animal's mind is free for its next step (it has one and no goal in its list).
bool AnimalMindIdle(avatar::avatarInst_s* avatar) {
  actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
  return mind != nullptr && mind->_goal.sentinel.nextPtr == nullptr;
}

// The strategy of an animal as the entity animal strategy it is.
entity::entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

// The animal's strategy set to the credits' (directly when its actor is in no scene to change from).
void SetCreditsStrategy(avatar::avatarInst_s* avatar) {
  actor::actorStrategyInst_s* const strategy = actor::ActorOf(avatar)->strategy;
  if (strategy->actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, kStrategyCredits);
  } else {
    strategy->initialStrategyId = kStrategyCredits;
  }
}

// The record of a tag among the streamed unit's animal records, null when there is none (or no unit).
entitySceneControlPinataCreditsAnimalRecord_s* FindAnimalRecord(entitySceneControlPinataCreditsAnimals_s* animals, int32_t tag) {
  if (animals == nullptr) {
    return nullptr;
  }
  for (entitySceneControlPinataCreditsAnimalRecord_s& record : animals->records) {
    if (record.tag == tag) {
      return &record;
    }
  }
  return nullptr;
}

// The ui game's can do sets of the current player (0 or 1): its two counts up, or down while above 0.
void CanDoSetsHold() {
  const uint32_t player = ui::uiGameCanDoSetsGetPlayer();
  if (player != 0 && player != 1) {
    return;
  }
  int32_t* const first = ui::uiGameCanDoSetsGetCount(player, 0);
  ++*first;
  int32_t* const second = ui::uiGameCanDoSetsGetCount(player, 1);
  ++*second;
}

void CanDoSetsRelease() {
  const uint32_t player = ui::uiGameCanDoSetsGetPlayer();
  if (player != 0 && player != 1) {
    return;
  }
  int32_t* const first = ui::uiGameCanDoSetsGetCount(player, 0);
  if (*first > 0) {
    --*first;
  }
  int32_t* const second = ui::uiGameCanDoSetsGetCount(player, 1);
  if (*second > 0) {
    --*second;
  }
}

// A goal's transition or flag name copied in as strncpy_s does (at most size less one characters).
template <std::size_t N>
void CopyGoalName(char (&dst)[N], const char* src) {
  CopyName(dst, src);
}

// The happy meter's freeze counts (g_happy_meter_events_frozen_flag and the word after it) and the pause workspace's
// +4 (g_appMainPauseWorkspace).
uint32_t* HappyMeterFrozen(uint32_t which) {
  return support::supportPinataHappyMeterGetFrozenCount(which);
}

}  // namespace

// creditsCompareWords(a, b): -1, 0 or 1 as the word at a is below, equal to or above the one at b (unsigned).
int32_t creditsCompareWords(const void* a, const void* b) {
  const uint32_t first = *static_cast<const uint32_t*>(a);
  const uint32_t second = *static_cast<const uint32_t*>(b);
  if (first < second) {
    return -1;
  }
  return first > second ? 1 : 0;
}
DETIP_NATIVE(sub_823BBB08, creditsCompareWords);

// creditsBorderSetSubState6(): the border scene (the first id of the handle manager's competition border list, -1
// without one) put in sub state 6 unless it already is.
void creditsBorderSetSubState6() {
  ui::uiXuiHandleManager_s* const manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
  const uint32_t id = ui::uiXuiHandleManagerGetCompetitionBorderId(manager);
  ui::uiCompetitionBorder_s* const border = reinterpret_cast<ui::uiCompetitionBorder_s*>(ui::uiXuiSystemGetXuiInstance(manager, id));
  if (ui::CompetitionBorderGetSubState(border) != 6) {
    ui::CompetitionBorder___MeSetSubState(border, 6);
  }
}
DETIP_NATIVE(sub_823BBB30, creditsBorderSetSubState6);

// CreditsBorder__MeEnsureCreditsBorder(handle): the credits border object of a handle; its class
// (IngameAlertSubjectLine) and the XuiScene base are looked up on the first call.
ui::uiXuiObject_s* CreditsBorder__MeEnsureCreditsBorder(uint32_t handle) {
  return ui::uiXuiObjectFromHandleOfClass(handle, u"IngameAlertSubjectLine", u"XuiScene");
}
DETIP_NATIVE(sub_823BC298, CreditsBorder__MeEnsureCreditsBorder);

namespace {

// meGetSize(sizeInfo): an instance is 1600 bytes on the guest, its parameters 640.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Credits, entitySceneControlPinataCreditsParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823BC310, meGetSize);

}  // namespace

// entitySceneControlPinataCreditsClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataCreditsClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataCredits_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<entitySceneControlPinataCredits_meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataCredits_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataCredits_meInstTick>;
  });
}
DETIP_NATIVE(sub_823BC328, entitySceneControlPinataCreditsClassFuncGet);

// meCreditsFinishedCallback(inst): the credits finished, both ways set.
void meCreditsFinishedCallback(Credits* inst) {
  meEntitySceneControlPinataCreditsFinished(inst, 1, 1);
}
DETIP_NATIVE(sub_823BE200, meCreditsFinishedCallback);

// meCreditsAnimalStopAndIdle(avatar): the avatar's goals cleared and its strategy set to 1141 (directly when its
// actor is in no scene).
void meCreditsAnimalStopAndIdle(avatar::avatarInst_s* avatar) {
  actor::actorMindGoalListClear(actor::ActorOf(avatar)->mind);
  SetCreditsStrategy(avatar);
}
DETIP_NATIVE(sub_823BEA60, meCreditsAnimalStopAndIdle);

// meSetCreditsModeEnd(inst): the credits go to mode 4.
void meSetCreditsModeEnd(Credits* inst) {
  meSetCreditsMode(inst, kCreditsModeEnd);
}
DETIP_NATIVE(sub_823BF148, meSetCreditsModeEnd);

// creditsSetPlayerPrompt(show, unused, xuid): the hud's button prompt 22531 of the local player's lobby slot (4 when
// it has none), enabled in a running session of type 1 for a player (xuid not 0), highlighted when that player is not
// the local one. Nothing without a lobby or a local user. (The original hands back whatever r3 last held.)
void creditsSetPlayerPrompt(entitySceneControlPinataCompetitionShowInst_s* show, [[maybe_unused]] uint32_t unused, uint64_t xuid) {
  constexpr uint32_t kPromptPlayer = 22531;
  constexpr uint32_t kPromptKind = 6;
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  const uint32_t player = ui::uiSystemInstGetUserIndex();
  uint32_t slot = 0;
  while (slot < 4 && ui::CompetitionLobbySlotGetUser(ui::CompetitionLobbyGetSlot(lobby, slot)) != player) {
    ++slot;
  }
  live::liveUser_s* const user = live::liveUserGroupGetUser(player);
  if (user == nullptr) {
    return;
  }
  const uint64_t own = live::liveUserGetXuid(user);
  const uint32_t inSession = live::liveSessionGetType(live::liveSessionsGetShow()) == 1 ? 1u : 0u;
  const uint32_t enabled = inSession & (xuid != 0 ? 1u : 0u);
  const uint32_t highlighted = (own != xuid ? 1u : 0u) & enabled;
  ui::CompetitionHud_SetSlotPrompts(show->hud, slot, kPromptPlayer, enabled, highlighted, kPromptKind);
}
DETIP_NATIVE(sub_823BBBA8, creditsSetPlayerPrompt);

// creditsRestoreTextures(show): every texture override of the show's lobby list is put back (once the graphics thread
// is idle): its mapping index found when not known yet (-1), the mapping's texture restored, the override freed and
// the list emptied. The show's cutscene is freed too.
void creditsRestoreTextures(entitySceneControlPinataCompetitionShowInst_s* show) {
  ds::dsList2_s& list = show->lobbyTextures;
  if (list.top.get() != list.base.get()) {
    scene::sceneMainPinataStallUntilGraphicsThreadIdle(show->base.scene);
    uint8_t* const end = list.top;
    for (uint8_t* slot = list.base; slot < end; slot += sizeof(Ptr<gl::glModelTexOverride_s>)) {
      Ptr<gl::glModelTexOverride_s>& entry = *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(slot);
      RestoreAndFreeTexOverride(entry);
      entry = nullptr;
    }
    list.listSize = 0;
    list.top = list.base.get();
  }
  cutscene::cutsceneStackNode_s* const cutscene = show->cutscene;
  if (cutscene != nullptr) {
    cutscene::cutsceneInstFree(cutscene, app::appSceneGetCutscenes(show->base.scene));
    show->cutscene = nullptr;
  }
}
DETIP_NATIVE(sub_823BC1A8, creditsRestoreTextures);

// entitySceneControlPinataCredits_meInstDestruct(inst): the streamed unit closed, the credits camera disconnected
// (while in mode 1), the happy meter events thawed by one (both counts; while still frozen the pause workspace's +4
// gains 3) and the animal load unit's bundles freed.
void entitySceneControlPinataCredits_meInstDestruct(Credits* inst) {
  if (inst->animalRecords != nullptr) {
    asset::assetManCloseData(inst->animalRecords);
    inst->animalRecords = nullptr;
  }
  if (static_cast<int32_t>(inst->mode) == 1) {
    cam::camManDisconnect(&inst->camera);
  }
  const uint32_t frozen = *HappyMeterFrozen(0) - 1;
  const uint32_t second = *HappyMeterFrozen(1) - 1;
  *HappyMeterFrozen(0) = frozen;
  *HappyMeterFrozen(1) = second;
  if (frozen != 0) {
    uint32_t* const pause = app::appMainPauseGetHappyMeterHold();
    *pause += 3;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->animalUnit);
}
DETIP_NATIVE(sub_823BC510, entitySceneControlPinataCredits_meInstDestruct);

// meOpenButtonMenu(inst): the credits' button menu (scene 125) opened for every user, its handle kept; its object is
// placed at (958.5, 19, 0) through its own position call.
void meOpenButtonMenu(Credits* inst) {
  constexpr uint32_t kSceneButtons = 125;
  constexpr uint32_t kAllUsers = 255;
  constexpr float kMenuX = 958.5f;  // 0x82161CD0 (0x446FA000)
  constexpr float kMenuY = 19.0f;   // 0x82161400 (0x41980000)
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = ui::uiXuiSystemOpenScene(system, kSceneButtons, nullptr, kAllUsers, inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
  inst->menu = handle;
  auto* const menu = reinterpret_cast<ui::uiButtonMenu_s*>(ui::uiXuiSystemGetXuiInstance(ui::uiXuiSystemGetHandleManager(system), handle));
  ml::mlVec pos{kMenuX, kMenuY, 0.0f};
  ml::mlVec* const home = ui::ButtonMenuGetHome(menu);
  *home = {kMenuX, pos.y, pos.z};
  ui::ButtonMenu__SetPosition(menu, &pos);
}
DETIP_NATIVE(sub_823BC5A8, meOpenButtonMenu);

// meTickMusic(inst): when the music's cue ended, the next cue of the list is played at the music's level (back to the
// first after the last); while fading out the level drops by its rate times a fifth of the frame's seconds, and the
// volume follows it, at most 1.
void meTickMusic(Credits* inst) {
  constexpr float kFadeScale = 0.2f;  // 0x820C92DC
  app::appScene_s* const scene = inst->base.scene;
  if (audio::audioCueGetPlayingStatus(inst->musicUnit.sfxRef) == 0) {
    scene::sceneSfxWorkspace_s* const sfx = app::appSceneGetSfxWorkspace(scene);
    scene::sceneSfxUnitRelease(sfx, &inst->musicUnit);
    const uint32_t* const cue = db::dbAudioCueListGetCue(inst->musicCues, inst->musicCue);
    scene::sceneSfxUnitRequestHash(sfx, &inst->musicUnit, 0, nullptr, cue, 0, nullptr, 0, inst->musicLevel);
    const int32_t next = inst->musicCue + 1;
    inst->musicCue = next;
    if (!(next < db::dbAudioCueListGetNumEntries(inst->musicCues))) {
      inst->musicCue = 0;
    }
  }
  if (inst->finished == 0) {
    return;
  }
  const float drop = app::appGetDeltaTick() * kFadeScale;
  float level = inst->musicLevel - drop * inst->params.musicLevel;
  inst->musicLevel = level;
  level = std::min(1.0f, level);
  inst->musicUnit.runTimeVolumeScale = level;
}
DETIP_NATIVE(sub_823BD280, meTickMusic);

// entitySceneControlPinataCredits_meSetupCursor(inst): the garden's cursor is the credits' one; the animal nearest the
// origin (meFindClose over every class) is the one watched, and the cursor is placed on it, its first two locks set
// once.
void entitySceneControlPinataCredits_meSetupCursor(Credits* inst) {
  static const scene::scenePinataSearchFlags_s kFindFilter = {0, 0, 0};  // 0x820DA08C
  static const ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};                  // mlVecConstOrigin
  app::appScene_s* const scene = inst->base.scene;
  cursor::cursorInst_s* cursor = nullptr;
  if (scene != nullptr) {
    cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
  }
  uint32_t matchClass = 0;
  float distance = 0.0f;
  inst->cursor = cursor;
  avatar::avatarInst_s* const animal = scene::meFindClose(scene, nullptr, &kOrigin, 1, scene::meMatchPinataClass, &matchClass, &kFindFilter, 0, 0.0f, &distance, 1, nullptr, nullptr, nullptr);
  ml::mlVec pos;
  avatar::avatarPosGet(animal, &pos);
  cursor::cursorInst_s* const credits = inst->cursor;
  inst->watched = animal;
  *cursor::cursorInstGetPos(credits) = pos;
  *cursor::cursorInstGetLastPos(credits) = pos;
  for (const uint32_t lock : {kLockCursor, kLockWatching}) {
    SetCursorLock(inst->cursor, lock);
  }
}
DETIP_NATIVE(sub_823BD368, entitySceneControlPinataCredits_meSetupCursor);

// creditsAddAnimal(inst, pos): a credits animal of the credits' tag made in the scene and put at pos, kept in the
// animal list with a random wait between the params' two, and set going. Returns whether one was made.
int32_t creditsAddAnimal(Credits* inst, const ml::mlVec* pos) {
  avatar::avatarInst_s* const avatar = support::supportPinataCreateSpecificPinata(inst->base.scene, inst->animalTag, 0, 3, 1, 4, 0);
  if (avatar == nullptr) {
    return 0;
  }
  auto* const animal = static_cast<Animal*>(ds::dsList2Insert(&inst->animals));
  animal->avatar = avatar;
  animal->way = 0;
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const float low = inst->params.waitMin;
  const float range = inst->params.waitMax - low;
  animal->wait = low + range * unit;
  actor::actorPosSet(avatar, pos);
  creditsAnimalSetWay(inst, animal, kWayFirst);
  return 1;
}
DETIP_NATIVE(sub_823BD790, creditsAddAnimal);

// creditsCameraInGarden(inst, out): out is the viewed camera's position (the origin without one) less the main
// camera's view direction set to length 50 (its y taken as 0); returns whether the garden's regions hold that point
// (kind 3).
int32_t creditsCameraInGarden(Credits* inst, ml::mlVec* out) {
  constexpr float kHeight = 50.0f;  // 0x820E74D0 +28
  float x = 0.0f;
  float z = 0.0f;
  cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  const cam::camVirt_s* const viewed = camera->virtCam;
  if (viewed != nullptr) {
    x = viewed->pos.x;
    z = viewed->pos.z;
  }
  ml::mlVec point{camera->dirVec.x, 0.0f, camera->dirVec.z};
  ml::mlVecMeSetLength(&point, kHeight);
  *out = {x - point.x, -point.y, z - point.z};
  return garden::gardenRegionContainsPosition(GardenRegions(GardenOf(inst->base.scene)), out, 3);
}
DETIP_NATIVE(sub_823BD880, creditsCameraInGarden);

// creditsFindAnimalSpot(avatar, out): a spot for a credits animal: up to 100 tries of a point within the animal's
// perimeter around a random point of the garden's region of kind 2 (away from the kind 3 one) that the path finding
// takes as safe. Returns the last try's answer.
int32_t creditsFindAnimalSpot(avatar::avatarInst_s* avatar, ml::mlVec* out) {
  garden::gardenMain_s* const garden = GardenOf(avatar->scene);
  ml::mlVec from;
  avatar::avatarPosGet(avatar, &from);
  int32_t result = 0;
  for (uint32_t tries = 0; tries < 100; ++tries) {
    result = static_cast<int32_t>(entity::entityStrategyPinataAnimalGardenGetPosInPerimeter(avatar, &from, out, 0));
    if (result != 0) {
      result = support::supportPinataAStarIsWpSafeForActorX(avatar, out, 0);
      if (result != 0) {
        return result;
      }
    }
    scene::sceneRegionWorkspace_s* const regions = GardenRegions(garden);
    scene::sceneRegion_s* const exclude = FindRegion(regions, 3);
    scene::sceneRegion_s* const within = FindRegion(regions, 2);
    result = scene::sceneRegionGetRandomPosInRegion(regions, within, exclude, &from);
  }
  return result;
}
DETIP_NATIVE(sub_823BDF98, creditsFindAnimalSpot);

// creditsAnimalStartCredits(inst, avatar): a credits animal stops, takes strategy 1141 and the goals to walk to the
// credits' point (goal 83 within 5), pop its state transition, then the scared one, and play its standing flag (goal
// 86, set). (The original hands back the last copy's answer.)
void creditsAnimalStartCredits(Credits* inst, avatar::avatarInst_s* avatar) {
  constexpr float kWalkRange = 5.0f;  // 0x820E6E90
  actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
  meCreditsAnimalStopAndIdle(avatar);
  SetCreditsStrategy(avatar);
  auto* const walk = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(actor::actorMindGoalAdd(mind, kGoalWalkTo));
  auto* const pop = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, kGoalTransition));
  CopyGoalName(pop->extra.transitionDb, kTransitionPopState);
  walk->extra.tolerance = kWalkRange;
  walk->extra.targetPosition = inst->point;
  auto* const scared = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, kGoalTransition));
  CopyGoalName(scared->extra.transitionDb, kTransitionScared);
  auto* const flag = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(actor::actorMindGoalAdd(mind, kGoalFlag));
  CopyGoalName(flag->extra.flag, kFlagIsStanding);
  flag->extra.value = 1;
}
DETIP_NATIVE(sub_823BE8D8, creditsAnimalStartCredits);

// meCreditGetCameraPoint(inst, pos, target): the position and target of the garden's camera point whose id is the
// credits'. Retail quirk: without one it reads the entry before the table (index -1).
void meCreditGetCameraPoint(Credits* inst, ml::mlVec* pos, ml::mlVec* target) {
  garden::gardenMain_s* const garden = GardenOf(inst->base.scene);
  const int32_t id = inst->params.cameraPointId;
  const int32_t count = garden::gardenMainGetCameraPointCount(garden);
  int32_t index = -1;
  for (int32_t i = 0; i < count; ++i) {
    if (static_cast<int32_t>(garden::gardenMainGetCameraPoint(garden, i)->id) == id) {
      index = i;
      break;
    }
  }
  const garden::gardenCameraPoint_s* const point = garden::gardenMainGetCameraPoint(garden, index);
  *pos = point->pos;
  *target = point->target;
}
DETIP_NATIVE(sub_823BE9D8, meCreditGetCameraPoint);

// creditsAnimalRemoved(inst, avatar): an animal leaving the credits: no longer watched, and when it is one of the
// credits animals its strategy's controllers are cleared, the cursor directing it is told (message 661) when that
// cursor is this box's, and it leaves the list.
void creditsAnimalRemoved(Credits* inst, avatar::avatarInst_s* avatar) {
  if (avatar == inst->watched.get()) {
    inst->watched = nullptr;
  }
  ds::dsList2_s& list = inst->animals;
  uint8_t* const end = list.top;
  uint8_t* animal = list.base;
  while (animal < end && reinterpret_cast<Animal*>(animal)->avatar.get() != avatar) {
    animal += sizeof(Animal);
  }
  if (animal >= end) {
    return;
  }
  ReleaseControlledStrategy(actor::ActorOf(avatar)->strategy);
  List2RemoveBlock(&list, animal);
}
DETIP_NATIVE(sub_823BEAC8, creditsAnimalRemoved);

// meEntitySceneControlPinataCreditsFinished(inst, how, autosave): the credits end (how 3 from the profile menu, which
// leaves profile mode first): once only, the ui keeps how, the credits border of the ui's scene is disabled, marked and
// swoops in, and the game saves when asked to.
void meEntitySceneControlPinataCreditsFinished(Credits* inst, uint32_t how, uint32_t autosave) {
  if (static_cast<int32_t>(how) == 3 && game::gameProfileIsActive() != 0) {
    game::meGameProfileSetMode(0);
  }
  if (inst->finished != 0) {
    return;
  }
  ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  ui::uiSystemInstSetCreditsExit(how);
  ui::uiXuiHandleManager_s* const manager = ui::uiXuiSystemGetHandleManager(xui);
  if (ui::uiXuiHandleManagerHasCreditsBorderList(manager) == 0) {
    return;
  }
  const uint32_t id = ui::uiXuiHandleManagerGetCreditsBorderId(manager);
  if (id == 0xFFFFFFFFu) {
    return;
  }
  const uint32_t handle = ui::uiXuiHandleManagerGetObject(manager, id);
  ui::uiCreditsBorder_s* const border = reinterpret_cast<ui::uiCreditsBorder_s*>(ui::uiXuiObjectFromHandleOfClass(handle, u"CreditsBorder", u"XuiScene"));
  ui::uiXuiControlSetEnable(border->dummyButton, 0);
  border->exiting = 1;
  ui::Border___MePlayAppearSwoopIn(&border->border);
  inst->finished = 1;
  if (autosave != 0) {
    support::supportPinataSaveGameAutoSaveToDefaultSpot(0, 1, 0, 0);
  }
}
DETIP_NATIVE(sub_823BEE40, meEntitySceneControlPinataCreditsFinished);

// creditsAnimalChosen(inst, avatar): an animal picked in the credits: the player's stat 30 for its tag counts up (a
// pest, class 0 with "pest" in its name, sets player stat 9230), the credits' point moves to it, the animal itself is
// set going in way 6 and every other credits animal within the params' choose radius of it in ways 3 and 4 in way 10.
void creditsAnimalChosen(Credits* inst, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kStatTagSeen = 30;
  constexpr uint32_t kStatPestSeen = 9230;
  const int32_t tag = avatar->_pinata.tag;
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatTagSeen, tag, 1);
  if (support::supportPinataTagClassify(tag) == 0 && tags::IsSour(tag)) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPestSeen);
  }
  ml::mlVec* const point = &inst->point;
  avatar::avatarPosGet(avatar, point);
  uint8_t* const end = inst->animals.top;
  for (uint8_t* at = inst->animals.base; at < end; at += sizeof(Animal)) {
    auto* const animal = reinterpret_cast<Animal*>(at);
    avatar::avatarInst_s* const other = animal->avatar;
    if (other == avatar) {
      creditsAnimalSetWay(inst, animal, kWayExplode);
      continue;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(other, &pos);
    const float distance = Distance(pos, *point);
    if (distance > inst->params.chooseRadius) {
      continue;
    }
    const int32_t way = animal->way;
    if (way < 3 || way > 4) {
      continue;
    }
    creditsAnimalSetWay(inst, animal, kWayStartCredits);
  }
}
DETIP_NATIVE(sub_823BEF68, creditsAnimalChosen);

// The bubble's scene state once closed and its subject line's sub state while a subject waits.
constexpr int32_t kSceneClosed = 5;     // uiXuiScene_s.state
constexpr int32_t kSubjectWaiting = 1;  // IngameAlertSubjectLine_s.subState

// meOpenCreditsBubble(inst, text): a subject queued on the credits bubble (an IngameAlertSubjectLine, the ui object of
// the bubble scene): the text as its loc text key (128 characters), no arguments and no award, label "pip" and tag
// "summary"; a line closed (scene state 5) whose subject is waiting (sub state 1) ticks by the frame's seconds.
void meOpenCreditsBubble(Credits* inst, const char* text) {
  ui::uiXuiHandleManager_s* const manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
  auto* const line = reinterpret_cast<ui::IngameAlertSubjectLine_s*>(CreditsBorder__MeEnsureCreditsBorder(ui::uiXuiHandleManagerGetObject(manager, inst->bubble)));
  auto* const subject = static_cast<ui::IngameAlertSubject_s*>(ds::dsList2Insert(&line->queue));
  CopyName(subject->key, text);
  subject->args = nullptr;
  subject->award = nullptr;
  CopyName(subject->label, kNamePip);
  CopyName(subject->tag, kNameSummary);
  ui::uiXuiScene_s* const scene = &line->base.scene;
  if (scene->state == kSceneClosed && line->subState == kSubjectWaiting) {
    scene->vtable->onTick(scene, app::appGetDeltaTick());
  }
}
DETIP_NATIVE(sub_823BF080, meOpenCreditsBubble);

// creditsGatherAnimals(inst): every animal of the scene (an unlimited search from the origin) becomes a credits animal
// (its wait left a NaN, its time outside 0) and is set going; the search's list is freed.
void creditsGatherAnimals(Credits* inst) {
  constexpr uint32_t kQuietNaN = 0x7FC00000;  // the wait's bits until one is drawn
  ds::dsList2_s found{};
  scene::scenePinataSearchGroupFindAnimalsInRange(inst->base.scene, 0, 0, 0, 0, 0, &found);
  uint32_t count = found.listSize;
  if (!(static_cast<int32_t>(count) > 1)) {
    count = 1;
  }
  ds::dsList2ConstructX(&inst->animals, static_cast<int32_t>(sizeof(Animal)), static_cast<int32_t>(count), 0);
  uint8_t* const end = found.top;
  for (uint8_t* entry = found.base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    auto* const animal = static_cast<Animal*>(List2AddBlock(&inst->animals));
    avatar::avatarInst_s* const avatar = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
    animal->outside = 0.0f;
    animal->avatar = avatar;
    animal->way = 0;
    animal->wait = std::bit_cast<float>(kQuietNaN);
    creditsAnimalSetWay(inst, animal, kWayFirst);
  }
  uint8_t* const data = found.base;
  if (data != nullptr && reinterpret_cast<uintptr_t>(data) != static_cast<uintptr_t>(-1) && ds::meKeepSpareList(&found) == 0) {
    gl::glMemFree(found.base);
  }
}
DETIP_NATIVE(sub_823BD490, creditsGatherAnimals);

// entitySceneControlPinataCredits_meInstTick(inst): the music and the credits animals ticked, then the credits mode
// moves on: from the start (0) to the wait (1), after the wait's time to the cursor (2), once the garden cursor's
// actor's pincam body no longer blends to 3; in 5 a pause runs down, then once every animal of the round was shown to 6;
// in 6, once the animal assets are in and the camera is in the garden, an animal is added there (7) or the round goes
// on (5). Then the controller's clock and net sync tick.
void entitySceneControlPinataCredits_meInstTick(Credits* inst) {
  meTickMusic(inst);
  creditsTickAnimals(inst);
  switch (inst->mode) {
    case kCreditsModeStart:
      SetCreditsMode(inst, kCreditsModeWait);
      break;
    case kCreditsModeWait: {
      const float left = inst->waitTime - app::appGetDeltaTick();
      inst->waitTime = left;
      if (!(left > 0.0f)) {
        SetCreditsMode(inst, kCreditsModeCursor);
      }
      break;
    }
    case kCreditsModeCursor: {
      cursor::cursorInst_s* cursor = inst->cursor;
      if (cursor::cursorInstIsPartnered(cursor) != 0) {
        cursor = cursor::cursorInstGetPartnerCursor(cursor);
      }
      if (CursorPincamBody(cursor)->blending == 0) {
        SetCreditsMode(inst, kCreditsModeMenu);
      }
      break;
    }
    case kCreditsModeRound: {
      const float pause = inst->roundPause;
      if (pause > 0.0f) {
        inst->roundPause = pause - app::appGetDeltaTick();
        break;
      }
      const uint32_t shown = inst->animalsShown;
      if (!(shown < static_cast<uint32_t>((inst->rounds + 1) * inst->params.animalsPerRound))) {
        SetCreditsMode(inst, kCreditsModeAddAnimal);
      }
      break;
    }
    case kCreditsModeAddAnimal: {
      ml::mlVec pos;
      if (asset::assetDbPackageManagerIsUnitLoaded(&inst->animalUnit) == 0 || creditsCameraInGarden(inst, &pos) == 0) {
        break;
      }
      SetCreditsMode(inst, creditsAddAnimal(inst, &pos) != 0 ? kCreditsModeAnimalAdded : kCreditsModeRound);
      break;
    }
    default:
      break;
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823BCC68, entitySceneControlPinataCredits_meInstTick);

// creditsIdInSet(id): 1 for the twelve ids 6, 17, 26, 27, 63, 73, 75, 97, 101, 109, 133 and 159, else 0.
int32_t creditsIdInSet(uint32_t id) {
  switch (id) {
    case 6:
    case 17:
    case 26:
    case 27:
    case 63:
    case 73:
    case 75:
    case 97:
    case 101:
    case 109:
    case 133:
    case 159:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_823BBF10, creditsIdInSet);

// creditsLobbyPlayerValue(unused, stat, slot): a value of the competition lobby's slot for the stats 382 to 420: a
// word of the slot's competitor record for most, whether its +268 is one of creditsIdInSet's ids (393) or its +348 is
// set (418), 0 for the others. Retail quirk: without a lobby the slot is read from guest address 508 on; natively the
// lobby accessor is handed the null lobby.
uint32_t creditsLobbyPlayerValue([[maybe_unused]] entitySceneControlPinataCompetitionShowInst_s* unused, uint32_t stat, uint32_t slot) {
  constexpr uint32_t kFirstStat = 382;
  // The record's words by stat, as their offset in the slot (0 for none); the record starts at +268.
  static constexpr uint16_t kOffsets[39] = {
      368, 396, 400, 404, 408, 380, 400, 408, 0, 0, 0, 0, 376, 412, 0, 332, 416, 416, 384, 392,
      376, 280, 372, 332, 380, 396, 388, 0, 0, 372, 420, 424, 368, 280, 388, 384, 0, 404, 392,
  };
  constexpr uint32_t kRecordStart = 268;
  const uint32_t* const record = ui::CompetitionLobbySlotGetRecord(ui::CompetitionLobbyGetSlot(support::supportPinataCompetitionGetLobby(), slot));
  const uint32_t index = stat - kFirstStat;
  if (index > 38) {
    return 0;
  }
  if (index == 11) {
    return creditsIdInSet(record[(268 - kRecordStart) / 4]) != 0 ? 1u : 0u;
  }
  if (index == 36) {
    return record[(348 - kRecordStart) / 4] != 0 ? 1u : 0u;
  }
  return kOffsets[index] != 0 ? record[(kOffsets[index] - kRecordStart) / 4] : 0u;
}
DETIP_NATIVE(sub_823BBC78, creditsLobbyPlayerValue);

// entitySceneControlPinataCredits_meInstConstruct(inst, params): the parameters copied in, the credits at their start
// (mode 0, no point yet: its three floats a NaN, no animal tag: 1), the animal load unit made, the credits bubble (scene
// 128) opened for the local user and placed at (860, 480, 0), and the happy meter frozen once more (the pause
// workspace's +4 set to 1 when it already was). 1.
int32_t entitySceneControlPinataCredits_meInstConstruct(Credits* inst, const entitySceneControlPinataCreditsParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  constexpr uint32_t kSceneBubble = 128;
  constexpr uint32_t kQuietNaN = 0x7FC00000;
  constexpr float kBubbleX = 860.0f;  // 0x82161CD4
  constexpr float kBubbleY = 480.0f;  // 0x8216116C
  inst->params = *params;
  inst->mode = kCreditsModeStart;
  inst->animalRecords = nullptr;
  inst->unknown_33C = 0;
  inst->unknown_340 = 0.0f;
  inst->finished = 0;
  inst->animalsShown = 0;
  inst->rounds = 0;
  inst->point = {std::bit_cast<float>(kQuietNaN), std::bit_cast<float>(kQuietNaN), std::bit_cast<float>(kQuietNaN)};
  inst->roundPause = 0.0f;
  inst->cursor = nullptr;
  inst->musicCues = nullptr;
  inst->musicCue = 0;
  inst->animalTag = 1;
  asset::assetDbPackageManagerInitLoadUnit(&inst->animalUnit);
  inst->watched = nullptr;
  inst->menu = 0xFFFFFFFFu;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = ui::uiXuiSystemOpenScene(system, kSceneBubble, nullptr, ui::uiSystemInstGetUserIndex(), inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
  inst->bubble = handle;
  ui::uiXuiInstance_s* const bubble = ui::uiXuiSystemGetXuiInstance(ui::uiXuiSystemGetHandleManager(system), handle);
  ml::mlVec pos;
  const uint32_t element = ui::uiXuiInstanceGetElement(bubble);
  pos.x = kBubbleX;
  pos.y = kBubbleY;
  pos.z = 0.0f;
  ui::uiXuiElementSetPosition(element, &pos);
  const uint32_t frozen = *HappyMeterFrozen(0);
  const uint32_t second = *HappyMeterFrozen(1);
  inst->unknown_320 = 9;
  *HappyMeterFrozen(1) = second + 1;
  *HappyMeterFrozen(0) = frozen + 1;
  if (frozen != 0) {
    *app::appMainPauseGetHappyMeterHold() = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_823BC3B0, entitySceneControlPinataCredits_meInstConstruct);

namespace {

// A pest picked in the credits: for each of its lines (tag pairs that are not 1) the ui is asked (message 664) whether
// the line was had; when not, the current player's unlockables unlock it and the pest's bubble text is shown.
void ShowPestLines(Credits* inst, int32_t tag) {
  for (const entitySceneControlPinataCreditsPestLine_s& entry : inst->params.pestLines) {
    if (entry.tag != tag) {
      continue;
    }
    const uint32_t line = entry.line;
    if (static_cast<int32_t>(line) == 1) {
      continue;
    }
    ui::uiMsgQueryLine_s query;
    obj::objMsgInit(&query.header, kMsgQueryLine);
    query.line = line;
    query.had = 0;
    ui::uiSystemMessageHandler(&query);
    if (query.had != 0) {
      continue;
    }
    player::playerInst_s* const player = ui::XuiClass_Scene_Pinata__GetCurrentPlayer();
    if (player == nullptr) {
      continue;
    }
    ui::uiGameShopUnlockablesManagerInstUnlockSpecies(player::playerInstGetUnlockables(player), line);
    meOpenCreditsBubble(inst, inst->params.pestText);
  }
}

}  // namespace

// entitySceneControlPinataCredits_meInstMessage(inst, msg): 135 ends the credits (17 when its byte is set, else 12);
// 160 an animal leaves; 163 starts the credits (the music's cue list and unit, the streamed unit, the player reset, the
// cursor and the animals); 167 stops them (the music released and closed, the cursor's first lock cleared, the animal
// list freed); 245 and 246 end them when asked for (246 only for the local player's bit) and say so; 316 picks an
// animal (none while finished or while one explodes): in mode 4 the next animal first (round 5, else the last 8), then
// an animal (class 0) is chosen and a pest (class 27) shows its lines. Every message goes on to the scene controller.
void entitySceneControlPinataCredits_meInstMessage(Credits* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case 135:
      meEntitySceneControlPinataCreditsFinished(inst, AsMsg<ui::uiMsgByte_s>(msg)->value != 0 ? 17u : 12u, 0);
      break;
    case 160:
      creditsAnimalRemoved(inst, AsMsg<ui::uiMsgAvatar_s>(msg)->avatar);
      break;
    case 163:
      inst->musicCues = static_cast<const db::dbAudioCueList_s*>(asset::assetManOpen_821D1CD0(inst->params.musicCueListAid));
      std::memset(&inst->musicUnit, 0, sizeof(inst->musicUnit));
      inst->musicLevel = inst->params.musicLevel;
      inst->musicCue = 0;
      inst->unknown_33C = 0;
      inst->animalRecords = static_cast<entitySceneControlPinataCreditsAnimals_s*>(asset::assetManOpen_821D1CD0(inst->params.animalRecordsAid));
      player::playerInstReset_82593398();
      entitySceneControlPinataCredits_meSetupCursor(inst);
      creditsGatherAnimals(inst);
      break;
    case 167:
      scene::sceneSfxUnitRelease(app::appSceneGetSfxWorkspace(inst->base.scene), &inst->musicUnit);
      asset::assetManCloseData(inst->musicCues);
      ClearCursorLock(inst->cursor, kLockCursor);
      ds::dsList2Destruct(&inst->animals);
      break;
    case 245: {
      auto* const ask = AsMsg<ui::uiMsgEndAsked_s>(msg);
      if (ask->asked != 0) {
        meEntitySceneControlPinataCreditsFinished(inst, 2, 0);
        ask->answered = 1;
      }
      break;
    }
    case 246: {
      auto* const ask = AsMsg<ui::uiMsgEndAskedByUser_s>(msg);
      const uint32_t shift = ui::uiSystemInstGetUserIndex() & 63;
      const uint32_t bit = shift < 32 ? 1u << shift : 0u;
      if ((bit & ask->users) != 0) {
        meEntitySceneControlPinataCreditsFinished(inst, 3, 0);
        ask->answered = 1;
      }
      break;
    }
    case 316: {
      if (inst->finished != 0) {
        break;
      }
      bool exploding = false;
      uint8_t* const end = inst->animals.top;
      for (uint8_t* at = inst->animals.base; at < end; at += sizeof(Animal)) {
        if (reinterpret_cast<Animal*>(at)->way == kWayExplode) {
          exploding = true;
          break;
        }
      }
      if (exploding) {
        break;
      }
      if (static_cast<int32_t>(inst->mode) == static_cast<int32_t>(kCreditsModeEnd)) {
        SetCreditsMode(inst, creditsPickNextAnimal(inst) != 0 ? kCreditsModeRound : kCreditsModeLastAnimal);
      }
      avatar::avatarInst_s* const avatar = AsMsg<ui::uiMsgAvatar_s>(msg)->avatar;
      const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
      if (kind == 0) {
        creditsAnimalChosen(inst, avatar);
      } else if (kind == 27) {
        ShowPestLines(inst, avatar->_pinata.tag);
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823BC678, entitySceneControlPinataCredits_meInstMessage);

// meSetCreditsMode(inst, mode): unless the credits finished, the mode left (1 disconnects the credits camera, 2 to 4
// clear their cursor lock, 6 frees the animal unit's bundles and forgets the tag) and the new one entered: 1 connects
// the credits camera at the garden's credits point, looking at its target, and slows the driving cursor's pincam body
// (0.1) with the ui's can do sets held; 2 puts the cursor's actor at the point, its look at 50 out along the target's
// angles, the camera watching with damping, the cursor's locks moved from 1 to 2; 3 opens the button menu with its pip
// line (403, 47) that ends the credits; 4 opens the cursor's tool 19 on the watched animal and releases the can do sets;
// 6 loads the bundles of the animal tag's stats asset.
void meSetCreditsMode(Credits* inst, uint32_t mode) {
  constexpr float kCursorSlowdown = 0.1f;  // 0x8215C720
  constexpr float kLookDistance = 50.0f;   // 0x820E74EC
  if (inst->finished != 0) {
    return;
  }
  cam::camVirt_s* const camera = &inst->camera;
  switch (static_cast<int32_t>(inst->mode)) {
    case 1:
      cam::camManDisconnect(camera);
      break;
    case 2:
      ClearCursorLock(inst->cursor, kLockCamera);
      break;
    case 3:
      ClearCursorLock(inst->cursor, kLockMenu);
      break;
    case 4:
      ClearCursorLock(inst->cursor, kLockEnd);
      break;
    case 6:
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->animalUnit);
      inst->animalTag = 1;
      break;
    default:
      break;
  }
  inst->mode = mode;
  switch (static_cast<int32_t>(mode)) {
    case 1: {
      ml::mlVec pos;
      ml::mlVec target;
      ml::mlQuat rotation;
      meCreditGetCameraPoint(inst, &pos, &target);
      cam::camVirtInit(camera, kNameSceneController, 9);
      inst->camera.pos = pos;
      math::mathEulerToQuat(0, target.x, target.y, target.z, &rotation);
      cam::camVirtSetQuat(camera, &rotation);
      cam::camManConnect(0, camera);
      cam::camManSetCameraViewX(0, kNameSceneController);
      cursor::cursorInst_s* const cursor = DrivingCursor(inst);
      CursorPincamBody(cursor)->settleTolerance = kCursorSlowdown;
      CanDoSetsHold();
      return;
    }
    case 2: {
      ml::mlVec pos;
      ml::mlVec target;
      meCreditGetCameraPoint(inst, &pos, &target);
      cursor::cursorControl_s* const owner = cursor::cursorInstGetControl(DrivingCursor(inst));
      avatar::avatarInst_s* const actor = cursor::cursorControlGetActor(owner);
      entity::entityBodyPincamInst_s* const body = reinterpret_cast<entity::entityBodyPincamInst_s*>(actor::ActorOf(actor)->body.get());
      actor::actorPosSet(actor, &pos);
      ml::mlVec offset{};
      ml::mlVecFromPitchYawRad(&offset, target.x, target.y, kLookDistance);
      actor::actorBodyLookAt_s& lookAt = body->pinataBody.actorBody._lookAt;
      lookAt.isValid = 1;
      lookAt.position = pos + offset;
      entity::_entityBodyPincamPostAnimBuild(&body->pinataBody.actorBody);
      entity::entityBodyPincamInstUpdateCamPosRot(body);
      // The original also leaves 1 in r4; the watch reads only the camera.
      cursor::cursorCameraWatchTargetWithDamping(reinterpret_cast<cursor::cursorCamera_s*>(owner));  // what the cursor drives is its camera
      ClearCursorLock(inst->cursor, kLockWatching);
      SetCursorLock(inst->cursor, kLockCamera);
      return;
    }
    case 3:
      meOpenButtonMenu(inst);
      game::gameEventSendCharacterFromTablePipCallback(403, 47, 0, inst, 0, PipCallbackOf<meSetCreditsModeEnd>, inst, 0xFFFFFFFFu);
      SetCursorLock(inst->cursor, kLockMenu);
      return;
    case 4: {
      SetCursorLock(inst->cursor, kLockEnd);
      cursor::cursorInstOpenToolEx(inst->cursor, 2, 19, 1, 0, 0);
      cursor::meFillTargetInfoStructureEx(cursor::cursorInstGetTarget(inst->cursor), inst->watched, nullptr, 0, 1);
      cursor::cursorInstSetTarget(inst->cursor, inst->watched);
      CanDoSetsRelease();
      return;
    }
    case 6: {
      char name[8];
      uint8_t statsAid[8];
      stats::statsCommonGetStatsAidFromTag(inst->animalTag, name);
      asset::statsCommonGetStatsAidFromTag(name, statsAid);
      asset::assetDbPackageManagerLoadBundlesX(statsAid, &inst->animalUnit, 0, 0);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_823BCE10, meSetCreditsMode);

// creditsPickNextAnimal(inst): the credits' next animal tag: from a random start in the params' tag group, the first
// usable tag the player (the tutorial's or the local one) has not seen yet (message 653 asks the player's stat 30 of
// it), each tried once. The group is released. Returns whether a tag is set (not 1).
int32_t creditsPickNextAnimal(Credits* inst) {
  constexpr uint32_t kMsgQueryStat = 653;
  constexpr uint32_t kStatSeen = 30;
  support::supportPinataTagGroup_Unit_s* const group = support::supportPinataTagGroupOpenAssetEx(inst->params.tagGroupAid, 1);
  const uint32_t count = group->tagGroup.listSize;
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  uint32_t index = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(static_cast<double>(unit * static_cast<float>(count))));
  // The original's divide traps on a zero count, which the loop never reaches.
  for (uint32_t tries = 0; tries < count; ++tries) {
    const auto* const entry = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(group->tagGroup.base.get() + group->tagGroup.blockSize * index);
    const int32_t tag = entry->value;
    bool seen = false;
    player::playerInst_s* const player = TutorialOrLocalPlayer();
    if (player != nullptr) {
      player::playerMsgQueryStat_s query;
      obj::objMsgInit(&query.header, kMsgQueryStat);
      query.tag = tag;
      query.stat = kStatSeen;
      query.value = 0;
      player::playerInstSendMessage(player, &query);
      seen = query.value != 0;
    }
    if (!seen && support::supportPinataTagIsUsable(tag) != 0) {
      inst->animalTag = tag;
      break;
    }
    index = (index + 1) % count;
  }
  --group->referenceCount;
  return inst->animalTag != 1 ? 1 : 0;
}
DETIP_NATIVE(sub_823BD600, creditsPickNextAnimal);

// creditsTickAnimals(inst): every credits animal of the list as it was at the start has its interrupts masked and its
// wait (when a number and not 0) run down by its frame step, at least 0; then its way goes on: 1 takes the credits'
// control and strategy (watched 2, else 3); 2 returns once the credits passed the menu; 3 and 11 count the time spent in
// the garden's kind 2 region (over 10 seconds it warps back, else it walks back unless it may not), outside reacting
// once its move ends; 4 once idle with its wait run out sets the round's pause and wanders (5), else returns; 5 at its
// move's end leaves (9), a pest picking the next animal (round 5); 6 once idle releases both cursors' reform locks and
// reforms (7): a pest counts a round and picks the next animal (round 5; none left: the achievement ui and the last
// bubble, mode 8), another animal opens its card; 7 and 8 wait for the reform to end (8, then 9); 9 plays the leaving
// effect and removes the animal; 10 waits idle to flee (11).
void creditsTickAnimals(Credits* inst) {
  static const entity::interruptMask_s kInterruptMask = {{0x1FFFFFFFu, 0x2FFFFFFFu}};  // 0x820E6D40
  constexpr float kOutsideLimit = 10.0f;  // 0x8210A9F4
  constexpr uint32_t kExponentBits = 0x7F800000;
  uint8_t* const end = inst->animals.top;
  for (uint8_t* at = inst->animals.base; at < end; at += sizeof(Animal)) {
    auto* const animal = reinterpret_cast<Animal*>(at);
    entity::entityStrategyPinataAnimalInterruptHandleMask(AnimalStrategy(animal->avatar), &kInterruptMask);
    const uint32_t waitBits = std::bit_cast<uint32_t>(animal->wait);
    if ((waitBits & kExponentBits) != kExponentBits && waitBits != 0) {
      const float left = animal->wait - animal->avatar->_timer.secs;
      animal->wait = std::max(left, 0.0f);
    }
    switch (animal->way) {
      case kWayFirst: {
        avatar::avatarInst_s* const avatar = animal->avatar;
        if (avatar->scene == nullptr) {
          break;
        }
        entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(avatar), reinterpret_cast<avatar::avatarInst_s*>(inst));
        SetCreditsStrategy(avatar);
        auto* const mind = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(actor::ActorOf(avatar)->mind.get());
        --mind->_trapped.enabledRefCount;
        creditsAnimalSetWay(inst, animal, animal->avatar.get() == inst->watched.get() ? kWayWatched : kWayReturn);
        break;
      }
      case kWayWatched:
        if (static_cast<int32_t>(inst->mode) > static_cast<int32_t>(kCreditsModeMenu)) {
          creditsAnimalSetWay(inst, animal, kWayReturn);
        }
        break;
      case kWayReturn:
      case kWayFlee: {
        avatar::avatarInst_s* const avatar = animal->avatar;
        entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(avatar);
        garden::gardenMain_s* const garden = GardenOf(avatar->scene);
        ml::mlVec pos;
        avatar::avatarPosGet(avatar, &pos);
        if (garden::gardenRegionContainsPositionMutuallyExclusive(garden, 2, &pos) != 0) {
          const float outside = animal->outside + app::appGetDeltaTick();
          animal->outside = outside;
          avatar::avatarInst_s* const who = animal->avatar;
          if (outside > kOutsideLimit) {
            creditsAnimalReturn(inst, who, 1, 1);
          } else if ((static_cast<const pinatajuice::pinatajuiceInst_s*>(who->_teamData.get())->runtime.hasFlagsTo & 2) == 0) {
            creditsAnimalReturn(inst, who, 1, 0);
          }
        } else {
          animal->outside = 0.0f;
          uint32_t moveEnded = 0;
          if (entity::entityStrategyPinataAnimalMoveTickX(strategy, &moveEnded) != 0) {
            creditsAnimalSetWay(inst, animal, kWayReact);
          }
        }
        break;
      }
      case kWayReact: {
        if (!AnimalMindIdle(animal->avatar)) {
          break;
        }
        const uint32_t bits = std::bit_cast<uint32_t>(animal->wait);
        if ((bits & kExponentBits) == kExponentBits || animal->wait > 0.0f) {
          creditsAnimalSetWay(inst, animal, kWayReturn);
          break;
        }
        const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
        const float low = inst->params.pauseMin;
        inst->roundPause = low + (inst->params.pauseMax - low) * unit;
        creditsAnimalSetWay(inst, animal, kWayWander);
        break;
      }
      case kWayStartCredits:
        if (AnimalMindIdle(animal->avatar)) {
          creditsAnimalSetWay(inst, animal, kWayFlee);
        }
        break;
      case kWayWander: {
        uint32_t moveEnded = 0;
        if (entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategy(animal->avatar), &moveEnded) == 0) {
          break;
        }
        creditsAnimalSetWay(inst, animal, kWayLeave);
        if (support::supportPinataTagIsPest(animal->avatar->_pinata.tag) != 0) {
          creditsPickNextAnimal(inst);
          SetCreditsMode(inst, kCreditsModeRound);
        }
        break;
      }
      case kWayExplode: {
        if (!AnimalMindIdle(animal->avatar)) {
          break;
        }
        ClearCursorLock(inst->cursor, kLockReform);
        cursor::cursorInst_s* const second = SecondCursor(inst);
        if (second != nullptr) {
          ClearCursorLock(second, kLockReform);
        }
        if (support::supportPinataTagIsPest(animal->avatar->_pinata.tag) != 0) {
          ++inst->rounds;
          if (creditsPickNextAnimal(inst) != 0) {
            SetCreditsMode(inst, kCreditsModeRound);
          } else {
            ui::uiAchievementShow(ui::uiSystemInstGetUserIndex(), 51, 0, 0);
            meOpenCreditsBubble(inst, inst->params.lastText);
            SetCreditsMode(inst, kCreditsModeLastAnimal);
          }
          creditsAnimalSetWay(inst, animal, kWayReform);
          break;
        }
        avatar::avatarInst_s* const avatar = animal->avatar;
        entitySceneControlPinataCreditsAnimalRecord_s* const record = FindAnimalRecord(inst->animalRecords, avatar->_pinata.tag);
        if (record != nullptr) {
          creditsOpenAnimalCard(inst, record, avatar);
        }
        creditsAnimalSetWay(inst, animal, kWayReform);
        break;
      }
      case kWayReform: {
        avatar::avatarInst_s* const avatar = animal->avatar;
        if (!AnimalMindIdle(avatar)) {
          break;
        }
        const pinataactor::pinataactorBodyInst_s* const body = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
        if (body->flags[99] == 0 && body->flags[100] != 0) {
          creditsAnimalSetWay(inst, animal, kWayReformed);
        }
        break;
      }
      case kWayReformed:
        if (AnimalMindIdle(animal->avatar)) {
          creditsAnimalSetWay(inst, animal, kWayLeave);
        }
        break;
      case kWayLeave: {
        avatar::avatarInst_s* const avatar = animal->avatar;
        if (!AnimalMindIdle(avatar)) {
          break;
        }
        ml::mlVec pos;
        avatar::avatarPosGet(avatar, &pos);
        support::supportFxNextGenQuickPos(inst->base.scene, inst->params.fxAid, &pos);
        RemoveAvatar(animal->avatar);
        break;
      }
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_823BD960, creditsTickAnimals);

// creditsCardClosed(inst): the animal card's callback: one more animal shown (the round's pause ends with each round
// of animals; the original traps on 0 animals a round), and once every animal with a card was shown the credits end, at
// once (1, saving) when the ui says (query 664 of 798), else after the game event 17 and its pip line (383, 202). (The
// original hands back what its last call left in r3.)
void creditsCardClosed(Credits* inst) {
  constexpr uint32_t kLineAllSeen = 798;
  constexpr uint32_t kGameEventCredits = 17;
  const uint32_t shown = inst->animalsShown + 1;
  const uint32_t perRound = static_cast<uint32_t>(inst->params.animalsPerRound);
  if (perRound == 0) {
    platform::ReportAssert("creditsCardClosed: no animals a round (the original traps)", __FILE__, __LINE__);
  }
  inst->animalsShown = shown;
  if ((perRound != 0 ? shown % perRound : shown) == 0) {
    inst->roundPause = 0.0f;
  }
  uint32_t cards = 0;
  if (inst->animalRecords != nullptr) {
    for (const entitySceneControlPinataCreditsAnimalRecord_s& record : inst->animalRecords->records) {
      if (record.tag != 1 && !record.text.empty()) {
        ++cards;
      }
    }
  }
  if (shown != cards) {
    return;
  }
  ui::uiMsgQueryLine_s query;
  obj::objMsgInit(&query.header, kMsgQueryLine);
  query.line = kLineAllSeen;
  query.had = 0;
  ui::uiSystemMessageHandler(&query);
  if (query.had != 0) {
    meEntitySceneControlPinataCreditsFinished(inst, 1, 1);
    return;
  }
  support::supportPinataGameEvent_s event{};
  event.type = kGameEventCredits;
  event.alert[0] = 1;
  support::supportPinataMsg_Send_GameEvent(&event);
  game::gameEventSendCharacterFromTablePipCallback(383, 202, 0, inst, 0, PipCallbackOf<meCreditsFinishedCallback>, inst, 0xFFFFFFFFu);
}
DETIP_NATIVE(sub_823BE090, creditsCardClosed);

namespace {

// supportPinataActorStrategyDestinationSelectNearPoint as the credits call it: exclusive 0, region 3 and enabled 1 in r8
// to r10, source 1 on the stack and a range of 0 to 1 (r6 holds a leftover 1 the callee never reads).
int32_t SelectDestinationNear(actor::actorStrategyInst_s* strategy, ml::mlVec* out, const ml::mlVec* near) {
  return support::supportPinataActorStrategyDestinationSelectNearPoint(reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(strategy), out, near, 0, 3, 1, 1, 0.0f, 1.0f);
}

// The surface costs of an animal's moves set (its will to cross reluctant surfaces, `free`, and whether it may still
// become a resident).
void AdjustSurfaceCosts(entity::entityMindPinataAnimalInst_s* mind, uint32_t free) {
  entity::entityMindPinataAnimal_meAdjustSurfaceCosts(mind, mind->willCrossReluctantSurfaces, free, CanBecomeResident(mind->mind.actor) ? 1u : 0u);
}

}  // namespace

// creditsAnimalReturn(inst, avatar, anywhere, warp): an animal back into the garden: to a destination near a random
// point of the garden's kind 3 region (clipped 8 in), or near the origin when anywhere; once one inside that region is
// found it warps there (the leaving effect at both ends) or walks there (creditsAnimalMoveTo).
void creditsAnimalReturn(Credits* inst, avatar::avatarInst_s* avatar, uint32_t anywhere, uint32_t warp) {
  constexpr float kClipInset = 8.0f;  // 0x82152408
  auto* const mind = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(actor::ActorOf(avatar)->mind.get());
  actor::actorStrategyInst_s* const strategy = actor::ActorOf(avatar)->strategy;
  garden::gardenMain_s* const garden = GardenOf(inst->base.scene);
  ml::mlVec near;
  ml::mlVec dest;
  if (anywhere != 0) {
    near = {};
  } else {
    scene::sceneRegionWorkspace_s* const regions = GardenRegions(garden);
    scene::sceneRegion_s* const region = FindRegion(regions, 3);
    scene::sceneRegionGetRandomPosInRegion(regions, region, nullptr, &near);
    garden::gardenRegionClipOffset(garden, 3, &near, kClipInset);
  }
  AdjustSurfaceCosts(mind, anywhere);
  if (SelectDestinationNear(strategy, &dest, &near) == 0 || garden::gardenRegionContainsPositionMutuallyExclusive(garden, 3, &dest) == 0) {
    return;
  }
  if (warp == 0) {
    creditsAnimalMoveTo(inst, avatar, &dest, 1);
    return;
  }
  ml::mlVec from;
  avatar::avatarPosGet(avatar, &from);
  support::supportFxNextGenQuickPos(inst->base.scene, inst->params.fxAid, &from);
  support::supportFxNextGenQuickPos(inst->base.scene, inst->params.fxAid, &dest);
  support::supportPinataActorPosWarp(avatar, &dest);
}
DETIP_NATIVE(sub_823BE210, creditsAnimalReturn);

// creditsAnimalFlee(inst, avatar): an animal runs from the credits' point: to the point its flee distance past itself
// away from the point (clipped 8 into the garden), and walks to a destination near it inside the garden's kind 3
// region.
void creditsAnimalFlee(Credits* inst, avatar::avatarInst_s* avatar) {
  constexpr float kClipInset = 8.0f;  // 0x82152408
  auto* const mind = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(actor::ActorOf(avatar)->mind.get());
  actor::actorStrategyInst_s* const strategy = actor::ActorOf(avatar)->strategy;
  garden::gardenMain_s* const garden = GardenOf(inst->base.scene);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const float x = pos.x;
  const float z = pos.z;
  ml::mlVec away{inst->point.x - x, 0.0f, inst->point.z - z};
  ml::mlVecMeSetLength(&away, inst->params.fleeDistance);
  ml::mlVec dest{x - away.x, pos.y - away.y, z - away.z};
  garden::gardenRegionClipOffset(garden, 3, &dest, kClipInset);
  // The original leaves the region kind 3 in r4 from the clip, which never changes it.
  if (garden::gardenRegionContainsPositionMutuallyExclusive(garden, 3, &dest) == 0) {
    return;
  }
  AdjustSurfaceCosts(mind, 0);
  if (SelectDestinationNear(strategy, &pos, &dest) == 0 || garden::gardenRegionContainsPositionMutuallyExclusive(garden, 3, &pos) == 0) {
    return;
  }
  creditsAnimalMoveTo(inst, avatar, &pos, 0);
}
DETIP_NATIVE(sub_823BE3C8, creditsAnimalFlee);

// creditsAnimalMoveTo(unused, avatar, pos, wander): an animal stopped, then sent to pos. Asked to wander it meanders
// there at its stats' speed (at least 16), except three times in four for an animal with flag 2 of its juice; otherwise
// it moves there by a move goal 35 and meMoveToPosition (within its stats' move radius, kind 2 when asked to wander,
// else 1).
// Retail quirk: an animal without stats reads its speed from guest address 1504 or 1128; natively the stats accessor is
// handed the null stats.
void creditsAnimalMoveTo([[maybe_unused]] Credits* unused, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t wander) {
  constexpr float kWalkChance = 0.75f;  // 0x8212BF74
  constexpr float kMinSpeed = 16.0f;    // 0x8200843C
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(avatar);
  meCreditsAnimalStopAndIdle(avatar);
  bool goal = wander == 0;
  if (!goal && (static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get())->runtime.hasFlagsTo & 2) != 0) {
    goal = ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kWalkChance);
  }
  if (!goal) {
    stats::statsCommon_s* const stats = ActorStats(reinterpret_cast<actor::actorStrategyInst_s*>(strategy)->actor);
    float speed = stats::statsCommonGetMeanderSpeed(stats);
    speed = std::max(kMinSpeed, speed);
    entity::entityStrategyPinataAnimalMoveMeanderToDestinationEx(strategy, pos, 2.0f, 0.0f, speed, 0, 2, 0);
    return;
  }
  // The move's context (the original stores 3, -1 and 1 in the first words and overwrites them).
  stats::statsCommon_s* const stats = ActorStats(avatar);
  entity::entityStrategyPinataAnimalMoveContext_s params{};
  params.allowClipping = 1;
  params.isWillingToCrossBoundaries = 1;
  params.startMovingQuickly = 1;
  params.finishWhenStationary = 1;
  params.makeDestinationSafe = 1;
  params.selectPointGrabFlags = 1;
  params.startFromRun = 1;
  params.animalStrategy = strategy;
  params.moveMask = wander != 0 ? 2u : 1u;
  params.urgency = 2.0f;
  params.radiusThreshold = stats::statsCommonGetMoveRadius(stats);
  actor::actorMindGoalAdd(actor::ActorOf(avatar)->mind, kGoalMove);
  entity::meMoveToPosition(&params, pos);
}
DETIP_NATIVE(sub_823BE558, creditsAnimalMoveTo);

// creditsAnimalReact(unused, avatar): an animal stopped and given the credits' strategy, walks to the viewed camera (the
// origin without one, within 5), pops its state, plays a random reaction (cheer, disappoint, flirt, taunt or scared),
// its standing flag (goal 86) and a goal 85 of (1, 2).
void creditsAnimalReact([[maybe_unused]] Credits* unused, avatar::avatarInst_s* avatar) {
  constexpr float kWalkRange = 5.0f;  // 0x820E6E90
  constexpr float kChoices = -5.0f;   // 0x821611B4
  static const ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};
  actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const int32_t pick = fpu::ConvertToInt32TowardZero(static_cast<double>(unit * kChoices));
  const char* const reaction = kReactions[-pick];
  meCreditsAnimalStopAndIdle(avatar);
  SetCreditsStrategy(avatar);
  const cam::camVirt_s* const camera = cam::camMainGetWorkspace()->virtCam;
  const ml::mlVec* const target = camera != nullptr ? &camera->pos : &kOrigin;
  auto* const walkTo = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(actor::actorMindGoalAdd(mind, kGoalWalkTo));
  auto* const pop = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, kGoalTransition));
  CopyGoalName(pop->extra.transitionDb, kTransitionPopState);
  walkTo->extra.tolerance = kWalkRange;
  walkTo->extra.targetPosition = *target;
  auto* const react = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, kGoalTransition));
  CopyGoalName(react->extra.transitionDb, reaction);
  auto* const flag = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(actor::actorMindGoalAdd(mind, kGoalFlag));
  CopyGoalName(flag->extra.flag, kFlagIsStanding);
  flag->extra.value = 1;
  auto* const wait = reinterpret_cast<actor::actorMindGoal_Wait_s*>(actor::actorMindGoalAdd(mind, kGoalWait));
  wait->extra.timeMin = 1.0f;
  wait->extra.timeMax = 2.0f;
}
DETIP_NATIVE(sub_823BE718, creditsAnimalReact);

// creditsAnimalSetWay(inst, animal, way): a credits animal's way set and started (an animal leaving way 8 gets a goal
// 85 of 0.8 first): 3 returns (near its region), 4 reacts, 5 stops being a resident and moves to a spot of its own, 6
// explodes (not a resident, abilities 5 and 6 cleared, its explode parameters, callout 21, a goal 85 of the credits'
// size, both cursors' reform locks held), 7 reforms at a spot of its own, 8 waits for the reform, 10 starts the
// credits, 11 flees.
void creditsAnimalSetWay(Credits* inst, entitySceneControlPinataCreditsAnimal_s* animal, int32_t way) {
  constexpr float kReformScale = 0.8f;  // 0x8204CCD0
  constexpr uint32_t kParamsExplode = 1187;
  ml::mlVec spot;
  if (animal->way == kWayReformed) {
    auto* const goal = reinterpret_cast<actor::actorMindGoal_Wait_s*>(actor::actorMindGoalAdd(actor::ActorOf(animal->avatar)->mind, kGoalWait));
    goal->extra.timeMin = kReformScale;
    goal->extra.timeMax = kReformScale;
  }
  animal->way = way;
  switch (way) {
    case kWayReturn:
      creditsAnimalReturn(inst, animal->avatar, 0, 0);
      return;
    case kWayReact:
      creditsAnimalReact(inst, animal->avatar);
      return;
    case kWayWander:
      support::supportPinataMsg_Send_SetResident(animal->avatar, 0, 1);
      creditsFindAnimalSpot(animal->avatar, &spot);
      creditsAnimalMoveTo(inst, animal->avatar, &spot, 0);
      return;
    case kWayExplode: {
      avatar::avatarInst_s* const avatar = animal->avatar;
      // The Reconstructing strategy's parameters (entity::ReconstructingParams_s): the explode's sound name.
      const auto* const params = reinterpret_cast<const entity::ReconstructingParams_s*>(entity::entityStrategyPinataAnimalIdParamsGet(AnimalStrategy(avatar), kParamsExplode));
      meCreditsAnimalStopAndIdle(avatar);
      support::supportPinataMsg_Send_SetResident(animal->avatar, 0, 1);
      support::supportPinataMsg_Send_AbilityModify(animal->avatar, 5, 0);
      support::supportPinataMsg_Send_AbilityModify(animal->avatar, 6, 0);
      support::supportPinataActorExplodeBegin(avatar, params->explode, 0);
      avatar::avatarInst_s* const who = animal->avatar;
      avatar::avatarCalloutExec(&who->_callout, 21, nullptr, nullptr, who, who);
      const float size = inst->params.explodeSize;
      auto* const goal = reinterpret_cast<actor::actorMindGoal_Wait_s*>(actor::actorMindGoalAdd(actor::ActorOf(avatar)->mind, kGoalWait));
      goal->extra.timeMin = size;
      goal->extra.timeMax = size;
      SetCursorLock(inst->cursor, kLockReform);
      cursor::cursorInst_s* const second = SecondCursor(inst);
      if (second != nullptr) {
        SetCursorLock(second, kLockReform);
      }
      return;
    }
    case kWayReform: {
      avatar::avatarInst_s* const avatar = animal->avatar;
      creditsFindAnimalSpot(avatar, &spot);
      support::supportPinataActorMindGoalAdd_ReformAtPositionX(actor::ActorOf(avatar)->mind, &spot);
      return;
    }
    case kWayReformed:
      support::supportPinataActorExplodeReformWaitForEnd(animal->avatar);
      return;
    case kWayStartCredits:
      creditsAnimalStartCredits(inst, animal->avatar);
      return;
    case kWayFlee:
      creditsAnimalFlee(inst, animal->avatar);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823BEBC8, creditsAnimalSetWay);

// creditsOpenAnimalCard(inst, record, avatar): the animal card (scene 76) opened on the cursor nearest the animal (the
// garden's first one without a second cursor or an animal): the card time, the animal, the card's asset id, the
// record's name and text, the close callback (creditsCardClosed) and the instance; the user is the one the cursor's ui
// gives. Returns the scene's handle.
uint32_t creditsOpenAnimalCard(Credits* inst, entitySceneControlPinataCreditsAnimalRecord_s* record, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kSceneCard = 76;
  ui::uiAnimalCardData_s data;
  data.avatar = avatar;
  data.time = inst->params.cardTime;
  CopyAssetId(data.aid, inst->params.cardAid);
  data.closed = CardCallbackOf<creditsCardClosed>;
  data.text = reinterpret_cast<const uint8_t*>(record->text.c_str());
  data.name = record->name.c_str();
  data.owner = inst;
  cursor::cursorInst_s* cursor = inst->cursor;
  cursor::cursorInst_s* const second = SecondCursor(inst);
  if (second != nullptr && avatar != nullptr) {
    cursor::cursorInst_s* const first = inst->cursor;
    const ml::mlVec* const secondPos = cursor::cursorInstGetPos(second);
    const ml::mlVec* const firstPos = cursor::cursorInstGetPos(first);
    const float toSecond = Distance(*secondPos, avatar->position);
    const float toFirst = Distance(*firstPos, avatar->position);
    cursor = toFirst > toSecond ? second : first;
  }
  const uint32_t user = cursor::cursorInstGetUiUser(cursor);
  return ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kSceneCard, &data, user, cursor, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
}
DETIP_NATIVE(sub_823BF150, creditsOpenAnimalCard);

// The credits' getter handed to the class table (native only). The credits save nothing of their own.
void entitySceneControlPinataCreditsInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataCredits, entitySceneControlPinataCreditsClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
