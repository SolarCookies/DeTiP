// entity_scenecontrol_pinata_script, native: the pinata script scene controller: the tutorial's script and the
// scripts queued for the scene, ticked each frame, the avatars they refer to kept across a save, and the messages that
// start, pause and release them.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_script.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatascript/pinatascript_inst.h"
#include "game/pinatascript/pinatascript_main.h"
#include "game/pinatascript/pinatascript_reflist/pinatascript_reflist_inst.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

namespace {

// The scripts queued for the next scene and the tutorial's start flag (0x83DBDC34 to 0x83DBDC8C on the guest).
constexpr uint32_t kQueuedScriptsMax = 10;

struct QueuedScripts {
  int32_t startTutorial;
  uint8_t aids[kQueuedScriptsMax][obj::kAidSize];
  uint32_t count;
};

QueuedScripts queuedScripts;

}  // namespace

uint8_t* entitySceneControlPinataScriptGetQueuedScriptAid(uint32_t index) {
  return queuedScripts.aids[index];
}

uint32_t* entitySceneControlPinataScriptGetQueuedScriptCount() {
  return &queuedScripts.count;
}

int32_t* entitySceneControlPinataScriptGetStartTutorial() {
  return &queuedScripts.startTutorial;
}

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataScriptInst_s;
using ScriptPtr = Ptr<pinatascript::pinatascriptInst_s>;

// The node types of the runtime's members and of the runtime in the instance.
constexpr uint32_t kNodeScriptPosition = 0xFFFFA411u;  // -23535
constexpr uint32_t kNodeAvatarList = 0xFFFFA413u;      // -23533
constexpr uint32_t kNodeRuntime = 0xFFFF9C5Du;         // -25507

constexpr uint32_t kStatStartCamSeen = 9150;

// The messages the controller handles, and what they carry.
constexpr uint32_t kMsgLoaded = 7;
constexpr uint32_t kMsgYoink = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgRelease = 167;
constexpr uint32_t kMsgYoinkSecond = 316;
constexpr uint32_t kMsgYoinkThird = 317;
constexpr uint32_t kMsgPause = 654;
constexpr uint32_t kMsgStartScript = 655;
constexpr uint32_t kMsgRemoveAlert = 658;

struct MsgAvatar {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

struct MsgAlert {
  obj::objMsg_s header;
  uint32_t alert;
};

// The script a block of the started scripts holds.
ScriptPtr& ScriptOf(void* block) {
  return *static_cast<ScriptPtr*>(block);
}

// meGetSize(sizeInfo): an instance and its parameters (232 and 208 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823FCF58, meGetSize);

// meInstConstruct(inst, params, isSerialising): no script yet, a new list for the scripts started; a new controller
// also gets its avatar list and an unset script position. Always 1.
int32_t meInstConstruct(Inst* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, int32_t isSerialising) {
  inst->script = nullptr;
  inst->ticked = 0;
  auto* const list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, sizeof(ScriptPtr), 10, 0);
  inst->scripts = list;
  if (isSerialising == 0) {
    inst->runtime.scriptPosition.bytes[0] = 0;
    ds::dsList2ConstructX(&inst->runtime.avatarList.list, sizeof(pinatascript::pinatascriptReflistEntry_s), 10, 0);
    inst->runtime.avatarList.itemSize = sizeof(pinatascript::pinatascriptRefItem_s);
  }
  return 1;
}
DETIP_NATIVE(sub_823FD008, meInstConstruct);

// meInstDraw(inst): the tutorial script's cutscene, when there is one, drawn.
void meInstDraw(Inst* inst, [[maybe_unused]] uint32_t drawParams) {
  pinatascript::pinatascriptInst_s* const script = inst->script;
  if (script == nullptr) {
    return;
  }
  cutscene::cutsceneStackNode_s* const cutscene = pinatascript::pinatascriptInstGetCutscene(script);
  if (cutscene == nullptr) {
    return;
  }
  cutscene::cutsceneInstDraw(cutscene, 0);
}
DETIP_NATIVE(sub_823FD918, meInstDraw);

// meInitTutorialScript(inst): the tutorial's start script ("startGameScript") started for the controller.
void meInitTutorialScript(Inst* inst) {
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAid("startGameScript", aid);
  inst->script = pinatascript::pinatascriptInstInitEx(aid, inst->base.scene, inst, &inst->runtime.avatarList, 0, nullptr, nullptr);
}
DETIP_NATIVE(sub_823FDA50, meInitTutorialScript);

