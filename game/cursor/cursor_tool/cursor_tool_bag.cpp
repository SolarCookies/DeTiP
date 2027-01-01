// cursor_tool_bag, native: the bag tool (sweets, a seed packet or a crate the cursor holds) and, after it in the retail
// link order, the camera tool (a retail tool absent from the beta): its table, small functions, tick, message handler
// and the state machine that takes a photo, saves it and shows the result; and the three photo functions stage 1 names
// after the bag: the photo write's callback, the result scene closed and the camera backed out of its state (stage 1
// game/cursor/cursor_tool/cursor_tool_bag.cpp). The camera tool's init and kill are still generated code in stage 1.

#include <cstdint>
#include <cstring>
#include <vector>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_types.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/fs/fs.h"
#include "game/garden/garden.h"
#include "game/garden/garden_support.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/photos/photo_gallery.h"
#include "game/render/render_photo.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr uint32_t kColourSolidWhite = 0xFFFFFFFFu;  // ColourSolidWhite (0x820E8FF8), the tint before its alpha
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The bag avatar's modes in which it is busy (asked and pouring), the bag kind it has while it holds a sweet and the
// crate's tag.
constexpr int32_t kBagModeAsked = 2;
constexpr int32_t kBagModePouring = 3;
constexpr int32_t kBagKindSweet = 28;
constexpr int32_t kTagCrate = 2152;

// The target kinds (tag classes) the bag tool looks for.
constexpr int32_t kKindHouse = 5;
constexpr int32_t kKindTree = 6;
constexpr int32_t kKindSweetJar = 29;
constexpr int32_t kKindTrap = 43;
constexpr int32_t kKindBagPacket = 5;
constexpr int32_t kKindBagPacketToo = 6;

// The messages the tools take: a button pressed and released (supportPinataMsgAction_s, the button its action's word,
// 220 without one; handled in its answer), the bag display refreshed, the camera's vision card avatar going, and the
// reticule told to update.
constexpr uint32_t kMsgButtonDown = 294;
constexpr uint32_t kMsgButtonUp = 295;
constexpr uint32_t kMsgBagRefresh = 312;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAvatarGoneToo = 316;
constexpr uint32_t kMsgReticuleUpdate = 304;
constexpr uint32_t kNoButton = 220;
constexpr uint32_t kButtonBagAvatar = 12;
constexpr uint32_t kButtonBagAvatarToo = 13;
constexpr uint32_t kButtonPutAway = 16;
constexpr uint32_t kButtonPutAwayToo = 82;
constexpr int32_t kButtonCameraBack = 81;
constexpr int32_t kButtonCameraBackToo = 82;
constexpr int32_t kButtonCameraShutter = 192;
constexpr int32_t kButtonCameraResult = 193;

// The scenes and pips the camera opens: the pip scene, the result (the PhotosSlideshow) and the reticule.
constexpr uint32_t kPipScene = 388;
constexpr uint32_t kResultSceneId = 94;
constexpr uint32_t kReticuleSceneId = 25;
constexpr char kFailedPipText[] = "photofailedtosave";

// The capture texture: 1 deep, 1 level, no usage, its format, the default pool, a texture.
constexpr uint32_t kCaptureFormat = 0x28280186u;
constexpr uint32_t kCaptureType = 3;

// A content file's failures: the unit's mode 29, the photo file's modes 38 (done) and 41 (failed), and the results
// that say the photo was there already or the device is full.
constexpr int32_t kUnitModeFailed = 29;
constexpr int32_t kFileModeDone = 38;
constexpr int32_t kFileModeFailed = 41;
constexpr int32_t kErrorAlreadyExists = static_cast<int32_t>(0x800700B7u);
constexpr int32_t kErrorDiskFull = static_cast<int32_t>(0x8014120Bu);

// Player stats and the message that sets one.
constexpr uint32_t kMsgPlayerStat = 645;
constexpr uint32_t kStatPhotosSaved = 9225;
constexpr uint32_t kStatPhotosSavedJustForFun = 9381;
constexpr uint32_t kStatHasStorage = 9052;

// The device selector's room beyond the save's size, and the hold counts a photo takes on its scene's can do set.
constexpr uint32_t kSelectorSlack = 0x100000;
constexpr uint32_t kCanDoPhotoHold = 40;
constexpr uint32_t kCanDoHijackHold = 244;

// The camera's hold on its cursor (the last of the cursor's lock words), counted in the cursor's hold count.
int32_t& CameraHold(cursorInst_s* cursor) {
  return cursor->locks.unknown_3828;
}

// The button a tool message carries.
uint32_t MessageButton(const support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  return action != nullptr ? action->action : kNoButton;
}

// The tool's cursor opening tool 0 (the plain cursor) again.
void OpenPlainCursor(cursorTool_s* tool) {
  cursorInstOpenToolEx(tool->cursor, 0, 1, 1, nullptr, 0);
}

// The tool of the box's main cursor of the top most garden scene, null without one. Stage 1 reads guest address 4040
// when there is no cursor; natively there is no tool then.
cursorTool_s* TopGardenTool() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  cursorInst_s* cursor = nullptr;
  if (scene != nullptr) {
    cursorMain_s* cursors = util::SceneCursors(scene);
    cursor = cursors != nullptr ? cursors->main.get() : nullptr;
  }
  return cursor != nullptr ? cursor->tool.get() : nullptr;
}

