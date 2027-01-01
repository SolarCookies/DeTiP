// support_pinata_savegame, native: the save game's helpers: the save slots and the photo content record, the save
// header and the empty garden a new save starts from, the content and display names, whether the garden and the profile
// can be saved now and the auto save, the collection count the save game shows (the species the player has unlocked)
// and the unlocked images, the thumbnail read, and the photo submit and the photo requests the card reader's thread
// services.
//
// None of these write the save tree itself: the save's bytes are the save and load manager's (game/serialise), and the
// header (supportPinataSaveGameHeader_s) is written out by the scene's saving as the original does.
//
// Native only and unmarked (the guest keeps these as constant data or statics): supportPinataSaveGameGetSlots,
// supportPinataSaveGameGetContent, supportPinataPhotoGetSubmit and supportPinataPhotoGetRequest.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/garden/garden_types.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_types.h"
#include "game/fs/fs.h"
#include "game/fs/fs_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/render/render_photo.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop_types.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// The species tag ranges the collection counts, and the count it starts from.
constexpr int32_t kFirstSpecies = 3;
constexpr int32_t kSpeciesEnd = 169;
constexpr int32_t kFirstLateSpecies = 382;
constexpr int32_t kLateSpeciesEnd = 429;
constexpr uint32_t kCountedAlways = 3;

constexpr uint32_t kStatAllUnlocked = 9226;
constexpr uint32_t kAutoStatSpecies = 35;
constexpr uint32_t kAutoStatVariant = 36;
constexpr int32_t kTagButterfly = 131;
constexpr int32_t kTagNone = 1;
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassVillager = 2;

// The empty garden a new garden save starts from (its header's size, which the garden slot's size function gives).
constexpr uint32_t kGardenHeaderSize = 48;

// The content's version and the names: the dashboard's loc text, the save's key in it, the name parts.
constexpr uint32_t kContentVersion = 1;
constexpr char kDashboardLocText[] = "dashboardLocText";  // 0x8213F358
constexpr char kSaveGameKey[] = "savegame";            // 0x8213F36C
constexpr char kJustForFun[] = "jff";                  // 0x8213F460
constexpr uint32_t kNameSize = 42;
constexpr uint32_t kDisplayNameSize = 128;
constexpr char16_t kNoText[] = u"";  // the slots' fallback display name ("", read as a wide string)

// The file unit flags a load and a save open their content with.
constexpr uint32_t kFileUnitLoad = 2068;
constexpr uint32_t kFileUnitSave = 2066;
constexpr uint32_t kAllUsers = 0xFFFFFFFFu;

// The error a thumbnail that cannot be loaded keeps (ERROR_FILE_NOT_FOUND, as the console's open of a missing file).
constexpr int32_t kErrorNoThumbnail = 2;

// The player stat messages: 648 sets a stat, 649 a tag's stat, 645 adds to a stat, 653 asks a tag's stat and 646 a stat.
constexpr uint32_t kMsgPlayerStat = 648;
constexpr uint32_t kMsgUnlockStat = 649;
constexpr uint32_t kMsgAddPlayerStat = 645;
constexpr uint32_t kMsgTagStat = 653;
constexpr uint32_t kMsgQueryPlayerStat = 646;

struct PlayerMsg_s {
  obj::objMsg_s head;
  uint32_t words[3];
};

// The scene unit types a garden can be saved from, the one the auto save looks for, and the garden scene's.
constexpr int32_t kSceneGarden = 1;
constexpr int32_t kSceneAutoSave = 20;

// The gift slots: free while each key is 4 or -2.
constexpr uint32_t kGiftSlots = 9;

// A mate controller (class 136) in its mini game mode holds the garden's save.
constexpr uint32_t kClassMateController = 136;

// The cursor marker modes that leave saving alone (1 and 4), and the keys of the cursors a save checks.
constexpr int32_t kMarkerModeIdleA = 1;
constexpr int32_t kMarkerModeIdleB = 4;
constexpr int32_t kFirstCursorKey = -1;
constexpr int32_t kCursorKeyEnd = 4;

constexpr uint32_t kSessionKeyCurrent = 101;
constexpr uint32_t kStatGardenCount = 9203;
constexpr uint32_t kStatGardens = 9135;
constexpr uint32_t kStatGardensJustForFun = 9177;

// The photo submit: seconds before it gives up, the timeout the online call is given and the base of its errors.
constexpr float kPhotoLimit = 120.0f;  // 0x821613FC
constexpr uint32_t kPhotoTimeout = 60000;
constexpr float kPhotoEntryLevel = 6.0f;  // 0x821319B0
constexpr int32_t kTaskPending = 2;

// The photo request messages to the game thread: a photo written (24) and read (26).
constexpr uint32_t kMsgPhotoWritten = 24;
constexpr uint32_t kMsgPhotoRead = 26;


// The unlocked images: the helpers' numbers start past 381, and three garden levels have images.
constexpr int32_t kFirstHelper = 382;
constexpr int32_t kHelperEnd = 429;
constexpr int32_t kHelperNumberBase = 381;
constexpr uint32_t kGardenImages = 3;
constexpr uint32_t kTagStatHelperVisits = 35;
constexpr uint32_t kTagStatVisits = 36;
constexpr uint32_t kImageNameSize = 128;
constexpr uint32_t kImageListAllocSize = 128;

constexpr char kImageMainAnimal[] = "aid_texture_pinata_ui_unlockedimages_main_animal_%i";      // 0x8213F1AC
constexpr char kImageThumbAnimal[] = "aid_texture_pinata_ui_unlockedimages_thumbs_animal_%i";   // 0x8213F1E0
constexpr char kImageMainHelper[] = "aid_texture_pinata_ui_unlockedimages_main_helper_%i";      // 0x8213F218
constexpr char kImageThumbHelper[] = "aid_texture_pinata_ui_unlockedimages_thumbs_helper_%i";   // 0x8213F24C
constexpr char kImageMainGarden[] = "aid_texture_pinata_ui_unlockedimages_main_garden_%i";      // 0x8213F284
constexpr char kImageThumbGarden[] = "aid_texture_pinata_ui_unlockedimages_thumbs_garden_%i";   // 0x8213F2B8
constexpr char kImageMainMisc[] = "aid_texture_pinata_ui_unlockedimages_main_misc_*";           // 0x8213F2F0
constexpr char kImageThumbMisc[] = "aid_texture_pinata_ui_unlockedimages_thumbs_misc_*";        // 0x8213F324

// A copy of a constant string in native memory, so a Ptr can hold it in 32 bit pointer mode too.
const char* NativeString(const char* text) {
  const uint32_t size = static_cast<uint32_t>(std::strlen(text)) + 1;
  char* const copy = static_cast<char*>(gl::glMemAlloc(size));
  std::memcpy(copy, text, size);
  return copy;
}

// The garden slot's data builders: no data of its own (the guest's rex_Null) and the size of its new data, the empty
// garden header (the guest's _sceneControlNetSyncCreateGetParamsSize, which gives 48).
void* GardenBuildData() {
  return nullptr;
}

uint32_t GardenDataSize(const void* data) {
  static_cast<void>(data);
  return kGardenHeaderSize;
}

// A save slot of the table (0x82BA4838) or the content record (0x82BA4C30) filled from the guest's constant data, the
// thumbnail named by its asset where the console named its PNG file (GAME:\gardensave.png).
void FillSlot(supportPinataSaveGameSlot_s& slot, const char* device, const char* fileName, const char* prefix, int32_t tiedToPlayer, uint32_t maxFileSize, const char* thumbnailAsset, uint32_t fileFlags) {
  slot.device = device != nullptr ? NativeString(device) : nullptr;
  slot.fileName = fileName != nullptr ? NativeString(fileName) : nullptr;
  slot.prefix = prefix != nullptr ? NativeString(prefix) : nullptr;
  slot.displayName = device != nullptr ? NativeString("") : nullptr;
  slot.tiedToPlayer = tiedToPlayer;
  slot.maxFileSize = maxFileSize;
  slot.thumbnailAsset = NativeString(thumbnailAsset);
  slot.thumbnailData = nullptr;
  slot.thumbnailSize = 0;
  slot.thumbnailRead = 0;
  slot.thumbnailError = 0;
  slot.fileFlags = fileFlags;
}

const supportPinataSaveGameSlot_s& Slot(uint32_t slot) {
  return supportPinataSaveGameGetSlots()[slot];
}

