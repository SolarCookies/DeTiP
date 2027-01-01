// game_profile, native: the player's game profile on a storage device (stage 1 game/game_profile.cpp): the list of
// the device's saves that belong to the player, the profile's dialogs, and the online stats handles the profile keeps.
//
// The profile's save data (meGameProfileBuildSaveData: its size, version 3, the player's description and the digital
// objects' settings) is host order natively, as the description module writes its components and the save slot reads
// the size word (support's supportPinataSaveGame_meGetFirstWord).

#include "game/game/game_profile.h"
#include "game/game/game_profile_types.h"

#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app.h"
#include "game/app/app_main_file_types.h"
#include "game/app/app_scene.h"
#include "game/app/app_types.h"
#include "game/desc/desc.h"
#include "game/desc/desc_tags.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/draw/draw.h"
#include "game/ds/ds_list2.h"
#include "game/fs/fs.h"
#include "game/fs/fs_game/fs_game_types.h"
#include "game/game/game.h"
#include "game/game/game_digitalobjects.h"
#include "game/game/game_digitalobjects/game_digitalobjects_tags.h"
#include "game/game/game_profile_pending.h"
#include "game/game_event/game_event.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live.h"
#include "game/obj/obj.h"
#include "game/pad/pad.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/stats/stats.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_system.h"