// The camera's hold on the cursor let go, as the camera does when it lets the garden go.
void ReleaseCursorHold(cursorInst_s* cursor) {
  if (CameraHold(cursor) == 0) {
    return;
  }
  const int32_t count = cursor->holdCount;
  CameraHold(cursor) = 0;
  cursor->holdCount = count - 1;
}

// The garden the camera holds for its photo let go (uiGameCanDoReleaseForScene28), and the cursor's hold with it.
void ReleaseGarden(cursorToolCamera_s* camera) {
  ui::uiGameCanDoReleaseForScene28(camera->tool.cursor->base.scene);
  cursorInst_s* cursor = camera->tool.cursor;
  camera->holdsGarden = 0;
  ReleaseCursorHold(cursor);
}

// The pending photo write of the content record dropped.
void DropPendingWrite() {
  Ptr<support::supportPinataContentOpenSlot_s>& open = support::supportPinataSaveGameContentCurrentOpen();
  support::supportPinataContentOpenSlot_s* slot = open;
  if (slot != nullptr) {
    slot->inUse = 0;
    slot->value = 0;
    open = nullptr;
  }
}

// The camera's content files let go: the unit's user dropped (closed once none is left), the file closed.
void ReleaseRequests(cursorToolCamera_s* camera) {
  app::appMainFileUnit_s* unit = camera->contentUnit;
  if (unit != nullptr) {
    const uint32_t users = app::appMainFileUnitCounter(unit) - 1;
    app::appMainFileUnitCounter(unit) = users;
    if (users == 0) {
      app::appMainFileUnitFlagForClose(unit) = 1;
    }
    camera->contentUnit = nullptr;
  }
  app::appMainFileSubUnit_s* file = camera->contentFile;
  if (file != nullptr) {
    app::appMainFileSubUnitFlagForClose(file) = 1;
    camera->contentFile = nullptr;
  }
}

// The saving box closed, when there is one.
void CloseSaving(cursorToolCamera_s* camera) {
  const uint32_t saving = camera->saving;
  if (saving != kNoHandle) {
    ui::uiGameCloseSaving(saving);
    camera->saving = kNoHandle;
  }
}

// The camera's vision card freed, and its avatar forgotten.
void FreeVisionCards(cursorToolCamera_s* camera) {
  if (camera->card != nullptr) {
    ui::meVisionFreeCards();
    camera->card = nullptr;
  }
  camera->cardAvatar = nullptr;
}

// The pip scene shown on the camera's avatar with a text (an asset id) and its args, answered through
// cursorToolCameraClearFlagA.
uint32_t ShowPip(cursorToolCamera_s* camera, const uint8_t* text, ui::uiLocTextArgList_s* args) {
  return ui::uiGameShowPipEx(camera->tool.avatar.get(), kPipScene, 1, 0, text, args, cursorToolCameraClearFlagA, camera, 0, 1, 0, kNoHandle, 0);
}

// The content unit pointed at the camera's request callback, and the pip not answered yet.
void AwaitRequest(cursorToolCamera_s* camera) {
  app::appMainFileUnitSetDoneCallback(camera->contentUnit, cursorToolCameraSetFlagB, camera);
  camera->pipAnswered = 0;
}

// Message 645 setting a player stat.
void SendPlayerStat(player::playerInst_s* player, uint32_t stat) {
  cursorToolCameraMsgStat_s msg{};
  obj::objMsgInit(&msg.header, kMsgPlayerStat);
  msg.set = 1;
  msg.stat = stat;
  player::playerInstSendMessage(player, &msg);
}

// The capture texture given back, when there is one.
void ReleaseCaptureTexture(cursorToolCamera_s* camera) {
  render::renderTexture_s* texture = camera->captureTexture;
  if (texture != nullptr) {
    render::renderTextureRelease(texture);
    camera->captureTexture = nullptr;
  }
}

// The ui scene of a handle played back out of its transition, when it is there.
void PlayOutScene(ui::uiXuiSystem_s* system, uint32_t handle) {
  ui::uiXuiObject_s* scene = ui::uiXuiSystemGetObj(system, handle);
  if (scene != nullptr) {
    ui::XuiSceneInterruptTransitions(scene);
    ui::XuiScenePlayBackFromTransition(scene);
  }
}

// The value a subject shows: kinds 5 and 6 always, kind 0 when it is resident, else none.
uint32_t SubjectValue(const cursorToolCameraSubject_s* subject) {
  const int32_t kind = subject->kind;
  if (kind == 0) {
    return subject->resident != 0 ? static_cast<uint32_t>(subject->value) : 0u;
  }
  return kind > 4 && kind <= 6 ? static_cast<uint32_t>(subject->value) : 0u;
}