// A player message (its words from +4) sent to the player.
void SendPlayerMsg(player::playerInst_s* player, uint32_t id, uint32_t a, uint32_t b, uint32_t c) {
  PlayerMsg_s msg = MakeMsg<PlayerMsg_s>(id);
  msg.words[0] = a;
  msg.words[1] = b;
  msg.words[2] = c;
  player::playerInstSendMessage(player, &msg);
}

// The local player's answer to a stat message (its words from +4, the answer at word `answer`), 0 without a local
// player.
uint32_t AskLocalPlayer(uint32_t id, uint32_t a, uint32_t b, uint32_t answer) {
  player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  if (player == nullptr) {
    return 0;
  }
  PlayerMsg_s msg = MakeMsg<PlayerMsg_s>(id);
  msg.words[0] = a;
  msg.words[1] = b;
  msg.words[answer] = 0;
  player::playerInstSendMessage(player, &msg);
  return msg.words[answer];
}

// The two words of the local player's id, 0 and 0 without a local player.
void LocalPlayerId(uint32_t& high, uint32_t& low) {
  const player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  if (player == nullptr) {
    high = 0;
    low = 0;
    return;
  }
  const uint32_t* const id = player::playerInstGetProfileId(player);
  high = id[0];
  low = id[1];
}

// The live user group's countdown has not run out (a NaN counts as running, as the original's ble falls through).
bool LiveUserGroupBusy() {
  return !(live::liveUserGroupGetSaveBlockTimer() <= 0.0f);
}

bool GiftSlotsFree() {
  const int8_t* const keys = supportPinataServiceGetSlotKeys();
  for (uint32_t i = 0; i < kGiftSlots; ++i) {
    if (keys[i] != 4 && keys[i] != -2) {
      return false;
    }
  }
  return true;
}

// One number scanned as sscanf's %d or %u does: white space skipped, an optional sign, then decimal digits (none is
// a failure); text moves past it.
bool ScanNumber(const char*& text, uint32_t* value) {
  const char* p = text;
  while (*p == ' ' || (*p >= '\t' && *p <= '\r')) {
    ++p;
  }
  bool negative = false;
  if (*p == '+' || *p == '-') {
    negative = *p == '-';
    ++p;
  }
  if (*p < '0' || *p > '9') {
    return false;
  }
  uint32_t number = 0;
  for (; *p >= '0' && *p <= '9'; ++p) {
    number = number * 10 + static_cast<uint32_t>(*p - '0');
  }
  *value = negative ? 0u - number : number;
  text = p;
  return true;
}

// sscanf(text, "%d_%u_%u", ...) as the slot test scans a name's numbers: how many it read.
int32_t ScanSlotNumbers(const char* text, uint32_t* number, uint32_t* high, uint32_t* low) {
  if (!ScanNumber(text, number)) {
    return 0;
  }
  if (*text++ != '_' || !ScanNumber(text, high)) {
    return 1;
  }
  if (*text++ != '_' || !ScanNumber(text, low)) {
    return 2;
  }
  return 3;
}

// A bounded copy as strncpy_s(dst, size, src, count) makes it: at most count characters and never more than fit.
void CopyBounded(char* dst, uint32_t size, const char* src, uint32_t count) {
  uint32_t i = 0;
  for (; i < count && i + 1 < size && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

float UnsignedToFloat(uint64_t value) {
  return static_cast<float>(static_cast<double>(static_cast<int64_t>(value)));
}

// An image entry's two aids printed from their formats, and its existence and index filled.
void FillImage(supportPinataSaveGameImage_s* entry, const char* mainFormat, const char* thumbFormat, int32_t number, uint32_t& shown) {
  char name[kImageNameSize];
  asset::assetIdPrintf(name, mainFormat, number);
  asset::statsCommonGetStatsAidFromTag(name, entry->mainAid);
  asset::assetIdPrintf(name, thumbFormat, number);
  asset::statsCommonGetStatsAidFromTag(name, entry->thumbAid);
  const int32_t exists = asset::assetDbExists(entry->mainAid);
  entry->index = shown;
  entry->exists = static_cast<uint32_t>(exists);
  ++shown;
}

// The aids of a pattern, in a new aid array (the original inlines the allocation of 128 strings).
asset::assetIdArray_s* ImageArray(const char* pattern) {
  asset::assetIdArray_s* const array = asset::assetIdArrayAllocX(kImageListAllocSize, 0);
  char name[kImageNameSize];
  CopyBounded(name, kImageNameSize, pattern, kImageNameSize - 1);
  asset::assetDbGetList(array, name);
  return array;
}

}  // namespace

// supportPinataSaveGameGetSlots() (native only): the save slots (0x82BA4838): the garden, the profile and the just for
// fun garden, made on first use from the guest's constant data.
supportPinataSaveGameSlot_s* supportPinataSaveGameGetSlots() {
  static supportPinataSaveGameSlot_s* const slots = [] {
    auto* const table = static_cast<supportPinataSaveGameSlot_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(supportPinataSaveGameSlot_s) * kSaveGameSlots)));
    supportPinataSaveGameSlot_s& garden = table[kSaveGameSlotGarden];
    garden.buildData = &GardenBuildData;
    garden.buildNewData = &meSupportPinataSaveGameGetGardenEmpty;
    garden.dataSize = &GardenDataSize;
    FillSlot(garden, "save", "save.txt", "pinsav", 1, 0xF00000, "aid_xenontv_pinata_gardensavethumbnail", 0);
    supportPinataSaveGameSlot_s& profile = table[kSaveGameSlotProfile];
    profile.buildData = &supportPinataSaveGameBuildProfileData;
    profile.buildNewData = &supportPinataSaveGameBuildProfileData;
    profile.dataSize = &supportPinataSaveGame_meGetFirstWord;
    FillSlot(profile, "profile", "profile.txt", "pinpro", 0, 0x400000, "aid_xenontv_pinata_settingssavethumbnail", 1);
    FillSlot(table[kSaveGameSlotJustForFun], nullptr, nullptr, nullptr, 1, 0, "aid_xenontv_pinata_gardensavethumbnailjfun", 0);
    return table;
  }();
  return slots;
}

// supportPinataSaveGameGetContent() (native only): the photo content record (0x82BA4C30), laid out as a save slot. Its
// three functions (supportPinataSaveGameSetCursorPhoto, supportPinataSaveGame_meAllocThumbnail and
// supportPinataSaveGame_meGetDataEnd) take other arguments than a slot's builders and are called by name natively, so
// they are not kept in it.
supportPinataSaveGameSlot_s* supportPinataSaveGameGetContent() {
  static supportPinataSaveGameSlot_s* const content = [] {
    auto* const record = static_cast<supportPinataSaveGameSlot_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(supportPinataSaveGameSlot_s))));
    FillSlot(*record, "photo", "photo.txt", "pinpic", 1, 0x35AC0, "aid_xenontv_pinata_photosavethumbnail", 0);
    return record;
  }();
  return content;
}

// supportPinataPhotoGetSubmit() and supportPinataPhotoGetRequest() (native only): the photo submit (0x82BF7170) and the
// photo request (0x83E9C590), made cleared on first use.
supportPinataPhotoSubmit_s* supportPinataPhotoGetSubmit() {
  static supportPinataPhotoSubmit_s* const submit = New<supportPinataPhotoSubmit_s>();
  return submit;
}

supportPinataPhotoRequest_s* supportPinataPhotoGetRequest() {
  static supportPinataPhotoRequest_s* const request = New<supportPinataPhotoRequest_s>();
  return request;
}

// supportPinataSaveGameCopyHeader(dst, src): the content data copied from src (cleared when there is none), and the
// eight words after it cleared.
void supportPinataSaveGameCopyHeader(supportPinataSaveGameContentHeader_s* dst, const platform::ContentData_s* src) {
  if (src == nullptr) {
    std::memset(&dst->content, 0, sizeof(dst->content));
  } else {
    dst->content = *src;
  }
  for (uint32_t& word : dst->extra) {
    word = 0;
  }
}
DETIP_NATIVE(sub_8258FA40, supportPinataSaveGameCopyHeader);

// supportPinataSaveGame_meCountUnlockedTags(): the species the collection counts (each usable tag that counts as
// itself), plus three.
uint32_t supportPinataSaveGame_meCountUnlockedTags() {
  uint32_t count = 0;
  for (int32_t tag = kFirstSpecies; tag < kSpeciesEnd; ++tag) {
    if (supportPinataTagIsUsable(tag) != 0 && supportPinataSaveGameGetCollectionTag(tag) == tag) {
      ++count;
    }
  }
  for (int32_t tag = kFirstLateSpecies; tag < kLateSpeciesEnd; ++tag) {
    if (supportPinataTagIsUsable(tag) != 0 && supportPinataSaveGameGetCollectionTag(tag) == tag) {
      ++count;
    }
  }
  return count + kCountedAlways;
}
DETIP_NATIVE(sub_8258FAD0, supportPinataSaveGame_meCountUnlockedTags);

