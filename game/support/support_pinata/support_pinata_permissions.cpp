// support_pinata_permissions, native: what the player may use yet (a pinata's class unlocked by its class tag's stat,
// just for fun unlocking everything, the spade's actions in the starter stage), whether the second player's couch
// cursor can join, and the photo upload and content file steps that live beside them.
//
// The photo upload (the guest's static at 0x82BF70F8) and the content open slots (0x82BF614C) are native allocations
// made cleared on first use (supportPinataPhotoGetUpload, supportPinataContentGetOpenSlots); the guest's initial bytes of
// them are its data section's.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/render/render_photo.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_service_types.h"
#include "game/support/support_pinata_shop_support.h"
#include "game/tags/sweet_tags.h"
#include "game/ui/ui_xui/ui_xui_pinata.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

// The auto stat that says a class tag is unlocked, and the player stat that allows a photo upload.
constexpr uint32_t kAutoStatClass = 29;
constexpr uint32_t kStatPhotoUploadAllowed = 9052;

// The upload's modes.
constexpr int32_t kModeStart = 1;
constexpr int32_t kModePips = 2;
constexpr int32_t kModeSaving = 3;
constexpr int32_t kModeSubmitting = 4;
constexpr int32_t kModeWriting = 5;
constexpr int32_t kModeFailedToSave = 6;
constexpr int32_t kModeResult = 7;
constexpr int32_t kModeFailed = 8;

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The upload's result pip's kind when the user is not signed in to Live.
constexpr int32_t kResultSignedOut = 4;

// The pips scene and the pip scene the upload's pips are shown in.
constexpr uint32_t kPipsSceneId = 113;
constexpr uint32_t kPipScene = 388;

// A live user's sign in state when signed in to Live.
constexpr int32_t kUserSignedIn = 2;

// The content's file units: the flags a content open and a content write go with.
constexpr uint32_t kContentUnitFlags = 2067;
constexpr uint32_t kContentWriteFlags = 2066;
constexpr uint32_t kContentCaptureFlags = 2065;

// The content data a photo file starts with (its first 0x134 bytes).
const platform::ContentData_s* ContentDataOf(const supportPinataPhotoFile_s* file) {
  return reinterpret_cast<const platform::ContentData_s*>(file);
}

// A content file's and its unit's modes the writing waits for: the file done (38) or failed (41), the device full (29).
constexpr int32_t kFileModeDone = 38;
constexpr int32_t kFileModeFailed = 41;
constexpr int32_t kUnitModeDeviceFull = 29;

// The thread messages to the save thread: the photo written and read.
constexpr uint32_t kSaveThread = 3;
constexpr uint32_t kMsgPhotoWrite = 23;
constexpr uint32_t kMsgPhotoRead = 25;

// The thumbnail: a player's score shown for the tutorial player in just for fun, the garden kinds by scene type, and
// the hours of the day (0x821319B0 and 0x8212B3E0).
constexpr uint32_t kTutorialScore = 9999;
constexpr int32_t kSceneTypeGarden = 1;
constexpr int32_t kSceneTypeTrapFirst = 33;
constexpr int32_t kSceneTypeTrapLast = 34;
constexpr uint32_t kSceneUnits = 5;
constexpr float kDawn = 6.0f;
constexpr float kDusk = 18.0f;

// The thumbnail's name check: its buffer, and the numbers after the prefix (0x8213F1A0).
constexpr uint32_t kNameSize = 42;
constexpr char kContentNumbersFormat[] = "_%8x_%d_%d";

// The asset names (0x8213F13C, 0x8213F128, 0x8212B5A0).
constexpr char kPhotoUploadPips[] = "photouploadpips";
constexpr char kPipUploadAgain[] = "photouploadagainpip";
constexpr char kPipFailedToSave[] = "photofailedtosave";

constexpr uint32_t kTextBufferSize = 2048;  // the ui's shared text buffer's characters
constexpr uint32_t kUploadNameSize = 16;

// The spade's abilities switched off for a player in the starter stage: first, for an ordinary target, for every
// target and last; the crate one unless the target is a crate, one more unless its tag class is 6.
constexpr uint32_t kSpadeAbilitiesFirst[] = {66, 34, 36, 70};
constexpr uint32_t kSpadeAbilitiesOrdinary[] = {59, 61, 60, 62, 39, 41, 40, 42};
constexpr uint32_t kSpadeAbilitiesTarget[] = {44, 45, 47, 49, 51, 53};
constexpr uint32_t kSpadeAbilitiesTargetLast[] = {55, 56, 58};
constexpr uint32_t kSpadeAbilitiesLast[] = {71, 72, 73, 74, 75, 76, 77, 78};
constexpr uint32_t kAbilityUnlessCrate = 64;
constexpr uint32_t kAbilityUnlessClass6 = 54;
constexpr uint32_t kTargetClass6 = 6;
constexpr int32_t kPlayerStageStarter = 1;

// The targets the ordinary abilities stay on for: these five tags and every pest.
constexpr int32_t kSpecialTargets[] = {402, 391, 392, 390, 393};

// The tag a class name gives when there are no stats to read it from (see ClassTagOf).
constexpr int32_t kTagUnknown = 0;

// Nonzero while uploads cannot be queued (the guest's word at 0x83DC1F6C, which only these functions touch).
int32_t& UploadsBusy() {
  static int32_t busy = 0;
  return busy;
}

supportPinataPhotoUpload_s* Upload() {
  return supportPinataPhotoGetUpload();
}

// The player the unlocks are kept for: the tutorial's player during the tutorial when there is one, else the local
// player.
player::playerInst_s* UnlockPlayer() {
  if (player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr) {
    return player::playerInstGetTutorialPlayer();
  }
  return player::playerInstGetLocalPlayer();
}