namespace detip::native::game {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The online stats' modes and the requests' sizes (the read sends the 640 byte stats block, the write gets 4096 bytes).
constexpr int32_t kOnlineStatsNone = 0;
constexpr int32_t kOnlineStatsRead = 1;
constexpr int32_t kOnlineStatsWrite = 2;
constexpr uint32_t kOnlineStatsDataSize = 640;
constexpr uint32_t kOnlineStatsWriteSize = 4096;
constexpr uint32_t kOnlineStatsRequestKind = 2;

// The player stat a profile marks once the player was told every rosette is won.
constexpr uint32_t kStatSaved = 9382;

// The profile save: the header before the description (its size and version) and the description's end component the
// count leaves out.
constexpr uint32_t kProfileVersion = 3;
constexpr uint32_t kProfileHeaderBytes = 8;
constexpr uint32_t kDescEndBytes = 68;
constexpr uint32_t kProfileNotAProfile = 8;  // a first word a profile never has

// The buttons held as the profile starts that make it ask before loading and keep the digital objects out.
constexpr uint32_t kComboButtons = 0xD104;

// The tag a save needs to be usable (the save menu's).
constexpr int32_t kTagSave = 6;

// The user's two game settings a new profile takes.
constexpr uint32_t kSettingProfileWord = 0x10040002;
constexpr uint32_t kSettingProfileFlag = 0x10040015;

// The saving's unit 1 (the profile) is blocked while a loaded profile's description runs: the guest's constant word
// at 0x82BA6D2C.
constexpr uint32_t kProfileLoadBlock = 0x20000000;

// The answers of meGameProfileTickCheckDeviceValidityForProfileCheck (gameProfileCheckDeviceForProfileResult_e).
constexpr uint32_t kCheckBusy = 0;
constexpr uint32_t kCheckNone = 1;
constexpr uint32_t kCheckOne = 2;
constexpr uint32_t kCheckMultiple = 3;

// The dialogs the tick opens (gameEventCreateButtonsAndPopup's text line).
constexpr uint32_t kConfirmLoadText = 258;
constexpr uint32_t kWarnWrongStorageText = 50;

// objMsg_System_UnableToSaveSavedGame_s (message 250, 8 bytes).
constexpr uint32_t kMsgUnableToSaveSavedGame = 250;
struct gameProfileMsgUnableToSave_s {
  obj::objMsg_s header;
  uint32_t uniqueId;
};

// The profile's save names: the slot's prefix, then, when the names carry the player's id, "%d_%d_%d".
constexpr uint32_t kNameCopySize = 42;
constexpr int32_t kNameSuffixFields = 3;

// sscanf(text, "%d_%d_%d", ...): how many of the three numbers the text holds before it stops matching.
int32_t ScanNameSuffix(const char* text, int32_t* fields) {
  for (int32_t field = 0; field < kNameSuffixFields; ++field) {
    if (field != 0) {
      if (*text != '_') {
        return field;
      }
      ++text;
    }
    char* end = nullptr;
    const long value = std::strtol(text, &end, 10);
    if (end == text) {
      return field;
    }
    fields[field] = static_cast<int32_t>(value);
    text = end;
  }
  return kNameSuffixFields;
}

gameProfileWorkspace_s& Workspace() {
  return *gameProfileGetWorkspace();
}

scene::scenePinataSavingUnit_s& ProfileSavingUnit() {
  return scene::scenePinataSavingGetWorkspace()->units[scene::kSavingUnitProfile];
}

// A popup callback of the profile, as the popup's button bar calls it (context, result, value).
gameEventPopupFunc AsPopupFunc(void (*callback)(void*, uint32_t, uint32_t)) {
  return reinterpret_cast<gameEventPopupFunc>(reinterpret_cast<void (*)()>(callback));
}

void DestroyDialog(gameProfileWorkspace_s& workspace) {
  gameEventDestroyButtonsAndPopup(&workspace.buttonMenu, &workspace.pip, 1);
}

// The leave half of meGameProfileSetMode, inlined by the tick: a dialog mode's dialog destroyed (the two write
// confirmations let their reserved device go first), and the create and load modes' file let go with the saving
// message. Retail quirk: the file unit is written without a null check once the content unit is there.
void LeaveMode(gameProfileWorkspace_s& workspace) {
  switch (workspace.mode) {
    case kGameProfileReadWarnSelectStorage:
    case kGameProfileWriteWarnWrongStorage:
    case kGameProfileReadConfirmLoad:
      DestroyDialog(workspace);
      break;
    case kGameProfileWriteConfirmation:
    case kGameProfileWriteOverwriteConfirmation:
      if (workspace.reservedDevice != nullptr) {
        app::appMainFileReservedDevice_s* reserved = workspace.reservedDevice;
        reserved->set = 0;
        reserved->deviceId = 0;
        workspace.reservedDevice = nullptr;
      }
      DestroyDialog(workspace);
      break;
    case kGameProfileWriteCreateFile:
    case kGameProfileLoadFile:
      if (workspace.contentUnit != nullptr) {
        app::appMainFileUnit_s* unit = workspace.contentUnit;
        --unit->counter;
        if (unit->counter == 0) {
          unit->flagForClose = 1;
        }
        workspace.fileUnit->flagForClose = 1;
        workspace.contentUnit = nullptr;
        workspace.fileUnit = nullptr;
      }
      ui::uiGameCloseSaving(workspace.saveMessage);
      workspace.saveMessage = kNoHandle;
      break;
    default:
      break;
  }
}

// A dialog mode entered: the mode set, then its dialog opened with the callback taking the answer.
void EnterDialog(gameProfileWorkspace_s& workspace, int32_t mode, uint32_t text, gameEventPopupFunc callback) {
  workspace.mode = mode;
  gameEventCreateButtonsAndPopup(&workspace.buttonMenu, &workspace.pip, nullptr, text, callback, nullptr);
}

// LoadFile entered: the load of the save at loadIndex begins (its content and file units go to the workspace) and the
// saving message shows. Stage 1 passes a fifth word (-1) the native load takes no more.
void EnterLoadFile(gameProfileWorkspace_s& workspace) {
  const uint32_t blockSize = workspace.list.blockSize;
  workspace.mode = kGameProfileLoadFile;
  const auto* save = reinterpret_cast<const platform::ContentData_s*>(workspace.list.base.get() + blockSize * workspace.loadIndex);
  support::supportPinataSaveGameBeginLoad(support::kSaveGameSlotProfile, save, &workspace.contentUnit, &workspace.fileUnit);
  workspace.saveMessage = ui::uiGameShowSaving(nullptr);
}

// Write_GetFileList entered: the device's saves enumerated, or the flow over when there is no device.
void EnterWriteGetFileList(gameProfileWorkspace_s& workspace) {
  workspace.mode = kGameProfileWriteGetFileList;
  if (meGameProfileSetupCheckDeviceValidityForProfileCheck() == 0) {
    meGameProfileSetMode(kGameProfileFinished);
  }
}

// Finished entered: the enumeration released and the list of saves emptied.
void EnterFinished(gameProfileWorkspace_s& workspace) {
  fs::fsGameEnumInst_s* const fileEnum = workspace.fileEnum;
  workspace.mode = kGameProfileFinished;
  if (fileEnum != nullptr) {
    fs::fsGameEnumInstRelease(fileEnum);
    workspace.fileEnum = nullptr;
  }
  workspace.list.listSize = 0;
  workspace.list.top = workspace.list.base;
}

// The one save found is loaded: straight away, or after asking when the combo was held.
void LoadSave(gameProfileWorkspace_s& workspace, uint32_t ask) {
  LeaveMode(workspace);
  if (ask != 0) {
    EnterDialog(workspace, kGameProfileReadConfirmLoad, kConfirmLoadText, AsPopupFunc(meGameProfileSelectionDone));
  } else {
    EnterLoadFile(workspace);
  }
}

// A live support request of the online stats let go.
void ReleaseRequest(Ptr<gameProfileOnlineStatsPlayer_s>& request) {
  if (request != nullptr) {
    live::liveSupportRequestRelease(reinterpret_cast<live::liveSupportRequest_s*>(request.get()));
    request = nullptr;
  }
}

// The modes of a file unit and its content unit, 0 for one there is not (the guest reads them from address 0).
int32_t FileMode(const app::appMainFileSubUnit_s* file) {
  return file != nullptr ? file->mode : 0;
}

int32_t UnitMode(const app::appMainFileUnit_s* unit) {
  return unit != nullptr ? unit->mode : 0;
}

}  // namespace