// supportPinataSaveGameHasSpecies(tag): whether the local player has the species the tag counts as: its species stat
// (35, or 36 for a variant) above 2.
uint32_t supportPinataSaveGameHasSpecies(int32_t tag) {
  const int32_t species = supportPinataSaveGameGetCollectionTag(tag);
  const int32_t kind = supportPinataTagClassify(species);
  uint32_t value = 0;
  if (kind == kClassAnimal || kind == kClassVillager) {
    value = supportPinataMsg_Send_QueryAutoPlayerStat(kind == kClassAnimal ? kAutoStatSpecies : kAutoStatVariant, species, player::playerInstGetLocalPlayer());
  }
  return value > 2 ? 1u : 0u;
}
DETIP_NATIVE(sub_82590390, supportPinataSaveGameHasSpecies);

// supportPinataSaveGame_meAllTagsUnlocked(): whether the collection count equals the local player's stat 9226.
uint32_t supportPinataSaveGame_meAllTagsUnlocked() {
  const uint32_t count = supportPinataSaveGame_meCountUnlockedTags();
  return count == supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAllUnlocked, player::playerInstGetLocalPlayer()) ? 1u : 0u;
}
DETIP_NATIVE(sub_82590500, supportPinataSaveGame_meAllTagsUnlocked);

// supportPinataSaveGameGetCollectionTag(tag): the tag a species counts as in the collection: its base tag; butterflies
// as 131; pests as themselves only for 102, 146, 148 and 156, else 1; the variants 390 to 393 as 391 and 398 to 399 as
// 398; any other kind of tag as 1.
int32_t supportPinataSaveGameGetCollectionTag(int32_t tag) {
  const int32_t base = supportPinataAnimalGetBaseTag(tag);
  const int32_t kind = supportPinataTagClassify(base);
  if (kind == kClassAnimal) {
    if (supportPinataTagIsButterfly(base) != 0) {
      return kTagButterfly;
    }
    if (supportPinataTagIsPest(base) == 0) {
      return base;
    }
    switch (base) {
      case 102:
      case 146:
      case 148:
      case 156:
        return base;
      default:
        return kTagNone;
    }
  }
  if (kind != kClassVillager) {
    return kTagNone;
  }
  if (base >= 390 && base <= 393) {
    return 391;
  }
  if (base >= 398 && base <= 399) {
    return 398;
  }
  return base;
}
DETIP_NATIVE(sub_82590550, supportPinataSaveGameGetCollectionTag);

// supportPinataSaveGameSetCursorPhoto(summary): the in game scene's first cursor's camera tool sums its shot up into
// summary (cursorToolCameraGetShotSummary). The original reads the tool from address 4040 when there is no cursor;
// natively the tool is then null. Stage 1 hands back what the call leaves in r3; the native call returns nothing.
uint32_t supportPinataSaveGameSetCursorPhoto(supportPinataPhotoCapture_s* summary) {
  app::appScene_s* const scene = ui::uiXuiSystemGetIngameScene(ui::uiSystemInstGetXuiSystem());
  cursor::cursorInst_s* const cursor = SceneFirstCursor(scene);
  cursor::cursorTool_s* const tool = cursor != nullptr ? cursor::cursorInstGetToolSlot(cursor)->get() : nullptr;
  cursor::cursorToolCameraGetShotSummary(tool, summary);
  return 0;
}
DETIP_NATIVE(sub_82590A90, supportPinataSaveGameSetCursorPhoto);

// supportPinataSaveGame_meCreateContent(data, size, content, outUnit, outFile, flags): the photo content's file unit set
// up and its file opened for saving, both stored out. 0 while content cannot be written.
uint32_t supportPinataSaveGame_meCreateContent(const void* data, uint32_t size, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile, uint32_t flags) {
  *outUnit = nullptr;
  *outFile = nullptr;
  if (app::appMainFileGetEnableSaving() == 0) {
    return 0;
  }
  const supportPinataSaveGameSlot_s* const record = supportPinataSaveGameGetContent();
  const void* thumbnail = nullptr;
  uint32_t thumbnailSize = 0;
  if (record->thumbnailRead != 0) {
    thumbnailSize = record->thumbnailSize;
    thumbnail = record->thumbnailData;
  }
  app::appMainFileUnit_s* const fileUnit = app::appMainFileUnitInit(kAllUsers, record->device, content, flags, 0, record->maxFileSize, thumbnail, thumbnailSize);
  *outUnit = fileUnit;
  *outFile = app::appMainFileSaveAddFile(fileUnit, record->fileName, 0, data, size, record->fileFlags);
  return 1;
}
DETIP_NATIVE(sub_825908E8, supportPinataSaveGame_meCreateContent);

// supportPinataSaveGameCreateContentData(slot, content, name, number): the content data's first two words set (the
// title id, and 1), its names built, and the display name replaced by the given one when there is one.
void supportPinataSaveGameCreateContentData(uint32_t slot, platform::ContentData_s* content, const char16_t* name, int32_t number) {
  content->contentType = kContentVersion;
  content->deviceId = app::appGetTitleId();
  meSupportPinataSaveGameConstructNames(slot, number, content->fileName, content->displayName);
  if (name != nullptr) {
    uint32_t i = 0;
    for (; i < kDisplayNameSize - 1 && name[i] != 0; ++i) {
      content->displayName[i] = name[i];
    }
    content->displayName[i] = 0;
  }
}
DETIP_NATIVE(sub_82591340, supportPinataSaveGameCreateContentData);

// supportPinataSaveGame_meAllocThumbnail(): a new thumbnail block, set up empty.
supportPinataPhotoThumbnail_s* supportPinataSaveGame_meAllocThumbnail() {
  auto* const thumbnail = static_cast<supportPinataPhotoThumbnail_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(supportPinataPhotoThumbnail_s))));
  supportPinataPhoto_meSetupThumbnail(reinterpret_cast<supportPinataPhotoThumbnailLayout_s*>(thumbnail), nullptr, 0, 0);
  return thumbnail;
}
DETIP_NATIVE(sub_82590AD0, supportPinataSaveGame_meAllocThumbnail);

// supportPinataSaveGame_meGetDataEnd(thumbnail): the end of the thumbnail's data, which follows its block.
const uint8_t* supportPinataSaveGame_meGetDataEnd(const supportPinataPhotoThumbnail_s* thumbnail) {
  return reinterpret_cast<const uint8_t*>(thumbnail) + thumbnail->dataSizeB + thumbnail->dataSizeA + sizeof(supportPinataPhotoThumbnail_s);
}
DETIP_NATIVE(sub_82590B18, supportPinataSaveGame_meGetDataEnd);

// meSupportPinataSaveGameGetGardenEmpty(): a new save header for an empty garden (the garden slot's new data).
void* meSupportPinataSaveGameGetGardenEmpty() {
  auto* const header = static_cast<supportPinataSaveGameHeader_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(supportPinataSaveGameHeader_s))));
  supportPinataSaveGameSetupHeader(header, 1);
  return header;
}
DETIP_NATIVE(sub_82592110, meSupportPinataSaveGameGetGardenEmpty);

// supportPinataSaveGame_meGetFirstWord(data): the first word of a block (the profile data's size, its first word).
uint32_t supportPinataSaveGame_meGetFirstWord(const void* data) {
  uint32_t word = 0;
  std::memcpy(&word, data, sizeof(word));
  return word;
}
DETIP_NATIVE(sub_82592150, supportPinataSaveGame_meGetFirstWord);