// The tag of a stats data's class name (supportPinataTagGetFromName writes the tag over the name, so the stats' name is
// written to, as in the original). Retail quirk: without stats the original reads the name at guest address 2368, where
// no name is; natively that gives tag 0.
int32_t ClassTagOf(const stats::statsCommon_s* data) {
  if (data == nullptr) {
    return kTagUnknown;
  }
  return supportPinataTagGetFromName(const_cast<char*>(stats::statsCommonGetClassName(data)));
}

// Whether the class tag of a stats data is unlocked: always in just for fun, else by its auto stat.
uint32_t ClassUnlocked(const stats::statsCommon_s* data) {
  const int32_t classTag = ClassTagOf(data);
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 1;
  }
  return supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatClass, classTag, UnlockPlayer());
}

// A tag's stats unit opened (meLoadStats), its data, and the unit closed again (the use count dropped, as the original
// inlines it). Retail quirk: without a unit the original reads the data from guest address 0 and lowers the word at
// guest address 8; natively there is no data and nothing to close.
stats::statsCommon_s* StatsData(stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

void StatsClose(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

// Ten to the power of a card's score power (32 bit, 1 for none).
uint32_t ScoreScale(const supportPinataPhotoCard_s& card) {
  uint32_t scale = 1;
  for (int32_t power = card.scorePower; power > 0; --power) {
    scale *= 10;
  }
  return scale;
}

// The upload's 64 bit id, kept as two words with the high word first.
void SetUploadId(uint64_t id) {
  Upload()->id[0] = static_cast<uint32_t>(id >> 32);
  Upload()->id[1] = static_cast<uint32_t>(id);
}

uint64_t GetUploadId() {
  return (static_cast<uint64_t>(Upload()->id[0]) << 32) | Upload()->id[1];
}

// The pip closed callback of the upload's pips: the upload reset (the guest passes supportPinataPhoto_meResetUpload,
// which ignores the context it is given).
void ResetUploadOnPipClosed([[maybe_unused]] void* context) {
  supportPinataPhoto_meResetUpload();
}

// uiGameShowPipEx for the upload's pips: closing them resets the upload.
uint32_t ShowUploadPip(const uint8_t* aid, ui::uiLocTextArgList_s* args) {
  return ui::uiGameShowPipEx(ui::uiGameGetIngameAllsObj(), kPipScene, 1, 0, aid, args, ResetUploadOnPipClosed, Upload(), 0, 1, 0, kNoHandle, 0);
}

// A content file's unit let go (its users dropped, flagged to close at the last) and its file flagged to close.
void ReleaseContentFile(supportPinataPhotoFile_s* file) {
  if (app::appMainFileUnit_s* const unit = file->unit; unit != nullptr) {
    const uint32_t users = app::appMainFileUnitCounter(unit) - 1;
    app::appMainFileUnitCounter(unit) = users;
    if (users == 0) {
      app::appMainFileUnitFlagForClose(unit) = 1;
    }
    file->unit = nullptr;
  }
  if (app::appMainFileSubUnit_s* const open = file->open; open != nullptr) {
    app::appMainFileSubUnitFlagForClose(open) = 1;
    file->open = nullptr;
  }
}

// The upload's written card's buffer released, its content file let go and the saving screen closed.
void ReleaseUploadWork() {
  supportPinataPhotoUpload_s* const upload = Upload();
  if (render::renderBuffer_s* const buffer = upload->pending; buffer != nullptr) {
    render::renderBufferRelease(buffer);
    upload->pending = nullptr;
  }
  ReleaseContentFile(upload->file);
  if (static_cast<int32_t>(upload->savingUi) != -1) {
    ui::uiGameCloseSaving(upload->savingUi);
    upload->savingUi = kNoHandle;
  }
}

// A thread message to the save thread with its five words, sent. 0 when none could be made.
uint32_t SendSaveThreadMsg(uint32_t id, Ptr<render::renderBuffer_s>* out, const void* header, uint32_t a, uint32_t b, supportPinataPhotoWrittenFunc done) {
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(id, kSaveThread, &msg);
  if (msg == nullptr) {
    return 0;
  }
  auto* const request = static_cast<supportPinataPhotoRequestMsg_s*>(thread::threadMsgGetPayload(msg));
  request->out = out;
  request->header = header;
  request->a = a;
  request->b = b;
  request->done = done;
  thread::threadMsgSend(msg);
  return 1;
}

}  // namespace

// supportPinataPhotoGetUpload() (native only): the photo upload, made cleared on first use.
supportPinataPhotoUpload_s* supportPinataPhotoGetUpload() {
  static supportPinataPhotoUpload_s* const upload = New<supportPinataPhotoUpload_s>();
  return upload;
}

// supportPinataContentGetOpenSlots() (native only): the eight content open slots, made cleared on first use.
supportPinataContentOpenSlot_s* supportPinataContentGetOpenSlots() {
  static supportPinataContentOpenSlot_s* const slots = NewArray<supportPinataContentOpenSlot_s>(kContentOpenSlots);
  return slots;
}

// supportPinataPermissions_meIsInstClassUnlocked(inst): whether the instance's class is unlocked.
uint32_t supportPinataPermissions_meIsInstClassUnlocked(avatar::avatarInst_s* inst) {
  return ClassUnlocked(stats::statsInstGetData(inst));
}
DETIP_NATIVE(sub_8258D5C0, supportPinataPermissions_meIsInstClassUnlocked);

// supportPinataPermissions_meIsTagClassUnlocked(tag): whether the tag's class is unlocked; its stats are opened for it
// and closed again.
int32_t supportPinataPermissions_meIsTagClassUnlocked(int32_t tag) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  const uint32_t unlocked = ClassUnlocked(StatsData(unit));
  StatsClose(unit);
  return static_cast<int32_t>(unlocked);
}
DETIP_NATIVE(sub_8258D650, supportPinataPermissions_meIsTagClassUnlocked);

