// entity_scenecontrol_pinata_dummyplayer, native: the pinata dummy player scene controller: a stand in player for the
// tutorial and the just for fun demo, which opens the loading border once its value reaches the demo's limit.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dummyplayer.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgActivate = 7;
constexpr int32_t kTagLeafos = 159;
constexpr float kSecondsPerMinute = 60.0f;  // 0x821611C0

// The settings words the dummy and the local player share (the offsets in the player's settings, +7792 of a player),
// in the original's order.
constexpr uint32_t kSharedSettings[] = {20, 16, 8, 12};
constexpr uint32_t kSettingDifficulty = 716;  // also copied when the dummy is made

// The shared settings copied from one player to another.
void CopySharedSettings(player::playerInst_s* to, player::playerInst_s* from) {
  for (const uint32_t offset : kSharedSettings) {
    *player::playerInstSettingsWord(to, offset) = *player::playerInstSettingsWord(from, offset);
  }
}

// meGetSize(sizeInfo): an instance and its parameters (176 and 216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataDummyPlayerInst_s, entitySceneControlPinataDummyPlayerParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823C8540, meGetSize);

// meInstTick(inst): once the dummy player's pinata seconds played, over the garden clock's time scale (real seconds),
// reach the limit, the loading border opens, once.
void meInstTick(entitySceneControlPinataDummyPlayerInst_s* inst) {
  if (inst->borderOpened != 0) {
    return;
  }
  player::playerInst_s* const player = inst->dummyPlayer;
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  const float limit = inst->justForFunDemoTimeoutSecs;
  const float value = player::playerInstGetDemoValue(player) / pinata::pinataClockStateGetTimeScale(garden::gardenMainGetClock(garden));
  if (value < limit) {
    return;
  }
  ui::uiGameOpenLoadingBorder();
  inst->borderOpened = 1;
}
DETIP_NATIVE(sub_823C8780, meInstTick);

// meInstMessage(inst, msg): on message 7 the dummy player becomes the tutorial player and the high scores are assessed
// again; then the scene controller's handling.
void meInstMessage(entitySceneControlPinataDummyPlayerInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgActivate) {
    player::playerInstSetTutorialPlayer(inst->dummyPlayer);
    player::playerMainReassessHighScores();
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823C87E8, meInstMessage);

// entitySceneControlPinataDummyPlayer_meInstDestruct(inst): the dummy player's shared settings handed to the local
// player, the dummy freed and no longer the tutorial's player, the high scores reassessed.
void meInstDestruct(entitySceneControlPinataDummyPlayerInst_s* inst) {
  player::playerInst_s* const dummy = inst->dummyPlayer;
  if (dummy == nullptr) {
    return;
  }
  player::playerInst_s* const local = player::playerInstGetLocalPlayer();
  if (local != nullptr) {
    CopySharedSettings(local, dummy);
  }
  player::playerInstFree(inst->dummyPlayer);
  inst->dummyPlayer = nullptr;
  player::playerInstSetTutorialPlayer(nullptr);
  player::playerMainReassessHighScores();
}
DETIP_NATIVE(sub_823C86F0, meInstDestruct);