// supportPinataSaveGameLoadThumbnail(thumbnail) (native only): the slot's thumbnail asset (aid_xenontv_pinata_*, the
// xenontv record of its PNG) opened and its PNG copied into a buffer of the slot's own, the thumbnail marked read; a
// thumbnail that cannot be opened keeps the file system's not found error. thumbnail is a save slot. On the console
// meSaveGameThumbnailOpenFileCompleteCB (sub_82590B30) and meSaveGameThumbnailReadFileCompleteCB (sub_82590BD8) read the
// PNG file by path on the file thread, into a buffer rounded up to whole sectors.
void supportPinataSaveGameLoadThumbnail(void* thumbnail) {
  auto* const slot = static_cast<supportPinataSaveGameSlot_s*>(thumbnail);
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(slot->thumbnailAsset, aid);
  const auto* const image = static_cast<const supportPinataSaveGameThumbnail_s*>(asset::assetManOpen_821D1CD0(aid));
  if (image == nullptr) {
    slot->thumbnailError = kErrorNoThumbnail;
    return;
  }
  const uint32_t size = static_cast<uint32_t>(image->png.size());
  void* const buffer = gl::glMemAlloc(size);
  std::memcpy(buffer, image->png.data(), size);
  slot->thumbnailData = buffer;
  slot->thumbnailSize = size;
  slot->thumbnailRead = 1;
  asset::assetManCloseData(image);
}

// supportPinataSaveGameCreateNew(slot, content, outUnit, outFile): the slot's new data built and saved to a new content
// file, the data freed. 0 when the slot builds no data.
uint32_t supportPinataSaveGameCreateNew(uint32_t slot, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile) {
  const supportPinataSaveGameSlot_s& entry = Slot(slot);
  void* const data = entry.buildNewData.get()();
  if (data == nullptr) {
    return 0;
  }
  const uint32_t size = entry.dataSize.get()(data);
  const uint32_t result = meSupportPinataSaveGameGameSaveSaveSaveGame(slot, data, size, 0, content, outUnit, outFile);
  gl::glMemFree(data);
  return result;
}
DETIP_NATIVE(sub_825913B8, supportPinataSaveGameCreateNew);

// supportPinataSaveGameBeginLoad(slot, content, outUnit, outFile): the slot's file unit set up for loading and its file
// opened, both stored out.
uint32_t supportPinataSaveGameBeginLoad(uint32_t slot, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile) {
  const supportPinataSaveGameSlot_s& entry = Slot(slot);
  app::appMainFileUnit_s* const fileUnit = app::appMainFileUnitInit(kAllUsers, entry.device, content, kFileUnitLoad, 0, entry.maxFileSize, nullptr, 0);
  *outUnit = fileUnit;
  *outFile = app::appMainFileLoadOpenFile(fileUnit, entry.fileName);
  return 1;
}
DETIP_NATIVE(sub_82591458, supportPinataSaveGameBeginLoad);

// supportPinataSaveGameBuildProfileData(): the profile slot's data builder, a jump to meGameProfileBuildSaveData.
void* supportPinataSaveGameBuildProfileData() {
  return game::meGameProfileBuildSaveData();
}
DETIP_NATIVE(sub_82592108, supportPinataSaveGameBuildProfileData);

// supportPinataSaveGameGetEntryPair(list, index, first, second): the image `index` of a list copied out, its main aid
// to first and its thumbnail aid to second (either may be null), when its main one exists; else both cleared.
void supportPinataSaveGameGetEntryPair(const supportPinataSaveGameImage_s* list, int32_t index, uint8_t* first, uint8_t* second) {
  const supportPinataSaveGameImage_s& entry = list[index];
  if (entry.exists == 0) {
    if (first != nullptr) {
      std::memset(first, 0, sizeof(entry.mainAid));
    }
    if (second != nullptr) {
      std::memset(second, 0, sizeof(entry.thumbAid));
    }
    return;
  }
  if (first != nullptr && first != entry.mainAid) {
    std::memcpy(first, entry.mainAid, sizeof(entry.mainAid));
  }
  if (second != nullptr && second != entry.thumbAid) {
    std::memcpy(second, entry.thumbAid, sizeof(entry.thumbAid));
  }
}
DETIP_NATIVE(sub_825903F8, supportPinataSaveGameGetEntryPair);

// supportPinataSaveGameUnlockAllCollectionTags(): every species unlocked in the collection, then the local player's
// collection stats set (9227 to 9229 to 3, and 9226 to the collection count).
void supportPinataSaveGameUnlockAllCollectionTags() {
  player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  for (int32_t tag = kFirstSpecies; tag < kSpeciesEnd; ++tag) {
    supportPinataSaveGameUnlockCollectionTag(tag);
  }
  for (int32_t tag = kFirstLateSpecies; tag < kLateSpeciesEnd; ++tag) {
    supportPinataSaveGameUnlockCollectionTag(tag);
  }
  if (player != nullptr) {
    SendPlayerMsg(player, kMsgPlayerStat, 9227, 3, 0);
    SendPlayerMsg(player, kMsgPlayerStat, 9228, 3, 0);
    SendPlayerMsg(player, kMsgPlayerStat, 9229, 3, 0);
  }
  const uint32_t count = supportPinataSaveGame_meCountUnlockedTags();
  if (player != nullptr) {
    SendPlayerMsg(player, kMsgPlayerStat, kStatAllUnlocked, count, 0);
  }
}
DETIP_NATIVE(sub_825906F0, supportPinataSaveGameUnlockAllCollectionTags);

// supportPinataSaveGameUnlockCollectionTag(tag): while the collection is not complete, a usable species the local
// player does not have yet is given (its species or variant stat set to 3) and the collection stat raised by one.
void supportPinataSaveGameUnlockCollectionTag(int32_t tag) {
  player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  const uint32_t count = supportPinataSaveGame_meCountUnlockedTags();
  if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAllUnlocked, player::playerInstGetLocalPlayer()) == count) {
    return;
  }
  if (supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  const int32_t kind = supportPinataTagClassify(tag);
  const int32_t species = supportPinataSaveGameGetCollectionTag(tag);
  if (supportPinataTagIsUsable(species) == 0) {
    return;
  }
  uint32_t stat = 0;
  if (kind == kClassAnimal) {
    stat = kAutoStatSpecies;
  } else if (kind == kClassVillager) {
    stat = kAutoStatVariant;
  } else {
    return;
  }
  if (supportPinataSaveGameHasSpecies(species) != 0 || player == nullptr) {
    return;
  }
  SendPlayerMsg(player, kMsgUnlockStat, stat, static_cast<uint32_t>(species), 3);
  SendPlayerMsg(player, kMsgAddPlayerStat, kStatAllUnlocked, 1, 0);
}
DETIP_NATIVE(sub_825907F0, supportPinataSaveGameUnlockCollectionTag);

// supportPinataSaveGame_meBuildContentNames(content, number): the photo content's file name ("<prefix>_<number>", with
// the player's id when the content is tied to the player) and its display name (the localised "savegame" and the
// number).
void supportPinataSaveGame_meBuildContentNames(platform::ContentData_s* content, int32_t number) {
  const supportPinataSaveGameSlot_s* const record = supportPinataSaveGameGetContent();
  char suffix[kNameSize] = {};
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAid(kDashboardLocText, aid);
  const char16_t* text = ui::uiLocTextGetTextById(aid, kSaveGameKey, record->device);
  if (text == nullptr) {
    text = kNoText;
  }
  if (record->tiedToPlayer != 0) {
    uint32_t high = 0;
    uint32_t low = 0;
    LocalPlayerId(high, low);
    std::snprintf(suffix, kNameSize, "_%u_%u", high, low);
  }
  std::snprintf(content->fileName, kNameSize, "%s_%08x%s", record->prefix.get(), static_cast<uint32_t>(number), suffix);
  gl::glStringUnicodePrintf(content->displayName, kDisplayNameSize, u"%ls %d", text, number);
}
DETIP_NATIVE(sub_82590998, supportPinataSaveGame_meBuildContentNames);

// supportPinataSaveGameIsAValidSaveGameSlot(slot, name, exact): whether a content name belongs to the slot: it starts
// with the slot's prefix (and is no longer, when exact), names the local player when the slot is tied to one (either
// half of the id matching, as retail checks it), and for the garden slot is a just for fun save exactly while just for
// fun runs.
uint32_t supportPinataSaveGameIsAValidSaveGameSlot(uint32_t slot, const char* name, uint32_t exact) {
  const supportPinataSaveGameSlot_s& entry = Slot(slot);
  char start[kNameSize] = {};
  const uint32_t prefixLength = static_cast<uint32_t>(std::strlen(entry.prefix));
  const uint32_t nameLength = static_cast<uint32_t>(std::strlen(name));
  if (exact != 0 && prefixLength != nameLength) {
    return 0;
  }
  CopyBounded(start, kNameSize, name, prefixLength);
  if (gl::glStringCompare(start, entry.prefix) != 0) {
    return 0;
  }
  const player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  if (entry.tiedToPlayer != 0 && player != nullptr) {
    const uint32_t* const id = player::playerInstGetProfileId(player);
    uint32_t number = 0;
    uint32_t high = 0;
    uint32_t low = 0;
    if (ScanSlotNumbers(name + prefixLength, &number, &high, &low) != 3) {
      return 0;
    }
    if (id[0] != high && id[1] != low) {
      return 0;
    }
  }
  if (slot != kSaveGameSlotGarden) {
    return 1;
  }
  const int32_t isJustForFun = std::strstr(name, kJustForFun) != nullptr ? 1 : 0;
  return player::playerInstGetJustForFunFlag() == isJustForFun ? 1u : 0u;
}
DETIP_NATIVE(sub_825917E8, supportPinataSaveGameIsAValidSaveGameSlot);