// supportPinataPermissions_meIsTagUnlocked(tag): 1 for a classified tag, else the tag its stats' class name gives.
int32_t supportPinataPermissions_meIsTagUnlocked(int32_t tag) {
  if (supportPinataTagClassify(tag) != 0) {
    return 1;
  }
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  const int32_t classTag = ClassTagOf(StatsData(unit));
  StatsClose(unit);
  return classTag;
}
DETIP_NATIVE(sub_8258D6E8, supportPinataPermissions_meIsTagUnlocked);

// supportPinataPhoto_meResetUpload(): the upload's state back to none.
void supportPinataPhoto_meResetUpload() {
  Upload()->state = kNoHandle;
}
DETIP_NATIVE(sub_8258E460, supportPinataPhoto_meResetUpload);

// supportPinataPhoto_meQueueUpload(pending, target): the written card's pair of buffers queued, or, while uploads are
// busy, both let go.
void supportPinataPhoto_meQueueUpload(render::renderBuffer_s* pending, render::renderBuffer_s* target) {
  if (UploadsBusy() != 0) {
    render::renderBufferRelease(pending);
    render::renderBufferRelease(target);
    return;
  }
  supportPinataPhotoUpload_s* const upload = Upload();
  upload->queued = 1;
  upload->pending = pending;
  upload->target = target;
}
DETIP_NATIVE(sub_8258E548, supportPinataPhoto_meQueueUpload);

// supportPinataPhoto_meSetUploadTarget(result, value): the submit's answer kept and its file told a target is set.
void supportPinataPhoto_meSetUploadTarget(uint32_t result, uint32_t value) {
  supportPinataPhotoUpload_s* const upload = Upload();
  upload->submitting->targetSet = 1;
  upload->submitResult = static_cast<int32_t>(result);
  upload->submitDetail = static_cast<int32_t>(value);
}
DETIP_NATIVE(sub_8258E718, supportPinataPhoto_meSetUploadTarget);

// supportPinataPermissions_meCanUseCouchCursor(): outside the tutorial, with a profile to save to, whether the top
// garden has no second player's cursor yet.
uint32_t supportPinataPermissions_meCanUseCouchCursor() {
  if (player::playerInstGetTutorialFlag() != 0) {
    return 0;
  }
  if (game::gameProfileIsAvailableForSave() == 0) {
    return 0;
  }
  cursor::cursorMain_s* const cursors = SceneCursors(garden::gardenMainGetTopMostGardenScene());
  cursor::cursorInst_s* const second = cursors != nullptr ? cursor::cursorMainGetSecondCursor(cursors) : nullptr;
  return second == nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_8258E880, supportPinataPermissions_meCanUseCouchCursor);

// supportPinataPermissions_meSetContentOpen(open): the current content open slot let go, and, when asked, the content
// value opened in the first free slot (the last slot when all are in use).
void supportPinataPermissions_meSetContentOpen(int32_t open) {
  Ptr<supportPinataContentOpenSlot_s>& current = supportPinataSaveGameContentCurrentOpen();
  if (current != nullptr) {
    current->inUse = 0;
    current->value = 0;
    current = nullptr;
  }
  if (open == 0) {
    return;
  }
  const uint32_t value = supportPinataSaveGameContentGetOpenValue();
  if (value == 0) {
    return;
  }
  supportPinataContentOpenSlot_s* const slots = supportPinataContentGetOpenSlots();
  supportPinataContentOpenSlot_s* slot = slots;
  for (uint32_t i = 0; i < kContentOpenSlots; ++i) {
    slot = &slots[i];
    if (slot->inUse == 0) {
      break;
    }
  }
  slot->value = value;
  current = slot;
  slot->inUse = 1;
}
DETIP_NATIVE(sub_8258EBE0, supportPinataPermissions_meSetContentOpen);

// supportPinataPermissions_meOpenContent(file): the file's unit set up on the content device for its content data,
// and the content file opened in it.
uint32_t supportPinataPermissions_meOpenContent(supportPinataPhotoFile_s* file) {
  app::appMainFileUnit_s* const unit = app::appMainFileUnitInit(0xFFFFFFFFu, supportPinataSaveGameContentGetDevice(), reinterpret_cast<const platform::ContentData_s*>(file), kContentUnitFlags, 0, supportPinataSaveGameContentGetMaxFileSize(), nullptr, 0);
  file->unit = unit;
  file->open = app::appMainFileLoadOpenFile(unit, supportPinataSaveGameContentGetFileName());
  file->active = 1;
  file->done = 0;
  return 1;
}
DETIP_NATIVE(sub_8258EC60, supportPinataPermissions_meOpenContent);

