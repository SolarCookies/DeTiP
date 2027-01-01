// entity_scenecontrol_pinata_competitionmanager, native: the pinata competition manager scene controller: the steps of
// setting up a competition (the compete options, the competition settings, hosting or joining the live session,
// waiting, the waiting scene, the competition's own controller), and the race's track item, which stage 1 keeps in this
// file.

#include <bit>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionmanager.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/support/support_pinata_competition.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "ml/ml_constants.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Manager = entitySceneControlPinataCompetitionManagerInst_s;
using ManagerParams = entitySceneControlPinataCompetitionManagerParams_s;

constexpr uint32_t kSceneCompeteOptions = 91;
constexpr uint32_t kSceneCompetitionSettings = 103;
constexpr uint32_t kSceneWaiting = 108;

// The steps defined further on.
void meSetManagerMode(Manager* inst, uint32_t mode);
void meShowCompeteOptions(Manager* inst);
void meShowCompetitionSettings(Manager* inst);
void meExitManager();
void meJoinFinishedCallback(Manager* inst, uint32_t ok, const uint32_t* result);
void meOptionsFinishedCallback(Manager* inst, uint32_t ok, uint32_t options);
void meCompeteJoin(Manager* inst);
void meCompeteCreate(Manager* inst);
support::supportPinataCompetitionSessionContexts_s* meSetupSessionContext(Manager* inst);

// strncpy_s(dst, N, src, N - 1): at most N - 1 characters of src, then a terminator.
template <std::size_t N>
void CopyName(char (&dst)[N], const char* src) {
  std::size_t i = 0;
  for (; i < N - 1 && src[i] != '\0'; ++i) {
    dst[i] = src[i];
  }
  dst[i] = '\0';
}

// The part of the competition controller's parameters the manager fills (after its sceneControlObjParams_s).
competitionControllerParams_s* CompetitionControllerParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<competitionControllerParams_s*>(reinterpret_cast<uint8_t*>(params) + sizeof(scene::sceneControlObjParams_s));
}

// A scene the manager created (`created`, the handle CreateScene returned) shown: inside the parent scene when the
// manager has one (its parent's scene object given its hand over words, +72 and +76, both 1), else as the first scene
// of the user.
void ShowManagerScene(Manager* inst, uint32_t created) {
  constexpr uint32_t kSceneHandOverWord = 72;
  constexpr uint32_t kSceneHeldWord = 76;
  ui::uiXuiHandleManager_s* const manager = ui::uiXuiSystemGetHandleManager(inst->xuiSystem);
  const uint32_t parentId = inst->parentScene;
  if (static_cast<int32_t>(parentId) != -1) {
    ui::uiXuiScene_s* const parent = ui::uiXuiSystemGetInstance(manager, parentId);
    if (parent != nullptr) {
      for (uint32_t word = kSceneHandOverWord; word <= kSceneHeldWord; word += 4) {
        const uint32_t cast = ui::uiXuiDynamicCast(ui::uiXuiObjectGetHandle(parent), ui::uiXuiPauseSceneClass());
        if (cast == 0) {
          continue;
        }
        void* object = nullptr;
        ui::uiXuiObjectFromHandle(cast, &object);
        if (object != nullptr) {
          ui::uiXuiPauseSceneSetWord(object, word, 1);
        }
      }
      ui::uiXuiSceneNavigateToScene(parent, created);
      return;
    }
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(manager, created);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRootHandle(inst->xuiSystem), object, ui::uiSystemInstGetUserIndex() & 0xFF);
}

// The can do counter a competition manager holds while it lives (+0x38 of the set).
constexpr uint32_t kCanDoManagers = 0x38;

// meInstConstruct(inst, params): the manager's settings from the params (hosting, joining, the owner, the invite, the
// user, the parent scene and the controller's tag), two slots, three players and options; an invite waiting
// (competition +56) joins at once with one player, else it is invited (mode 3), joins (2) or shows its options (1).
// The current can do set counts it. 1.
int32_t meInstConstruct(Manager* inst, const ManagerParams* params, [[maybe_unused]] int32_t isSerialising) {
  inst->hosting = params->hosting;
  inst->joining = params->joining;
  inst->owner = params->owner;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  inst->timer = 0.0f;
  inst->slots = 2;
  inst->competition = 3;
  inst->unknown_C0 = 0xFFFFFFFFu;
  inst->options = 3;
  inst->xuiSystem = system;
  inst->user = params->user;
  inst->invited = params->invited;
  inst->parentScene = params->parentScene;
  CopyName(inst->controllerTag, params->controllerTag);
  inst->mode = 0;
  uint32_t mode;
  if (support::supportPinataCompetitionGetWorkspace()->invite != 0) {
    inst->slots = 0;
    inst->options = 0;
    inst->competition = 1;
    mode = 4;
  } else if (inst->invited != 0) {
    mode = 3;
  } else {
    mode = inst->joining != 0 ? 2u : 1u;
  }
  meSetManagerMode(inst, mode);
  const int32_t current = ui::uiGameCanDoGetCurrentSet();
  if (current == 0 || current == 1) {
    ui::uiGameCanDoSet_s* const set = ui::uiGameCanDoGetSet(static_cast<uint32_t>(current));
    set->counts[kCanDoManagers / 4] += 1;
    set->holdCount += 1;
  }
  return 1;
}
DETIP_NATIVE(sub_823AEBC0, meInstConstruct);