// supportPinataSaveGameGetSaveGameSlot(unused, name): the number of a garden save's name, -1 when the name is not a
// garden save or the number is past the player's garden count (stat 9177 while just for fun runs, else 9135).
int32_t supportPinataSaveGameGetSaveGameSlot(uint32_t unused, const char* name) {
  static_cast<void>(unused);
  int32_t number = -1;
  if (supportPinataSaveGameIsAValidSaveGameSlot(kSaveGameSlotGarden, name, 0) == 0) {
    return number;
  }
  const uint32_t prefixLength = static_cast<uint32_t>(std::strlen(Slot(kSaveGameSlotGarden).prefix));
  const char* digits = name + prefixLength;
  uint32_t scanned = 0;
  if (!ScanNumber(digits, &scanned)) {
    return -1;
  }
  number = static_cast<int32_t>(scanned);
  uint32_t stat = kStatGardens;
  player::playerInst_s* player = nullptr;
  if (player::playerInstGetJustForFunFlag() != 0) {
    stat = kStatGardensJustForFun;
    player = player::playerInstGetTutorialPlayer();
  } else if (player::playerInstGetTutorialFlag() != 0) {
    player = player::playerInstGetTutorialPlayer();
  }
  if (player == nullptr) {
    player = player::playerInstGetLocalPlayer();
  }
  const int32_t count = static_cast<int32_t>(supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player));
  if (number > count) {
    return -1;
  }
  return number;
}
DETIP_NATIVE(sub_82591948, supportPinataSaveGameGetSaveGameSlot);

// supportPinataSaveGameSetupHeader(header, empty): the save header of the current garden: the time, a version 1, the
// garden's id (its time name word, +4), whether the player's tool is usable, the empty flag, the player's id and the
// garden count stat (9203). 0 without a local player or a garden.
uint32_t supportPinataSaveGameSetupHeader(supportPinataSaveGameHeader_s* header, uint32_t empty) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  player::playerInst_s* const player = player::playerInstGetLocalPlayer();
  if (player == nullptr) {
    return 0;
  }
  player::profileInst_s* const profile = player::playerInstGetProfile(player);
  if (garden == nullptr) {
    return 0;
  }
  platform::SystemTimeGet(&header->time);
  header->version = 1;
  header->gardenId = static_cast<uint32_t>(garden->gardenWidth);
  const uint32_t tool = player::playerProfileGetToolIsUseable(profile, player, 0, 1);
  header->empty = empty;
  header->toolUseable = tool;
  header->gardenCount = supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatGardenCount, player::playerInstGetCurrentPlayer());
  header->unknown_2C = 0;
  const uint32_t* const id = player::playerInstGetProfileId(player);
  header->playerId[0] = id[0];
  header->playerId[1] = id[1];
  return 1;
}
DETIP_NATIVE(sub_82591A50, supportPinataSaveGameSetupHeader);

// meSupportPinataSaveGameGameSaveSaveSaveGame(slot, data, size, unused, content, outUnit, outFile): the slot's file unit
// set up for saving (with the just for fun slot's thumbnail for the garden while just for fun runs) and its file opened
// with the data, both stored out. 0 while saving is blocked or content cannot be written.
uint32_t meSupportPinataSaveGameGameSaveSaveSaveGame(uint32_t slot, const void* data, uint32_t size, uint32_t unused, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile) {
  static_cast<void>(unused);
  *outUnit = nullptr;
  *outFile = nullptr;
  if (LiveUserGroupBusy() || app::appMainFileGetEnableSaving() == 0) {
    return 0;
  }
  const bool justForFun = player::playerInstGetJustForFunFlag() != 0;
  const uint32_t thumbnailSlot = slot == kSaveGameSlotGarden && justForFun ? kSaveGameSlotJustForFun : slot;
  const supportPinataSaveGameSlot_s& thumbnailEntry = Slot(thumbnailSlot);
  const bool hasThumbnail = thumbnailEntry.thumbnailRead != 0;
  const uint32_t thumbnailSize = hasThumbnail ? thumbnailEntry.thumbnailSize : 0u;
  const void* const thumbnail = hasThumbnail ? thumbnailEntry.thumbnailData.get() : nullptr;
  const supportPinataSaveGameSlot_s& entry = Slot(slot);
  app::appMainFileUnit_s* const fileUnit = app::appMainFileUnitInit(kAllUsers, entry.device, content, kFileUnitSave, 0, entry.maxFileSize, thumbnail, thumbnailSize);
  *outUnit = fileUnit;
  *outFile = app::appMainFileSaveAddFile(fileUnit, entry.fileName, 0, data, size, entry.fileFlags);
  return 1;
}
DETIP_NATIVE(sub_82591E78, meSupportPinataSaveGameGameSaveSaveSaveGame);

// meSupportPinataSaveGameConstructNames(slot, number, fileName, displayName): the slot's file name (its prefix, the
// number unless -1, the player's id when tied to the player, "_jff" for a just for fun garden) and display name. The
// original prints each part over the name it reads; natively each part is appended to a copy.
void meSupportPinataSaveGameConstructNames(uint32_t slot, int32_t number, char* fileName, char16_t* displayName) {
  const supportPinataSaveGameSlot_s& entry = Slot(slot);
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAid(kDashboardLocText, aid);
  const char16_t* text = ui::uiLocTextGetTextById(aid, kSaveGameKey, entry.device);
  if (text == nullptr) {
    text = kNoText;
  }
  char previous[kNameSize];
  std::snprintf(fileName, kNameSize, "%s", entry.prefix.get());
  gl::glStringUnicodePrintf(displayName, kDisplayNameSize, u"%ls", text);
  if (number != -1) {
    std::memcpy(previous, fileName, kNameSize);
    std::snprintf(fileName, kNameSize, "%s%d", previous, number);
  }
  if (entry.tiedToPlayer != 0) {
    uint32_t high = 0;
    uint32_t low = 0;
    LocalPlayerId(high, low);
    std::memcpy(previous, fileName, kNameSize);
    std::snprintf(fileName, kNameSize, "%s_%u_%u", previous, high, low);
  }
  if (player::playerInstGetJustForFunFlag() != 0 && slot == kSaveGameSlotGarden) {
    std::memcpy(previous, fileName, kNameSize);
    std::snprintf(fileName, kNameSize, "%s_%s", previous, kJustForFun);
  }
}
DETIP_NATIVE(sub_82591FB8, meSupportPinataSaveGameConstructNames);