// supportPinataPhoto_meBeginUpload(file, entry, data, dataSize, dataB, dataSizeB, doneCallback, doneArgument): an upload
// started: its words kept, its state cleared and the uploads let run, then the mode set to start.
void supportPinataPhoto_meBeginUpload(supportPinataPhotoFile_s* file, supportPinataPhotoThumbnailLayout_s* entry, const void* data, uint32_t dataSize, const void* dataB, uint32_t dataSizeB, supportPinataPhotoDoneFunc doneCallback, void* doneArgument) {
  supportPinataPhotoUpload_s* const upload = Upload();
  upload->file = file;
  upload->entry = entry;
  upload->data = data;
  upload->dataSize = dataSize;
  upload->dataB = dataB;
  upload->dataSizeB = dataSizeB;
  upload->doneCallback = doneCallback;
  upload->doneArgument = doneArgument;
  upload->pending = nullptr;
  upload->target = nullptr;
  upload->unknown_2C = 0;
  upload->queued = 0;
  upload->submitting = nullptr;
  upload->submitResult = 0;
  upload->submitDetail = 0;
  upload->name[0] = u'\0';
  upload->pipsScene = kNoHandle;
  SetUploadId(0);
  upload->state = kNoHandle;
  upload->savingUi = kNoHandle;
  UploadsBusy() = 0;
  supportPinataPhoto_meSetUploadMode(kModeStart);
}
DETIP_NATIVE(sub_8258DA20, supportPinataPhoto_meBeginUpload);

// supportPinataPhoto_meEndUpload(): the upload's work let go as it ends: the content file's unit forgotten when its
// device is gone, then by mode the saving screen told to close (3), the photo submit closed (4) or the content file's
// unit and file released (5); last the saving ui and the upload scene closed.
void supportPinataPhoto_meEndUpload() {
  supportPinataPhotoUpload_s* const upload = Upload();
  supportPinataPhotoFile_s* const file = upload->file;
  if (fs::fsGameDeviceIsValidDeviceId(&file->deviceId) == 0) {
    file->unit = nullptr;
    file->open = nullptr;
  }
  const int32_t mode = upload->mode;
  if (mode == kModeSaving) {
    if (upload->queued == 0) {
      ui::uiSystemInstSavingCloseRequest() = 1;
    }
  } else if (mode == kModeSubmitting) {
    supportPinataPhotoSubmit_s* const submit = supportPinataPhotoGetSubmit();
    if (submit->task != 0) {
      platform::online::TaskClose(submit->task);
      submit->task = 0;
    }
    submit->state = kPhotoSubmitIdle;
  } else if (mode == kModeWriting) {
    ReleaseContentFile(upload->file);
  }
  if (static_cast<int32_t>(upload->savingUi) != -1) {
    ui::uiGameCloseSaving(upload->savingUi);
    upload->savingUi = kNoHandle;
  }
  if (static_cast<int32_t>(upload->state) != -1) {
    ui::uiXuiObject_s* const object = ui::uiXuiSystemGetObj(ui::uiSystemInstGetXuiSystem(), upload->state);
    if (object != nullptr) {
      ui::XuiSceneInterruptTransitions(object);
      ui::XuiScenePlayBackFromTransition(object);
    }
    upload->state = kNoHandle;
  }
}
DETIP_NATIVE(sub_8258DDD0, supportPinataPhoto_meEndUpload);

// supportPinataPhoto_meOpenPipsScene(): the upload's pips scene (113) opened with its done callback, the upload and the
// entry's score; the upload's callback told 1 when it is set.
void supportPinataPhoto_meOpenPipsScene() {
  supportPinataPhotoUpload_s* const upload = Upload();
  const supportPinataPhotoCard_s& card = upload->entry->card;
  supportPinataPhotoPipsSceneData_s data{};
  data.done = supportPinataPhoto_meOnPipsDone;
  data.upload = upload;
  data.score = card.score * ScoreScale(card);
  upload->pipsScene = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kPipsSceneId, &data, ui::uiSystemInstGetUserIndex(), nullptr, 0, kNoHandle, 0, 0, 0, 0);
  if (supportPinataPhotoDoneFunc const callback = upload->doneCallback; callback != nullptr) {
    callback(upload->doneArgument, 1);
  }
}
DETIP_NATIVE(sub_8258E478, supportPinataPhoto_meOpenPipsScene);

// supportPinataPhoto_meOnPipsDone(unused, name, id, succeeded): the pips scene's done callback. An upload under a name
// counts on the entry (the name's hash kept, its score cleared) and keeps the name and id; a failed one ends the upload
// (mode 8); a dismissed one takes the entry's score from the player. The upload's callback is told 0 at the end.
void supportPinataPhoto_meOnPipsDone([[maybe_unused]] void* unused, const char16_t* name, uint64_t id, uint32_t succeeded) {
  supportPinataPhotoUpload_s* const upload = Upload();
  upload->pipsScene = kNoHandle;
  if (name != nullptr) {
    supportPinataPhotoCard_s& card = upload->entry->card;
    const uint32_t hash = ui::meVisionStringHash(name);
    card.uploadHash = hash;
    card.uploadWords[0] = 0;
    card.uploadWords[1] = 0;
    ++card.uploads;
    libcmt::wcsncpy_s(upload->name, kUploadNameSize, name, kUploadNameSize - 1);
    SetUploadId(id);
    card.score = 0;
    card.scorePower = 0;
    card.unknown_10C = 0;
  } else if (succeeded == 0) {
    SetUploadId(0);
    upload->name[0] = u'\0';
    supportPinataPhoto_meSetUploadMode(kModeFailed);
  } else {
    const supportPinataPhotoCard_s& card = upload->entry->card;
    const uint32_t score = card.score * ScoreScale(card);
    if (score != 0) {
      player::playerCreditsDebit(player::playerInstGetCurrentPlayer(), score);
    }
    SetUploadId(0);
    upload->name[0] = u'\0';
  }
  if (supportPinataPhotoDoneFunc const callback = upload->doneCallback; callback != nullptr) {
    callback(upload->doneArgument, 0);
  }
}
DETIP_NATIVE(sub_8258E5D0, supportPinataPhoto_meOnPipsDone);

