// entity_scenecontrol_pinata_competitionlobby2, native: the pinata competition lobby scene controller: the lobby's
// camera, its ui scene and its tune.

#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionlobby2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/support/support_pinata_competition.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Lobby = entitySceneControlPinataCompetitionLobby2Inst_s;
using LobbyParams = entitySceneControlPinataCompetitionLobby2Params_s;

constexpr uint32_t kSceneLobby = 92;  // the lobby's ui scene
constexpr float kFullVolume = 1.0f;   // 0x8215C734

// The lobby's tune pushed on the scene's stream stack at full volume.
void PushTune(Lobby* inst) {
  inst->tuneRef = scene::sceneStreamStackPushTune(app::appSceneGetStreams(inst->base.scene), &inst->tune, kFullVolume, 0);
}

// The lobby's tune taken off the stream stack (when one plays) and forgotten.
void PopTune(Lobby* inst) {
  if (inst->tuneRef == -1) {
    return;
  }
  scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(inst->base.scene);
  if (scene::sceneStreamGetTuneCount(streams) != 0) {
    scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
  }
  inst->tuneRef = -1;
}

// meGetSize(sizeInfo): the lobby's instance and parameter sizes (296 and 216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Lobby, LobbyParams>(sizeInfo);
}
DETIP_NATIVE(sub_823AE7D0, meGetSize);

// meInstConstruct(inst, params): the lobby's camera made the view, no tune pushed, the lobby's tune from the params.
// Always 1.
int32_t meInstConstruct(Lobby* inst, const LobbyParams* params, [[maybe_unused]] int32_t isSerialising) {
  cam::camVirtInit(&inst->camera, "scenecontroller", 1);
  cam::camManConnect(0, &inst->camera);
  cam::camManSetCameraViewX(0, "scenecontroller");
  inst->tuneRef = -1;
  inst->displayScene = 0;
  inst->tune = params->tune;
  return 1;
}
DETIP_NATIVE(sub_823AE870, meInstConstruct);

// meInstDestruct(inst): the lobby's camera disconnected.
void meInstDestruct(Lobby* inst) {
  cam::camManDisconnect(&inst->camera);
}
DETIP_NATIVE(sub_823AE8E0, meInstDestruct);

// meInstMessage(inst, msg): the controller starting (163) starts the live controller, asks for the lobby scene on the
// next tick and plays the lobby's tune; leaving (167 and 181) stops the tune, coming back (182) plays it again. Then the
// scene controller's handling.
void meInstMessage(Lobby* inst, obj::objMsg_s* msg) {
  switch (static_cast<int32_t>(msg->id)) {
    case 163:
      support::supportPinataMsg_Send_StartLiveController();
      inst->displayScene = 1;
      PushTune(inst);
      break;
    case 167:
    case 181:
      PopTune(inst);
      break;
    case 182:
      PushTune(inst);
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823AE8E8, meInstMessage);

// meDisplayLobbyScene(inst): the lobby's ui scene opened for the signed in user with the competition's lobby state (its
// third word then cleared to -1) and whether nothing is going on (no state and no active live session), kept as its
// handle.
void meDisplayLobbyScene(Lobby* inst) {
  support::supportPinataCompetitionWorkspace_s* const competition = support::supportPinataCompetitionGetWorkspace();
  competitionLobbySceneData_s data{};
  const uint32_t first = competition->state;
  const uint32_t third = competition->lobbyState2;
  const uint32_t second = competition->lobbyState1;
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  data.state = first;
  data.lobbyState2 = third;
  data.lobbyState1 = second;
  competition->lobbyState2 = 0xFFFFFFFFu;
  data.user = static_cast<uint8_t>(user);
  const bool idle = first == 0 && second == 0 && live::liveSessionInstIsActive(1) == 0;
  data.idle = idle ? 1u : 0u;
  inst->lobbyScene = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kSceneLobby, &data, 255, inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
}
DETIP_NATIVE(sub_823AEA58, meDisplayLobbyScene);

// meInstTick(inst): the lobby scene shown when it was asked for, then the presence of the active player.
void meInstTick(Lobby* inst) {
  if (inst->displayScene != 0) {
    meDisplayLobbyScene(inst);
    inst->displayScene = 0;
  }
  player::playerTickPresenceOfActivePlayer();
}
DETIP_NATIVE(sub_823AEA10, meInstTick);

}  // namespace

// entitySceneControlPinataCompetitionLobby2ClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataCompetitionLobby2ClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823AE7E8, entitySceneControlPinataCompetitionLobby2ClassFuncGet);

// The lobby's getter handed to the class table (native only, unmarked).
void entitySceneControlPinataCompetitionLobby2Install() {
  obj::objDefSetClassFuncGet(kDefIdPinataCompetitionLobby2, entitySceneControlPinataCompetitionLobby2ClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