// meSupportPinataSaveGameCanSaveGarden(gardenOk, gardenWait): 0 when the garden can be saved now, else why not: 11 a
// save in flight, 12 saving not ready, 13 no garden, 14 the current scene is not a garden, 15 a cutscene, 16 a cutscene
// blends in, 17 a client, 20 a gift slot in use (gardenWait: nobody is in a shop), 21 the store is busy (gardenWait:
// its state is above 0). gardenOk (and gardenWait, when given) is cleared on every refusal.
uint32_t meSupportPinataSaveGameCanSaveGarden(uint32_t* gardenOk, uint32_t* gardenWait) {
  const auto refuse = [&](uint32_t reason) {
    *gardenOk = 0;
    if (gardenWait != nullptr) {
      *gardenWait = 0;
    }
    return reason;
  };
  const scene::scenePinataSavingUnit_s& gardenUnit = scene::scenePinataSavingGetWorkspace()->units[scene::kSavingUnitGarden];
  if (gardenUnit.saveBlocked != 0) {
    return refuse(11);
  }
  if (gardenUnit.hasContent == 0) {
    return refuse(12);
  }
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr || garden::gardenMainActiveForSave(garden) == 0) {
    return refuse(13);
  }
  const app::appScene_s* const current = app::appSceneGetReallyActiveScene();
  bool isGarden = false;
  if (current != nullptr) {
    for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
      if (app::appSceneWorkspaceGetUnitScene(unit) == current) {
        const int32_t type = app::appSceneWorkspaceGetUnitType(unit);
        isGarden = type == kSceneGarden || app::IsTrapArea(type);
        break;
      }
    }
  }
  if (!isGarden) {
    return refuse(14);
  }
  if (app::appGetAllocatedCutscenes() != 0) {
    return refuse(15);
  }
  if (cutscene::cutsceneMainGetBlendCount() > 0) {
    return refuse(16);
  }
  if (live::liveSessionInstIsClient(kSessionKeyCurrent) != 0) {
    return refuse(17);
  }
  if (!GiftSlotsFree()) {
    *gardenOk = 0;
    if (gardenWait != nullptr) {
      *gardenWait = supportPinataServiceIsAnyPlayerInShop() == 0 ? 1u : 0u;
    }
    return 20;
  }
  if (static_cast<int8_t>(entity::scenecontrol::entitySceneControlPinataStoreGetInteractionState()) == -2) {
    return 0;
  }
  *gardenOk = 0;
  if (gardenWait != nullptr) {
    *gardenWait = static_cast<int8_t>(entity::scenecontrol::entitySceneControlPinataStoreGetInteractionState()) > 0 ? 1u : 0u;
  }
  return 21;
}
DETIP_NATIVE(sub_82592158, meSupportPinataSaveGameCanSaveGarden);

// supportPinataSaveGameCanSaveDataSafely(gardenOk, profileOk, gardenWait, profileWait): whether the garden and the
// profile can be saved now, in the two flags, and the reason when not (0 for none): 13 a save runs, 1 the tutorial, 2
// the live user group is busy, 3 content cannot be written, 5 this box's cursor carries something, 6 another box's does,
// 7 no garden, 8 the garden is busy, 9 a pinata is being delivered, 10 a competition or session runs; then the
// garden's and the profile's own checks. The wait flags say the save only has to wait. The original writes gardenWait
// without its own null test beside profileWait; natively it is tested.
uint32_t supportPinataSaveGameCanSaveDataSafely(uint32_t* gardenOk, uint32_t* profileOk, uint32_t* gardenWait, uint32_t* profileWait) {
  *gardenOk = 1;
  *profileOk = 1;
  uint32_t reason = 0;
  if (gardenWait != nullptr) {
    *gardenWait = 0;
  }
  if (profileWait != nullptr) {
    *profileWait = 0;
  }
  const auto refuse = [&](uint32_t why) {
    *gardenOk = 0;
    *profileOk = 0;
    return why;
  };
  if (scene::scenePinataSavingIsActive() != 0) {
    return refuse(13);
  }
  if (player::playerInstGetTutorialFlag() != 0) {
    return refuse(1);
  }
  if (LiveUserGroupBusy()) {
    return refuse(2);
  }
  if (app::appMainFileGetEnableSaving() == 0) {
    return refuse(3);
  }
  const int32_t* const blends = game::gameCutsceneBlendCountMirror();
  if (live::liveSessionInstIsClient(kSessionKeyCurrent) == 0 && blends[1] == 0 && blends[0] == 0) {
    for (int32_t key = kFirstCursorKey; key < kCursorKeyEnd; ++key) {
      cursor::cursorMain_s* const workspace = cursor::cursorMainGetWorkspace(garden::gardenMainGetGardenScene());
      cursor::cursorInst_s* const cursor = cursor::cursorMainGetCursor(workspace, static_cast<uint8_t>(key));
      if (cursor == nullptr || cursor::cursorInstGetScene(cursor) == nullptr) {
        continue;
      }
      const int32_t mode = cursor::cursorMarkerGetMode(cursor::cursorInstGetMarker(cursor));
      if (mode == kMarkerModeIdleA || mode == kMarkerModeIdleB) {
        continue;
      }
      *gardenOk = 0;
      *profileOk = 0;
      const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
      if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1) {
        return 5;
      }
      *profileOk = 1;
      if (profileWait != nullptr) {
        if (gardenWait != nullptr) {
          *gardenWait = 1;
        }
        *profileWait = 1;
      }
      reason = 6;
    }
    garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
    if (garden == nullptr) {
      return refuse(7);
    }
    if (garden::gardenMainGetNameId(garden) != -1) {
      return refuse(8);
    }
    app::appScene_s* const scene = app::appSceneGetSceneInState(kSceneGarden);
    if (scene != nullptr) {
      for (ds::dsLinkedListNode_s* node = FirstControllerNode(scene); node != nullptr; node = node->nextPtr) {
        scene::sceneControlObjInst_s* const controller = ControllerOfNode(node);
        if (controller->objInstance.defId == kClassMateController && reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataMateInst_s*>(controller)->mode == entity::scenecontrol::kMateModeMinigame) {
          *gardenOk = 0;
          if (gardenWait != nullptr) {
            *gardenWait = 1;
          }
          reason = 9;
          break;
        }
      }
    }
    if (supportPinataCompetitionGetWorkspace()->joining != 0 || live::liveSessionsGetJoining() != nullptr) {
      return refuse(10);
    }
  }
  const uint32_t gardenReason = meSupportPinataSaveGameCanSaveGarden(gardenOk, gardenWait);
  if (gardenReason != 0) {
    reason = gardenReason;
  }
  const uint32_t profileReason = meSupportPinataSaveGameCanSaveProfile(profileOk, profileWait);
  if (player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr && *profileOk == 0) {
    // Retail quirk: this way out returns the profile check's result, not the reason.
    *gardenOk = 0;
    return profileReason;
  }
  return reason;
}
DETIP_NATIVE(sub_82591B70, supportPinataSaveGameCanSaveDataSafely);

// supportPinataSaveGameAutoSaveToDefaultSpot(garden, profile, flags, force): an auto save of the garden or the profile
// started when the game allows it now, else the request kept in the saving's unit (its autoSave set and the flags or'd
// in) for later. For the garden 1 when the save started, for the profile whether it may be saved; 0 when saving is not
// possible now.
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t garden, uint32_t profile, uint32_t flags, uint32_t force) {
  scene::scenePinataSavingWorkspace_s* const saving = scene::scenePinataSavingGetWorkspace();
  const int32_t* const blends = game::gameCutsceneBlendCountMirror();
  const live::liveSessionInst_s* const session = live::liveSessionsGetCurrent();
  const bool sessionRuns = session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetEnding(session) == 0 && live::liveSessionsGetDefault() != nullptr;
  if (!sessionRuns && blends[0] == 0 && garden == 0) {
    bool found = false;
    for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
      if (app::appSceneWorkspaceGetUnitState(unit) == 0 && app::appSceneWorkspaceGetUnitType(unit) == kSceneAutoSave) {
        found = true;
        break;
      }
    }
    if (!found) {
      return 0;
    }
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    garden = 0;
  }
  if (live::liveUserGroupGetSaveBlockTimer() > 0.0f) {
    return 0;
  }
  if (app::appMainFileGetEnableSaving() == 0) {
    return 0;
  }
  if (flags != 0) {
    if (force == 0) {
      const ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
      if (xui != nullptr && ui::uiXuiSystemIsShowingScene(xui) != 0) {
        return 0;
      }
    }
    if (garden != 0) {
      if (app::appSceneGetSceneInState(kSceneGarden) == nullptr) {
        return 0;
      }
      for (uint32_t i = 0; i < 2; ++i) {
        cursor::cursorMain_s* const workspace = cursor::cursorMainGetWorkspace(garden::gardenMainGetGardenScene());
        cursor::cursorInst_s* const cursor = i == 0 ? cursor::cursorMainGetLocalCursor(workspace) : cursor::cursorMainGetSecondCursor(workspace);
        if (cursor == nullptr) {
          continue;
        }
        cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
        if (marker != nullptr && cursor::cursorMarkerIsCarrying(marker) != 0) {
          return 0;
        }
      }
      if (!GiftSlotsFree()) {
        return 0;
      }
    }
    if (blends[1] != 0) {
      return 0;
    }
  }
  uint32_t gardenOk = 0;
  uint32_t profileOk = 0;
  if (saving->saveBusy == 0) {
    supportPinataSaveGameCanSaveDataSafely(&gardenOk, &profileOk, nullptr, nullptr);
  }
  if (garden != 0) {
    if (gardenOk != 0 && profileOk != 0) {
      saving->autoSaveADone = 0;
      saving->nearStarted = 0;
      saving->autoSaveBDone = 0;
      saving->stillStarted = 0;
      saving->forceAutoSaveA = 0;
      saving->forceAutoSaveB = 0;
      saving->profileRequest = 1;
      const scene::scenePinataSavingSettings_s& settings = scene::scenePinataSavingGetSettings();
      for (int32_t i = 0; i < scene::kSavingTimers; ++i) {
        saving->timers[i] = settings.timers[i];
      }
      scene::scenePinataSavingSaveProfileToDefaultSpot();
    } else {
      scene::scenePinataSavingUnit_s& unit = saving->units[scene::kSavingUnitGarden];
      unit.autoSave = 1;
      unit.autoSaveFlags |= flags;
    }
    if (profileOk == 0) {
      return 0;
    }
    return gardenOk != 0 ? 1u : 0u;
  }
  if (profile == 0) {
    return 0;
  }
  if (profileOk != 0) {
    scene::scenePinataSavingSaveProfileToDefaultSpot();
    return profileOk;
  }
  scene::scenePinataSavingUnit_s& unit = saving->units[scene::kSavingUnitProfile];
  unit.autoSave = 1;
  unit.autoSaveFlags |= flags;
  return profileOk;
}
DETIP_NATIVE(sub_825914D0, supportPinataSaveGameAutoSaveToDefaultSpot);

