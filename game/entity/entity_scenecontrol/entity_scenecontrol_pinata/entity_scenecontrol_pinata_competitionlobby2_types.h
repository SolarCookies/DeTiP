#pragma once

// entity_scenecontrol_pinata_competitionlobby2, native: the pinata competition lobby scene controller's instance (296
// bytes on the guest) and parameters (216), and the block its lobby scene opens with.

#include <cstddef>
#include <cstdint>

#include "game/cam/cam_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataCompetitionLobby2Params_s: the lobby's parameters: its tune.
struct entitySceneControlPinataCompetitionLobby2Params_s {
  scene::sceneControlObjParams_s base;
  uint32_t tune;                 // +0xD0 the lobby's tune's cue
  uint8_t unknown_D4[4];
};

// entitySceneControlPinataCompetitionLobby2Inst_s: the lobby's camera, its scene and its tune.
struct entitySceneControlPinataCompetitionLobby2Inst_s {
  scene::sceneControlObjInst_s base;
  cam::camVirt_s camera;         // +0xA0
  uint32_t lobbyScene;           // +0x118 the open lobby scene's handle
  int32_t displayScene;          // +0x11C nonzero: the lobby scene is shown on the next tick
  uint32_t tune;                 // +0x120 the lobby's tune, from the params
  int32_t tuneRef;               // +0x124 the pushed tune on the stream stack, -1 for none
};

// The block the lobby scene opens with (20 bytes in the original's frame): the competition's lobby state, the signed in
// user and whether nothing is going on.
struct competitionLobbySceneData_s {
  uint32_t state;
  uint32_t lobbyState1;
  uint32_t lobbyState2;
  uint8_t user;
  uint8_t unknown_0D[3];
  uint32_t idle;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataCompetitionLobby2Params_s) == 216 && offsetof(entitySceneControlPinataCompetitionLobby2Params_s, tune) == 208);
static_assert(sizeof(entitySceneControlPinataCompetitionLobby2Inst_s) == 296 && offsetof(entitySceneControlPinataCompetitionLobby2Inst_s, lobbyScene) == 0x118 && offsetof(entitySceneControlPinataCompetitionLobby2Inst_s, tuneRef) == 0x124);
static_assert(sizeof(competitionLobbySceneData_s) == 20);
#endif

}  // namespace detip::native::entity::scenecontrol
