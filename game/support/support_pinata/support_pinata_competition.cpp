// support_pinata_competition, native: the online pinata competitions: joining one, the lobby's slots and the
// competitors' params, entering and leaving the lobby, the start, and the random seeds the members share.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/game_live/game_live_search_result.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionmanager_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_types.h"
#include "platform/platform_online.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// The labels of the competition scenes' asset refs.
constexpr char kLobbyRef[] = "competitionlobbyscene";      // 0x8213DC48
constexpr char kStartRefMode0[] = "competitionracescene";  // 0x8213DC60
constexpr char kStartRefMode1[] = "competitionshowscene";  // 0x8213DC78

constexpr uint32_t kMsgEnterLobby = 708;
constexpr uint32_t kMsgCompetitionStart = 705;

struct MsgEmpty_s {
  obj::objMsg_s head;
};

// The scene ids the lobby and the competition scenes are pushed with, and the states asked for.
constexpr int32_t kSceneIdLobby = 5;
constexpr int32_t kSceneIdCompetition = 6;
constexpr int32_t kSceneStateActive = 1;

// The pinata factory's kind of the competition's controller.
constexpr uint32_t kFactoryCompetition = 6;

// The session types of the competitions on offer, and the live sessions asked.
constexpr int32_t kSessionTypeRace = 1;
constexpr int32_t kSessionTypeShow = 2;
constexpr uint32_t kSessionCompetition = 1;
constexpr uint32_t kSessionKeyBox = 0;

// What a pinata needs to enter a competition: the player's competition stat, and of the session's members' keys.
constexpr uint32_t kStatCompetitions = 9119;
constexpr int32_t kLiveStateSignedIn = 2;
constexpr uint32_t kKindUnknown = 101;
constexpr uint32_t kKindDefault = 100;
constexpr uint32_t kSessionMembers = 4;
constexpr uint32_t kUserConnected = 1;
constexpr uint32_t kUserReady = 2;
constexpr int8_t kAllMembers = -1;

// The filter the competition's pinata count is given: cleared, it asks nothing.
constexpr scene::scenePinataSearchFlags_s kCountFilter = {0, 0, 0};

// The lobby slot of index i.
ui::uiCompetitionLobbySlot_s* LobbySlot(uint32_t index) {
  return ui::CompetitionLobbyGetSlot(supportPinataCompetitionGetWorkspace()->lobby, index);
}

// The session properties' mode set, the session timer restarted when it changes.
void SetSessionMode(int32_t mode) {
  if (game::gameLiveSessionIsActive(kSessionCompetition) == 0) {
    return;
  }
  game::gameLiveSession_s* const session = game::gameLiveSessionGetFull(kSessionCompetition);
  uint32_t* const current = game::gameLiveSessionGetJoinKind(session);
  if (*current != static_cast<uint32_t>(mode)) {
    *game::gameLiveSessionGetUpdateTimer(session) = 0.0f;
  }
  *current = static_cast<uint32_t>(mode);
}

// msg sent to every controller of the scene (each link's next read before its controller runs), then to the ui.
void SendToSceneControllers(app::appScene_s* scene, obj::objMsg_s* msg) {
  for (ds::dsLinkedListNode_s* node = FirstControllerNode(scene); node != nullptr;) {
    scene::sceneControlObjInst_s* const controller = ControllerOfNode(node);
    node = node->nextPtr;
    SendMsg(&controller->objInstance, msg);
  }
  ui::uiSystemMessageHandler(msg);
}

// gameAssetRefGetAid(label, aid) and the aid exists.
bool AidOfRefExists(const char* label, uint8_t* aid) {
  if (game::gameAssetRefGetAid(label, aid) == 0) {
    return false;
  }
  return asset::assetDbExists(aid) != 0;
}

}  // namespace