// supportPinataSaveGamePhotoStatsFromGarden(source, stats): the photo's stats from a garden: the three base tags, the
// counts (not the fourth), and the level (three more when it is not final), each as a float.
void supportPinataSaveGamePhotoStatsFromGarden(const supportPinataPhotoSource_s* source, supportPinataPhotoStats_s* stats) {
  stats->values[0] = static_cast<float>(supportPinataAnimalGetBaseTag(source->tags[0]));
  stats->values[1] = static_cast<float>(supportPinataAnimalGetBaseTag(source->tags[1]));
  stats->values[2] = static_cast<float>(supportPinataAnimalGetBaseTag(source->tags[2]));
  stats->values[3] = UnsignedToFloat(source->counts[0]);
  stats->values[4] = UnsignedToFloat(source->counts[1]);
  stats->values[5] = UnsignedToFloat(source->counts[2]);
  stats->values[6] = UnsignedToFloat(source->counts[4]);
  stats->values[7] = UnsignedToFloat(source->counts[5]);
  uint8_t level = source->level;
  if (source->levelIsFinal == 0) {
    level = static_cast<uint8_t>(level + 3);
  }
  stats->values[8] = UnsignedToFloat(level);
}
DETIP_NATIVE(sub_8258F7D8, supportPinataSaveGamePhotoStatsFromGarden);

// supportPinataSaveGamePhotoStatsFromEntry(source, packed, stats): the photo's stats from a competition entry: its base
// tag, its entry value, its rank less one, the score times ten to its power, the four 16 bit fields of packed from the
// top down, and 6.
void supportPinataSaveGamePhotoStatsFromEntry(const supportPinataPhotoSource_s* source, uint64_t packed, supportPinataPhotoStats_s* stats) {
  stats->values[0] = static_cast<float>(supportPinataAnimalGetBaseTag(source->tags[0]));
  stats->values[1] = UnsignedToFloat(source->entryValue);
  stats->values[2] = static_cast<float>(static_cast<int32_t>(source->counts[3] - 1u));
  uint32_t scale = 1;
  for (int32_t power = source->scorePower; power > 0; --power) {
    scale *= 10;
  }
  const uint32_t score = source->score * scale;
  stats->values[8] = kPhotoEntryLevel;
  stats->values[6] = UnsignedToFloat((packed >> 16) & 0xFFFF);
  stats->values[3] = UnsignedToFloat(score);
  stats->values[7] = UnsignedToFloat(packed & 0xFFFF);
  stats->values[5] = UnsignedToFloat((packed >> 32) & 0xFFFF);
  stats->values[4] = UnsignedToFloat(packed >> 48);
}
DETIP_NATIVE(sub_8258F908, supportPinataSaveGamePhotoStatsFromEntry);

// supportPinataSaveGamePhotoSubmitStart(): the photo submit started: its stats filled and the online photo submit
// called; running when the task started, else done at once with the error as a result code (1 to 4).
void supportPinataSaveGamePhotoSubmitStart() {
  supportPinataPhotoSubmit_s* const submit = supportPinataPhotoGetSubmit();
  submit->resultValue = 0xFFFFFFFFu;
  submit->task = 0;
  const uint64_t packed = submit->packed;
  const supportPinataPhotoSource_s* const source = submit->source;
  std::memset(&submit->stats, 0, sizeof(submit->stats));
  platform::SystemTimeGet(&submit->stats.taken);
  platform::SystemTimeGet(&submit->stats.submitted);
  if (source->isCompetitionEntry != 0) {
    supportPinataSaveGamePhotoStatsFromEntry(source, packed, &submit->stats);
  } else {
    supportPinataSaveGamePhotoStatsFromGarden(source, &submit->stats);
  }
  const int32_t result = platform::online::PhotoSubmit(submit->user, &submit->stats, submit->size, submit->data, &submit->resultValue, kPhotoTimeout, &submit->task);
  if (result >= 0 && submit->task != 0) {
    submit->state = kPhotoSubmitRunning;
    submit->elapsed = 0.0f;
    return;
  }
  // The original's test below 0x8051301A compares for 0x80500001 and ignores the result: every such error is 4.
  constexpr int32_t kErrorBase = static_cast<int32_t>(0x8051301Au);
  uint32_t code = 4;
  if (result == kErrorBase) {
    code = 1;
  } else if (result > kErrorBase) {
    switch (static_cast<uint32_t>(result) - 0x8051301Bu) {
      case 0:
        code = 1;
        break;
      case 1:
        code = 2;
        break;
      case 2:
        code = 3;
        break;
      default:
        break;
    }
  }
  submit->result = code;
  submit->resultValue = 0xFFFFFFFFu;
  submit->state = kPhotoSubmitDone;
}
DETIP_NATIVE(sub_8258F698, supportPinataSaveGamePhotoSubmitStart);

// supportPinataSaveGamePhotoSubmitTick(seconds): the photo submit ticked: waiting, it starts once the digital objects
// are running; running, the task is continued (a failure gives result 5 for 0x80500010, else 6); either gives up with 5
// after 120 seconds. Done, the task is closed, the done callback told the result and the submit is idle again.
void supportPinataSaveGamePhotoSubmitTick(float seconds) {
  supportPinataPhotoSubmit_s* const submit = supportPinataPhotoGetSubmit();
  const auto finish = [submit](uint32_t code) {
    submit->result = code;
    submit->resultValue = 0xFFFFFFFFu;
    submit->state = kPhotoSubmitDone;
  };
  const int32_t state = submit->state;
  if (state == kPhotoSubmitWaiting || state == kPhotoSubmitRunning) {
    const float elapsed = submit->elapsed + seconds;
    submit->elapsed = elapsed;
    if (elapsed > kPhotoLimit) {
      finish(5);
      return;
    }
    if (state == kPhotoSubmitWaiting) {
      if (*game::gameDigitalObjectsGetRunning() != 0) {
        supportPinataSaveGamePhotoSubmitStart();
      }
      return;
    }
    const int32_t result = platform::online::TaskContinue(submit->task);
    if (result == kTaskPending) {
      return;
    }
    if (result >= 0) {
      submit->result = 0;
      submit->state = kPhotoSubmitDone;
      return;
    }
    // A jump table (0x8258F5B4) over 0x80500001 to 0x80500010, all 6 but the last.
    finish(static_cast<uint32_t>(result) == 0x80500010u ? 5u : 6u);
    return;
  }
  if (state != kPhotoSubmitDone) {
    return;
  }
  if (submit->task != 0) {
    platform::online::TaskClose(submit->task);
    submit->task = 0;
  }
  submit->doneCallback.get()(submit->result, submit->resultValue);
  submit->state = kPhotoSubmitIdle;
}
DETIP_NATIVE(sub_8258F4B8, supportPinataSaveGamePhotoSubmitTick);

