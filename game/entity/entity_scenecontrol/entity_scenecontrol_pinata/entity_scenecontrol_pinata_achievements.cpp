// entity_scenecontrol_pinata_achievements, native: the pinata achievements scene controller: the requirement of each
// of the 50 Live achievements opened, the saves checked as the signed in user's own, and each achievement whose
// requirement is met awarded once; and the accessory achievements an actor's worn accessories earn.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_misc_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_types.h"
#include "game/serialise/serialise.h"
#include "platform/platform_online.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataAchievementsInst_s;
using Params = entitySceneControlPinataAchievementsParams_s;

constexpr uint32_t kMsgInit = 163;
constexpr uint32_t kMsgRelease = 167;
constexpr uint32_t kMsgRestart = 173;

constexpr int32_t kTagAchievements = 73;  // supportPinataTag_e of the achievements
constexpr int32_t kRequirementNone = 1;   // an accessory achievement's empty requirement
constexpr int32_t kAccessoryPosSpecial = 12;  // the accessory position whose tag 1 rules the achievements out

constexpr float kWaitTime = 10.0f;   // 0x8210A9F4
constexpr float kWaitDone = 0.001f;  // 0x8204A4A0

constexpr uint32_t kStatAchievementFirst = 5538;  // the player stat of achievement 0

// The Live achievement id of each of the 50 (0x820E7408).
constexpr uint32_t kAchievementIds[kAchievementCount] = {11, 13, 14, 16, 17, 19, 21, 23, 27, 32, 33, 35, 36, 38, 50, 51, 52, 53, 54, 56, 57, 59, 71, 74, 78, 79, 80, 81, 88, 89, 90, 91, 92, 93, 94, 95, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118};

// The node types of the achievements' sub structure and of each runtime pointer in it.
constexpr uint32_t kNodeAchievements = 19;
constexpr uint32_t kNodeRuntime = 0xFFFF9C41u;  // -25535

int32_t meSetupAchievementsFileCheck(Inst* inst, uint32_t which);

// The pinata actor's own part of an actor (pinataactor_support.h's PinataActorOf; that header's pending declarations
// clash with this module's): after the actor's part, at its alignment.
pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize());
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// The overlapped call cleared.
void ClearOverlapped(Inst* inst) {
  gl::glMemClear1(&inst->overlapped, 0, sizeof(inst->overlapped));
}

// meGetSize(sizeInfo): an instance and its parameters (1512 and 856 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823A12F8, meGetSize);

// meInstConstruct(inst, params): no achievements in just for fun mode or when their tag is not usable (0); else the
// requirement lists and the achievements table named by the params. 1 on success.
int32_t meInstConstruct(Inst* inst, const Params* params, [[maybe_unused]] int32_t isSerialising) {
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 0;
  }
  if (support::supportPinataTagIsUsable(kTagAchievements) == 0) {
    return 0;
  }
  gl::glMemClear1(&inst->achievements, 0, sizeof(inst->achievements));
  gl::glMemClear1(inst->textureList, 0, sizeof(inst->textureList));
  inst->achievementsCount = 0;
  gl::glMemClear1(inst->achievementsTable, 0, sizeof(inst->achievementsTable));
  inst->mode = kAchievementsModeIdle;
  inst->achievements.wait = kWaitTime;
  for (uint32_t i = 0; i < kAchievementTextureLists; ++i) {
    std::memcpy(inst->textureList[i], params->textureList[i], kAchievementNameSize);
  }
  inst->achievementsCount = params->achievementsCount;
  std::memcpy(inst->achievementsTable, params->achievementsTable, kAchievementNameSize);
  return 1;
}
DETIP_NATIVE(sub_823A1398, meInstConstruct);

// meSetupAchievements(inst): the 50 requirement assets opened by the names in the first requirement list, and the 15
// accessory achievements copied from the table asset; both lists are closed again. The list asset's record is
// asset::assetMiscTexts_s (its names), the table's entitySceneControlPinataAccessoryAchievementTable_s.
void meSetupAchievements(Inst* inst) {
  const auto* const list = static_cast<const asset::assetMiscTexts_s*>(asset::assetManOpen(inst->textureList[0]));
  for (uint32_t i = 0; i < kAchievementCount; ++i) {
    inst->achievements.runtime[i] = static_cast<const requirements::reqAnimal_Structure_s*>(asset::assetManOpen(list->values[i].c_str()));
  }
  asset::assetManCloseData(list);
  const auto* const table = static_cast<const entitySceneControlPinataAccessoryAchievementTable_s*>(asset::assetManOpen(inst->achievementsTable));
  entitySceneControlPinataAccessoryAchievement_s* const achievements = entitySceneControlPinataAchievementsGetTable();
  for (uint32_t i = 0; i < kAccessoryAchievements; ++i) {
    achievements[i] = table->achievements[i];
  }
  asset::assetManCloseData(table);
}
DETIP_NATIVE(sub_823A1990, meSetupAchievements);