// Entering the shutter: the capture texture made (back to idle without one), the shutter heard on this box, and the
// garden held for the photo (uiGameDoHoldForScene28, inlined) with the cursor's hold.
void EnterShutter(cursorToolCamera_s* camera) {
  render::renderTexture_s* texture = render::renderTextureCreate(camera->captureWidth, camera->captureHeight, 1, 1, 0, kCaptureFormat, 0, kCaptureType);
  camera->captureTexture = texture;
  if (texture == nullptr) {
    cursorToolCameraSetState(camera, kCameraIdle);
    return;
  }
  *ui::uiSystemInstGetPhotoTaken() = 1;
  if (util::IsLocal(camera->tool.cursor)) {
    app::appScene_s* workspace = ui::uiXuiSystemGetSceneWorkspace(ui::uiSystemInstGetXuiSystem(), 0);
    const uint32_t token = audio::audioCueIdGetToken(camera->shutterCue);
    scene::sceneSfxOneShotHash(workspace, &token, nullptr, nullptr, 1.0f);
  }
  if (camera->holdsGarden != 0) {
    return;
  }
  const int32_t sub = support::supportSceneIsThisASubGardenScene(camera->tool.cursor->base.scene);
  if (sub == 0 || ui::uiGameCanDoGetCurrentSet() == 1) {
    *ui::uiGameCanDoGetCount(sub, kCanDoPhotoHold) += 1;
    *ui::uiGameCanDoGetCount(sub, kCanDoHijackHold) += 1;
  }
  cursorInst_s* cursor = camera->tool.cursor;
  camera->holdsGarden = 1;
  if (CameraHold(cursor) != 0) {
    return;
  }
  const int32_t count = cursor->holdCount;
  CameraHold(cursor) = 1;
  cursor->holdCount = count + 1;
}

// Entering the write: the photo's write asked for (its buffers to the camera through cursorToolBagSwapItems), and the
// thumbnail of the content record opened unless it is read or being read.
void EnterWrite(cursorToolCamera_s* camera) {
  support::supportPinataPhoto_meRequestWrite(&camera->photoPending, camera->captureTexture.get(), camera->photoWidth, camera->photoHeight, cursorToolBagSwapItems);
  camera->photoWritten = 0;
  support::supportPinataSaveGameSlot_s* content = support::supportPinataSaveGameGetContent();
  if (content->thumbnailRead != 0 || content->thumbnailData != nullptr) {
    return;
  }
  support::supportPinataSaveGameLoadThumbnail(content);
}

// Entering the save: the content opened, the capture saved under the content name of the next photo (the two photo
// stats summed) on the content's device (the profile's device when it is gone), the saving box shown.
void EnterSave(cursorToolCamera_s* camera) {
  support::supportPinataPermissions_meSetContentOpen(1);
  const uint32_t saved = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPhotosSaved, player::playerInstGetLocalPlayer());
  const uint32_t savedJustForFun = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPhotosSavedJustForFun, player::playerInstGetLocalPlayer());
  uint32_t device = 0;
  if (fs::fsGameDeviceIsValidDeviceId(&support::supportPinataSaveGameContentOpenValue()) == 0) {
    device = scene::scenePinataSavingGetWorkspace()->units[scene::kSavingUnitProfile].content.deviceId;
    support::supportPinataSaveGameContentOpenValue() = device;
  } else {
    device = support::supportPinataSaveGameContentOpenValue();
  }
  // The content data (XCONTENT_DATA): its device, its type 1, then the names the build fills.
  support::supportPinataPhotoFile_s content{};
  content.deviceId = device;
  const uint32_t contentType = 1;
  std::memcpy(content.contentRest, &contentType, sizeof(contentType));
  const uint32_t index = savedJustForFun + saved;
  support::supportPinataSaveGame_meBuildContentNames(reinterpret_cast<platform::ContentData_s*>(&content), static_cast<int32_t>(index));
  support::supportPinataPhoto_meSaveCapture(&content, &camera->contentUnit, &camera->contentFile);
  photos::photoGalleryNameLast(reinterpret_cast<const platform::ContentData_s*>(&content)->fileName);  // native only
  if (camera->saving == kNoHandle) {
    camera->saving = ui::uiGameShowSaving(nullptr);
  }
}

// Entering the failed save: the "photofailedtosave" pip naming the content's device, then the content files, the
// saving box and the vision card let go.
void EnterSaveFailed(cursorToolCamera_s* camera) {
  DropPendingWrite();
  AwaitRequest(camera);
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  char16_t* name = ui::uiGetTextBuffer();
  platform::ContentGetDeviceName(app::appMainFileUnitGetDevice(camera->contentUnit), name, 2048);
  const int32_t length = xapi::lstrlenW(name);
  ui::uiLocTextArgListAddTextArg(args, name, static_cast<uint32_t>(length) + 1);
  uint8_t text[avatar::kAidSize] = {};
  game::gameAssetRefGetAid(kFailedPipText, text);
  camera->pip = ShowPip(camera, text, args);
  ui::uiLocTextArgListRelease(args);
  ReleaseRequests(camera);
  CloseSaving(camera);
  FreeVisionCards(camera);
}

// Entering the result: the capture texture given back, the reticule played out and forgotten, and the result scene
// (the PhotosSlideshow) opened with the photo's tag slots (each set to 1 behind them), the slot its kind unlocked,
// whether every tag is, the vision card and its avatar, all handed over.
void EnterShowResult(cursorToolCamera_s* camera) {
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  ReleaseCaptureTexture(camera);
  PlayOutScene(system, camera->reticule);
  camera->reticule = kNoHandle;
  ui::uiPhotosSlideshowParams_s params{};
  for (uint32_t slot = 0; slot < kCameraPhotoSlots; ++slot) {
    const int32_t tag = camera->newTags[slot];
    camera->newTags[slot] = 1;
    params.newTags[slot] = tag;
  }
  support::supportPinataPhotoCard_s* cards = camera->card;
  const int32_t newSlot = camera->newSlot;
  const int32_t allUnlocked = camera->allUnlocked;
  avatarInst_s* owner = camera->cardAvatar;
  camera->newSlot = -1;
  camera->allUnlocked = 0;
  camera->card = nullptr;
  camera->cardAvatar = nullptr;
  params.newSlot = newSlot;
  params.receivedCards = cards;
  params.openNewest = allUnlocked;
  params.avatar = owner;
  camera->resultScene = ui::uiXuiSystemOpenScene(system, kResultSceneId, &params, ui::uiSystemInstGetUserIndex(), camera->tool.avatar.get(), 0, kNoHandle, 0, 0, 0, 0);
}

}  // namespace