// entitySceneControlPinataDummyPlayer_meInstConstruct(inst, params, isSerialising): only in the tutorial or just for
// fun mode (else 0): a fresh dummy player on the local player's pad with its settings, its time from the parameters
// in minutes; the dummy becomes the tutorial's player. 1.
int32_t meInstConstruct(entitySceneControlPinataDummyPlayerInst_s* inst, const entitySceneControlPinataDummyPlayerParams_s* params, int32_t isSerialising) {
  if (player::playerInstGetJustForFunFlag() == 0 && player::playerInstGetTutorialFlag() == 0) {
    return 0;
  }
  if (isSerialising == 0) {
    player::playerInst_s* const local = player::playerInstGetLocalPlayer();
    if (local != nullptr) {
      player::playerInst_s* const dummy = player::playerInstAlloc(player::playerInstGetPad(local), 1);
      inst->dummyPlayer = dummy;
      CopySharedSettings(dummy, local);
      *player::playerInstSettingsWord(dummy, kSettingDifficulty) = *player::playerInstSettingsWord(local, kSettingDifficulty);
    } else {
      inst->dummyPlayer = nullptr;
    }
    inst->justForFunDemoTimeoutSecs = params->timeoutMinutes * kSecondsPerMinute;
  }
  player::playerInst_s* const dummy = inst->dummyPlayer;
  inst->borderOpened = 0;
  if (dummy != nullptr) {
    player::playerInstSetTutorialPlayer(dummy);
    player::playerMainReassessHighScores();
  }
  return 1;
}
DETIP_NATIVE(sub_823C8618, meInstConstruct);

// entitySceneControlPinataDummyPlayerInst_Serialise(stream, inst): the dummy player as a pointed to structure (read:
// a fresh player when the stream has one; write: when there is one), on a read stream given the local player's shared
// settings again, then the demo's timeout. 1.
int32_t entitySceneControlPinataDummyPlayerInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDummyPlayerInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodePlayer = 0xFFFFB3DAu;  // playerInst_s (-19494)
  const char* const kNameDummyPlayer = "dummyPlayer";
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDummyPlayerInst_s));
  const bool reading = stream->streamType == kStreamRead || stream->streamType == kStreamReadStub;
  if (reading) {
    serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, kNodePlayer, kNameDummyPlayer, 1);
    if (node != nullptr) {
      auto* const player = static_cast<player::playerInst_s*>(gl::glMemAllocCleared(player::playerInstGetSize()));
      serialiseStreamReadBeginStructureX2(stream, node, player, kNameDummyPlayer, kNodePlayer);
      inst->dummyPlayer = player;
      player::playerInst_Serialise(stream, player);
      serialiseStreamRW_EndStructureX2(stream);
    }
  } else {
    player::playerInst_s* const player = inst->dummyPlayer;
    if (player != nullptr) {
      serialiseStreamWriteBeginStructureX(stream, player, kNameDummyPlayer, kNodePlayer, 1);
      player::playerInst_Serialise(stream, player);
      serialiseStreamRW_EndStructureX2(stream);
    }
  }
  if (stream->streamType == kStreamRead || stream->streamType == kStreamReadStub) {
    player::playerInst_s* const local = player::playerInstGetLocalPlayer();
    // The original writes through the dummy's settings without a test: with no dummy read it writes near guest
    // address 0. Natively a missing dummy is passed over.
    if (local != nullptr && inst->dummyPlayer != nullptr) {
      CopySharedSettings(inst->dummyPlayer, local);
    }
  }
  RWFloat(stream, &inst->justForFunDemoTimeoutSecs, "justForFunDemoTimeoutSecs");
  return 1;
}
DETIP_NATIVE(sub_823C8848, entitySceneControlPinataDummyPlayerInst_Serialise);

}  // namespace

// entitySceneControlPinataDummyPlayerClassFuncGet(): the class table, filled on the first call; the tick only while
// the Leafos tag (159) is not usable in just for fun mode.
obj::objFunc_s* entitySceneControlPinataDummyPlayerClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    if (support::supportPinataTagIsUsable(kTagLeafos) == 0 && player::playerInstGetJustForFunFlag() != 0) {
      funcs.tick = TickSlot<meInstTick>;
    }
  });
}
DETIP_NATIVE(sub_823C8558, entitySceneControlPinataDummyPlayerClassFuncGet);

void entitySceneControlPinataDummyPlayerInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataDummyPlayer, entitySceneControlPinataDummyPlayerClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataDummyPlayer), serialise::SerialiseFuncOf<entitySceneControlPinataDummyPlayerInst_s, entitySceneControlPinataDummyPlayerInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