// meEntitySceneControllerAchievementsSetMode(inst, mode): the achievements' mode: leaving idle sets them up first and
// every change clears the pending overlapped call. Idle closes the 50 requirements, the two setup modes run their file
// check (a failed check goes on to the next mode), and the last waits 10 seconds.
void meEntitySceneControllerAchievementsSetMode(Inst* inst, uint32_t mode) {
  if (inst->mode == mode) {
    return;
  }
  do {
    if (inst->mode == kAchievementsModeIdle) {
      meSetupAchievements(inst);
    }
    ClearOverlapped(inst);
    inst->mode = mode;
    switch (mode) {
      case kAchievementsModeIdle:
        for (uint32_t i = 0; i < kAchievementCount; ++i) {
          asset::assetManCloseData(inst->achievements.runtime[i]);
        }
        return;
      case kAchievementsModeSetup:
        if (meSetupAchievementsFileCheck(inst, 0) != 0) {
          return;
        }
        mode = kAchievementsModeCheckFirst;
        break;
      case kAchievementsModeCheckFirst:
        if (meSetupAchievementsFileCheck(inst, 1) != 0) {
          return;
        }
        mode = kAchievementsModeCheckSecond;
        break;
      case kAchievementsModeCheckSecond:
        inst->achievements.wait = kWaitTime;
        return;
      default:
        return;
    }
  } while (inst->mode != mode);
}
DETIP_NATIVE(sub_823A1DD0, meEntitySceneControllerAchievementsSetMode);

// meInstDestruct(inst): back to idle, which closes the requirements.
void meInstDestruct(Inst* inst) {
  meEntitySceneControllerAchievementsSetMode(inst, kAchievementsModeIdle);
}
DETIP_NATIVE(sub_823A1480, meInstDestruct);

// meInstMessage(inst, msg): the init message sets the achievements up (once) and starts the first file check, the
// restart message sets them up again; a failed check moves on to the second. Release goes back to idle. Then the
// scene controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  bool check = false;
  if (id == kMsgInit) {
    const uint32_t mode = inst->mode;
    if (mode != kAchievementsModeSetup) {
      if (mode == kAchievementsModeIdle) {
        meSetupAchievements(inst);
      }
      ClearOverlapped(inst);
      inst->mode = kAchievementsModeSetup;
      check = true;
    }
  } else if (id == kMsgRelease) {
    meEntitySceneControllerAchievementsSetMode(inst, kAchievementsModeIdle);
  } else if (id == kMsgRestart) {
    inst->mode = kAchievementsModeIdle;
    meSetupAchievements(inst);
    ClearOverlapped(inst);
    inst->mode = kAchievementsModeSetup;
    check = true;
  }
  if (check && meSetupAchievementsFileCheck(inst, 0) == 0) {
    meEntitySceneControllerAchievementsSetMode(inst, kAchievementsModeCheckFirst);
  }
  scene::j__sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823A1488, meInstMessage);

// The inlined meEntitySceneControllerAchievementsSetMode up to its mode's own step: a change of mode sets the
// achievements up when they were idle and clears the overlapped call. False when the mode is already `mode`.
bool BeginMode(Inst* inst, uint32_t mode) {
  if (inst->mode == mode) {
    return false;
  }
  if (inst->mode == kAchievementsModeIdle) {
    meSetupAchievements(inst);
  }
  ClearOverlapped(inst);
  inst->mode = mode;
  return true;
}

// A file check that finished: its result kept; true while it is still pending (and nothing else happens).
bool FileCheckPending(Inst* inst) {
  if (inst->overlapped.internalLow == platform::kOverlappedPending) {
    return true;
  }
  uint32_t result = 0;
  inst->result = platform::GetOverlappedResult(&inst->overlapped, &result, 1);
  return false;
}