// supportPinataPhoto_meGetPipsAsset(stage, aid): the upload pips' asset for a stage: the asset list of
// "photouploadpips" stepped by stage 0 to 0, 5 to 2 and the rest to 1, or 3 when the user is not signed in to Live;
// the asset unit closed again.
void supportPinataPhoto_meGetPipsAsset(uint32_t stage, uint8_t* aid) {
  uint32_t steps = 3;
  const int32_t user = live::liveUserGroupGetSignedInUser();
  if (user != -1 && live::liveUserGroupGetUserState(static_cast<uint32_t>(user)) == kUserSignedIn) {
    steps = stage == 0 ? 0u : stage == 5 ? 2u : 1u;
  }
  uint8_t listAid[obj::kAidSize] = {};
  game::gameAssetRefGetAid(kPhotoUploadPips, listAid);
  const auto* const list = static_cast<const asset::assetList_s*>(asset::assetManOpen_821D1CD0(listAid));
  const uint8_t* entry = asset::assetListGetNextAid(list, nullptr);
  for (int32_t i = static_cast<int32_t>(steps); i > 0; --i) {
    entry = asset::assetListGetNextAid(list, entry);
  }
  // Retail quirk: without the list the original copies the aid from guest address 0; natively nothing is copied.
  if (aid != entry && entry != nullptr) {
    std::memcpy(aid, entry, obj::kAidSize);
  }
  if (list != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(list));
  }
}
DETIP_NATIVE(sub_8258E738, supportPinataPhoto_meGetPipsAsset);

// supportPinataPhoto_meIsOwnContentName(name): whether a content name has the content's prefix and, when the content is
// tied to the player, names the local player (either half of the id matching, as retail checks it).
uint32_t supportPinataPhoto_meIsOwnContentName(const char* name) {
  char start[kNameSize] = {};
  const char* const prefix = supportPinataSaveGameContentGetPrefix();
  const uint32_t prefixLength = static_cast<uint32_t>(std::strlen(prefix));
  libcmt::strncpy_s(start, kNameSize, name, prefixLength);
  if (gl::glStringCompare(start, prefix) != 0) {
    return 0;
  }
  if (supportPinataSaveGameContentGetTiedToPlayer() == 0) {
    return 1;
  }
  player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  if (player == nullptr) {
    return 1;
  }
  const uint32_t* const profileId = player::playerInstGetProfileId(player);
  const uint32_t high = profileId[0];
  const uint32_t low = profileId[1];
  uint32_t number = 0;
  int32_t first = 0;
  int32_t second = 0;
  if (libcmt::sscanf_s(name + prefixLength, kContentNumbersFormat, &number, &first, &second) != 3) {
    return 0;
  }
  return high == static_cast<uint32_t>(first) || low == static_cast<uint32_t>(second) ? 1u : 0u;
}
DETIP_NATIVE(sub_8258ECE8, supportPinataPhoto_meIsOwnContentName);

// supportPinataPhoto_meFreeThumbnailData(): the thumbnail's data let go and its read state cleared.
void supportPinataPhoto_meFreeThumbnailData() {
  Ptr<void>& data = supportPinataSaveGameContentThumbnailData();
  if (data != nullptr) {
    gl::glMemFree(data);
    data = nullptr;
  }
  supportPinataSaveGameContentThumbnailRead() = 0;
}
DETIP_NATIVE(sub_8258EDE0, supportPinataPhoto_meFreeThumbnailData);

// supportPinataPhoto_meWriteContent(content, outUnit, outFile, thumbnail, dataA, dataB): the photo content written: a
// block of the thumbnail and the two data parts after it, saved as content.
uint32_t supportPinataPhoto_meWriteContent(supportPinataPhotoFile_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile, const supportPinataPhotoThumbnailLayout_s* thumbnail, const void* dataA, const void* dataB) {
  const uint32_t sizeA = thumbnail->sizeA;
  const uint32_t sizeB = thumbnail->sizeB;
  const uint32_t total = sizeB + sizeA + kPhotoThumbnailSize;
  auto* const block = static_cast<uint8_t*>(gl::glMemAlloc(total));
  if (block == nullptr) {
    return 0;
  }
  if (block != reinterpret_cast<const uint8_t*>(thumbnail)) {
    std::memcpy(block, thumbnail, kPhotoThumbnailSize);
  }
  uint8_t* const partA = block + kPhotoThumbnailSize;
  if (sizeA != 0 && partA != dataA) {
    std::memcpy(partA, dataA, sizeA);
  }
  uint8_t* const partB = partA + sizeA;
  if (sizeB != 0 && partB != dataB) {
    std::memcpy(partB, dataB, sizeB);
  }
  const uint32_t result = supportPinataSaveGame_meCreateContent(block, total, ContentDataOf(content), outUnit, outFile, kContentWriteFlags);
  gl::glMemFree(block);
  return result;
}
DETIP_NATIVE(sub_8258EAB8, supportPinataPhoto_meWriteContent);