// supportPinataCompetitionGetWorkspace() (native only): the competition workspace, g_supportPinataCompetitionWorkspace
// on the guest (zero in the image).
supportPinataCompetitionWorkspace_s* supportPinataCompetitionGetWorkspace() {
  static supportPinataCompetitionWorkspace_s workspace = {};
  return &workspace;
}

// Whether a competition (or a join to one) is under way (+0x0C), and its mode (+0x10), which the border and the
// player read as the stage: nonzero past the first.
int32_t supportPinataCompetitionIsRunning() {
  return static_cast<int32_t>(supportPinataCompetitionGetWorkspace()->joining);
}

uint32_t supportPinataCompetitionGetStage() {
  return supportPinataCompetitionGetWorkspace()->mode;
}

// The workspace's lobby scene, null while no lobby is open (the lobby sets itself as it opens and clears it as it goes).
ui::uiCompetitionLobby_s* supportPinataCompetitionGetLobby() {
  return supportPinataCompetitionGetWorkspace()->lobby;
}

void supportPinataCompetitionSetLobby(ui::uiCompetitionLobby_s* lobby) {
  supportPinataCompetitionGetWorkspace()->lobby = lobby;
}

scene::sceneMultiplayerWorkspace_s* supportPinataCompetitionGetLobbyPads() {
  ui::uiCompetitionLobby_s* const lobby = supportPinataCompetitionGetWorkspace()->lobby;
  return lobby != nullptr ? &lobby->pads : nullptr;
}

// supportPinataCompetitionJoin(index): the search result at index joined, its join kind (+0x34 of its session info) the
// competition's session type, which picks mode 0 or 1; 0 for an index past the results or a session of another type.
// (The original reads the session info of a missing node through guest address 0; natively a missing result reads as
// closed, another type.)
uint32_t supportPinataCompetitionJoin(uint32_t index) {
  if (static_cast<int32_t>(index) >= *live::liveSearchResultsGetCount()) {
    return 0;
  }
  live::liveSearchResultsUnit_s* node = live::liveSearchResultsGetFirst();
  for (int32_t i = 0; node != nullptr && i != static_cast<int32_t>(index); ++i) {
    node = live::liveSearchResultsUnitGetNext(node);
  }
  const int32_t type = static_cast<int32_t>(live::liveSearchResultGetJoinKind(live::liveSearchResultsUnitGetResult(node)));
  uint32_t mode = 0;
  if (type == kSessionTypeRace) {
    mode = 0;
  } else if (type == kSessionTypeShow) {
    mode = 1;
  } else {
    return 0;
  }
  supportPinataCompetitionWorkspace_s* const competition = supportPinataCompetitionGetWorkspace();
  competition->mode = mode;
  competition->joining = 1;
  game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  SetSessionMode(type);
  return 1;
}
DETIP_NATIVE(sub_82573E08, supportPinataCompetitionJoin);

// supportPinataCompetitionFillParams(slot, objParams): a competitor's params (a race's racer or a show's entrant, both
// entityAvatarPinataCompetitor's) filled from its lobby slot: its mode (the slot's avatar type), tag, pad, lobby user
// and slot, and the tag's default model. (The original closes the stats unit without a null check.)
void supportPinataCompetitionFillParams(uint32_t slot, obj::objParams_s* params) {
  uint8_t aid[obj::kAidSize];
  const uint32_t mode = static_cast<uint32_t>(ui::XuiCompetitionLobbySlot__GetAvatarType(LobbySlot(slot)));
  const int32_t tag = ui::CompetitionLobbySlotGetTag(LobbySlot(slot));
  const uint32_t pad = ui::CompetitionLobbySlotGetUser(LobbySlot(slot));
  const uint8_t user = static_cast<uint8_t>(ui::CompetitionLobbySlotGetPlayer(LobbySlot(slot)));
  entity::entityAvatarPinataCompetitorParamsSetLobbySlot(params, mode, tag, pad, user, slot);
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  stats::statsCommonGetDefaultModelAid(tag, aid);
  unit->refCount -= 1;
  uint8_t* const modelAid = reinterpret_cast<avatar::avatarParams_s*>(params)->modelAid;
  if (modelAid != aid) {
    for (uint32_t i = 0; i < obj::kAidSize; ++i) {
      modelAid[i] = aid[i];
    }
  }
}
DETIP_NATIVE(sub_82573EF8, supportPinataCompetitionFillParams);