// The next of the 50 achievements whose player stat is not set yet whose requirement is met: the stat set, and the
// achievement queued for the user (the first free of its 15 pending slots, with the user's XUID); a write starts when
// none runs. Each check steps the index on; at most 50 checks, ending once as many unearned ones as the table has
// achievements were looked at.
void AwardAchievements(Inst* inst) {
  if (inst->achievementsCount == 0) {
    return;
  }
  uint32_t looked = 0;
  for (uint32_t checks = 0; checks < kAchievementCount; ++checks) {
    if (inst->achievements.currentCheckCount >= kAchievementCount) {
      inst->achievements.currentCheckCount %= kAchievementCount;
    }
    const uint32_t index = inst->achievements.currentCheckCount;
    const uint32_t stat = index + kStatAchievementFirst;
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, TutorialOrLocalPlayer()) == 0) {
      ++looked;
      garden::gardenMain_s* const garden = SceneGarden(inst->base.scene);
      if (requirements::requirementsMet(garden, inst->achievements.runtime[index], nullptr, 0, nullptr, nullptr) != 0) {
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
        const uint32_t user = live::liveUiSystemGetUser() & 0xFF;
        const uint32_t id = kAchievementIds[inst->achievements.currentCheckCount];
        if (achievement::achievementQueueAdd(user, id, platform::online::GetXuid(user)) && achievement::achievementQueueIsBusy(user) == 0) {
          achievement::meWriteNextAchievement(static_cast<uint8_t>(user));
        }
      }
    }
    ++inst->achievements.currentCheckCount;
    if (looked >= inst->achievementsCount) {
      return;
    }
  }
}

// entitySceneControlPinataAchievements_meInstTick(inst): with a player, the achievements' modes: the two file checks
// wait for their overlapped call and move on (to the second check, or to waiting 10 seconds) when the save is this
// user's, else are done; the wait counts down to awarding; awarding checks the achievements earned. Then the clock
// steps on and the net sync ticks.
void entitySceneControlPinataAchievements_meInstTick(Inst* inst) {
  if (TutorialOrLocalPlayer() != nullptr) {
    switch (inst->mode) {
      case kAchievementsModeSetup:
        if (FileCheckPending(inst)) {
          break;
        }
        if (inst->isCreator != 0) {
          if (BeginMode(inst, kAchievementsModeCheckFirst) && meSetupAchievementsFileCheck(inst, 1) == 0) {
            meEntitySceneControllerAchievementsSetMode(inst, kAchievementsModeCheckSecond);
          }
        } else {
          BeginMode(inst, kAchievementsModeDone);
        }
        break;
      case kAchievementsModeCheckFirst:
        if (FileCheckPending(inst)) {
          break;
        }
        if (inst->isCreator != 0) {
          if (BeginMode(inst, kAchievementsModeCheckSecond)) {
            inst->achievements.wait = kWaitTime;
          }
        } else {
          BeginMode(inst, kAchievementsModeDone);
        }
        break;
      case kAchievementsModeCheckSecond:
        scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->achievements.wait);
        if (inst->achievements.wait < kWaitDone) {
          BeginMode(inst, kAchievementsModeAward);
        }
        break;
      case kAchievementsModeAward:
        AwardAchievements(inst);
        break;
      default:
        break;
    }
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823A1568, entitySceneControlPinataAchievements_meInstTick);

// meEntitySceneControllerAchievementsSetupFileCheck(inst, which): the file check of save `which` (0 or 1) started:
// nothing (0) when the save is not in use; else its content copied in and the platform asked whether this user made
// it, overlapped. 1. (The original also copies the save's 512 byte display name into its frame, unused.)
int32_t meSetupAchievementsFileCheck(Inst* inst, uint32_t which) {
  const scene::scenePinataSavingUnit_s& save = scene::scenePinataSavingGetWorkspace()->units[which];
  if (save.hasContent == 0) {
    return 0;
  }
  const platform::ContentData_s* const content = &save.content;
  inst->content = *content;
  inst->result = platform::ContentGetCreator(live::liveUiSystemGetUser(), &inst->content, &inst->isCreator, nullptr, &inst->overlapped);
  return 1;
}
DETIP_NATIVE(sub_823A1ED8, meSetupAchievementsFileCheck);

// A structure begun (unregistered unless asked), its members, then its end; a failed begin clears it and fails the
// stream (the sub structure macro: the end is not checked).
template <typename T, typename Body>
void SubStructure(serialise::serialiseStream_s* stream, T* structure, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, structure, name, nodeType, registerPointer) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, structure, static_cast<uint32_t>(sizeof(T)));
}

// A member structure: begun, its members, ended; a failed begin or end clears it and fails the stream.
template <typename T, typename Body>
void Member(serialise::serialiseStream_s* stream, T* structure, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, structure, name, nodeType, registerPointer) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, structure, static_cast<uint32_t>(sizeof(T)));
}

}  // namespace

// entitySceneControlPinataAchievementsClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataAchievementsClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataAchievements_meInstTick>;
  });
}
DETIP_NATIVE(sub_823A1310, entitySceneControlPinataAchievementsClassFuncGet);

entitySceneControlPinataAccessoryAchievement_s* entitySceneControlPinataAchievementsGetTable() {
  static entitySceneControlPinataAccessoryAchievement_s* const table = NewArray<entitySceneControlPinataAccessoryAchievement_s>(kAccessoryAchievements);
  return table;
}

// entitySceneControlPinataAchievementsFindEarned(actor, sound, bonus, index): the first of the 15 accessory
// achievements whose requirements (up to 3 tags, 1 for none) are all worn by the actor, its index and its two words.
// The actor must wear 3 or 4 accessories, and with 4 the one at position 12 must not be of tag 1. 1 when one is
// found, else 0.
int32_t entitySceneControlPinataAchievementsFindEarned(avatar::avatarInst_s* actor, uint32_t* sound, int32_t* bonus, uint32_t* index) {
  pinataactor::pinataactorAccessories_s& workspace = PinataActorOf(actor)->accessoryWorkspace;
  ds::dsList_s* list = workspace.list;
  if (list == nullptr) {
    return 0;
  }
  const uint32_t worn = list->listSize;
  if (worn < 3 || worn > 4) {
    return 0;
  }
  if (worn == 4) {
    list = workspace.list;
    if (list == nullptr) {
      return 0;
    }
    uint8_t* block = list->base;
    uint8_t* const end = list->top;
    if (block >= end) {
      return 0;
    }
    while (reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block)->accessoryPos != kAccessoryPosSpecial) {
      block += list->blockSize;
      if (block >= end) {
        return 0;
      }
    }
    if (reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block)->tag == 1) {
      return 0;
    }
  }
  const entitySceneControlPinataAccessoryAchievement_s* const achievements = entitySceneControlPinataAchievementsGetTable();
  for (uint32_t i = 0; i < kAccessoryAchievements; ++i) {
    const entitySceneControlPinataAccessoryAchievement_s& entry = achievements[i];
    bool searched = false;
    bool missing = false;
    for (uint32_t j = 0; j < 3 && !missing; ++j) {
      const int32_t requirement = entry.requirements[j];
      if (requirement == kRequirementNone) {
        continue;
      }
      ds::dsList_s* const blocks = workspace.list;
      if (blocks == nullptr) {
        missing = true;
        break;
      }
      bool found = false;
      for (uint8_t* block = blocks->base; block < blocks->top.get(); block += blocks->blockSize) {
        if (reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block)->tag == requirement) {
          found = true;
          break;
        }
      }
      if (!found) {
        missing = true;
        break;
      }
      searched = true;
    }
    if (missing || !searched) {
      continue;
    }
    *index = i;
    *sound = entry.sound;
    *bonus = entry.bonus;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_823A1A60, entitySceneControlPinataAchievementsFindEarned);

// entitySceneControlPinataAchievementsWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// slotController.
int32_t entitySceneControlPinataAchievementsWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAchievementsWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAchievementsWorkspace_s));
  serialise::RWPointer(stream, &workspace->slotController, "slotController");
  return 1;
}
DETIP_NATIVE(sub_823A1D78, entitySceneControlPinataAchievementsWorkspace_Serialise);

// entitySceneControlPinataAchievementsInst_Serialise(stream, inst): the instance (1512 bytes on the guest): the
// achievements (208 bytes, an unregistered sub structure): their 50 runtime pointers as a loop of registered empty
// structures, then the check index. 1.
int32_t entitySceneControlPinataAchievementsInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  entitySceneControlPinataAchievementsList_s* const achievements = &inst->achievements;
  SubStructure(stream, achievements, "achievements", kNodeAchievements, 0, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAchievementsList_s));
    stream->isSerialisingLoop = 1;
    for (uint32_t i = 0; i < kAchievementCount; ++i) {
      Member(stream, &achievements->runtime[i], "runtime", kNodeRuntime, 1, [&] {
        serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(achievements->runtime[i]));
      });
    }
    stream->isSerialisingLoop = 0;
    serialise::RWInt(stream, &achievements->currentCheckCount, "currentCheckCount");
  });
  return 1;
}
DETIP_NATIVE(sub_823A1BA8, entitySceneControlPinataAchievementsInst_Serialise);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataAchievementsInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataAchievements, entitySceneControlPinataAchievementsClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataAchievements), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataAchievementsInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