// supportPinataPhoto_meSaveCapture(content, outUnit, outFile): the current photo saved as content: the content
// record's capture callback (supportPinataSaveGameSetCursorPhoto, called by name natively) fills two buffers (and the
// stats after them), the thumbnail block is set up and both buffers copied after it, written as content, and the
// buffers released.
uint32_t supportPinataPhoto_meSaveCapture(supportPinataPhotoFile_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile) {
  supportPinataPhotoCapture_s capture{};
  supportPinataSaveGameSetCursorPhoto(&capture);
  uint32_t result = 0;
  render::renderBuffer_s* bufferA = capture.bufferA;
  if (bufferA != nullptr) {
    if (capture.bufferB != nullptr) {
      const uint32_t sizeA = render::renderBufferGetSize(bufferA);
      const uint32_t sizeB = render::renderBufferGetSize(capture.bufferB);
      const uint32_t total = sizeB + sizeA + kPhotoThumbnailSize;
      auto* const block = static_cast<uint8_t*>(gl::glMemAlloc(total));
      if (block != nullptr) {
        auto* const thumbnail = reinterpret_cast<supportPinataPhotoThumbnailLayout_s*>(block);
        supportPinataPhoto_meSetupThumbnail(thumbnail, &capture, sizeA, sizeB);
        uint8_t* const partA = block + kPhotoThumbnailSize;
        const void* const dataA = render::renderBufferGetPointer(capture.bufferA);
        if (sizeA != 0 && partA != dataA) {
          std::memcpy(partA, dataA, sizeA);
        }
        uint8_t* const partB = partA + sizeA;
        const void* const dataB = render::renderBufferGetPointer(capture.bufferB);
        if (sizeB != 0 && partB != dataB) {
          std::memcpy(partB, dataB, sizeB);
        }
        result = supportPinataSaveGame_meCreateContent(block, total, ContentDataOf(content), outUnit, outFile, kContentCaptureFlags);
        gl::glMemFree(block);
      }
      bufferA = capture.bufferA;
    }
    if (bufferA != nullptr) {
      render::renderBufferRelease(bufferA);
      capture.bufferA = nullptr;
    }
  }
  if (render::renderBuffer_s* const bufferB = capture.bufferB; bufferB != nullptr) {
    render::renderBufferRelease(bufferB);
  }
  return result;
}
DETIP_NATIVE(sub_8258E900, supportPinataPhoto_meSaveCapture);

// supportPinataPhoto_meSetupThumbnail(thumbnail, capture, sizeA, sizeB): the thumbnail block set up: the player's id,
// the capture's picture when it has one, whether this box hosts, the data sizes, the capture's stats and place, the
// player's level and score (9999 for the tutorial player in just for fun), the garden's kind (0 a garden, 1 and 2 the
// trap gardens) and whether it is day there (6 to 18 hours). 0 without a local player or a garden. The block is a
// content file's, so the player's id keeps the guest's byte order (big endian, high word first).
uint32_t supportPinataPhoto_meSetupThumbnail(supportPinataPhotoThumbnailLayout_s* thumbnail, const supportPinataPhotoCapture_s* capture, uint32_t sizeA, uint32_t sizeB) {
  gl::glMemClear1(thumbnail, 0, kPhotoThumbnailSize);
  thumbnail->place = 1;
  // Retail quirk: without a top garden scene the original reads the garden through guest address 0; natively there is
  // no garden.
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  garden::gardenMain_s* const garden = scene != nullptr ? scene->game->garden.get() : nullptr;
  player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  if (player == nullptr || garden == nullptr) {
    return 0;
  }
  const uint32_t* const profileId = player::playerInstGetProfileId(player);
  for (uint32_t word = 0; word < 2; ++word) {
    for (uint32_t byte = 0; byte < 4; ++byte) {
      thumbnail->playerId[word * 4 + byte] = static_cast<uint8_t>(profileId[word] >> (24 - byte * 8));
    }
  }
  if (capture != nullptr && capture->picture != nullptr) {
    thumbnail->pictureSet = 1;
    if (&thumbnail->card != capture->picture.get()) {
      std::memcpy(&thumbnail->card, capture->picture.get(), kPhotoCardSize);
    }
  } else {
    thumbnail->pictureSet = 0;
  }
  thumbnail->host = live::liveSessionInstIsHosting(0);
  thumbnail->sizeA = sizeA;
  thumbnail->sizeB = sizeB;
  if (capture != nullptr) {
    for (uint32_t i = 0; i < 3; ++i) {
      thumbnail->statsA[i] = capture->statsA[i];
      thumbnail->statsB[i] = capture->statsB[i];
    }
    thumbnail->place = capture->place;
  }
  uint32_t score = player::playerInstGetScore(player);
  if (player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player) {
    score = kTutorialScore;
  }
  thumbnail->score = score;
  thumbnail->level = player::playerInstGetLevel(player);
  if (app::appScene_s* const gardenScene = garden::gardenMainGetScene(garden); gardenScene != nullptr) {
    for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
      if (app::appSceneWorkspaceGetUnitScene(unit) != gardenScene) {
        continue;
      }
      const int32_t type = app::TrapAreaLike(app::appSceneWorkspaceGetUnitType(unit));
      if (type == kSceneTypeGarden) {
        thumbnail->kind = 0;
      } else if (type == kSceneTypeTrapFirst) {
        thumbnail->kind = 1;
      } else if (type == kSceneTypeTrapLast) {
        thumbnail->kind = 2;
      }
      break;
    }
  }
  thumbnail->daytime = supportPinataTimeIsBetweenHours(garden::gardenMainGetClockState(garden), kDawn, kDusk) != 0 ? 1 : 0;
  return 1;
}
DETIP_NATIVE(sub_8258EE50, supportPinataPhoto_meSetupThumbnail);

// supportPinataPhoto_meRequestWrite(out, header, a, b, done) and supportPinataPhoto_meRequestRead: the photo write (23)
// and read (25) requests to the save thread, with their five words. 0 when no message was made.
uint32_t supportPinataPhoto_meRequestWrite(Ptr<render::renderBuffer_s>* out, const void* header, uint32_t a, uint32_t b, supportPinataPhotoWrittenFunc done) {
  return SendSaveThreadMsg(kMsgPhotoWrite, out, header, a, b, done);
}
DETIP_NATIVE(sub_8258F078, supportPinataPhoto_meRequestWrite);