// meSetManagerMode(inst, mode): the mode's step: 1 shows the compete options, 2 the competition settings, 3 keeps the
// options as the competition's kind (under 3) and goes on to hosting (4, create) or joining (5); 6 waits 5 seconds, 7
// opens the waiting scene in the current scene, 8 makes the controller from its tag (the manager, its kind, its options
// and scene in its params).
void meSetManagerMode(Manager* inst, uint32_t mode) {
  constexpr float kWaitSeconds = 5.0f;  // 0x820E6E90
  inst->mode = mode;
  for (;;) {
    switch (mode) {
      case 1:
        meShowCompeteOptions(inst);
        return;
      case 2:
        meShowCompetitionSettings(inst);
        return;
      case 3: {
        const uint32_t options = inst->options;
        if (static_cast<int32_t>(options) < 3) {
          support::supportPinataCompetitionGetWorkspace()->kind = options;
        }
        mode = (inst->hosting == 0 ? 1u : 0u) + 4;
        inst->mode = mode;
        continue;
      }
      case 4:
        meCompeteCreate(inst);
        return;
      case 5:
        meCompeteJoin(inst);
        return;
      case 6:
        inst->timer = kWaitSeconds;
        return;
      case 7: {
        ui::uiXuiSystem_s* const system = inst->xuiSystem;
        ui::uiXuiHandleManager_s* const manager = ui::uiXuiSystemGetHandleManager(system);
        const uint32_t parentId = ui::uiXuiHandleManagerGetFirstCompetitionSceneId(manager);
        ui::uiXuiScene_s* const parent = ui::uiXuiSystemGetInstance(manager, parentId);
        ui::uiXuiSystemOpenScene(inst->xuiSystem, kSceneWaiting, nullptr, ui::uiSystemInstGetUserIndex(), ui::uiXuiSceneGetOwner(parent), 0, 0xFFFFFFFFu, 0, 0, 0, 0);
        return;
      }
      case 8: {
        uint8_t aid[obj::kAidSize];
        asset::statsCommonGetStatsAidFromTag(inst->controllerTag, aid);
        obj::objParams_s* const controllerParams = obj::objParamsAssetOpenDuplicate(aid);
        competitionControllerParams_s* const own = CompetitionControllerParamsOf(controllerParams);
        own->manager = inst;
        own->owner = inst->owner;
        own->options = inst->options;
        controllerParams->scene = inst->base.scene;
        inst->controller = obj::objFactoryNewInstX(controllerParams);
        gl::glMemFree(controllerParams);
        return;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_823AEEE8, meSetManagerMode);

// The init a manager's option scene is made with: over the parent scene, for the signed in user, owned by the params'
// avatar, with the scene's block.
ui::uiXuiSceneCreateInit_s* MakeSceneInit(const Manager* inst, void* block) {
  ui::uiXuiSceneCreateInit_s* const init = New<ui::uiXuiSceneCreateInit_s>();
  init->data = block;
  init->parent = inst->parentScene;
  init->owner = reinterpret_cast<obj::objInst_s*>(inst->owner.get());
  init->rendersToTexture = 0;
  init->user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  return init;
}

// meShowCompeteOptions(inst): the compete options scene (91) created for the user with the join callback, the manager,
// whether no live session runs and whether it hosts, then shown.
void meShowCompeteOptions(Manager* inst) {
  competitionManagerJoinBlock_s* const block = New<competitionManagerJoinBlock_s>();
  block->manager = inst;
  block->callback = meJoinFinishedCallback;
  block->inactive = game::gameLiveSessionIsInactive(1);
  ui::uiXuiSceneCreateInit_s* const init = MakeSceneInit(inst, block);
  block->hosting = inst->hosting;
  uint32_t created = 0;
  const uint32_t scene = ui::uiXuiSystemCreateScene(inst->xuiSystem, kSceneCompeteOptions, &created, init, 0, 0);
  ShowManagerScene(inst, scene);
  Delete(init);
  Delete(block);
}
DETIP_NATIVE(sub_823AF0B8, meShowCompeteOptions);

// meShowCompetitionSettings(inst) (name proposed): the competition settings scene (103) created for the user with the
// options callback and the manager, then shown.
void meShowCompetitionSettings(Manager* inst) {
  competitionManagerOptionsBlock_s* const block = New<competitionManagerOptionsBlock_s>();
  block->manager = inst;
  block->callback = meOptionsFinishedCallback;
  ui::uiXuiSceneCreateInit_s* const init = MakeSceneInit(inst, block);
  uint32_t created = 0;
  const uint32_t scene = ui::uiXuiSystemCreateScene(inst->xuiSystem, kSceneCompetitionSettings, &created, init, 0, 0);
  ShowManagerScene(inst, scene);
  Delete(init);
  Delete(block);
}
DETIP_NATIVE(sub_823AF210, meShowCompetitionSettings);

// meGetSize(sizeInfo): the manager's instance and parameter sizes (352 and 360 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Manager, ManagerParams>(sizeInfo);
}
DETIP_NATIVE(sub_823AEB20, meGetSize);

// meInstDestruct(inst): the manager lets go of the current can do set (0 or 1): both of its counts drop by one, never
// below 0.
void meInstDestruct([[maybe_unused]] Manager* inst) {
  const int32_t current = ui::uiGameCanDoGetCurrentSet();
  if (current != 0 && current != 1) {
    return;
  }
  ui::uiGameCanDoSet_s* const set = ui::uiGameCanDoGetSet(static_cast<uint32_t>(current));
  if (set->counts[kCanDoManagers / 4] > 0) {
    set->counts[kCanDoManagers / 4] -= 1;
  }
  if (set->holdCount > 0) {
    --set->holdCount;
  }
}
DETIP_NATIVE(sub_823AED18, meInstDestruct);

// meExitManager(): the competition's live session shut down when active, the competition's joining state cleared, its
// pad push given back, the session's contexts set again and its manager removed.
void meExitManager() {
  support::supportPinataCompetitionWorkspace_s* const competition = support::supportPinataCompetitionGetWorkspace();
  if (live::liveSessionInstIsActive(1) != 0 && game::gameLiveSessionIsActive(1) != 0) {
    game::gameLiveSessionShutdown(1);
  }
  const int32_t pushed = static_cast<int32_t>(competition->padLocked);
  competition->mode = 0;
  competition->joining = 0;
  if (pushed != 0) {
    competition->padLocked = 0;
    uint32_t* const pushes = pad::padManagerGetPushCount();
    --*pushes;
  }
  game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  scene::sceneControlObjInst_s* const controller = competition->manager;
  if (controller != nullptr) {
    scene::sceneControlRemoveInst(controller);
    competition->manager = nullptr;
  }
}
DETIP_NATIVE(sub_823AEE20, meExitManager);

// meInstMessage(inst, msg): the release message (167) clears the competition's manager; then the scene controller's
// handling.
void meInstMessage(Manager* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgRelease = 167;
  if (msg->id == kMsgRelease) {
    support::supportPinataCompetitionGetWorkspace()->manager = nullptr;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823AEEC8, meInstMessage);

// meJoinFinishedCallback(inst, ok, result): on ok the manager keeps the two words of the result and moves to mode 3;
// else it exits.
void meJoinFinishedCallback(Manager* inst, uint32_t ok, const uint32_t* result) {
  if (ok == 0) {
    meExitManager();
    return;
  }
  const uint32_t first = result[0];
  inst->slots = 0;
  inst->competition = 1;
  inst->options = first;
  inst->publicSlots = result[1];
  meSetManagerMode(inst, 3);
}
DETIP_NATIVE(sub_823AF350, meJoinFinishedCallback);

// meOptionsFinishedCallback(inst, ok, options): on ok the manager takes the chosen options and moves to mode 3; else it
// exits.
void meOptionsFinishedCallback(Manager* inst, uint32_t ok, uint32_t options) {
  if (ok == 0) {
    meExitManager();
    return;
  }
  inst->options = 1;
  inst->publicSlots = 1;
  inst->slots = 2;
  inst->competition = 3;
  support::supportPinataCompetitionGetWorkspace()->lobbyState2 = options;
  meSetManagerMode(inst, 3);
}
DETIP_NATIVE(sub_823AF388, meOptionsFinishedCallback);

// meCompeteJoin(inst): the session's contexts set up for joining a competition, then the manager moves to mode 7.
void meCompeteJoin(Manager* inst) {
  meSetupSessionContext(inst);
  support::supportPinataCompetitionGetWorkspace()->joining = 1;
  game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  meSetManagerMode(inst, 7);
}
DETIP_NATIVE(sub_823AF670, meCompeteJoin);

// meInstManagerTick(inst): in mode 6 a manager whose default user is not in the session counts down and exits once the
// session is inactive and the time is up; one whose user is in it moves on to mode 7 for competitions 1 and 2.
void meInstManagerTick(Manager* inst) {
  constexpr uint32_t kModeWaiting = 6;
  constexpr uint32_t kModeJoined = 7;
  if (inst->mode != kModeWaiting) {
    return;
  }
  if (live::liveUserGroupIsDefaultUserInSession(1) != 0) {
    const int32_t competition = static_cast<int32_t>(inst->competition);
    if (competition == 1 || competition == 2) {
      meSetManagerMode(inst, kModeJoined);
    }
    return;
  }
  const float left = inst->timer - app::appGetDeltaTick();
  inst->timer = left;
  if (game::gameLiveSessionIsInactive(1) == 0) {
    return;
  }
  if (!(left < 0.0f)) {
    return;
  }
  meExitManager();
}
DETIP_NATIVE(sub_823AED70, meInstManagerTick);

// meSetupSessionContext(inst): the live session's contexts for the competition: set, its game type and mode looked up in
// the two tables of four {competition, value} pairs (0 when not there), and the context id 46. Returns the contexts.
support::supportPinataCompetitionSessionContexts_s* meSetupSessionContext(Manager* inst) {
  struct Pair {
    uint32_t competition;
    uint32_t value;
  };
  static constexpr Pair kGameTypes[4] = {{0, 0}, {1, 1}, {2, 1}, {3, 0}};  // 0x82BA612C
  static constexpr Pair kModes[4] = {{0, 2}, {1, 3}, {2, 4}, {3, 0}};      // 0x82BA614C
  constexpr uint32_t kContextId = 46;
  const auto lookUp = [inst](const Pair (&table)[4]) {
    for (const Pair& pair : table) {
      if (pair.competition == inst->competition) {
        return pair.value;
      }
    }
    return 0u;
  };
  support::supportPinataCompetitionSessionContexts_s* const contexts = &support::supportPinataCompetitionGetWorkspace()->contexts;
  contexts->set = 1;
  contexts->gameType = lookUp(kGameTypes);
  const uint32_t mode = lookUp(kModes);
  contexts->contextId = kContextId;
  contexts->mode = mode;
  return contexts;
}
DETIP_NATIVE(sub_823AF5B0, meSetupSessionContext);

// The live session instance of a session key (101 is the current one).
live::liveSessionInst_s* LiveSessionOfKey(uint32_t key) {
  constexpr uint32_t kKeyCurrent = 101;
  return key == kKeyCurrent ? live::liveSessionsGetCurrent() : live::liveSessionsGetInstanceSlot(key)->get();
}

// meCompeteCreate(inst): the competition's live session created and begun: its contexts set up, the game's session
// filled (key 1, the competition's kind, the hosting user, or the local user group's when the manager names none), the
// player stat 9293 set, the instance made current and begun when it may start (three private slots unless the manager
// asked for public ones), then its mode set; the manager waits (mode 6).
void meCompeteCreate(Manager* inst) {
  constexpr uint32_t kStatCompeting = 9293;
  constexpr uint8_t kKeyCompetition = 1;
  constexpr uint32_t kModeWaiting = 6;
  const uint32_t kind = support::supportPinataCompetitionGetWorkspace()->kind;  // read before meSetupSessionContext, as the original
  support::supportPinataCompetitionSessionContexts_s* const contexts = meSetupSessionContext(inst);
  const uint32_t privateSlots = inst->publicSlots == 0 ? 3u : 0u;
  const uint32_t userId = inst->user;
  const uint32_t user = static_cast<int32_t>(userId) == -1 ? live::liveUserGroupGetLocal() : userId;
  game::gameLiveSession_s* const session = game::gameLiveSessionGetCompetition();
  session->user = user;
  session->network = kind;
  session->key = kKeyCompetition;
  session->kind = 1;
  session->checkPending = 0;
  session->booted = 0;
  session->value = 0xFFFFFFFFu;
  session->timerA = 0.0f;
  session->timerB = 0.0f;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatCompeting);
  session->invite = 0;
  const uint32_t sessionKind = session->kind;
  uint32_t gameMode = 0;
  if (sessionKind < 1) {
    gameMode = 1798;
  } else if (sessionKind == 1) {
    gameMode = 1838;
  }
  const uint32_t key = session->key;
  const uint32_t competitionKind = session->network;
  const uint32_t hostUser = session->user;
  live::liveSessionInstCreate(live::liveSessionsGetInstanceSlot(key), key, competitionKind);
  *static_cast<uint32_t*>(ds::dsList2Insert(live::liveSessionsGetKeys())) = key;
  live::liveSessionInstUpdateCurrent(0);
  live::liveSessionInst_s* const instance = live::liveSessionsGetInstanceSlot(key)->get();
  const uint32_t canStart = live::liveSessionInstCanStartSession(hostUser, live::liveSessionInstGetKind(instance));
  if (static_cast<int32_t>(obj::objNetSyncCanSync(canStart)) >= 0) {
    live::liveSessionInstBegin(instance, 1, gameMode, 0, 4 - privateSlots, privateSlots, contexts);
  }
  game::gameLiveSessionSetMode(session, 1);
  const uint32_t sessionKey = session->key;
  session->session = LiveSessionOfKey(sessionKey);
  live::liveSessionInstSetCompetition(LiveSessionOfKey(sessionKey), 1);
  if (session->key == kKeyCompetition) {
    uint32_t* const flags = live::liveMsgsInboxGetSessionFlags();
    *flags |= 2;
  }
  meSetManagerMode(inst, kModeWaiting);
}
DETIP_NATIVE(sub_823AF3C8, meCompeteCreate);

}  // namespace

// competitionRace2TrackItemCreate(item, scale, pos, lane, distance) (name proposed): a race track item (tag 870)
// spawned at `pos` with a random yaw of -180 to 180 degrees and the given scale, its garden budget exception set and
// cleared around the spawn, both times marked for net sync; the lane and distance kept. (The original's second and
// fourth arguments are not read.)
void competitionRace2TrackItemCreate(competitionRace2TrackItem_s* item, float scale, const ml::mlVec* pos, uint32_t lane, uint32_t distance) {
  constexpr int32_t kTagTrackItem = 870;
  constexpr int32_t kClassFence = 46;
  constexpr uint32_t kTrackItemFlags = 16;
  constexpr float kFullTurn = std::bit_cast<float>(0x43B40000u);          // 0x82161460: 360.0
  constexpr float kHalfTurn = std::bit_cast<float>(0x43340000u);          // 0x82161498: 180.0
  app::appScene_s* const scene = item->race->base.scene;
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const float unit = ml::mlRndInstStepOneToTwo(seed) - 1.0f;
  const float yaw = (unit * kFullTurn - kHalfTurn) * ml::kDegreesToRadians;
  ml::mlRot_s rot{0.0f, yaw, 0.0f};
  const int32_t classified = support::supportPinataTagClassify(kTagTrackItem);
  garden::gardenBudgetSetException(kTagTrackItem, classified);
  // The item's kind is what gardenBudgetSetException hands back in r3: the tag it was given.
  item->kind = kTagTrackItem;
  // supportPinataCreateGeneralEx reads f2 too: 1.0, still there from the random draw (the two calls before keep it).
  avatar::avatarInst_s* const avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, pos, &rot, kTagTrackItem, nullptr, kTrackItemFlags, scale, 1.0f);
  item->avatar = avatar;
  if (avatar != nullptr) {
    obj::objInst_s* const object = &avatar->objectInstance;
    object->_netsync.properties |= 1u;
    object->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(object);
  }
  garden::gardenBudgetSetException(1, kClassFence);
  avatar::avatarInst_s* const spawned = item->avatar;
  if (spawned != nullptr) {
    obj::objInst_s* const object = &spawned->objectInstance;
    object->_netsync.properties |= 1u;
    object->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(object);
  }
  item->distance = distance;
  item->lane = lane;
}
DETIP_NATIVE(sub_823AF6C0, competitionRace2TrackItemCreate);

// entitySceneControlPinataCompetitionManagerClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataCompetitionManagerClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstManagerTick>;
  });
}
DETIP_NATIVE(sub_823AEB38, entitySceneControlPinataCompetitionManagerClassFuncGet);

// The manager's getter handed to the class table (native only, unmarked).
void entitySceneControlPinataCompetitionManagerInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataCompetitionManager, entitySceneControlPinataCompetitionManagerClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