gameProfileWorkspace_s* gameProfileGetWorkspace() {
  static gameProfileWorkspace_s* const workspace = static_cast<gameProfileWorkspace_s*>(AllocateCleared(sizeof(gameProfileWorkspace_s)));
  return workspace;
}

gameProfileOnlineStats_s* gameProfileGetOnlineStats() {
  static gameProfileOnlineStats_s* const online = static_cast<gameProfileOnlineStats_s*>(AllocateCleared(sizeof(gameProfileOnlineStats_s)));
  return online;
}

int32_t gameProfileGetMode() {
  return Workspace().mode;
}

int32_t gameProfileGetSignedIn() {
  return Workspace().mode;
}

int32_t gameProfileGetActive() {
  return Workspace().mode;
}

int32_t gameProfileIsActive() {
  return Workspace().mode;
}

// meGameProfileSetOnlineStatsMode(mode): the online stats requests for mode: none for 0, the stats read (with its data
// built) for 1, the write for 2. A request that cannot be made falls back to mode 0. 0 when the mode does not change,
// else 1. The request's name word (the guest's string at 0x82137818) is not read natively.
int32_t meGameProfileSetOnlineStatsMode(uint32_t mode) {
  gameProfileOnlineStats_s* const online = gameProfileGetOnlineStats();
  Ptr<gameProfileOnlineStatsPlayer_s>& readRequest = online->players[0];
  Ptr<gameProfileOnlineStatsPlayer_s>& writeRequest = online->players[1];
  if (static_cast<int32_t>(mode) == online->inPlay) {
    return 0;
  }
  if (online->inPlay == kOnlineStatsRead) {
    ReleaseRequest(readRequest);
  } else if (online->inPlay == kOnlineStatsWrite) {
    ReleaseRequest(writeRequest);
  }
  online->inPlay = static_cast<int32_t>(mode);
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (static_cast<int32_t>(mode) == kOnlineStatsNone) {
    ReleaseRequest(readRequest);
    ReleaseRequest(writeRequest);
  } else if (static_cast<int32_t>(mode) == kOnlineStatsRead) {
    uint8_t data[kOnlineStatsDataSize] = {};
    gameProfileBuildOnlineStatsData(data);
    readRequest = reinterpret_cast<gameProfileOnlineStatsPlayer_s*>(live::liveSupportRequestCreate(kOnlineStatsRequestKind, kOnlineStatsRead, user, 0, data, kOnlineStatsDataSize));
    if (readRequest == nullptr) {
      meGameProfileSetOnlineStatsMode(kOnlineStatsNone);
    }
  } else if (static_cast<int32_t>(mode) == kOnlineStatsWrite) {
    writeRequest = reinterpret_cast<gameProfileOnlineStatsPlayer_s*>(live::liveSupportRequestCreate(kOnlineStatsRequestKind, kOnlineStatsWrite, user, 0, nullptr, kOnlineStatsWriteSize));
    if (writeRequest == nullptr) {
      meGameProfileSetOnlineStatsMode(kOnlineStatsNone);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824D9060, meGameProfileSetOnlineStatsMode);

// meGameProfileSetStatSaved(): sets player stat 9382. The guest returns the send's answer; the native send answers
// nothing, so 0.
uint32_t meGameProfileSetStatSaved() {
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatSaved, 1);
  return 0;
}
DETIP_NATIVE(sub_824D91C8, meGameProfileSetStatSaved);

// gameProfileInit(): the workspace reset (no dialogs, no saves listed), the signed in state read, then the player and
// stats modules set up with a new player and no digital objects.
void gameProfileInit() {
  gameProfileWorkspace_s& workspace = Workspace();
  workspace.mode = kGameProfileInactive;
  workspace.fileEnum = nullptr;
  workspace.fileUnit = nullptr;
  workspace.loadIndex = 0;
  workspace.forceGuide = 1;
  workspace.contentUnit = nullptr;
  workspace.isAvailableForSave = 0;
  workspace.buttonMenu = kNoHandle;
  workspace.signedIn = 0;
  workspace.pip = kNoHandle;
  workspace.saveMessage = kNoHandle;
  workspace.reservedDevice = nullptr;
  workspace.comboHeld = 0;
  ds::dsList2ConstructX(&workspace.list, static_cast<int32_t>(sizeof(platform::ContentData_s)), 4, 0);
  workspace.signedIn = live::liveUserGroupGetSignedInMask(0) != 0 ? 1u : 0u;
  player::playerMainInit();
  stats::statsManagerInit();
  player::playerMainNew(0xFF, 1);
  gameDigitalObjectsClearList();
}
DETIP_NATIVE(sub_824D91D8, gameProfileInit);

// gameProfileActivate(forceGuide, allowSave): the profile dialogs start (the guide always forced in retail) unless they
// already run; whether the combo is held on the active pad is noted first.
void gameProfileActivate([[maybe_unused]] uint32_t forceGuide, uint32_t allowSave) {
  gameProfileWorkspace_s& workspace = Workspace();
  workspace.forceGuide = 1;
  workspace.allowSave = allowSave;
  if (workspace.mode != kGameProfileInactive) {
    return;
  }
  const pad::padHistory_s& history = pad::padHardwareGetWorkspace()->pads[ui::uiSystemInstGetUserIndex()]->history;
  workspace.comboHeld = history.history[history.currentPage].buttons == kComboButtons ? 1u : 0u;
  meGameProfileSetMode(kGameProfileActive);
}
DETIP_NATIVE(sub_824D9E58, gameProfileActivate);

// gameProfileIsAvailableForSave(): saving is offered: the profile allows it, the tutorial is not running and the save
// tag is usable.
int32_t gameProfileIsAvailableForSave() {
  if (Workspace().isAvailableForSave == 0 || player::playerInstGetTutorialFlag() != 0) {
    return 0;
  }
  return support::supportPinataTagIsUsable(kTagSave) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824D9ED8, gameProfileIsAvailableForSave);

// meGameProfileBuildSaveData(): the profile save: a header (its size, version 3), the local player's description and
// the digital objects settings, in one new allocation; the two parts are freed. An empty description (the guest reads
// address 0 then) counts as none and leaves its bytes clear. Natively the profile's tag section follows (its tags by
// key and the mod tags' stats, docs/native_tags.md 3.5), and the size counts it.
void* meGameProfileBuildSaveData() {
  desc::descList_s description{};
  tags::SaveDictionary profileTags;
  {
    const tags::ScopedSave tagScope(&profileTags);
    player::playerInstSaveToProfile(player::playerInstGetLocalPlayer(), &description);
  }
  std::vector<uint8_t> tagSection;
  tags::AppendProfileSection(tagSection, profileTags, tags::ProfileRawTags{desc::descTagsSave(description.components), gameDigitalObjectsTagsSave()});
  uint32_t settingsSize = 0;
  uint8_t* const settings = gameDigitalObjectsSettingsOutputToBuffer(&settingsSize);
  const uint8_t* const profile = description.components;
  uint32_t descBytes = 0;
  if (profile != nullptr) {
    desc::desc_meCountEntries(profile, &descBytes);
  }
  const uint32_t profileSize = descBytes + kDescEndBytes;
  const uint32_t total = profileSize + settingsSize + kProfileHeaderBytes + static_cast<uint32_t>(tagSection.size());
  auto* const save = static_cast<uint8_t*>(gl::glMemAlloc(total));
  std::memcpy(save, &total, sizeof(total));
  std::memcpy(save + 4, &kProfileVersion, sizeof(kProfileVersion));
  uint8_t* const profileData = save + kProfileHeaderBytes;
  if (profile != nullptr) {
    std::memcpy(profileData, profile, profileSize);
  } else {
    std::memset(profileData, 0, profileSize);
  }
  uint8_t* const settingsData = profileData + profileSize;
  if (settingsSize != 0) {
    std::memcpy(settingsData, settings, settingsSize);
  }
  std::memcpy(settingsData + settingsSize, tagSection.data(), tagSection.size());
  gl::glMemFree(description.components.get());
  gl::glMemFree(settings);
  return save;
}
DETIP_NATIVE(sub_824D9F48, meGameProfileBuildSaveData);

// meGameProfileCreateListOfValidProfiles(): the saves found on the device whose name is the profile slot's prefix;
// when the slot's names carry the player's id, only those whose "%d_%d_%d" suffix names the local player's profile.
// Answers how many.
uint32_t meGameProfileCreateListOfValidProfiles() {
  gameProfileWorkspace_s& workspace = Workspace();
  workspace.list.listSize = 0;
  workspace.list.top = workspace.list.base;
  const fs::fsGameEnumInst_s* const fileEnum = workspace.fileEnum;
  const auto* const saves = static_cast<const platform::ContentData_s*>(fileEnum->buffer.get());
  const support::supportPinataSaveGameSlot_s& slot = support::supportPinataSaveGameGetSlots()[support::kSaveGameSlotProfile];
  for (uint32_t i = 0; i < fileEnum->itemCount; ++i) {
    const platform::ContentData_s& save = saves[i];
    const char* const prefix = slot.prefix;
    const char* const name = save.fileName;
    char copy[kNameCopySize] = {};
    const size_t prefixLength = std::strlen(prefix);
    if (prefixLength != std::strlen(name)) {
      continue;
    }
    std::memcpy(copy, name, prefixLength < kNameCopySize - 1 ? prefixLength : kNameCopySize - 1);  // strncpy_s(copy, 42, name, length)
    if (gl::glStringCompare(copy, slot.prefix) != 0) {
      continue;
    }
    const player::playerInst_s* const local = player::playerInstGetLocalPlayer();
    if (slot.tiedToPlayer != 0 && local != nullptr) {
      uint32_t id[2] = {};
      std::memcpy(id, player::playerInstGetProfile(local)->id, sizeof(id));  // high word first, as the names carry it
      int32_t fields[kNameSuffixFields] = {};
      if (ScanNameSuffix(name + prefixLength, fields) != kNameSuffixFields) {
        continue;
      }
      if (id[0] != static_cast<uint32_t>(fields[1]) && id[1] != static_cast<uint32_t>(fields[2])) {
        continue;
      }
    }
    void* const block = ds::dsList2Insert(&workspace.list);
    std::memcpy(block, &save, sizeof(platform::ContentData_s));
  }
  return workspace.list.listSize;
}
DETIP_NATIVE(sub_824DA4D0, meGameProfileCreateListOfValidProfiles);

// meGameProfileLoadSettings(loaded, failed): whether the file just read is a profile (*loaded) and whether reading it
// failed or was cancelled (*failed). A loaded version 3 profile runs its description (the profile's saving held off
// meanwhile) and, unless the combo was held, loads the digital objects' settings after it; either way the profile's
// auto save takes the file, and the photo device becomes the profile's.
void meGameProfileLoadSettings(uint32_t* loaded, uint32_t* failed) {
  gameProfileWorkspace_s& workspace = Workspace();
  app::appMainFileSubUnit_s* fileUnit = workspace.fileUnit;
  app::appMainFileUnit_s* contentUnit = workspace.contentUnit;
  const int32_t fileState = FileMode(fileUnit);
  // Native only: a file that could not be opened completes without data, which counts as a failed read.
  const bool isUnreadable = fileState == app::kSubModeProcessingComplete && fileUnit->data.get() == nullptr;
  const uint32_t isLoaded = fileState == app::kSubModeProcessingComplete && !isUnreadable ? 1u : 0u;
  *loaded = isLoaded;
  *failed = (UnitMode(contentUnit) == app::kUnitModeError || fileState == app::kSubModeError || isUnreadable) ? 1u : 0u;
  if (isLoaded == 0) {
    return;
  }
  const auto* const data = static_cast<const uint8_t*>(fileUnit->data.get());
  uint32_t size = 0;
  uint32_t version = 0;
  std::memcpy(&size, data, sizeof(size));
  std::memcpy(&version, data + 4, sizeof(version));
  scene::scenePinataSavingUnit_s& saving = ProfileSavingUnit();
  if (size != kProfileNotAProfile && version == kProfileVersion) {
    const uint8_t* const profile = data + kProfileHeaderBytes;
    saving.saveBlocked = static_cast<int32_t>(static_cast<uint32_t>(saving.saveBlocked) | kProfileLoadBlock);
    uint32_t descBytes = 0;
    desc::desc_meCountEntries(profile, &descBytes);
    // Native only: the profile's tags by key (docs/native_tags.md 3.5 and 3.9).
    tags::ProfileRawTags rawTags;
    const tags::LoadDictionary profileTags = tags::ReadProfileSection(data, size, &rawTags);
    const tags::ScopedLoad tagScope(&profileTags);
    const std::vector<uint8_t> description = desc::descTagsLoad(profile, rawTags.description);
    if (diggablesurface::descComExecuteList(0, description.data()) == 0) {
      *loaded = 0;
      *failed = 1;
      return;
    }
    if (workspace.comboHeld == 0) {
      gameDigitalObjectsLoadSettings(profile + descBytes + kDescEndBytes, rawTags.crates);
    }
    saving.saveBlocked = static_cast<int32_t>(static_cast<uint32_t>(saving.saveBlocked) & ~kProfileLoadBlock);
    fileUnit = workspace.fileUnit;
    contentUnit = workspace.contentUnit;
  }
  scene::scenePinataSavingAutoSaveSet(scene::kSavingUnitProfile, &contentUnit->content.contentData, &fileUnit->header);
  support::supportPinataSaveGameContentOpenValue() = saving.content.deviceId;
}
DETIP_NATIVE(sub_824DA690, meGameProfileLoadSettings);

// meGameProfileSetupPlayerProfile(fromSettings): a new player with no digital objects; from the settings, its profile
// takes the user's two game settings (0x10040002, and whether 0x10040015 is 1).
void meGameProfileSetupPlayerProfile(uint32_t fromSettings) {
  player::playerMainNew(0xFF, 1);
  gameDigitalObjectsClearList();
  desc::descTagsClear();
  if (fromSettings == 0) {
    return;
  }
  player::profileInst_s* const profile = player::playerInstGetProfile(player::playerInstGetCurrentPlayer());
  uint32_t word = 0;
  const uint32_t userIndex = ui::uiSystemInstGetUserIndex();
  meGetSetting(userIndex, kSettingProfileWord, &word);
  profile->unknown_10 = 0;
  uint32_t flag = 0;
  profile->unknown_14 = word;
  meGetSetting(userIndex, kSettingProfileFlag, &flag);
  profile->unknown_08 = static_cast<int32_t>(flag) == 1 ? 1u : 0u;
}
DETIP_NATIVE(sub_824DA7C8, meGameProfileSetupPlayerProfile);

// meGameProfileClearPlayerProfile(): the active player deleted with the digital objects, the three auto save units
// cleared, no saves listed, the dialogs closed and the gamma reset.
void meGameProfileClearPlayerProfile() {
  player::playerInst_s* const active = player::playerInstGetCurrentPlayer();
  if (active != nullptr) {
    player::playerMainDelete(active);
  }
  gameDigitalObjectsClearList();
  desc::descTagsClear();
  scene::scenePinataSavingWorkspace_s* const saving = scene::scenePinataSavingGetWorkspace();
  saving->unknown_00C = 1;
  for (uint32_t unit = 0; unit < scene::kSavingUnits; ++unit) {
    scene::scenePinataSavingAutoSaveSet(unit, nullptr, nullptr);
  }
  saving->unknown_00C = 0;
  gameProfileWorkspace_s& workspace = Workspace();
  workspace.list.listSize = 0;
  support::supportPinataSaveGameContentOpenValue() = 0;
  workspace.list.top = workspace.list.base;
  gameEventDestroyButtonsAndPopup(&workspace.buttonMenu, &workspace.pip, 1);
  workspace.isAvailableForSave = 0;
  draw::drawGammaReset();
}
DETIP_NATIVE(sub_824DA8A0, meGameProfileClearPlayerProfile);

// meGameProfileSelection(context): the storage selection dialog's answer: select storage to read.
void meGameProfileSelection([[maybe_unused]] void* context) {
  Workspace().pip = kNoHandle;
  meGameProfileSetMode(kGameProfileReadSelectStorage);
}
DETIP_NATIVE(sub_824DA988, meGameProfileSelection);

// meGameProfileSelectionDone(context, result, choice): the profile is done; choice 0 notes the combo in the workspace.
void meGameProfileSelectionDone([[maybe_unused]] void* context, [[maybe_unused]] uint32_t result, uint32_t choice) {
  gameProfileWorkspace_s& workspace = Workspace();
  workspace.pip = kNoHandle;
  workspace.comboHeld = choice == 0 ? 1u : 0u;
  meGameProfileSetMode(kGameProfileLoadFile);
}
DETIP_NATIVE(sub_824DA9A0, meGameProfileSelectionDone);

// meGameProfileCreationConfirmation(context, result, choice): no means pick a device to write to; yes leaves the
// session properties' mode when it is set, and ends.
void meGameProfileCreationConfirmation([[maybe_unused]] void* context, [[maybe_unused]] uint32_t result, uint32_t choice) {
  Workspace().pip = kNoHandle;
  if (choice == 0) {
    meGameProfileSetMode(kGameProfileWriteSelectStorage);
    return;
  }
  if (gameLiveSessionPropertiesGetState()->mode != 0) {
    gameLiveSessionPropertiesSetMode(0);
  }
  meGameProfileSetMode(kGameProfileFinished);
}
DETIP_NATIVE(sub_824DA9C8, meGameProfileCreationConfirmation);

// meGameProfileOverwriteConfirmation(context, result, choice): no means create the file, yes ends.
void meGameProfileOverwriteConfirmation([[maybe_unused]] void* context, [[maybe_unused]] uint32_t result, uint32_t choice) {
  Workspace().pip = kNoHandle;
  meGameProfileSetMode(choice == 0 ? kGameProfileWriteCreateFile : kGameProfileFinished);
}
DETIP_NATIVE(sub_824DAA30, meGameProfileOverwriteConfirmation);

// meGameProfileCreationWarnWrong(context): back to picking a device to write to.
void meGameProfileCreationWarnWrong([[maybe_unused]] void* context) {
  Workspace().pip = kNoHandle;
  meGameProfileSetMode(kGameProfileWriteSelectStorage);
}
DETIP_NATIVE(sub_824DAA58, meGameProfileCreationWarnWrong);

// meGameProfileSetupCheckDeviceValidityForProfileCheck(): with a valid device, the profile's auto save reserves it and
// a new enumeration of its saves starts. 0 when there is no device. Stage 1 passes the enumeration's flags, content
// type and item count (1, 4096, 500); the native enumeration takes its own.
int32_t meGameProfileSetupCheckDeviceValidityForProfileCheck() {
  fs::fsGameDeviceWorkspace_s* const chosen = fs::fsGameDeviceGetWorkspace();
  if (fs::fsGameDeviceIsValidDeviceId(&chosen->deviceId) == 0) {
    return 0;
  }
  const uint32_t device = chosen->deviceId;
  scene::scenePinataSavingAutoSaveReserveDrive(scene::kSavingUnitProfile, device);
  gameProfileWorkspace_s& workspace = Workspace();
  const uint32_t userIndex = ui::uiSystemInstGetUserIndex();
  if (workspace.fileEnum != nullptr) {
    fs::fsGameEnumInstRelease(workspace.fileEnum);
    workspace.fileEnum = nullptr;
  }
  if (device == 0) {
    return 0;
  }
  fs::fsGameEnumInstInit(&workspace.fileEnum, static_cast<int32_t>(userIndex), device);
  return 1;
}
DETIP_NATIVE(sub_824DAA70, meGameProfileSetupCheckDeviceValidityForProfileCheck);

// meGameProfileTickCheckDeviceValidityForProfileCheck(): 0 while the enumeration runs, then 1 when the device has no
// saves of the player, 2 for exactly one, 3 for more.
uint32_t meGameProfileTickCheckDeviceValidityForProfileCheck() {
  gameProfileWorkspace_s& workspace = Workspace();
  fs::fsGameEnumInstTick(workspace.fileEnum);
  const fs::fsGameEnumInst_s* const fileEnum = workspace.fileEnum;
  if (fileEnum->pending != 0) {
    return kCheckBusy;
  }
  if (fileEnum->itemCount == 0) {
    return kCheckNone;
  }
  const uint32_t count = meGameProfileCreateListOfValidProfiles();
  if (count == 0) {
    return kCheckNone;
  }
  return count == 1 ? kCheckOne : kCheckMultiple;
}
DETIP_NATIVE(sub_824DAB10, meGameProfileTickCheckDeviceValidityForProfileCheck);

// gameProfileTick(): one step of the profile flow. Once the guide's sign in is down the device is checked for the
// player's saves: one is loaded (after asking, when the combo was held), several ask for a device to read from, none
// asks to create a profile. Creating one waits for the device selector and the new file; a load that fails reserves its
// device and offers to overwrite. The modes the tick moves to itself it enters inline, as the original inlines
// meGameProfileSetMode there.
void gameProfileTick() {
  gameProfileWorkspace_s& workspace = Workspace();
  switch (workspace.mode) {
    case kGameProfileActive:
      if ((app::appMainGuideGetInst()->activeBlades & app::kBladeLogon) == 0) {
        meGameProfileSetMode(kGameProfileReadWhatFilesExist);
      }
      return;
    case kGameProfileReadWhatFilesExist: {
      const uint32_t result = meGameProfileTickCheckDeviceValidityForProfileCheck();
      if (result == kCheckNone) {
        meGameProfileSetMode(kGameProfileWriteConfirmation);
      } else if (result == kCheckOne) {
        const uint32_t ask = workspace.comboHeld;
        workspace.loadIndex = 0;
        // The save's content data starts with its device.
        fs::fsGameDeviceGetWorkspace()->deviceId = reinterpret_cast<const platform::ContentData_s*>(workspace.list.base.get())->deviceId;
        LoadSave(workspace, ask);
      } else if (result == kCheckMultiple) {
        meGameProfileSetMode(kGameProfileReadWarnSelectStorage);
      }
      return;
    }
    case kGameProfileReadSelectStorage:
      if (fs::fsGameDeviceGetWorkspace()->deviceChanged == 0) {
        meGameProfileSetMode(kGameProfileReadGetFileList);
      }
      return;
    case kGameProfileReadGetFileList: {
      const uint32_t result = meGameProfileTickCheckDeviceValidityForProfileCheck();
      if (result == kCheckNone) {
        meGameProfileSetMode(kGameProfileWriteConfirmation);
      } else if (result == kCheckOne) {
        const uint32_t ask = workspace.comboHeld;
        workspace.loadIndex = 0;
        LoadSave(workspace, ask);
      }
      return;
    }
    case kGameProfileWriteSelectStorage:
      if (fs::fsGameDeviceGetWorkspace()->deviceChanged != 0) {
        return;
      }
      if (fs::fsGameDeviceIsValidDeviceId(&fs::fsGameDeviceGetWorkspace()->deviceId) == 0) {
        meGameProfileSetMode(kGameProfileWriteConfirmation);
        return;
      }
      LeaveMode(workspace);
      EnterWriteGetFileList(workspace);
      return;
    case kGameProfileWriteCreateFile: {
      app::appMainFileSubUnit_s* const fileUnit = workspace.fileUnit;
      app::appMainFileUnit_s* const contentUnit = workspace.contentUnit;
      const int32_t fileMode = FileMode(fileUnit);
      const int32_t unitMode = UnitMode(contentUnit);
      if (fileMode == app::kSubModeProcessingComplete) {
        scene::scenePinataSavingAutoSaveSet(scene::kSavingUnitProfile, &contentUnit->content.contentData, &fileUnit->header);
        workspace.isAvailableForSave = 1;
        support::supportPinataSaveGameContentOpenValue() = ProfileSavingUnit().content.deviceId;
        LeaveMode(workspace);
        EnterFinished(workspace);
      } else if (unitMode == app::kUnitModeError || fileMode == app::kSubModeError) {
        gameProfileMsgUnableToSave_s msg;
        obj::objMsgInit(&msg.header, kMsgUnableToSaveSavedGame);
        msg.uniqueId = 1;
        app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
        meGameProfileSetMode(kGameProfileInactive);
      }
      return;
    }
    case kGameProfileWriteGetFileList: {
      const uint32_t result = meGameProfileTickCheckDeviceValidityForProfileCheck();
      if (result == kCheckNone) {
        meGameProfileSetMode(kGameProfileWriteCreateFile);
      } else if (result == kCheckOne) {
        LeaveMode(workspace);
        EnterDialog(workspace, kGameProfileWriteWarnWrongStorage, kWarnWrongStorageText, meGameProfileCreationWarnWrong);
      }
      return;
    }
    case kGameProfileLoadFile: {
      uint32_t loaded = 0;
      uint32_t failed = 0;
      meGameProfileLoadSettings(&loaded, &failed);
      if (loaded != 0) {
        workspace.isAvailableForSave = 1;
        LeaveMode(workspace);
        EnterFinished(workspace);
      } else if (failed != 0) {
        // The content's device reserved in the first free slot. Retail quirk: with all eight taken the last is reused.
        const uint32_t device = workspace.contentUnit->content.contentData.deviceId;
        app::appMainFileReservedDevice_s* reserved = nullptr;
        for (app::appMainFileReservedDevice_s& slot : app::appMainFileGetWorkspace()->reservedDevices) {
          reserved = &slot;
          if (slot.set == 0) {
            break;
          }
        }
        reserved->deviceId = device;
        workspace.reservedDevice = reserved;
        reserved->set = 1;
        meGameProfileSetMode(kGameProfileWriteOverwriteConfirmation);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824D92A0, gameProfileTick);

}  // namespace detip::native::game