// cursorToolBagTickTargets(targets): the cursor's targets ticked as for a bag (their info refilled for the tick), when
// the cursor is in a scene.
void cursorToolBagTickTargets(cursorTarget_s* targets) {
  if (targets->cursor->base.scene == nullptr) {
    return;
  }
  const int32_t saved = targets->alwaysRefill;
  targets->alwaysRefill = 1;
  cursorTargetTick(targets);
  targets->alwaysRefill = saved;
}
DETIP_NATIVE(sub_822E7680, cursorToolBagTickTargets);

// _cursorToolBagSetFunctionTable(tool): the bag's tool functions.
void _cursorToolBagSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolBagInit;
  funcs.kill = cursorToolNullKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolNullTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolBagSetPosRot;
  funcs.setOpenClose = cursorToolBagSetOpenCloseState;
  funcs.message = cursorToolBagMessage;
  funcs.targetChange = cursorToolBagTargetChange;
  funcs.setAppearance = cursorToolBagSetAppearance;
  funcs.getIsBusy = cursorToolBagGetIsBusy;
  funcs.setEnabled = cursorToolNullSetEnabled;
}
DETIP_NATIVE(sub_822E76D8, _cursorToolBagSetFunctionTable);

// _cursorToolBagGetSize(): the bag's size, the tool alone.
uint32_t _cursorToolBagGetSize() {
  return static_cast<uint32_t>(sizeof(cursorTool_s));
}
DETIP_NATIVE(sub_822E7780, _cursorToolBagGetSize);

// cursorToolBagInit(tool, classParams, instParams, data): the target's kinds emptied and set up for what the bag holds:
// sweets and crates target kinds 29 and 43; a seed packet targets kinds 5 and 6 with the target in its talking mode,
// the cursor's talking lock taken (cursorTargetSetMode, inlined).
void cursorToolBagInit(cursorTool_s* tool, [[maybe_unused]] const void* classParams, [[maybe_unused]] const void* instParams, [[maybe_unused]] const void* data) {
  cursorTarget_s* target = tool->cursor->target;
  target->kindCount = 0;
  const int32_t level = tool->level;
  if (level == kBagToolSweets) {
    target->kinds[0] = kKindSweetJar;
    ++target->kindCount;
    return;
  }
  if (level == kBagToolCrate) {
    target->kinds[0] = kKindTrap;
    ++target->kindCount;
    return;
  }
  if (level != kBagToolPacket) {
    return;
  }
  target->kinds[0] = kKindBagPacket;
  const int32_t count = target->kindCount + 1;
  target->kindCount = count;
  target->kinds[count] = kKindBagPacketToo;
  ++target->kindCount;
  if (target->mode == kCursorTargetModeTalking) {
    cursorInst_s* cursor = target->cursor;
    if (cursor->locks.targetTalk != 0) {
      cursor->locks.targetTalk = 0;
      --cursor->holdCount;
    }
  }
  const int32_t mode = target->mode;
  cursorInst_s* cursor = target->cursor;
  target->mode = kCursorTargetModeTalking;
  target->previousMode = mode;
  if (cursor->locks.targetTalk != 0) {
    return;
  }
  const int32_t locks = cursor->holdCount;
  cursor->locks.targetTalk = 1;
  cursor->holdCount = locks + 1;
}
DETIP_NATIVE(sub_822E7788, cursorToolBagInit);

// cursorToolBagSetPosRot(tool, pos, rot, offset, offsetRot): the bag avatar moved to the offset (turned half a circle
// back) and given its target.
void cursorToolBagSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot) {
  ml::mlRot_s turned{};
  turned = {offsetRot->p, offsetRot->y - ml::kPi, offsetRot->r};
  // The native message still takes the rotation's address as a word (consolidation retypes it).
  support::supportPinataMsg_Send_SetXZ(tool->avatar, offset, &turned);
  entity::entityAvatarPinataBagSetTargetEx(tool->avatar, pos, rot, 0);
}
DETIP_NATIVE(sub_822E7878, cursorToolBagSetPosRot);

// cursorToolBagSetAppearance(tool, target, appearance): the default appearance, for a seed packet with the bag avatar's
// fertilise radius as the seed hole's radius and the pond hole's reach. Returns 1.
uint32_t cursorToolBagSetAppearance(cursorTool_s* tool, avatarInst_s* target, cursorAppearance_s* appearance) {
  cursorToolGetDefaultAppearance(tool, target, appearance);
  if (tool->level == kBagToolPacket) {
    const float scale = entity::BagOf(tool->avatar)->fertiliseRadius;
    appearance->seedHoleRadius = scale;
    appearance->pondHoleReach = scale;
  }
  return 1;
}
DETIP_NATIVE(sub_822E7CC0, cursorToolBagSetAppearance);