// meInstDestruct(inst): the queued scripts' count cleared; the started scripts released from the last on and the list
// freed; the runtime's avatar list cleared and destructed.
void meInstDestruct(Inst* inst) {
  *entity::entitySceneControlPinataScriptGetQueuedScriptCount() = 0;
  while (inst->scripts->top.get() != inst->scripts->base.get()) {
    ds::dsList2_s* const scripts = inst->scripts;
    uint8_t* const last = scripts->top.get() - scripts->blockSize;
    pinatascript::pinatascriptInstRelease(ScriptOf(last));
    ScriptOf(last) = nullptr;
    List2RemoveBlock(inst->scripts, last);
  }
  ds::dsList2_s* const scripts = inst->scripts;
  ds::dsList2Destruct(scripts);
  gl::glMemFree(scripts);
  inst->scripts = nullptr;
  pinatascript::pinatascriptReflistInstClear(&inst->runtime.avatarList);
  ds::dsList2Destruct(&inst->runtime.avatarList.list);
}
DETIP_NATIVE(sub_823FD080, meInstDestruct);

// The start camera's bundles loaded and freed at once. The original loads them into a load unit in its frame that it
// never initialises; natively the unit is a fresh allocation, freed after.
void TouchStartCamBundles() {
  constexpr char kStartCamAid[] = "aid_cutscene_pinata_startcam";  // 0x82130F90, 29 bytes with its terminator
  char name[128];
  std::memcpy(name, kStartCamAid, sizeof(kStartCamAid));
  std::memset(name + sizeof(kStartCamAid), 0, sizeof(name) - sizeof(kStartCamAid));
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  auto* const unit = New<asset::assetDbPackageManagerLoadUnit_s>();
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 1, 0);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
  Delete(unit);
}

// entitySceneControlPinataScript_meInstTick(inst): with a player, on the first tick the start camera's bundles are
// touched (always without a script, else once the player's stat 9150 is set); the tutorial's script ticks, then every
// started script, a finished one released and taken out of the list. The controller has ticked. (The clock does not
// step.)
void entitySceneControlPinataScript_meInstTick(Inst* inst) {
  if (TutorialOrLocalPlayer() != nullptr) {
    if (inst->ticked == 0) {
      if (inst->script == nullptr || support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatStartCamSeen, TutorialOrLocalPlayer()) != 0) {
        TouchStartCamBundles();
      }
    }
    if (inst->script != nullptr) {
      pinatascript::pinatascriptInstTick(inst->script);
    }
    ds::dsList2_s* const scripts = inst->scripts;
    if (scripts->top.get() != scripts->base.get()) {
      uint8_t* entry = scripts->base;
      while (entry != inst->scripts->top.get()) {
        if (pinatascript::pinatascriptInstTick(ScriptOf(entry)) != 0) {
          pinatascript::pinatascriptInstRelease(ScriptOf(entry));
          ScriptOf(entry) = nullptr;
          ds::dsList2RemoveBlock(inst->scripts, entry);
        } else {
          entry += sizeof(ScriptPtr);
        }
      }
    }
  }
  inst->ticked = 1;
}
DETIP_NATIVE(sub_823FD7B0, entitySceneControlPinataScript_meInstTick);

}  // namespace

// entitySceneControlPinataScriptClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataScriptClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataScript_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataScript_meInstTick>;
    funcs.draw = DrawSlot<meInstDraw>;
  });
}
DETIP_NATIVE(sub_823FCF70, entitySceneControlPinataScriptClassFuncGet);

// entitySceneControlPinataScriptRuntime_Serialise(stream, runtime): the runtime (56 bytes on the guest):
// scriptPosition, avatarList.
int32_t entitySceneControlPinataScriptRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataScriptRuntime_s* runtime) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataScriptRuntime_s));
  serialise::RWStructure(stream, &runtime->scriptPosition, "scriptPosition", kNodeScriptPosition, 1, pinatascript::pinatascriptLabel_Serialise);
  serialise::RWStructure(stream, &runtime->avatarList, "avatarList", kNodeAvatarList, 1, pinatascript::pinatascriptReflistInst_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823FDB68, entitySceneControlPinataScriptRuntime_Serialise);