// supportPinataPhoto_meServiceRequest(): the pending photo request run on the reader's thread: a write saves the photo
// (and its thumbnail) as JPEG and posts message 24 with the buffers to the game thread; a read makes a texture from the
// JPEG data (a linear X8R8G8B8 texture of the asked size, no mips) and posts message 26 with it (null when that failed).
void supportPinataPhoto_meServiceRequest() {
  supportPinataPhotoRequest_s* const request = supportPinataPhotoGetRequest();
  thread::threadMsg_s* msg = nullptr;
  if (request->request == kPhotoRequestWrite) {
    supportPinataPhoto_meSaveToJpeg();
    thread::threadMsgCreate(kMsgPhotoWritten, 0, &msg);
    auto* const written = static_cast<supportPinataPhotoWrittenMsg_s*>(thread::threadMsgGetPayload(msg));
    written->photo = request->writtenPhoto;
    written->thumbnail = request->writtenThumbnail;
    written->done = request->writeDone;
    thread::threadMsgSend(msg);
    request->request = 0;
    return;
  }
  if (request->request != kPhotoRequestRead) {
    return;
  }
  const void* const data = request->readData;
  if (data != nullptr) {
    const uint32_t size = request->readSize;
    if (size != 0) {
      render::renderBuffer_s* texture = nullptr;
      const int32_t result = render::textureCreateFromJpegInMemory(data, size, request->readWidth, request->readHeight, &texture);
      request->readTexture = texture;
      if (result < 0 && texture != nullptr) {
        render::textureRelease(texture);
        request->readTexture = nullptr;
      }
    }
  }
  thread::threadMsgCreate(kMsgPhotoRead, 0, &msg);
  auto* const read = static_cast<supportPinataPhotoReadMsg_s*>(thread::threadMsgGetPayload(msg));
  read->texture = request->readTexture;
  read->done = request->readDone;
  thread::threadMsgSend(msg);
  request->request = 0;
}
DETIP_NATIVE(sub_8258F208, supportPinataPhoto_meServiceRequest);

// supportPinataPhoto_meSaveToJpeg(): the request's texture saved as JPEG into its photo buffer (released on failure);
// when its slots want a thumbnail too, the JPEG decoded at the thumbnail's size and saved as JPEG again into the
// thumbnail buffer (cleared without one). Natively both are kept small enough that the photo's content file (the
// thumbnail block, the photo, the thumbnail) fits in the content record's size, which D3DX's JPEGs always did.
void supportPinataPhoto_meSaveToJpeg() {
  supportPinataPhotoRequest_s* const request = supportPinataPhotoGetRequest();
  const uint32_t room = supportPinataSaveGameGetContent()->maxFileSize - kPhotoThumbnailSize;
  const uint32_t thumbnailRoom = room / 8;
  // The camera's capture texture. The upload's write names the vision card's texture through its frame header, which is
  // not native (dbTextureGetCurrentFrameHeaderData gives null), so it writes nothing.
  auto* const texture = static_cast<render::renderTexture_s*>(const_cast<void*>(request->writeTexture.get()));
  render::renderBuffer_s* const photo = render::renderTextureSaveToJpegInMemory(texture, room - thumbnailRoom);
  request->writtenPhoto = photo;
  if (photo == nullptr) {
    return;
  }
  if (request->writeSlots->withThumbnail == 0) {
    request->writtenThumbnail = nullptr;
    return;
  }
  request->writtenThumbnail = render::renderJpegResizedInMemory(photo, request->thumbnailWidth, request->thumbnailHeight, thumbnailRoom);
}
DETIP_NATIVE(sub_8258F378, supportPinataPhoto_meSaveToJpeg);

// supportPinataSaveGame_meBuildUnlockedImageList(list): the images unlocked: each collected species (3 to 168), each
// helper the player has had over twice (by its class's visit stat), each garden level past 2; and once every species is
// collected, the misc images that exist. The original reads the main images past their list when there are fewer of
// them than thumbnails; so does this.
void supportPinataSaveGame_meBuildUnlockedImageList(supportPinataSaveGameImageList_s* list) {
  std::memset(list->images, 0, sizeof(list->images));
  list->miscCount = 0;
  supportPinataSaveGameImage_s* entry = list->images;
  uint32_t shown = 0;
  for (int32_t tag = kFirstSpecies; tag < kSpeciesEnd; ++tag, ++entry) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    const int32_t collection = supportPinataSaveGameGetCollectionTag(tag);
    if (tag != collection) {
      continue;
    }
    if (supportPinataSaveGameHasSpecies(collection) == 0) {
      continue;
    }
    FillImage(entry, kImageMainAnimal, kImageThumbAnimal, collection - 2, shown);
  }
  for (int32_t tag = kFirstHelper; tag < kHelperEnd; ++tag, ++entry) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    const int32_t collection = supportPinataSaveGameGetCollectionTag(tag);
    if (tag != collection) {
      continue;
    }
    const int32_t helper = supportPinataSaveGameGetCollectionTag(collection);
    const int32_t kind = supportPinataTagClassify(helper);
    uint32_t visits = 0;
    if (kind == kClassAnimal) {
      visits = AskLocalPlayer(kMsgTagStat, kTagStatHelperVisits, static_cast<uint32_t>(helper), 2);
    } else if (kind == kClassVillager) {
      visits = AskLocalPlayer(kMsgTagStat, kTagStatVisits, static_cast<uint32_t>(helper), 2);
    }
    if (visits > 2) {
      FillImage(entry, kImageMainHelper, kImageThumbHelper, collection - kHelperNumberBase, shown);
    }
  }
  for (uint32_t garden = 1; garden <= kGardenImages; ++garden, ++entry) {
    if (AskLocalPlayer(kMsgQueryPlayerStat, kStatAllUnlocked + garden, 0, 1) > 2) {
      FillImage(entry, kImageMainGarden, kImageThumbGarden, static_cast<int32_t>(garden), shown);
    }
  }
  const uint32_t collected = supportPinataSaveGame_meCountUnlockedTags();
  if (AskLocalPlayer(kMsgQueryPlayerStat, kStatAllUnlocked, 0, 1) != collected) {
    return;
  }
  asset::assetIdArray_s* const mains = ImageArray(kImageMainMisc);
  asset::assetIdArray_s* const thumbs = ImageArray(kImageThumbMisc);
  const uint32_t count = thumbs->aidList.listSize;
  for (uint32_t i = 0; i < count; ++i, ++entry) {
    asset::statsCommonGetStatsAidFromTag(asset::assetIdArrayGetString(mains, i), entry->mainAid);
    asset::statsCommonGetStatsAidFromTag(asset::assetIdArrayGetString(thumbs, i), entry->thumbAid);
    const int32_t exists = asset::assetDbExists(entry->mainAid);
    entry->exists = static_cast<uint32_t>(exists);
    if (exists != 0) {
      entry->index = shown++;
      ++list->miscCount;
    }
  }
  asset::assetIdArrayFree(mains);
  asset::assetIdArrayFree(thumbs);
}
DETIP_NATIVE(sub_8258FB70, supportPinataSaveGame_meBuildUnlockedImageList);

// The content record's words as the photo and profile code reads and writes them inline (native only), and past the
// slot the value to open (+60) and the open slot in use (+64).
const char* supportPinataSaveGameContentGetDevice() {
  return supportPinataSaveGameGetContent()->device;
}

const char* supportPinataSaveGameContentGetFileName() {
  return supportPinataSaveGameGetContent()->fileName;
}

const char* supportPinataSaveGameContentGetPrefix() {
  return supportPinataSaveGameGetContent()->prefix;
}

int32_t supportPinataSaveGameContentGetTiedToPlayer() {
  return supportPinataSaveGameGetContent()->tiedToPlayer;
}

uint32_t supportPinataSaveGameContentGetMaxFileSize() {
  return supportPinataSaveGameGetContent()->maxFileSize;
}

Ptr<void>& supportPinataSaveGameContentThumbnailData() {
  return supportPinataSaveGameGetContent()->thumbnailData;
}

int32_t& supportPinataSaveGameContentThumbnailRead() {
  return supportPinataSaveGameGetContent()->thumbnailRead;
}

int32_t supportPinataSaveGameContentGetThumbnailError() {
  return supportPinataSaveGameGetContent()->thumbnailError;
}

uint32_t& supportPinataSaveGameContentOpenValue() {
  static uint32_t value = 0;
  return value;
}

uint32_t supportPinataSaveGameContentGetOpenValue() {
  return supportPinataSaveGameContentOpenValue();
}

Ptr<supportPinataContentOpenSlot_s>& supportPinataSaveGameContentCurrentOpen() {
  static Ptr<supportPinataContentOpenSlot_s> open;
  return open;
}

// The bytes the garden's save needs (its slot's largest file).
uint32_t supportPinataSaveGameGetBytesRequired() {
  return supportPinataSaveGameGetSlots()[0].maxFileSize;
}

}  // namespace detip::native::support