uint32_t supportPinataPhoto_meRequestRead(Ptr<render::renderBuffer_s>* out, const void* header, uint32_t a, uint32_t b, supportPinataPhotoWrittenFunc done) {
  return SendSaveThreadMsg(kMsgPhotoRead, out, header, a, b, done);
}
DETIP_NATIVE(sub_8258F140, supportPinataPhoto_meRequestRead);

// supportPinataPermissionsLimitSpadeActions(spade, target): for a player in the starter stage, the spade's advanced
// actions switched off, the target's ones too when there is a target (the ordinary ones only for an ordinary target,
// the crate one unless it is a crate, one more unless the target's tag class is 6).
void supportPinataPermissionsLimitSpadeActions(avatar::avatarInst_s* spade, avatar::avatarInst_s* target) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr || player::playerInstGetStage(player) != kPlayerStageStarter) {
    return;
  }
  const auto modify = [spade](uint32_t ability) { supportPinataMsg_Send_AbilityModify(spade, ability, 0); };
  for (const uint32_t ability : kSpadeAbilitiesFirst) {
    modify(ability);
  }
  if (target != nullptr) {
    const int32_t tag = target->_pinata.tag;
    const uint32_t tagClass = target->_pinata.tagClass;
    bool special = false;
    for (const int32_t specialTag : kSpecialTargets) {
      special = special || tag == specialTag;
    }
    if (!special && supportPinataTagIsPest(tag) == 0) {
      for (const uint32_t ability : kSpadeAbilitiesOrdinary) {
        modify(ability);
      }
    }
    if (!tags::IsBadSweet(tag)) {
      modify(kAbilityUnlessCrate);
    }
    for (const uint32_t ability : kSpadeAbilitiesTarget) {
      modify(ability);
    }
    if (tagClass != kTargetClass6) {
      modify(kAbilityUnlessClass6);
    }
    for (const uint32_t ability : kSpadeAbilitiesTargetLast) {
      modify(ability);
    }
  }
  for (const uint32_t ability : kSpadeAbilitiesLast) {
    modify(ability);
  }
}
DETIP_NATIVE(sub_8258D768, supportPinataPermissionsLimitSpadeActions);

// supportPinataPhoto_meTickUpload(seconds): the photo upload stepped by its mode: waiting for its pips and scenes to
// close, rendering the vision card, submitting the photo (and crediting the entry's score) and writing its content
// file; 1 once it has finished (mode 8).
uint32_t supportPinataPhoto_meTickUpload(float seconds) {
  supportPinataPhotoUpload_s* const upload = Upload();
  switch (upload->mode) {
    case kModeStart: {
      if (static_cast<int32_t>(upload->state) != -1) {
        return 0;
      }
      const supportPinataPhotoThumbnailLayout_s* const entry = upload->entry;
      if (entry->needed != 0 && supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPhotoUploadAllowed, player::playerInstGetCurrentPlayer()) == 0 && entry->pictureSet == 0) {
        supportPinataPhoto_meSetUploadMode(kModeFailed);
        return 0;
      }
      supportPinataPhoto_meSetUploadMode(kModePips);
      return 0;
    }
    case kModePips:
      if (static_cast<int32_t>(upload->pipsScene) != -1) {
        return 0;
      }
      supportPinataPhoto_meSetUploadMode(kModeSaving);
      return 0;
    case kModeSaving: {
      if (upload->queued == 0) {
        return 0;
      }
      upload->name[0] = u'\0';
      ui::PhotosVisioncard__SetCaption(upload->name);
      ui::uiXuiScene_s* const card = ui::uiGetPhotosVisionCard();
      ui::uiXuiElementSetShow(ui::PhotosVisioncardGetRenderElement(card), 0);
      ui::uiSceneRenderToTexture(card);
      upload->queued = 0;
      supportPinataPhoto_meSetUploadMode(kModeSubmitting);
      return 0;
    }
    case kModeSubmitting: {
      const bool idle = supportPinataSaveGameContentThumbnailRead() == 0 && supportPinataSaveGameContentGetThumbnailError() == 0;
      supportPinataSaveGamePhotoSubmitTick(seconds);
      if (idle) {
        return 0;
      }
      supportPinataPhotoFile_s* const file = upload->submitting;
      // Retail quirk: without a file the original reads its flags from guest memory near 0; natively it waits.
      if (file == nullptr || file->submitting == 0 || file->targetSet == 0) {
        return 0;
      }
      file->submitting = 0;
      const int32_t result = upload->submitResult;
      upload->submitting = nullptr;
      if (result == 0) {
        supportPinataPhoto_meSetUploadMode(kModeWriting);
        return 0;
      }
      supportPinataPhotoThumbnailLayout_s* const entry = upload->entry;
      if (entry->pictureSet != 0) {
        supportPinataPhotoCard_s& card = entry->card;
        const uint32_t amount = card.score * ScoreScale(card);
        if (amount != 0) {
          player::playerCreditsCredit(player::playerInstGetCurrentPlayer(), amount);
        }
        card.uploadHash = 0;
        card.uploadWords[0] = 0;
        card.uploadWords[1] = 0;
        card.uploads = 0;
      }
      supportPinataPhoto_meSetUploadMode(kModeResult);
      return 0;
    }
    case kModeWriting: {
      const supportPinataPhotoFile_s* const file = upload->file;
      const int32_t state = app::appMainFileSubUnitGetMode(file->open);
      if (state == kFileModeDone) {
        supportPinataPhoto_meSetUploadMode(kModeResult);
        return 0;
      }
      if (app::appMainFileUnitGetMode(file->unit) != kUnitModeDeviceFull && state != kFileModeFailed) {
        return 0;
      }
      supportPinataPhoto_meSetUploadMode(kModeFailedToSave);
      return 0;
    }
    case kModeFailedToSave:
      if (static_cast<int32_t>(upload->state) != -1) {
        return 0;
      }
      supportPinataPhoto_meSetUploadMode(kModeResult);
      return 0;
    case kModeResult:
      if (static_cast<int32_t>(upload->state) != -1) {
        return 0;
      }
      supportPinataPhoto_meSetUploadMode(kModeFailed);
      return 0;
    case kModeFailed:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8258DAD0, supportPinataPhoto_meTickUpload);