// entitySceneControlPinataScript_meEntitySceneControlPinataScriptYoinkAvatar(inst, avatar): an avatar taken away
// leaves the runtime's avatar list (by its game id, as an owner first, then as a plain entry).
void entitySceneControlPinataScript_meEntitySceneControlPinataScriptYoinkAvatar(Inst* inst, avatar::avatarInst_s* avatar) {
  pinatascript::pinatascriptRefItem_s key{};
  key.id = actor::AsObj(avatar)->_id.complete;
  key.value = 1;
  if (pinatascript::pinatascriptReflistInstRemoveEntryByItem(&inst->runtime.avatarList, &key) != 0) {
    return;
  }
  key.value = 0;
  pinatascript::pinatascriptReflistInstRemoveEntryByItem(&inst->runtime.avatarList, &key);
}
DETIP_NATIVE(sub_823FDAB0, entitySceneControlPinataScript_meEntitySceneControlPinataScriptYoinkAvatar);

// entitySceneControlPinataScriptInst_Serialise(stream, inst): the instance (232 bytes on the guest): runtime; a read
// stream starts with the controller not yet ticked.
int32_t entitySceneControlPinataScriptInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  serialise::RWStructure(stream, &inst->runtime, "runtime", kNodeRuntime, 1, entitySceneControlPinataScriptRuntime_Serialise);
  if (stream->streamType == serialise::kStreamRead) {
    inst->ticked = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_823FDC88, entitySceneControlPinataScriptInst_Serialise);

// entitySceneControlPinataScript_meProcessAvatarListOnSerialise(inst): after a load, each entry of the runtime's
// avatar list whose avatar came back is marked for saving; the others' items are freed and the entries taken out.
void entitySceneControlPinataScript_meProcessAvatarListOnSerialise(Inst* inst) {
  ds::dsList2_s* const list = &inst->runtime.avatarList.list;
  uint32_t count = list->listSize;
  uint32_t index = 0;
  while (index < count) {
    uint8_t* const entry = list->blockSize * index + list->base.get();
    auto* const item = static_cast<pinatascript::pinatascriptRefItem_s*>(reinterpret_cast<pinatascript::pinatascriptReflistEntry_s*>(entry)->item.get());
    if (item->value != 0) {
      game::gameIdCompleteMarkForSave(&item->id);
      ++index;
      continue;
    }
    gl::glMemFree(item);
    List2RemoveBlock(list, entry);
    count = list->listSize;
  }
}
DETIP_NATIVE(sub_823FD6E8, entitySceneControlPinataScript_meProcessAvatarListOnSerialise);

// entitySceneControlPinataScript_meOnSceneBegin(inst): the tutorial's script started when it is due (its flag
// cleared), then every script queued for the scene started, from the last queued, each into the list of scripts.
void entitySceneControlPinataScript_meOnSceneBegin(Inst* inst) {
  if (static_cast<int32_t>(*entity::entitySceneControlPinataScriptGetStartTutorial()) != 0) {
    inst->runtime.scriptPosition.bytes[0] = 0;
    meInitTutorialScript(inst);
    *entity::entitySceneControlPinataScriptGetStartTutorial() = 0;
  }
  for (uint32_t count = *entity::entitySceneControlPinataScriptGetQueuedScriptCount(); count != 0; count = *entity::entitySceneControlPinataScriptGetQueuedScriptCount()) {
    const uint8_t* const aid = entity::entitySceneControlPinataScriptGetQueuedScriptAid(count - 1);
    void* const block = List2AddBlock(inst->scripts);
    ScriptOf(block) = pinatascript::pinatascriptInstInitEx(aid, inst->base.scene, inst, nullptr, 0, nullptr, nullptr);
    *entity::entitySceneControlPinataScriptGetQueuedScriptCount() = *entity::entitySceneControlPinataScriptGetQueuedScriptCount() - 1;
  }
}
DETIP_NATIVE(sub_823FD940, entitySceneControlPinataScript_meOnSceneBegin);

