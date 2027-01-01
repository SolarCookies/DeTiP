#pragma once

// entity_scenecontrol_pinata_houseinterior_materoom, native: the pinata house interior mate room scene controller's
// structures (the room the mating cutscene plays in, its two animals dressed as the real ones). Field names come from
// entitySceneControlPinataHouseInteriorMateRoomInst_Serialise and its mate structure's serialiser.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_bedroom_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneStreamWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::entity::scenecontrol {

// The mate room's mating (40 bytes on the guest): the mating cutscene, where the stage stands, the romantic music cue
// and the delay after the cutscene.
struct entitySceneControlPinataHouseInteriorMateRoomInstMate_s {
  Ptr<cutscene::cutsceneStackNode_s> matingCutscene;  // +0x00
  ml::mlVec stagePos;                            // +0x04
  ml::mlRot_s stageRot;                          // +0x10
  uint32_t romanticMusicCue;                     // +0x1C an audio cue id, 0 for none
  uint32_t romanceTuneStarted;                   // +0x20
  float postCutsceneDelay;                       // +0x24
};

// entitySceneControlPinataHouseInteriorMateRoomInst_s: a mate room (648 bytes on the guest).
struct entitySceneControlPinataHouseInteriorMateRoomInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<scene::sceneStreamWorkspace_s> streamWorkspace;          // +0xA0 the room scene's streams
  uint32_t mode;                                               // +0xA4 1 once the mating ended
  int32_t animal0;                                             // +0xA8 the two animals' tags
  int32_t animal1;                                             // +0xAC
  Ptr<avatar::avatarInst_s> realAnimals[2];                    // +0xB0 the real animals the cutscene's actors copy
  cam::camVirt_s virtualCamera;                                // +0xB8
  uint32_t cameraConnected;                                    // +0x130
  Ptr<cutscene::cutsceneStackNode_s> roomCutsceneProps;             // +0x134
  entitySceneControlPinataHouseInteriorMateRoomInstMate_s mate;  // +0x138
  obj::gameIdComplete_s mateControllerUid;                     // +0x160
  uint8_t unknown_166[2];
  uint32_t cutscenePlaying;                                    // +0x168 the room is retextured
  Ptr<void> labelOverrides[2];                                 // +0x16C the actors' label textures
  entityScenePinataTextureVariant_s occupantVariants[2];       // +0x174
  uint8_t unknown_284[4];
};

// objMsgId 330: answered (+4 set to 1).
struct entitySceneControlPinataHouseInteriorMsgAnswer_s {
  obj::objMsg_s header;
  uint32_t answer;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataHouseInteriorMateRoomInstMate_s) == 40 && offsetof(entitySceneControlPinataHouseInteriorMateRoomInstMate_s, romanticMusicCue) == 0x1C);
static_assert(sizeof(entitySceneControlPinataHouseInteriorMateRoomInst_s) == 648 && offsetof(entitySceneControlPinataHouseInteriorMateRoomInst_s, virtualCamera) == 184 && offsetof(entitySceneControlPinataHouseInteriorMateRoomInst_s, cameraConnected) == 304);
static_assert(offsetof(entitySceneControlPinataHouseInteriorMateRoomInst_s, mate) == 312 && offsetof(entitySceneControlPinataHouseInteriorMateRoomInst_s, mateControllerUid) == 352 && offsetof(entitySceneControlPinataHouseInteriorMateRoomInst_s, labelOverrides) == 364);
static_assert(offsetof(entitySceneControlPinataHouseInteriorMateRoomInst_s, occupantVariants) == 372);
#endif

}  // namespace detip::native::entity::scenecontrol