// supportPinataCompetitionEnterLobby(): the enter lobby message (708) sent to the active scene and the ui, and the lobby
// scene pushed unless it is already up. 0 when the lobby's asset is missing.
uint32_t supportPinataCompetitionEnterLobby() {
  uint8_t aid[obj::kAidSize];
  char name[stats::kAidTextSize];
  const uint32_t ok = AidOfRefExists(kLobbyRef, aid) ? 1u : 0u;
  MsgEmpty_s msg = MakeMsg<MsgEmpty_s>(kMsgEnterLobby);
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneStateActive);
  if (scene != nullptr) {
    scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
    SendToSceneControllers(scene, &msg.head);
  }
  ui::uiSystemMessageHandler(&msg);
  if (ok == 0) {
    return 0;
  }
  app::appScene_s* const parent = app::appSceneGetActiveScene();
  for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitState(unit) == 0 && app::appSceneWorkspaceGetUnitType(unit) == kSceneIdLobby) {
      return ok;
    }
  }
  asset::assetDbFindByHash(name, aid);
  app::appScenePush(parent, name, kSceneIdLobby, 1, 0, 1, 0);
  return ok;
}
DETIP_NATIVE(sub_82573FE8, supportPinataCompetitionEnterLobby);

// supportPinataCompetitionStart(): the competition started: the start message sent on, the competition scene of the
// mode pushed. 0 when the mode's scene asset is missing. (The original pushes the scene of an aid it never read for a
// mode above 1; natively that aid is cleared.)
uint32_t supportPinataCompetitionStart() {
  uint8_t aid[obj::kAidSize] = {};
  char name[stats::kAidTextSize];
  app::appScene_s* const parent = app::appSceneGetActiveScene();
  supportPinataMsg_Send_CompetitionStart();
  const uint32_t mode = supportPinataCompetitionGetWorkspace()->mode;
  if (mode < 1) {
    if (!AidOfRefExists(kStartRefMode0, aid)) {
      return 0;
    }
  } else if (mode == 1) {
    if (!AidOfRefExists(kStartRefMode1, aid)) {
      return 0;
    }
  }
  MsgEmpty_s msg = MakeMsg<MsgEmpty_s>(kMsgCompetitionStart);
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneIdLobby);
  if (scene != nullptr) {
    SendToSceneControllers(scene, &msg.head);
  }
  asset::assetDbFindByHash(name, aid);
  app::appScenePush(parent, name, kSceneIdCompetition, 1, 0, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_82574140, supportPinataCompetitionStart);

// supportPinataCompetitionSetup(hosting, joining, user, avatar, parentScene, invite): the competition's manager made
// by the avatar's scene's pinata factory, owned by the avatar (the star menu's target), with the setup kept in the
// competition workspace.
void supportPinataCompetitionSetup(uint32_t hosting, uint32_t joining, uint32_t user, avatar::avatarInst_s* avatar, uint32_t parentScene, uint32_t invite) {
  entity::scenecontrol::entitySceneControlPinataFactoryInst_s* const factory = static_cast<entity::scenecontrol::entitySceneControlPinataFactoryInst_s*>(avatar->scene->game->controllers.get());
  if (factory == nullptr) {
    return;
  }
  obj::objParams_s* const params = entity::scenecontrol::entitySceneControlPinataFactoryGetParams(factory, kFactoryCompetition);
  entity::scenecontrol::entitySceneControlPinataCompetitionManagerParams_s* const manager = entity::scenecontrol::CompetitionManagerParamsOf(params);
  manager->hosting = hosting;
  manager->joining = joining;
  manager->owner = avatar;
  manager->user = user;
  manager->invited = 0;
  manager->parentScene = parentScene;
  supportPinataCompetitionWorkspace_s* const competition = supportPinataCompetitionGetWorkspace();
  competition->state = hosting;
  competition->lobbyState1 = joining;
  competition->lobbyState2 = 0xFFFFFFFFu;
  competition->padLocked = 0;
  competition->invite = invite;
  if (invite != 0) {
    competition->kind = 2;
  }
  scene::sceneControlObjInst_s* const inst = reinterpret_cast<scene::sceneControlObjInst_s*>(entity::scenecontrol::entitySceneControlPinataFactoryAddNewObject(factory, params, kFactoryCompetition));
  gl::glMemFree(params);
  competition->manager = inst;
}
DETIP_NATIVE(sub_825742A8, supportPinataCompetitionSetup);