// supportPinataPhoto_meSetUploadMode(mode): the upload moved to a mode, unless it is in it: 1 asks to upload again (a
// pip) when the entry needs it, 2 opens the pips scene, 3 renders and writes the vision card and opens the thumbnail
// file under the saving screen, 4 submits the photo (or, signed out, fails as 7), 5 writes the content file, 6 shows
// the failed to save pip, 7 shows the result pip.
void supportPinataPhoto_meSetUploadMode(int32_t mode) {
  supportPinataPhotoUpload_s* const upload = Upload();
  if (upload->mode == mode) {
    return;
  }
  uint8_t aid[obj::kAidSize] = {};
  supportPinataPhotoThumbnailLayout_s* const entry = upload->entry;
  for (;;) {
    upload->mode = mode;
    switch (mode) {
      case kModeStart:
        if (entry->pictureSet != 0 || entry->needed == 0) {
          upload->state = kNoHandle;
          return;
        }
        game::gameAssetRefGetAid(kPipUploadAgain, aid);
        supportPinataMsg_Send_SetClearPlayerStat(kStatPhotoUploadAllowed, 0);
        upload->state = ShowUploadPip(aid, nullptr);
        return;
      case kModePips:
        if (entry->pictureSet != 0) {
          supportPinataPhoto_meOpenPipsScene();
          return;
        }
        upload->pipsScene = kNoHandle;
        return;
      case kModeSaving: {
        int32_t queued = 1;
        if (entry->pictureSet != 0) {
          ui::PhotosVisioncard__SetCaption(upload->name);
          ui::PhotosVisioncard__SetCard(&entry->card);
          const void* const header = db::dbTextureGetCurrentFrameHeaderData(ui::PhotosVisioncardGetTexture(ui::uiGetPhotosVisionCard()));
          supportPinataPhoto_meRequestWrite(&upload->pending, header, 0, 0, supportPinataPhoto_meQueueUpload);
          queued = 0;
        }
        upload->queued = queued;
        if (supportPinataSaveGameContentThumbnailRead() == 0 && supportPinataSaveGameContentThumbnailData() == nullptr) {
          supportPinataSaveGameLoadThumbnail(supportPinataSaveGameGetContent());
        }
        if (static_cast<int32_t>(upload->savingUi) != -1) {
          return;
        }
        upload->savingUi = ui::uiGameShowSaving(nullptr);
        return;
      }
      case kModeSubmitting: {
        if (live::liveUserGroupIsDefaultUserSignedInLive() == 0) {
          upload->submitResult = kResultSignedOut;
          mode = kModeResult;
          continue;
        }
        const void* data = nullptr;
        uint32_t size = 0;
        if (entry->pictureSet != 0) {
          data = render::renderBufferGetPointer(upload->pending);
          size = render::renderBufferGetSize(upload->pending);
        } else {
          data = upload->data;
          size = upload->dataSize;
        }
        supportPinataPhotoFile_s* const file = upload->file;
        const uint64_t id = GetUploadId();
        upload->submitting = file;
        upload->submitResult = 0;
        const uint32_t user = ui::uiSystemInstGetUserIndex();
        upload->submitDetail = -1;
        supportPinataPhotoSubmit_s* const submit = supportPinataPhotoGetSubmit();
        submit->elapsed = 0.0f;
        submit->data = data;
        submit->size = size;
        // The entry is the block the stats are read from (supportPinataPhotoSource_s lays it out as they reach it).
        submit->source = reinterpret_cast<const supportPinataPhotoSource_s*>(entry);
        submit->packed = id;
        submit->user = user;
        submit->doneCallback = supportPinataPhoto_meSetUploadTarget;
        submit->state = kPhotoSubmitWaiting;
        file->submitting = 1;
        upload->submitting->targetSet = 0;
        return;
      }
      case kModeWriting: {
        gl::glMemClear1(&entry->card, 0, kPhotoCardSize);
        const int32_t saved = entry->pictureSet;
        if (saved == 0) {
          entry->needed = 1;
        }
        entry->pictureSet = 0;
        supportPinataPhotoFile_s* const file = upload->file;
        supportPinataPhoto_meWriteContent(file, &file->unit, &file->open, entry, upload->data, upload->dataB);
        entry->pictureSet = saved;
        return;
      }
      case kModeFailedToSave: {
        ReleaseUploadWork();
        ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
        char16_t* const text = ui::uiGetTextBuffer();
        platform::ContentGetDeviceName(upload->file->deviceId, text, kTextBufferSize);
        const int32_t length = xapi::lstrlenW(text);
        ui::uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(length) + 1);
        game::gameAssetRefGetAid(kPipFailedToSave, aid);
        upload->state = ShowUploadPip(aid, args);
        ui::uiLocTextArgListRelease(args);
        return;
      }
      case kModeResult:
        if (entry->pictureSet != 0 && upload->submitResult == 0) {
          entry->pictureSet = 0;
        }
        ReleaseUploadWork();
        supportPinataPhoto_meGetPipsAsset(static_cast<uint32_t>(upload->submitResult), aid);
        upload->state = ShowUploadPip(aid, nullptr);
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_8258DF10, supportPinataPhoto_meSetUploadMode);

}  // namespace detip::native::support