// cursorToolBagGetIsBusy(tool): 1 while the bag avatar is asked or pouring.
int32_t cursorToolBagGetIsBusy(cursorTool_s* tool) {
  const int32_t mode = entity::BagOf(tool->avatar)->mode;
  return mode >= kBagModeAsked && mode <= kBagModePouring ? 1 : 0;
}
DETIP_NATIVE(sub_822E7D18, cursorToolBagGetIsBusy);

// cursorToolBagSetOpenCloseState(tool, progress, curve): the avatar scaled to the curve (its matrix rebuilt and the
// scale synced) when it changed, spun by a full turn times the progress, and its tint's alpha set from the progress.
void cursorToolBagSetOpenCloseState(cursorTool_s* tool, float progress, float curve) {
  avatarInst_s* avatar = tool->avatar;
  ml::mlVec& scale = avatar->_model.scale;
  if (!(curve == scale.x) || !(curve == scale.y) || !(curve == scale.z)) {
    scale = {curve, curve, curve};
    avatar->_mtx.isValid = 0;
    avatar->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyModelScale;
  }
  ml::mlRot_s pyr{};
  avatar::avatarRotGetPYR(tool->avatar, &pyr);
  pyr.y += progress * ml::kTwoPi;
  avatar::avatarRotSetPYR(tool->avatar, &pyr);
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(tool->avatar->_teamData.get());
  if (juice != nullptr) {
    const uint8_t alpha = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(progress * 255.0f)));
    juice->colour.rgb = (kColourSolidWhite & 0xFFFFFF00u) | alpha;
  }
}
DETIP_NATIVE(sub_822EBEF8, cursorToolBagSetOpenCloseState);

// _cursorToolCameraSetFunctionTable(tool) (name proposed): the camera tool's functions.
void _cursorToolCameraSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolCameraInit;
  funcs.kill = cursorToolCameraKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolCameraTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolNullSetPosRot;
  funcs.setOpenClose = cursorToolNullOpenClose;
  funcs.message = cursorToolCameraMessage;
  funcs.targetChange = cursorToolPacketTargetChange;
  funcs.setAppearance = cursorToolCursorSetAppearance;
  funcs.getIsBusy = cursorToolCameraGetIsBusy;
  funcs.setEnabled = cursorToolCameraSetEnabled;
}
DETIP_NATIVE(sub_822E7D40, _cursorToolCameraSetFunctionTable);

// _cursorToolCameraGetSize() (name proposed): the camera tool's size.
uint32_t _cursorToolCameraGetSize() {
  return static_cast<uint32_t>(sizeof(cursorToolCamera_s));
}
DETIP_NATIVE(sub_822E7DE8, _cursorToolCameraGetSize);

// cursorToolCameraGetIsBusy(tool) (name proposed): 1 unless the camera is idle.
int32_t cursorToolCameraGetIsBusy(cursorTool_s* tool) {
  return CameraOf(tool)->state != kCameraIdle ? 1 : 0;
}
DETIP_NATIVE(sub_822E9038, cursorToolCameraGetIsBusy);

// cursorToolCameraSetEnabled(tool, held) (name proposed): the reticule updated, the open PhotosSlideshow hidden while
// the tool is held (else shown) when the camera has its result scene, and the zoom effects released.
void cursorToolCameraSetEnabled(cursorTool_s* tool, uint32_t held) {
  cursorToolCamera_s* camera = CameraOf(tool);
  cursorToolCameraUpdateReticule(camera);
  if (camera->resultScene != kNoHandle) {
    ui::uiXuiObject_s* slideshow = ui::uiGetOpenPhotosSlideshow();
    if (held != 0) {
      ui::uiXuiObjectHide(slideshow);
    } else {
      ui::uiXuiObjectShow(slideshow);
    }
  }
  cursorToolCameraRelease(camera);
}
DETIP_NATIVE(sub_822E9050, cursorToolCameraSetEnabled);

// cursorToolCameraGetShotSummary(tool, summary) (name proposed): the shot summed up for the photo's content: the
// photo's two buffers, the first three distinct subject tags and their values (tag 1 and 0 for the rest), the photo's
// variant type as its place and no picture.
void cursorToolCameraGetShotSummary(cursorTool_s* tool, support::supportPinataPhotoCapture_s* summary) {
  cursorToolCamera_s* camera = CameraOf(tool);
  summary->bufferA = camera->photoPending;
  summary->bufferB = camera->photoTarget;
  const uint32_t count = camera->subjects.listSize;
  uint32_t kept = 0;
  for (uint32_t index = 0; index < count; ++index) {
    if (kept >= kCameraPhotoSlots) {
      break;
    }
    const auto* subject = reinterpret_cast<const cursorToolCameraSubject_s*>(camera->subjects.base.get() + static_cast<uint32_t>(camera->subjects.blockSize) * index);
    bool fresh = true;
    for (uint32_t seen = 0; seen < kept && fresh; ++seen) {
      if (static_cast<int32_t>(summary->statsA[seen]) == subject->tag) {
        fresh = false;
      }
    }
    if (!fresh) {
      continue;
    }
    summary->statsA[kept] = static_cast<uint32_t>(subject->tag);
    summary->statsB[kept] = SubjectValue(subject);
    ++kept;
  }
  for (; kept < kCameraPhotoSlots; ++kept) {
    summary->statsA[kept] = 1;
    summary->statsB[kept] = 0;
  }
  summary->picture = nullptr;
  summary->place = static_cast<uint32_t>(camera->shotVariant);
}
DETIP_NATIVE(sub_822E90C8, cursorToolCameraGetShotSummary);