// supportPinataCompetitionExitLobby(scene, toFrontend): the lobby left: its scene popped, the game session shut down,
// optionally back to the frontend, the lent pinata given back and the competition's controller removed.
void supportPinataCompetitionExitLobby(app::appScene_s* scene, uint32_t toFrontend) {
  if (scene != nullptr) {
    for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
      if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
        if (app::appSceneWorkspaceGetUnitInUse(unit) != 0) {
          app::appScenePop(scene, 0);
        }
        break;
      }
    }
  }
  if (live::liveSessionInstIsActive(kSessionCompetition) != 0 && game::gameLiveSessionIsActive(kSessionCompetition) != 0) {
    game::gameLiveSessionShutdown(kSessionCompetition);
  }
  if (toFrontend != 0) {
    ui::uiGameGotoFrontendEx(0);
  }
  supportPinataCompetitionWorkspace_s* const competition = supportPinataCompetitionGetWorkspace();
  const int32_t locked = static_cast<int32_t>(competition->padLocked);
  competition->mode = 0;
  competition->joining = 0;
  if (locked != 0) {
    competition->padLocked = 0;
    *pad::padManagerGetPushCount() -= 1;
  }
  game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  if (scene::sceneControlObjInst_s* const inst = competition->manager; inst != nullptr) {
    scene::sceneControlRemoveInst(inst);
    competition->manager = nullptr;
  }
}
DETIP_NATIVE(sub_82574368, supportPinataCompetitionExitLobby);

// supportPinataCompetitionGetGameModeFromType(type): the competition's mode set and the session's mode (1, 2 or 3 by
// type) passed on to the game session.
void supportPinataCompetitionGetGameModeFromType(uint32_t type) {
  supportPinataCompetitionGetWorkspace()->mode = type;
  int32_t mode = 3;
  if (type < 1) {
    mode = 1;
  } else if (type == 1) {
    mode = 2;
  }
  SetSessionMode(mode);
}
DETIP_NATIVE(sub_82574478, supportPinataCompetitionGetGameModeFromType);

// supportPinataCompetitionGetRandomNumberSeeds(member, seeds): the lobby's random seeds for a member, or (member -1) for
// every connected and ready member in turn. Stage 1 passes the seeds value itself on to CompetitionLobby_meSetUserValue
// (its callers hand a word: 1, 0 or the value a message carried); this definition still takes it by address until the
// UI and scene control callers pass the value (docs/native_consolidation.md), null standing for 0.
void supportPinataCompetitionGetRandomNumberSeeds(uint32_t member, uint32_t* seeds) {
  ui::uiCompetitionLobby_s* const lobby = supportPinataCompetitionGetWorkspace()->lobby;
  const uint32_t value = seeds != nullptr ? *seeds : 0;
  if (static_cast<int8_t>(member) != kAllMembers) {
    ui::CompetitionLobby_meSetUserValue(lobby, member, value);
    return;
  }
  for (int32_t i = 0; i < static_cast<int32_t>(kSessionMembers); ++i) {
    live::liveSessionGroup_s* const members = live::liveSessionInstGetGroup(kSessionCompetition);
    if (members == nullptr) {
      continue;
    }
    live::liveSessionUser_s* const user = live::liveSessionGroupGetUser(members, i);
    if (user == nullptr) {
      continue;
    }
    const uint32_t flags = *live::liveSessionUserGetFlags(user);
    if ((flags & kUserConnected) == 0 || (flags & kUserReady) == 0) {
      continue;
    }
    ui::CompetitionLobby_meSetUserValue(lobby, live::liveSessionUserGetSeedKey(user), value);
  }
}
DETIP_NATIVE(sub_825744F8, supportPinataCompetitionGetRandomNumberSeeds);

