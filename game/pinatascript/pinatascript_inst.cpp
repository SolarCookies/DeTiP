// pinatascript_inst, native: a running pinata script: its reference lists (avatars by name, alerts, labels,
// subroutines and checkpoints), its task stack and the cutscene it may be playing.

#include "game/pinatascript/pinatascript_inst.h"

#include <cstdint>
#include <cstring>
#include <string>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/cheats/cheats_cutscenes.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pincam/entity_body_pincam_postanim.h"
#include "game/entity/entity_body/entity_body_pincam_ida.h"
#include "game/entity/entity_pincam_types.h"
#include "game/game/game.h"
#include "game/gl/gl.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatascript/pinatascript_opcode_names.h"
#include "game/pinatascript/pinatascript_opcodes.h"
#include "game/pinatascript/pinatascript_pending.h"
#include "game/pinatascript/pinatascript_reflist/pinatascript_reflist_inst.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_game.h"
#include "ml/ml_vec_b3.h"
#include "platform/platform_log.h"

namespace detip::native::pinatascript {

namespace {

// The default camera view a cutscene's camera hands back to (0x8212F5B8), and how far behind its target the cursor
// camera is put after a cutscene (0x820E74EC).
constexpr const char* kDefaultCameraView = "Barry the WonderCam";
constexpr float kCamDistance = 50.0f;

// The bytes of an asset's name assetDbFindByHash writes (the original's frame room for it), and of a short name.
constexpr uint32_t kAssetNameSize = 160;
constexpr uint32_t kShortNameSize = static_cast<uint32_t>(sizeof(pinatascriptLabel_s));

constexpr int32_t kTaskStackGrowth = 10;

// The combination a condition's result takes: kept as it is, ored, anded.
constexpr uint32_t kCombineSet = 0;
constexpr uint32_t kCombineOr = 1;
constexpr uint32_t kCombineAnd = 2;

// The scene's cutscenes (its +3144).
cutscene::cutsceneMainWorkspace_s* Cutscenes(app::appScene_s* scene) {
  return &scene->cutscene;
}

// A reference list freed: cleared, destructed and its memory given back.
void FreeReflist(Ptr<pinatascriptReflistInst_s>& reflist) {
  pinatascriptReflistInstClear(reflist);
  ds::dsList2Destruct(&reflist->list);
  gl::glMemFree(reflist);
  reflist = nullptr;
}

// An asset's short name as a label: its name without the domain and project, at most 31 characters.
void ShortName(const uint8_t* aid, pinatascriptLabel_s* label) {
  char name[kAssetNameSize];
  asset::assetDbFindByHash(name, aid);
  const char* shortName = asset::assetIdGetStringMinusDomainAndProject(name);
  libcmt::strncpy_s(reinterpret_cast<char*>(label->bytes), kShortNameSize, shortName, kShortNameSize - 1);
}

// Whether the task stack holds a task.
bool HasTask(const ds::dsList_s* stack) {
  return stack->top.get() != stack->base.get();
}

// The script trace (pinatascriptInstSetTrace): whether it is on, and the label it logged last, so that a loop passing
// the same label every tick logs it once.
bool gTrace = false;
std::string gTraceLastLabel;

// The command about to run logged when the trace is on: labels, subroutine calls and every command that is not flow
// control (an if, a goto, a wait or a sleep), which the scripts only run once on their way through.
void TraceCommand(pinatascriptInst_s* inst, pinatascriptOp_s* op) {
  constexpr uint32_t kOpIfStart = 62;
  constexpr uint32_t kOpGoto = 63;
  constexpr uint32_t kOpSleep = 66;
  constexpr uint32_t kOpWaitOneTick = 68;
  constexpr uint32_t kOpWaitStart = 69;
  const uint32_t code = op->code;
  if (code == kOpIfStart || code == kOpIfEnd || code == kOpGoto || code == kOpSleep || code == kOpWaitOneTick || code == kOpWaitStart || code == kOpWaitEnd) {
    return;
  }
  pinatascriptLabel_s script;
  ShortName(inst->aid, &script);
  const char* const scriptName = reinterpret_cast<const char*>(script.bytes);
  if (code == kOpLabel) {
    const char* const label = reinterpret_cast<const char*>(CommandOf<pinatascriptCmdName_s>(op)->name.bytes);
    const std::string where = std::string(scriptName) + ":" + label;
    if (where != gTraceLastLabel) {
      gTraceLastLabel = where;
      platform::LogInfo("script {}: label {}", scriptName, label);
    }
    return;
  }
  if (code == kOpCallSubroutine) {
    pinatascriptLabel_s subroutine;
    ShortName(CommandOf<pinatascriptCmdAidOnly_s>(op)->aid.bytes, &subroutine);
    platform::LogInfo("script {}: call {}", scriptName, reinterpret_cast<const char*>(subroutine.bytes));
    return;
  }
  platform::LogInfo("script {}: {}", scriptName, kPinataScriptOpcodeNames[code]);
}

}  // namespace

// pinatascriptInstOpcodeNone(op, inst) (name proposed): the handler of the commands that do nothing when run (the
// labels, the end of a wait, the conditions' or, and and not, opcodes 56 and 57): done.
uint32_t pinatascriptInstOpcodeNone([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  return kOpResultDone;
}
DETIP_NATIVE(sub_82528298, pinatascriptInstOpcodeNone);

// pinatascriptInstAddAvatarById(inst, avatar, name, value): the avatar's game id and the value added to the script's
// avatars under the name.
void pinatascriptInstAddAvatarById(pinatascriptInst_s* inst, avatar::avatarInst_s* avatar, const pinatascriptLabel_s* name, uint32_t value) {
  pinatascriptRefItem_s item{};
  item.id = avatar->objectInstance._id.complete;
  item.value = value;
  pinatascriptReflistInstAddItem(inst->avatars, name, &item);
}
DETIP_NATIVE(sub_82528B40, pinatascriptInstAddAvatarById);

// meAddSubroutine(subroutines, aid): the subroutine script of the asset loaded (its own label list and its commands,
// kept in a block of their own), added to the subroutines under its short name and preprocessed. The original hands
// the preprocessing no checkpoint list (a subroutine with a checkpoint would add it to a list at guest address 0).
void meAddSubroutine(pinatascriptReflistInst_s* subroutines, const uint8_t* aid) {
  Ptr<pinatascriptSubroutine_s> subroutine = static_cast<pinatascriptSubroutine_s*>(gl::glMemAlloc(sizeof(pinatascriptSubroutine_s)));
  subroutine->labels = pinatascriptReflistInstInit(static_cast<uint32_t>(sizeof(Ptr<pinatascriptOp_s>)));
  subroutine->asset = static_cast<pinatascriptAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  pinatascriptLabel_s name;
  ShortName(aid, &name);
  pinatascriptReflistInstAddItem(subroutines, &name, &subroutine);
  mePreProcessScript(pinatascriptAssetFirstCommand(subroutine->asset), subroutine->labels, subroutines, nullptr);
}
DETIP_NATIVE(sub_82528D40, meAddSubroutine);

// pinatascriptInstRemoveAlert(inst, alert): the alert removed from the script's alerts and from those of every script
// nested in it.
void pinatascriptInstRemoveAlert(pinatascriptInst_s* inst, uint32_t alert) {
  pinatascriptReflistInstRemoveEntryByItem(inst->alerts, &alert);
  for (pinatascriptInst_s* nested = inst->child; nested != nullptr; nested = nested->child) {
    pinatascriptReflistInstRemoveEntryByItem(nested->alerts, &alert);
  }
}
DETIP_NATIVE(sub_82528E00, pinatascriptInstRemoveAlert);

// mePopCurrentTask(inst): the top task (its command and labels) taken off the task stack; 0 when it is empty.
int32_t mePopCurrentTask(pinatascriptInst_s* inst) {
  ds::dsList_s* stack = inst->taskStack;
  if (!HasTask(stack)) {
    return 0;
  }
  auto* task = reinterpret_cast<pinatascriptTask_s*>(stack->top.get() - stack->blockSize);
  inst->current = task->op;
  inst->taskLabels = task->labels;
  ds::dsListRemoveBlock(stack, task);
  return 1;
}
DETIP_NATIVE(sub_82528E60, mePopCurrentTask);

// pinatascriptInstGetAvatar(inst, name): the avatar of the script's name: the owner of its game id, else the scene's
// avatar of that id; null for a name it does not know.
avatar::avatarInst_s* pinatascriptInstGetAvatar(pinatascriptInst_s* inst, const pinatascriptLabel_s* name) {
  const auto* item = static_cast<const pinatascriptRefItem_s*>(pinatascriptReflistInstGetItem(inst->avatars, name));
  if (item == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&item->id, 1u, 1u);
  if (owner != nullptr) {
    return owner;
  }
  return scene::sceneSearchFindAvatarFromCompleteId(inst->scene, &item->id);
}
DETIP_NATIVE(sub_82528FA0, pinatascriptInstGetAvatar);

// meCleanUpCutscene(inst, setupCam): the script's cutscene freed and its camera disconnected (set up for after the
// cutscene first when asked); the default camera view back, and the cutscene mode ended when it was the last.
void meCleanUpCutscene(pinatascriptInst_s* inst, uint32_t setupCam) {
  if (setupCam != 0) {
    meSetupCursorCamPostCutscene(&inst->camera, inst->scene);
  }
  cam::camManDisconnect(&inst->camera);
  cam::camManSetCameraViewX(0, kDefaultCameraView);
  cutscene::cutsceneInstFree(inst->cutscene, Cutscenes(inst->scene));
  inst->cutscene = nullptr;
  int32_t* const playing = ui::uiGameGetHoldCount();
  --*playing;
  if (*playing == 0) {
    scene::sceneCutsceneBlendOut();
  }
}
DETIP_NATIVE(sub_82529010, meCleanUpCutscene);

// mePreProcessScript(script, labels, subroutines, checkpoints): the script's commands walked once: each subroutine it
// calls (an if's end calls one when its +8 is 0) added to the subroutines, each label and checkpoint added to its list
// under its name with the command as the item. (The original takes a fifth argument it does not read.)
void mePreProcessScript(pinatascriptOp_s* script, pinatascriptReflistInst_s* labels, pinatascriptReflistInst_s* subroutines, pinatascriptReflistInst_s* checkpoints) {
  if (script->code == 0) {
    return;
  }
  pinatascriptOp_s* op = script;
  do {
    switch (op->code) {
      case kOpCallSubroutine:
        meAddSubroutine(subroutines, CommandOf<pinatascriptCmdAidOnly_s>(op)->aid.bytes);
        break;
      case kOpIfEnd: {
        const pinatascriptCmdIfEnd_s* ifEnd = CommandOf<pinatascriptCmdIfEnd_s>(op);
        if (ifEnd->action == 0) {
          meAddSubroutine(subroutines, ifEnd->subroutine.bytes);
        }
        break;
      }
      case kOpLabel:
      case kOpCheckpoint: {
        Ptr<pinatascriptOp_s> item = op;
        pinatascriptReflistInstAddItem(op->code == kOpLabel ? labels : checkpoints, &CommandOf<pinatascriptCmdName_s>(op)->name, &item);
        break;
      }
      default:
        break;
    }
    op = pinatascriptOpNext(op);
  } while (op->code != 0);
}
DETIP_NATIVE(sub_82528BD0, mePreProcessScript);

// pinatascriptInstInitEx(aid, scene, owner, avatars, value, endCallback, endCallbackData): a new script instance for
// the asset: its reference lists (its own avatars list unless one is given), task stack and load unit, the script
// opened and preprocessed (an empty script is finished at once).
pinatascriptInst_s* pinatascriptInstInitEx(const uint8_t* aid, app::appScene_s* scene, void* owner, pinatascriptReflistInst_s* avatars, uint32_t value, pinatascriptEndFunc endCallback, void* endCallbackData) {
  auto* inst = static_cast<pinatascriptInst_s*>(gl::glMemAlloc(sizeof(pinatascriptInst_s)));
  if (inst->aid != aid) {
    std::memcpy(inst->aid, aid, sizeof(inst->aid));
  }
  inst->scene = scene;
  inst->owner = owner;
  inst->endCallback = endCallback;
  inst->endCallbackData = endCallbackData;
  inst->finished = 0;
  inst->child = nullptr;
  inst->timer = 0.0f;
  inst->value = value;
  inst->waitTime = 0.0f;
  inst->waitCommand = nullptr;
  inst->bundlesLoading = 0;
  asset::assetDbPackageManagerInitLoadUnit(&inst->loadUnit);
  inst->alerts = pinatascriptReflistInstInit(static_cast<uint32_t>(sizeof(uint32_t)));
  pinatascriptReflistInst_s* labels = pinatascriptReflistInstInit(static_cast<uint32_t>(sizeof(Ptr<pinatascriptOp_s>)));
  inst->taskLabels = labels;
  inst->labels = labels;
  inst->subroutines = pinatascriptReflistInstInit(static_cast<uint32_t>(sizeof(Ptr<pinatascriptSubroutine_s>)));
  inst->checkpoints = pinatascriptReflistInstInit(static_cast<uint32_t>(sizeof(Ptr<pinatascriptOp_s>)));
  if (avatars != nullptr) {
    inst->avatars = avatars;
    inst->ownsAvatars = 0;
  } else {
    inst->avatars = pinatascriptReflistInstInit(static_cast<uint32_t>(sizeof(pinatascriptRefItem_s)));
    inst->ownsAvatars = 1;
  }
  inst->taskStack = ds::dsListAllocX(static_cast<int32_t>(sizeof(pinatascriptTask_s)), kTaskStackGrowth);
  inst->cutscene = nullptr;
  inst->cutsceneSetupCam = 0;
  inst->asset = static_cast<pinatascriptAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  pinatascriptOp_s* const data = pinatascriptAssetFirstCommand(inst->asset);
  inst->unknown_0D0 = 0;
  if (data->code == 0) {
    inst->finished = 1;
    inst->current = nullptr;
    return inst;
  }
  inst->current = data;
  mePreProcessScript(data, inst->labels, inst->subroutines, inst->checkpoints);
  return inst;
}
DETIP_NATIVE(sub_825282A0, pinatascriptInstInitEx);

// pinatascriptInstRelease(inst): everything the script holds freed: its own avatars list, its bundles, each subroutine
// (its labels list emptied and destructed, dsList2Destruct inlined, then freed; its asset closed), its other lists,
// its task stack, its cutscene (as meCleanUpCutscene does, without the camera set up), its child script and its asset;
// then the instance.
void pinatascriptInstRelease(pinatascriptInst_s* inst) {
  if (inst->ownsAvatars != 0) {
    FreeReflist(inst->avatars);
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->loadUnit);
  Ptr<pinatascriptSubroutine_s> subroutine;
  while (pinatascriptReflistInstRemoveItemFromTail(inst->subroutines, &subroutine) != 0) {
    pinatascriptReflistInst_s* labels = subroutine->labels;
    pinatascriptReflistInstClear(labels);
    ds::dsList2Destruct(&labels->list);
    gl::glMemFree(labels);
    asset::assetManCloseData(subroutine->asset);
    gl::glMemFree(subroutine);
  }
  FreeReflist(inst->subroutines);
  FreeReflist(inst->alerts);
  FreeReflist(inst->labels);
  FreeReflist(inst->checkpoints);
  gl::glMemFree(inst->taskStack);
  inst->taskStack = nullptr;
  if (inst->cutscene != nullptr) {
    meCleanUpCutscene(inst, 0);
  }
  if (inst->child != nullptr) {
    pinatascriptInstRelease(inst->child);
    inst->child = nullptr;
  }
  asset::assetManCloseData(inst->asset);
  inst->current = nullptr;
  inst->asset = nullptr;
  inst->taskLabels = nullptr;
  gl::glMemFree(inst);
}
DETIP_NATIVE(sub_82528430, pinatascriptInstRelease);

// meExecuteCurrentTask(inst): the current command run by its handler. A command done (3 or 4) moves on to the next;
// one that ends (5) pops the task it ran in, or, with none left, finishes the script and calls its end callback once.
// A finished script gives 5; the result otherwise (2 after a pop).
uint32_t meExecuteCurrentTask(pinatascriptInst_s* inst) {
  if (inst->finished != 0) {
    return kOpResultEnd;
  }
  pinatascriptOp_s* op = inst->current;
  if (gTrace) {
    TraceCommand(inst, op);
  }
  const int32_t result = static_cast<int32_t>(pinatascriptOpcodeGetHandler(op->code)(op, inst));
  if (result < static_cast<int32_t>(kOpResultDone)) {
    return static_cast<uint32_t>(result);
  }
  if (result <= static_cast<int32_t>(kOpResultNotYet)) {
    inst->current = pinatascriptOpNext(inst->current);
    return static_cast<uint32_t>(result);
  }
  if (result != static_cast<int32_t>(kOpResultEnd)) {
    return static_cast<uint32_t>(result);
  }
  if (HasTask(inst->taskStack)) {
    mePopCurrentTask(inst);
    return kOpResultMoved;
  }
  inst->current = nullptr;
  inst->finished = 1;
  if (inst->endCallback != nullptr) {
    inst->endCallback(inst->endCallbackData);
    inst->endCallback = nullptr;
  }
  return static_cast<uint32_t>(result);
}
DETIP_NATIVE(sub_82528758, meExecuteCurrentTask);

// pinatascriptInstTick(inst): a script with a child script ticks the child, and once the child is finished releases
// it and moves on past the command that started it. Otherwise its timer runs down and its wait time up by the frame's
// seconds, its cutscene is ticked (and cleaned up once it ended), and its commands run until one waits or ends.
// Whether it is finished.
int32_t pinatascriptInstTick(pinatascriptInst_s* inst) {
  if (inst->child != nullptr) {
    if (pinatascriptInstTick(inst->child) == 0) {
      return static_cast<int32_t>(inst->finished);
    }
    pinatascriptInstRelease(inst->child);
    pinatascriptOp_s* op = inst->current;
    inst->child = nullptr;
    inst->current = pinatascriptOpNext(op);
    return static_cast<int32_t>(inst->finished);
  }
  const float delta = gl::glTickerGetWorkspace()->secs;
  inst->timer -= delta;
  if (inst->waitCommand != nullptr) {
    inst->waitTime += delta;
  }
  cheats::cheatsScriptCutsceneTick(inst);  // native only: the cheat No Cutscenes (game/cheats)
  if (inst->cutscene != nullptr && cutscene::cutsceneInstTick(inst->cutscene, &inst->camera, delta) != 0) {
    meCleanUpCutscene(inst, inst->cutsceneSetupCam);
  }
  for (;;) {
    const uint32_t result = meExecuteCurrentTask(inst);
    if (result == kOpResultWait || result == kOpResultEnd) {
      break;
    }
  }
  return static_cast<int32_t>(inst->finished);
}
DETIP_NATIVE(sub_82528658, pinatascriptInstTick);

// pinatascriptInstCallSubroutine(inst, aid): the subroutine of the asset's short name looked up; when it is loaded
// the command after the current one is pushed as the task to come back to (with the current labels), and the script
// goes on at the subroutine's start with its labels. The original reads an unknown name's subroutine at guest address
// 0; natively an unknown name does nothing.
void pinatascriptInstCallSubroutine(pinatascriptInst_s* inst, const uint8_t* aid) {
  pinatascriptLabel_s name;
  ShortName(aid, &name);
  auto* item = static_cast<Ptr<pinatascriptSubroutine_s>*>(pinatascriptReflistInstGetItem(inst->subroutines, &name));
  if (item == nullptr || *item == nullptr) {
    return;
  }
  pinatascriptSubroutine_s* subroutine = *item;
  pinatascriptTask_s task{};
  task.op = pinatascriptOpNext(inst->current);
  inst->current = task.op;
  task.labels = inst->taskLabels;
  ds::dsListInsertAndSetBlock(&inst->taskStack, &task);
  inst->current = pinatascriptAssetFirstCommand(subroutine->asset);
  inst->taskLabels = subroutine->labels;
}
DETIP_NATIVE(sub_82528ED0, pinatascriptInstCallSubroutine);

// meSetupCursorCamPostCutscene(camera, scene): after a cutscene the cursor's camera picks up where the cutscene camera
// left off: the pin camera's focal length from it, its avatar placed on the cutscene camera's position, its look at 50
// units on along the camera's direction, rebuilt, and watching its target again.
void meSetupCursorCamPostCutscene(cam::camVirt_s* camera, app::appScene_s* scene) {
  if (scene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return;
  }
  ml::mlVec position = camera->pos;
  ml::mlVec direction{};
  cam::camVirtGetDirVec(camera, &direction);
  const float zoom = camera->focalLength;
  cursor::cursorCamera_s* holder = cursor->couch != 0 ? cursor::cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
  avatar::avatarInst_s* avatar = holder->avatar;
  actor::actorBodyInst_s* body = actor::ActorOf(avatar)->body;
  entity::entityBodyPincamInst_s* pincam = entity::EntityPincamBodyOf(body);
  pincam->virtualCamera.focalLength = zoom;
  actor::actorPosSet(avatar, &position);
  ml::mlVec offset{};
  ml::mlVecSetLength(&offset, &direction, kCamDistance);
  body->_lookAt.position.x = offset.x + camera->pos.x;
  body->_lookAt.position.y = offset.y + camera->pos.y;
  body->_lookAt.isValid = 1;
  body->_lookAt.position.z = offset.z + camera->pos.z;
  entity::_entityBodyPincamPostAnimBuild(body);
  entity::entityBodyPincamInstUpdateCamPosRot(pincam);
  cursor::cursorCameraWatchTargetWithDamping(holder);
}
DETIP_NATIVE(sub_82529098, meSetupCursorCamPostCutscene);

// pinatascriptInstExecuteConditional(inst, op, end): the commands after op up to end run as one condition: each
// condition's result (3 true, 4 false) negated after a not, ored or anded after an or or an and (which short circuit
// on a result already decided), else taken as it is. Returns the result, 4 (false) without conditions or when a
// command answers anything else.
uint32_t pinatascriptInstExecuteConditional(pinatascriptInst_s* inst, pinatascriptOp_s* op, pinatascriptOp_s* end) {
  pinatascriptOp_s* current = pinatascriptOpNext(op);
  uint32_t result = kOpResultNotYet;
  uint32_t combine = kCombineSet;
  uint32_t negate = 0;
  while (current < end) {
    const uint32_t code = current->code;
    if (code == kOpOr) {
      if (result == kOpResultDone) {
        return kOpResultDone;
      }
      combine = kCombineOr;
    } else if (code == kOpAnd) {
      if (result == kOpResultNotYet) {
        return kOpResultNotYet;
      }
      combine = kCombineAnd;
    } else if (code == kOpNot) {
      negate = 1;
    } else if (code != 0) {
      uint32_t answer = pinatascriptOpcodeGetHandler(code)(current, inst);
      if (static_cast<int32_t>(answer) < static_cast<int32_t>(kOpResultDone) || static_cast<int32_t>(answer) > static_cast<int32_t>(kOpResultNotYet)) {
        return kOpResultNotYet;
      }
      if (negate != 0) {
        answer = answer == kOpResultNotYet ? kOpResultDone : kOpResultNotYet;
      }
      if (combine == kCombineSet) {
        result = answer;
      } else if (combine == kCombineOr) {
        result = (result == kOpResultDone || answer == kOpResultDone) ? kOpResultDone : kOpResultNotYet;
      } else if (combine < 3) {
        result = (result == kOpResultDone && answer == kOpResultDone) ? kOpResultDone : kOpResultNotYet;
      }
      combine = kCombineSet;
      negate = 0;
    }
    current = pinatascriptOpNext(current);
  }
  return result;
}
DETIP_NATIVE(sub_82528868, pinatascriptInstExecuteConditional);

void pinatascriptInstSetTrace(bool on) {
  gTrace = on;
}

uint32_t* pinatascriptInstPaused(pinatascriptInst_s* inst) {
  return &inst->finished;
}

Ptr<pinatascriptOp_s>* pinatascriptInstPosition(pinatascriptInst_s* inst) {
  return &inst->current;
}

pinatascriptReflistInst_s* pinatascriptInstGetLabels(pinatascriptInst_s* inst) {
  return inst->checkpoints;
}

cutscene::cutsceneStackNode_s* pinatascriptInstGetCutscene(pinatascriptInst_s* inst) {
  return inst->cutscene;
}

}  // namespace detip::native::pinatascript