// cursorToolBagSwapItems(pending, target) (stage 1's name; the camera's photo write callback): both buffers released
// at once while the ui drops photo writes, else kept by the top garden's camera as its photo, marked written. Natively
// nothing is kept without a cursor (stage 1 writes into guest address 4040 then).
void cursorToolBagSwapItems(render::renderBuffer_s* pending, render::renderBuffer_s* target) {
  if (*ui::uiSystemInstGetDropPhotoWrites() != 0) {
    render::renderBufferRelease(pending);
    render::renderBufferRelease(target);
    return;
  }
  cursorTool_s* tool = TopGardenTool();
  if (tool == nullptr) {
    return;
  }
  cursorToolCamera_s* camera = CameraOf(tool);
  camera->photoWritten = 1;
  camera->photoPending = pending;
  camera->photoTarget = target;
}
DETIP_NATIVE(sub_822E91F0, cursorToolBagSwapItems);

// cursorToolBagCloseScene() (stage 1's name): the top garden camera's result scene played back out of its transition
// and forgotten. Natively nothing happens without a cursor (stage 1 reads guest address 4040 then).
void cursorToolBagCloseScene() {
  cursorTool_s* tool = TopGardenTool();
  if (tool == nullptr) {
    return;
  }
  cursorToolCamera_s* camera = CameraOf(tool);
  PlayOutScene(ui::uiSystemInstGetXuiSystem(), camera->resultScene);
  camera->resultScene = kNoHandle;
}
DETIP_NATIVE(sub_822E92A0, cursorToolBagCloseScene);

// cursorToolBagCancel() (stage 1's name): on this box, the camera of the top most garden's cursor backs out of its
// state (undoing what the state left: the capture forgotten and the photo write dropped while writing, the content
// files forgotten when the device went while saving, the unit's callback cleared at a failed save or full storage, the
// slideshow told the devices changed while it shows) and is put away.
void cursorToolBagCancel() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  cursorMain_s* cursors = util::SceneCursors(scene);
  if (cursors == nullptr) {
    return;
  }
  cursorInst_s* cursor = cursors->main;
  if (cursor == nullptr) {
    return;
  }
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr || !util::IsLocal(cursor) || tool->type != kCursorToolCamera) {
    return;
  }
  cursorToolCamera_s* camera = CameraOf(tool);
  switch (camera->state) {
    case kCameraWrite:
      if (camera->photoWritten == 0) {
        camera->captureTexture = nullptr;
        *ui::uiSystemInstGetDropPhotoWrites() = 1;
      }
      break;
    case kCameraSave:
      if (fs::fsGameDeviceIsValidDeviceId(&support::supportPinataSaveGameContentOpenValue()) == 0) {
        camera->contentUnit = nullptr;
        camera->contentFile = nullptr;
      }
      break;
    case kCameraSaveFailed:
    case kCameraStorageFull:
      app::appMainFileUnitSetDoneCallback(camera->contentUnit, nullptr, nullptr);
      break;
    case kCameraShowResult:
      ui::uiPhotosSlideshowOnDevicesChanged(ui::uiGetOpenPhotosSlideshow());
      break;
    default:
      break;
  }
  cursorToolCameraSetState(camera, kCameraPutAway);
}
DETIP_NATIVE(sub_822E9330, cursorToolBagCancel);

// cursorToolBagMessage(tool, msg): a button released over the bag: buttons 12 and 13 go to the bag avatar, 16 and 82
// put the bag away (the plain cursor opened again, the message handled). Message 312 refreshes every item of the bag's
// display.
void cursorToolBagMessage(cursorTool_s* tool, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgButtonUp) {
    auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    if (action->answer != 0) {
      return;
    }
    switch (MessageButton(action)) {
      case kButtonBagAvatar:
      case kButtonBagAvatarToo: {
        obj::objInst_s* avatar = &tool->avatar->objectInstance;
        avatar->func->message(avatar, msg);
        break;
      }
      case kButtonPutAway:
      case kButtonPutAwayToo:
        OpenPlainCursor(tool);
        action->answer = 1;
        break;
      default:
        break;
    }
    return;
  }
  if (id != kMsgBagRefresh) {
    return;
  }
  avatarInst_s* avatar = tool->avatar;
  ui::uiXuiHandleManager_s* manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
  ui::uiBagDisplay_s* display = entity::BagDisplay_GetObjectFromHandle(ui::uiXuiHandleManagerGetObj(manager, entity::BagOf(avatar)->display));
  if (display == nullptr) {
    return;
  }
  const uint32_t items = entity::BagOf(avatar)->items.listSize;
  for (uint32_t item = 0; item < items; ++item) {
    ui::BagDisplay__RefreshItem(display, item);
  }
}
DETIP_NATIVE(sub_822E78E0, cursorToolBagMessage);