// meGetLobbySlotValueForMember(member) (name proposed): the value (+136) of the lobby slot of a session member, 0 when
// no slot holds the member.
uint32_t meGetLobbySlotValueForMember(uint32_t member) {
  ui::uiCompetitionLobby_s* const lobby = supportPinataCompetitionGetWorkspace()->lobby;
  if (lobby == nullptr) {
    return 0;
  }
  const int8_t wanted = static_cast<int8_t>(member);
  for (uint32_t i = 0; i < kCompetitionLobbySlots; ++i) {
    if (wanted == ui::CompetitionLobbySlotGetPlayer(ui::CompetitionLobbyGetSlot(lobby, i))) {
      ui::uiCompetitionLobbySlot_s* const slot = ui::CompetitionLobbyGetSlot(lobby, i);
      if (slot == nullptr) {
        return 0;
      }
      return ui::CompetitionLobbySlotGetValue(slot);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825745B0, meGetLobbySlotValueForMember);

// meCanEnterCompetition(avatar) (name proposed): nonzero when the current player may enter the avatar (a settled
// pinata) in a competition: the player has the stat, is online, every connected member owns the kind of the session's
// first member, and some pinata is in the scene.
uint32_t meCanEnterCompetition(avatar::avatarInst_s* avatar) {
  if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCompetitions, player::playerInstGetCurrentPlayer()) == 0) {
    return 0;
  }
  if (avatar != nullptr) {
    const uint32_t state = avatar->_pinata.tagClass;
    if (state == 0 || state == 2) {
      actor::actorBodyInst_s* const body = BodyOf(avatar);
      if (body != nullptr && BodyFlag(body, kBodyFlagWantResident) == 0) {
        return 0;
      }
    }
  }
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (support::IsUserOnlineReady(user) == 0) {
    if (platform::online::GetSignInState(user) == platform::online::SignInState::kNotSignedIn) {
      return 0;
    }
    if (live::liveGetState() != kLiveStateSignedIn) {
      return 0;
    }
  }
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(kSessionKeyBox);
  if (session != nullptr) {
    if (live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetPlaying(session) != 0 && live::liveSessionInstGetEnding(session) == 0) {
      return 0;
    }
    live::liveSessionInst_s* const lobbyDetails = live::liveSessionsGetCurrentGroup();
    for (uint32_t i = 0; i < kSessionMembers; ++i) {
      live::liveSessionUser_s* const member = live::liveSessionInstGetMemberUser(session, static_cast<int32_t>(static_cast<int8_t>(i)));
      if (member == nullptr || (*live::liveSessionUserGetFlags(member) & kUserConnected) == 0) {
        continue;
      }
      uint32_t kind = live::liveSessionInstGetFirstMemberKey(session) & 0xFFu;
      if (kind == kKindUnknown) {
        kind = lobbyDetails == nullptr ? kKindDefault : (live::liveSessionInstGetKey(lobbyDetails) & 0xFFu);
      }
      if (*live::liveSessionUserGetInSession(member, kind & 0xFFu) == 0) {
        return 0;
      }
    }
  }
  const int32_t count = scene::scenePinataCount_meCountSceneObjects(1, 1, 0, &kCountFilter, 0, 1, 1, 0, 0, 0, 10, 1, 0, 0);
  return count != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82574620, meCanEnterCompetition);

}  // namespace detip::native::support