// entitySceneControlPinataScript_meInstMessage(inst, msg): 7 after a load (the tutorial's script started again when
// due, at its label's position from the runtime and unpaused; the avatar list processed; nothing queued), 163 the
// scene begins (and the player reset or the script's unlocks given, once), 167 the script released, 160, 316 and 317
// an avatar taken away, 654 the script paused, 655 a script started from the message (its flag set), 658 an alert
// removed from every script. Then the scene controller's own handler.
void entitySceneControlPinataScript_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgSceneBegin) {
    entitySceneControlPinataScript_meOnSceneBegin(inst);
    garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
    if (*garden::gardenMainResetPlayerOnBegin(garden) != 0) {
      player::playerInstReset_82593398();
      *garden::gardenMainResetPlayerOnBegin(garden) = 0;
    } else if (*garden::gardenMainUnlockOnBegin(garden) != 0) {
      support::supportPinataScriptUnlockStuff();
      *garden::gardenMainUnlockOnBegin(garden) = 0;
    }
  } else if (id == kMsgLoaded) {
    if (inst->runtime.scriptPosition.bytes[0] != 0) {
      meInitTutorialScript(inst);
      pinatascript::pinatascriptInst_s* const script = inst->script;
      const auto* const label = static_cast<const Ptr<pinatascript::pinatascriptOp_s>*>(pinatascript::pinatascriptReflistInstGetItem(pinatascript::pinatascriptInstGetLabels(script), &inst->runtime.scriptPosition));
      if (label != nullptr) {
        *pinatascript::pinatascriptInstPosition(script) = *label;
        if (*pinatascript::pinatascriptInstPaused(script) != 0) {
          *pinatascript::pinatascriptInstPaused(script) = 0;
        }
      }
    }
    entitySceneControlPinataScript_meProcessAvatarListOnSerialise(inst);
    *entity::entitySceneControlPinataScriptGetStartTutorial() = 0;
    *entity::entitySceneControlPinataScriptGetQueuedScriptCount() = 0;
  } else if (id == kMsgRelease) {
    pinatascript::pinatascriptInst_s* const script = inst->script;
    if (script != nullptr) {
      pinatascript::pinatascriptInstRelease(script);
      inst->script = nullptr;
    }
  } else if (id == kMsgYoink || id == kMsgYoinkSecond || id == kMsgYoinkThird) {
    entitySceneControlPinataScript_meEntitySceneControlPinataScriptYoinkAvatar(inst, AsMsg<MsgAvatar>(msg)->avatar);
  } else if (id == kMsgPause) {
    pinatascript::pinatascriptInst_s* const script = inst->script;
    if (script != nullptr) {
      *pinatascript::pinatascriptInstPaused(script) = 1;
      *pinatascript::pinatascriptInstPosition(script) = nullptr;
    }
  } else if (id == kMsgStartScript) {
    support::supportPinataMsgRunScript_s* const start = AsMsg<support::supportPinataMsgRunScript_s>(msg);
    void* const data = start->endCallbackData;
    const support::supportPinataRunScriptEndFunc callback = start->endCallback;
    const uint8_t* const aid = start->script;
    void* const block = ds::dsList2Insert(inst->scripts);
    ScriptOf(block) = pinatascript::pinatascriptInstInitEx(aid, inst->base.scene, inst, nullptr, 0, callback, data);
    start->answer = 1;
  } else if (id == kMsgRemoveAlert) {
    const uint32_t alert = AsMsg<MsgAlert>(msg)->alert;
    if (inst->script != nullptr) {
      pinatascript::pinatascriptInstRemoveAlert(inst->script, alert);
    }
    ds::dsList2_s* const scripts = inst->scripts;
    if (scripts->top.get() != scripts->base.get()) {
      for (uint8_t* entry = scripts->base; entry != inst->scripts->top.get(); entry += sizeof(ScriptPtr)) {
        pinatascript::pinatascriptInstRemoveAlert(ScriptOf(entry), alert);
      }
    }
  }
  scene::j__sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823FD170, entitySceneControlPinataScript_meInstMessage);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataScriptInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataScript, entitySceneControlPinataScriptClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataScript), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataScriptInst_Serialise>);
}

pinatascript::pinatascriptLabel_s* entitySceneControlPinataScriptOwnerGetCheckpoint(void* owner) {
  return &static_cast<Inst*>(owner)->runtime.scriptPosition;
}

uint32_t entitySceneControlPinataScriptOwnerGetTicked(const void* owner) {
  return static_cast<const Inst*>(owner)->ticked;
}

}  // namespace detip::native::entity::scenecontrol