// cursorToolBagTargetChange(tool, info, current, suck, removing): the old and new targets told, nothing sucked. A new
// sweet jar while the bag holds a sweet, or a new trap while the bag avatar is the crate, keeps the target (returns 1);
// a seed packet's current target follows the new one. Returns 1 when the new target is gone but the current one
// remains, or while the target is being removed; else 0.
uint32_t cursorToolBagTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing) {
  avatarInst_s* previous = current->avatar;
  if (previous != nullptr) {
    cursorInst_s* cursor = tool->cursor;
    support::supportPinataMsg_Send_CursorTarget(cursor->base.scene, &previous->objectInstance, cursor, 0, static_cast<uint8_t>(cursor->sessionKey));
  }
  avatarInst_s* next = info->avatar;
  if (next != nullptr) {
    cursorInst_s* cursor = tool->cursor;
    support::supportPinataMsg_Send_CursorTarget(cursor->base.scene, &next->objectInstance, cursor, 1, static_cast<uint8_t>(cursor->sessionKey));
  }
  *suck = 0;
  avatarInst_s* target = info->avatar;
  if (target != nullptr) {
    switch (static_cast<int32_t>(target->_pinata.tagClass)) {
      case kKindHouse:
      case kKindTree:
        *suck = 0;
        break;
      case kKindSweetJar:
        if (entity::BagOf(tool->avatar)->kind == kBagKindSweet) {
          return 1;
        }
        break;
      case kKindTrap:
        if (tool->avatar->_pinata.tag == kTagCrate) {
          return 1;
        }
        break;
      default:
        break;
    }
  } else if (current->avatar != nullptr) {
    return 1;
  }
  if (tool->level == kBagToolPacket) {
    current->avatar = info->avatar;
  }
  return removing != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822E7B08, cursorToolBagTargetChange);

// cursorToolCameraTick(tool) (name proposed): the camera's frustum built from its field of view and clip distances,
// then its state moved on: the shot's subjects found and its vision card built, the save waited for and answered (a
// photo stat sent to the player when the photo was there already), the device chosen, the reticule opened. Then the
// reticule and the zoom effects ticked.
void cursorToolCameraTick(cursorTool_s* tool) {
  cursorToolCamera_s* camera = CameraOf(tool);
  support::supportFrustumConstructClippingFrustum(camera->fov, 1.0f, camera->nearDist, camera->farDist, &cam::camMainGetWorkspace()->visCamToWorldMtx, &camera->frustum);
  constexpr int32_t kNoState = -1;
  int32_t next = kNoState;
  support::supportPinataSaveGameSlot_s* content = support::supportPinataSaveGameGetContent();
  switch (camera->state) {
    case kCameraStarting:
      next = kCameraOpening;
      break;
    case kCameraOpening:
      next = kCameraIdle;
      break;
    case kCameraShot:
      cursorToolCameraFindSubjects(camera);
      cursorToolCamera_meBuildVisionCards(camera);
      photos::photoGallerySave(camera->captureTexture, garden::support::IsClientOfRunningSession() ? std::vector<avatarInst_s*>() : cursorToolCameraFindCrates(camera));  // native only
      next = fs::fsGameDeviceIsValidDeviceId(&support::supportPinataSaveGameContentOpenValue()) != 0 ? kCameraWrite : kCameraChooseDevice;
      break;
    case kCameraWrite:
      if ((content->thumbnailRead != 0 || content->thumbnailError != 0) && camera->photoWritten != 0) {
        next = kCameraSave;
      }
      break;
    case kCameraSave: {
      const int32_t fileMode = app::appMainFileSubUnitGetMode(camera->contentFile);
      if (fileMode == kFileModeDone) {
        next = kCameraSaved;
        break;
      }
      app::appMainFileUnit_s* unit = camera->contentUnit;
      if (app::appMainFileUnitGetMode(unit) != kUnitModeFailed && fileMode != kFileModeFailed) {
        break;
      }
      const int32_t result = app::appMainFileUnitGetResult(unit);
      if (result != kErrorAlreadyExists) {
        next = result == kErrorDiskFull ? kCameraStorageFull : kCameraSaveFailed;
        break;
      }
      // The photo is there already: the content files let go, the photo counted on the player, the write asked again.
      ReleaseRequests(camera);
      player::playerInst_s* player = player::playerInstGetLocalPlayer();
      if (player::playerInstGetJustForFunFlag() != 0) {
        if (player != nullptr) {
          SendPlayerStat(player, kStatPhotosSavedJustForFun);
        }
      } else if (player != nullptr) {
        SendPlayerStat(player, kStatPhotosSaved);
      }
      next = kCameraWrite;
      break;
    }
    case kCameraSaved:
      next = kCameraShowResult;
      break;
    case kCameraSaveFailed:
      if (camera->pipAnswered != 0 && camera->pip == kNoHandle) {
        next = kCameraIdle;
      }
      break;
    case kCameraStorageFull:
      if (camera->pipAnswered != 0 && camera->pip == kNoHandle) {
        next = kCameraChooseDevice;
      }
      break;
    case kCameraChooseDevice: {
      fs::fsGameDeviceWorkspace_s* chosen = fs::fsGameDeviceGetWorkspace();
      if (chosen->deviceChanged != 0) {
        break;
      }
      if (fs::fsGameDeviceIsValidDeviceId(&chosen->deviceId) != 0) {
        support::supportPinataSaveGameContentOpenValue() = chosen->deviceId;
        chosen->deviceId = camera->keptDevice;
        next = kCameraWrite;
      } else {
        chosen->deviceId = camera->keptDevice;
        next = kCameraNoDevice;
      }
      break;
    }
    case kCameraNoDevice: {
      if (camera->pip != kNoHandle) {
        break;
      }
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHasStorage, player::playerInstGetCurrentPlayer()) == 0) {
        next = kCameraChooseDevice;
        break;
      }
      // No storage to save to after all: the garden let go and the card freed.
      if (camera->holdsGarden != 0) {
        ReleaseGarden(camera);
      }
      FreeVisionCards(camera);
      next = kCameraIdle;
      break;
    }
    case kCameraShowResult:
      if (camera->resultScene != kNoHandle || !util::IsLocal(camera->tool.cursor)) {
        break;
      }
      camera->reticule = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kReticuleSceneId, nullptr, ui::uiSystemInstGetUserIndex(), camera->tool.avatar.get(), 0, kNoHandle, 0, 0, 0, 0);
      next = kCameraIdle;
      break;
    default:
      break;
  }
  if (next != kNoState) {
    cursorToolCameraSetState(camera, next);
  }
  cursorToolCameraUpdateReticule(camera);
  cursorToolCameraTickZoomEffects(camera);
}
DETIP_NATIVE(sub_822E8668, cursorToolCameraTick);

// cursorToolCameraMessage(tool, msg) (name proposed): the vision card's avatar forgotten when it goes (messages 160 and
// 316); a button press handled (192 takes a photo while idle; 81, 82 and 193 are only marked handled); a button release
// handled (81 and 82 put the camera away while idle and open the plain cursor, 193 shows the result while idle);
// message 304 updates the reticule and releases the zoom effects.
void cursorToolCameraMessage(cursorTool_s* tool, obj::objMsg_s* msg) {
  cursorToolCamera_s* camera = CameraOf(tool);
  auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  switch (msg->id) {
    case kMsgAvatarGone:
    case kMsgAvatarGoneToo: {
      avatarInst_s* owner = camera->cardAvatar;
      if (owner != nullptr && owner == reinterpret_cast<cursorToolCameraMsgAvatar_s*>(msg)->avatar.get()) {
        camera->cardAvatar = nullptr;
      }
      break;
    }
    case kMsgButtonDown:
      if (action->answer != 0) {
        break;
      }
      switch (static_cast<int32_t>(MessageButton(action))) {
        case kButtonCameraBack:
        case kButtonCameraBackToo:
        case kButtonCameraResult:
          action->answer = 1;
          break;
        case kButtonCameraShutter:
          if (camera->state == kCameraIdle) {
            cursorToolCameraSetState(camera, kCameraShutter);
          }
          action->answer = 1;
          break;
        default:
          break;
      }
      break;
    case kMsgButtonUp: {
      if (action->answer != 0 || action->action == nullptr) {
        break;
      }
      const int32_t button = static_cast<int32_t>(action->action->action);
      if (button < kButtonCameraBack) {
        break;
      }
      if (button <= kButtonCameraBackToo) {
        if (camera->state == kCameraIdle) {
          cursorToolCameraSetState(camera, kCameraPutAway);
          OpenPlainCursor(tool);
        }
        action->answer = 1;
      } else if (button == kButtonCameraResult) {
        if (camera->state == kCameraIdle) {
          cursorToolCameraSetState(camera, kCameraShowResult);
        }
        action->answer = 1;
      }
      break;
    }
    case kMsgReticuleUpdate:
      cursorToolCameraUpdateReticule(camera);
      cursorToolCameraRelease(camera);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_822E8A68, cursorToolCameraMessage);

// cursorToolCameraSetState(camera, state) (name proposed): the camera moved to state, unless it is there; leaving the
// saved or failed state lets the garden go. Entering a state does its work (the camera's states in
// cursor_tool_bag_types.h).
void cursorToolCameraSetState(cursorToolCamera_s* camera, int32_t state) {
  const int32_t old = camera->state;
  if (old == state) {
    return;
  }
  if ((old == kCameraSaved || old == kCameraSaveFailed) && camera->holdsGarden != 0) {
    ReleaseGarden(camera);
  }
  camera->state = state;
  switch (state) {
    case kCameraIdle:
      DropPendingWrite();
      ReleaseCaptureTexture(camera);
      break;
    case kCameraShutter:
      EnterShutter(camera);
      break;
    case kCameraWrite:
      EnterWrite(camera);
      break;
    case kCameraSave:
      EnterSave(camera);
      break;
    case kCameraSaved:
      cursorToolCamera_meUpdatePhotoStats(camera);
      ReleaseRequests(camera);
      CloseSaving(camera);
      support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 1);
      break;
    case kCameraSaveFailed:
      EnterSaveFailed(camera);
      break;
    case kCameraStorageFull:
      DropPendingWrite();
      AwaitRequest(camera);
      ReleaseRequests(camera);
      camera->pip = ShowPip(camera, camera->pipTextFull, nullptr);
      CloseSaving(camera);
      break;
    case kCameraChooseDevice:
      camera->keptDevice = fs::fsGameDeviceGetWorkspace()->deviceId;
      fs::fsGameDeviceSelect(static_cast<int32_t>(ui::uiSystemInstGetUserIndex()), 0, support::supportPinataSaveGameGetContent()->maxFileSize + kSelectorSlack);
      break;
    case kCameraNoDevice:
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatHasStorage, 0);
      camera->pip = ShowPip(camera, camera->pipTextNoDevice, nullptr);
      break;
    case kCameraShowResult:
      EnterShowResult(camera);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_822E9470, cursorToolCameraSetState);

}  // namespace detip::native::cursor
