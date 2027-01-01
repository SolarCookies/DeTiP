// game_digitalobjects, native: the digital objects (stage 1 game/game_digitalobjects.cpp): the crates the game holds
// (the crate table), the crates added since the last mail, the queue of offers to show, and the live messages of a
// crate placed in another box's garden.
//
// The CRT's wide string calls the original makes (wcsncpy_s, wcscoll) have no native version; the two local helpers
// below do what they do (wcscoll in the "C" locale compares as wcscmp). The crate's own part, whose types can not be
// seen beside the live module's, is written in game_digitalobjects/game_digitalobjects_crate.cpp.

#include "game/game/game_digitalobjects.h"

#include <cstring>
#include <utility>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/award/award.h"
#include "game/award/award_types.h"
#include "game/budget/budget.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/game/game_digitalobjects/game_digitalobjects_tags.h"
#include "game/game/game_digitalobjects_pending.h"
#include "game/game_event/game_event_send.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live.h"
#include "game/live/live_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_msg_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/xenontv/xenontv.h"

namespace detip::native::game {

namespace {

// The block size the crate table and the offers grow by is the app's (meAppInitCallback makes both lists).

// The send flags: 0x10 the crate is the user's own, 0x8 no auto save afterwards.
constexpr uint32_t kSendOwn = 0x10;
constexpr uint32_t kSendNoAutosave = 0x8;

// A crate is handled once either flag is set.
constexpr uint32_t kFlagHandled = 0x20;
constexpr uint32_t kFlagHandledToo = 0x200;

// The scene a queued offer may not be shown under (a scene unit that is not unloading with this id).
constexpr int32_t kSceneIdShop = 20;

// The offers' names (wide constant data at 0x82137784 and 0x82137798) and the crates' numbered names (0x821377BC and
// 0x8212D438).
constexpr char16_t kForwardName[] = u"Forwarded";
constexpr char16_t kReturnName[] = u"Return to sender";
constexpr char16_t kNumberedFormat[] = u"%s(%d)";
constexpr char16_t kPlainFormat[] = u"%s";

// The player stat the host must have before new crates are mailed (the mailbox), and the one a first crate sets.
constexpr uint32_t kStatMailbox = 4633;
constexpr uint32_t kStatFirstCrate = 9231;

// The award a first crate gives, by the name of its stats.
constexpr char kPostOfficeAward[] = "aid_reqspinata_pinata_awards_shop_unlock_postoffice";
constexpr uint32_t kAidNameSize = 128;

// A crate's version 2 create params as gameDigtialObjectsAdd reads them: the guest's unpacked bytes, laid out as
// entity_avatar_pinata_crate_create.h's crateDOV2CreateParams_s (its cash, scene, host, count, top tag, from and
// message).
struct CrateParamsView_s {
  uint8_t generic[24];                                // +0x000
  uint8_t label[16];                                  // +0x018
  uint32_t cash;                                      // +0x028
  int32_t accessoryTag;                               // +0x02C
  int32_t accessoryColour;                            // +0x030
  int32_t sceneId;                                    // +0x034
  int32_t tag;                                        // +0x038
  uint32_t hasWildcards;                              // +0x03C
  int32_t surpriseType;                               // +0x040
  uint32_t host;                                      // +0x044
  uint32_t count;                                     // +0x048
  int32_t topTag;                                     // +0x04C
  char16_t from[support::kCrateFromChars];            // +0x050
  char16_t message[support::kCrateMessageChars];      // +0x070
};
static_assert(offsetof(CrateParamsView_s, host) == 68 && offsetof(CrateParamsView_s, from) == 80 && sizeof(CrateParamsView_s) == 624);

constexpr int32_t kAutoSaveGarden = 1;
constexpr int32_t kAutoSaveProfile = 1;

gameDigitalObjectsWorkspace_s* Workspace() {
  return gameDigitalObjectsGetWorkspace();
}

support::supportPinataCrate_s* CrateAt(uint32_t index) {
  ds::dsList2_s& crates = Workspace()->crates;
  return reinterpret_cast<support::supportPinataCrate_s*>(crates.base.get() + crates.blockSize * index);
}

// wcsncpy_s(dst, dstChars, src, count): at most count characters of src and a terminator (the original's are all
// within the destination's room).
void CopyWide(char16_t* dst, uint32_t dstChars, const char16_t* src, uint32_t count) {
  uint32_t i = 0;
  for (; i < count && i + 1 < dstChars && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

// wcscoll(a, b) in the "C" locale: 0 when the strings are the same.
int32_t CompareWide(const char16_t* a, const char16_t* b) {
  for (;; ++a, ++b) {
    if (*a != *b) {
      return *a < *b ? -1 : 1;
    }
    if (*a == 0) {
      return 0;
    }
  }
}

// The crate at index sent on as an offer of the current user with the name given (its id at `id`): the header at
// the start of its data made a gift crate of that user, stamped with the time, its data copied into the offer, and
// the crate taken off the table.
void OfferCrate(uint32_t index, const uint64_t* id, const char16_t* name) {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  support::supportPinataCrate_s* const crate = CrateAt(index);
  auto* const header = reinterpret_cast<gameDigitalObjectsHeader_s*>(crate->data.get());
  header->senderId = user;
  header->kind = kDigitalObjectKindCrate;
  header->flags = 0;
  header->giftKind = kDigitalObjectGift;
  platform::SystemTimeGet(&header->sentTime);
  gameDigitalObjectsOffer_s* const offer = gameDigitalObjectsQueueOffer(user, id, name, 0);
  offer->dataSize = crate->dataSize;
  auto* const data = static_cast<uint8_t*>(gl::glMemAlloc(crate->dataSize));
  offer->data = data;
  if (crate->dataSize != 0) {
    std::memcpy(data, crate->data.get(), crate->dataSize);
  }
  ds::dsList2RemoveBlock(&Workspace()->crates, CrateAt(index));
  meGameDigitalObjectsReassessCrateNumbering();
}

}  // namespace

// The workspace (0x83A58FA0) and the globals (0x83A58970), made cleared on first use.
gameDigitalObjectsWorkspace_s* gameDigitalObjectsGetWorkspace() {
  static gameDigitalObjectsWorkspace_s* const workspace = static_cast<gameDigitalObjectsWorkspace_s*>(AllocateCleared(sizeof(gameDigitalObjectsWorkspace_s)));
  return workspace;
}

gameDigitalObjectsGlobals_s* gameDigitalObjectsGetGlobals() {
  static gameDigitalObjectsGlobals_s* const globals = static_cast<gameDigitalObjectsGlobals_s*>(AllocateCleared(sizeof(gameDigitalObjectsGlobals_s)));
  return globals;
}

int32_t* gameDigitalObjectsGetRunning() {
  return &gameDigitalObjectsGetGlobals()->running;
}

int32_t* gameDigitalObjectsGetRetrieveOnCommit() {
  return &gameDigitalObjectsGetGlobals()->retrieveOnCommit;
}

int32_t* gameDigitalObjectsGetAddedCount() {
  return &Workspace()->addedCount;
}

ds::dsList2_s* gameDigitalObjectsGetList() {
  return &Workspace()->offers;
}

uint32_t gameDigitalObjectsListBlockSize() {
  return static_cast<uint32_t>(sizeof(gameDigitalObjectsOffer_s));
}

}  // namespace detip::native::game

namespace detip::native::support {

ds::dsList2_s* supportPinataCrateGetTable() {
  return &game::gameDigitalObjectsGetWorkspace()->crates;
}

uint32_t supportPinataCrateSize() {
  return static_cast<uint32_t>(sizeof(supportPinataCrate_s));
}

supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index) {
  return game::CrateAt(static_cast<uint32_t>(index));
}

uint32_t supportPinataCrateTableGetCount() {
  return game::gameDigitalObjectsGetWorkspace()->crates.listSize;
}

void* supportPinataCrateGetData(const supportPinataCrate_s* crate) {
  return crate->data.get();
}

uint32_t supportPinataCrateGetFlags(const supportPinataCrate_s* crate) {
  return crate->header.flags;
}

uint64_t supportPinataCrateGetFromId(const supportPinataCrate_s* crate) {
  return crate->header.senderId;
}

const char16_t* supportPinataCrateGetName(const supportPinataCrate_s* crate) {
  return crate->numberedName;
}

const char16_t* supportPinataCrateGetText(const supportPinataCrate_s* crate) {
  return crate->message;
}

uint32_t supportPinataCrateGetContents(const supportPinataCrate_s* crate) {
  return crate->count;
}

uint32_t supportPinataCrateGetUnlocked(const supportPinataCrate_s* crate) {
  return crate->host;
}

}  // namespace detip::native::support

namespace detip::native::game {

// gameDigitalObjectsHasUnhandled(): whether any crate has neither handled flag set.
uint32_t gameDigitalObjectsHasUnhandled() {
  const ds::dsList2_s& crates = Workspace()->crates;
  for (const uint8_t* block = crates.base; block < crates.top.get(); block += sizeof(support::supportPinataCrate_s)) {
    const uint32_t flags = reinterpret_cast<const support::supportPinataCrate_s*>(block)->header.flags;
    if ((flags & kFlagHandled) == 0 && (flags & kFlagHandledToo) == 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824C8C70, gameDigitalObjectsHasUnhandled);

// gameDigitalObjectsQueueOffer(kind, id, name, flags): an offer queued with its kind, its 8 byte id, its wide name (255
// characters) and its flags; the new offer.
gameDigitalObjectsOffer_s* gameDigitalObjectsQueueOffer(uint32_t kind, const uint64_t* id, const char16_t* name, uint32_t flags) {
  auto* const offer = static_cast<gameDigitalObjectsOffer_s*>(ds::dsList2Insert(&Workspace()->offers));
  offer->state = kOfferQueued;
  offer->kind = kind;
  offer->flags = flags;
  if (&offer->id != id) {
    std::memcpy(&offer->id, id, sizeof(offer->id));
  }
  CopyWide(offer->name, kOfferNameChars, name, kOfferNameChars - 1);
  offer->data = nullptr;
  offer->dataSize = 0;
  return offer;
}
DETIP_NATIVE(sub_824C9150, gameDigitalObjectsQueueOffer);

// gameDigitalObjectsCanShowOffers(): whether a queued offer may be shown now: a user signed in to Live, no shop scene
// up, the happy meter's events not frozen, and the just for fun game on or session 0 active.
int32_t gameDigitalObjectsCanShowOffers() {
  const ds::dsList2_s& offers = Workspace()->offers;
  if (offers.top == offers.base) {
    return 0;
  }
  if (live::liveUserGroupIsDefaultUserSignedInLive() == 0) {
    return 0;
  }
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.unload == 0 && unit.id == kSceneIdShop) {
      return 0;
    }
  }
  if (support::supportPinataGetHappyMeterEventsFrozen() != 0) {
    return 0;
  }
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 1;
  }
  return live::liveSessionInstIsActive(0) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824C9200, gameDigitalObjectsCanShowOffers);

// gameDigitalObjectsClearList(): every crate's and offer's data freed and both lists emptied.
void gameDigitalObjectsClearList() {
  gameDigitalObjectsWorkspace_s* workspace = Workspace();
  for (uint8_t* block = workspace->crates.base; block < workspace->crates.top.get(); block += sizeof(support::supportPinataCrate_s)) {
    auto* const crate = reinterpret_cast<support::supportPinataCrate_s*>(block);
    if (crate->data != nullptr) {
      gl::glMemFree(crate->data.get());
      crate->data = nullptr;
    }
  }
  workspace->crates.top = workspace->crates.base;
  workspace->crates.listSize = 0;
  for (uint8_t* block = workspace->offers.base; block < workspace->offers.top.get(); block += sizeof(gameDigitalObjectsOffer_s)) {
    auto* const offer = reinterpret_cast<gameDigitalObjectsOffer_s*>(block);
    if (offer->data != nullptr) {
      gl::glMemFree(offer->data.get());
      offer->data = nullptr;
    }
  }
  workspace->offers.top = workspace->offers.base;
  workspace->offers.listSize = 0;
  gameDigitalObjectsTagsClear();  // native only: nor any crate waiting for its mod
}
DETIP_NATIVE(sub_824C8890, gameDigitalObjectsClearList);

// gameDigitalObjectsDeliver(crate): a delivered crate's create params unpacked from its data (version 2, or the
// version 1 master params for a header of kind 32, made through their class's execute) and executed, the unpacked
// block freed. The object made. Params that do not unpack make nothing natively (the guest executes from address 0).
avatar::avatarInst_s* gameDigitalObjectsDeliver(support::supportPinataCrate_s* crate) {
  uint32_t pos = kDigitalObjectParamsBit;
  obj::objNetSyncCreateParams_s* unpacked = nullptr;
  obj::objInst_s* result = nullptr;
  if (crate->header.kind != kDigitalObjectKindDOV1) {
    unpacked = obj::objNetSyncUnpackDOV2CreateParams(crate->data, &pos, nullptr);
    if (unpacked != nullptr) {
      result = obj::objNetSyncExecuteDOV2CreateParams(unpacked);
    }
  } else {
    unpacked = obj::objNetSyncUnpackDOV1CreateMASTERParams(crate->data, &pos);
    if (unpacked != nullptr) {
      // The class table's create of the params' class, then its master create's execute (stage 1 passes the class's
      // table as a third word the native execute does not take).
      const obj::objFunc_s* const funcs = obj::objDefGetFuncPtr(static_cast<int32_t>(unpacked->defId));
      result = funcs->netsync[obj::kSetDOV1CreateMaster].netSyncGenericExecute(nullptr, unpacked);
    }
  }
  gl::glMemFree(unpacked);
  return reinterpret_cast<avatar::avatarInst_s*>(result);
}
DETIP_NATIVE(sub_824C8CD0, gameDigitalObjectsDeliver);

// gameDigitalObjectsForward(index, xuid): the crate at index forwarded as an offer (named "Forwarded", its id the
// xuid). Retail quirk: the header's sender gets the current user index, not the xuid.
void gameDigitalObjectsForward(uint32_t index, uint64_t xuid) {
  OfferCrate(index, &xuid, kForwardName);
}
DETIP_NATIVE(sub_824C8A88, gameDigitalObjectsForward);

// gameDigitalObjectsReturnToSender(index): the crate at index returned as an offer to its sender (named "Return to
// sender", its id the crate's sender).
void gameDigitalObjectsReturnToSender(uint32_t index) {
  const uint64_t sender = CrateAt(index)->header.senderId;
  OfferCrate(index, &sender, kReturnName);
}
DETIP_NATIVE(sub_824C8B78, gameDigitalObjectsReturnToSender);

// gameDigitalObjectsLoadSettings(buffer): the saved digital objects read back from the profile's settings buffer: each
// gift crate added (its data after its record), then each saved offer still queued, queued again for the current user
// with a fresh (uncopied) data block of its size. Natively the crates go through what the profile kept of their mod tags
// (game_digitalobjects_tags.h).
void gameDigitalObjectsLoadSettings(const uint8_t* buffer, const std::vector<uint8_t>& modTags) {
  uint32_t crates = 0;
  uint32_t offers = 0;
  std::memcpy(&crates, buffer, sizeof(crates));
  std::memcpy(&offers, buffer + 4, sizeof(offers));
  const uint8_t* record = buffer + kSettingsHeadBytes;
  std::vector<DeliveredCrate> delivered;
  for (int32_t i = 0; i < static_cast<int32_t>(crates); ++i) {
    DeliveredCrate& crate = delivered.emplace_back();
    std::memcpy(&crate.record, record, sizeof(crate.record));
    const uint8_t* const data = record + kSettingsCrateRecordBytes;
    record = data + crate.record.dataSize;
    crate.data.assign(data, record);
  }
  for (const DeliveredCrate& crate : gameDigitalObjectsTagsLoad(std::move(delivered), modTags)) {
    const gameDigitalObjectsHeader_s& header = crate.record.header;
    if (header.kind == kDigitalObjectKindCrate && header.giftKind == kDigitalObjectGift) {
      gameDigtialObjectsAdd(crate.data.data(), crate.record.dataSize, &header, crate.record.name);
    }
  }
  for (int32_t i = 0; i < static_cast<int32_t>(offers); ++i) {
    gameDigitalObjectsOfferRecord_s saved;
    std::memcpy(&saved, record, sizeof(saved));
    record = record + saved.dataSize + kSettingsOfferRecordBytes;
    if (saved.state >= kOfferShown) {
      continue;
    }
    gameDigitalObjectsOffer_s* const offer = gameDigitalObjectsQueueOffer(ui::uiSystemInstGetUserIndex(), &saved.id, saved.name, saved.flags);
    offer->state = saved.state;
    offer->data = static_cast<uint8_t*>(gl::glMemAlloc(saved.dataSize));
    offer->dataSize = saved.dataSize;
  }
}
DETIP_NATIVE(sub_824C8588, gameDigitalObjectsLoadSettings);

// gameDigitalObjectsSend(obj, userIndex, xuid, name, queue, flags): an object sent as a gift crate. To the user's own
// xuid (or with flag 0x10, or when not queued) the crate's data is made now and handed to the gift code, with an auto
// save unless flag 0x8; otherwise it is queued as an offer that makes its data.
void gameDigitalObjectsSend(avatar::avatarInst_s* obj, uint32_t userIndex, uint64_t xuid, const char16_t* name, uint32_t queue, uint32_t flags) {
  obj::objInst_s* const inst = &obj->objectInstance;
  if ((flags & kSendOwn) == 0) {
    if (live::liveUserGroupGetWorkspace()->users[userIndex].userId == xuid) {
      flags |= kSendOwn;
    } else if (queue == 0) {
      gameDigitalObjectsOffer_s* const offer = gameDigitalObjectsQueueOffer(userIndex, &xuid, name, flags);
      offer->data = xenontv::xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(offer->kind, inst, 0, &offer->dataSize, offer->flags);
      return;
    }
  }
  uint32_t size = 0;
  uint8_t* const data = xenontv::xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(userIndex, inst, 0, &size, flags);
  app::appMainDigitalObjectsGiftData(data, size, userIndex, xuid, name, flags);
  gl::glMemFree(data);
  if ((flags & kSendNoAutosave) == 0) {
    support::supportPinataSaveGameAutoSaveToDefaultSpot(kAutoSaveGarden, kAutoSaveProfile, 0, 0);
  }
}
DETIP_NATIVE(sub_824C8980, gameDigitalObjectsSend);

// meGameDigitalObjectsReassessCrateNumbering(): the crates numbered by subject: each run of crates sharing a subject
// counted in order, and each named "subject" alone or "subject(number)" when the subject is shared.
void meGameDigitalObjectsReassessCrateNumbering() {
  ds::dsList2_s& table = Workspace()->crates;
  auto* const first = reinterpret_cast<support::supportPinataCrate_s*>(table.base.get());
  auto* const top = reinterpret_cast<support::supportPinataCrate_s*>(table.top.get());
  for (support::supportPinataCrate_s* crate = first; crate < top; ++crate) {
    crate->number = 0;
    crate->numbered = 0;
  }
  for (support::supportPinataCrate_s* crate = first; crate < top; ++crate) {
    if (crate->numbered != 0) {
      continue;
    }
    const char16_t* const subject = crate->subject;
    uint32_t count = 0;
    for (support::supportPinataCrate_s* other = crate; other < top; ++other) {
      if (CompareWide(subject, other->subject) == 0) {
        ++count;
        other->number = count;
      }
    }
    for (support::supportPinataCrate_s* other = crate; other < top; ++other) {
      if (CompareWide(subject, other->subject) != 0) {
        continue;
      }
      other->numbered = count;
      if (count > 1) {
        gl::glStringUnicodePrintf(other->numberedName, support::kCrateNumberedNameChars, kNumberedFormat, other->subject, other->number);
      } else {
        gl::glStringUnicodePrintf(other->numberedName, support::kCrateNumberedNameChars, kPlainFormat, other->subject);
      }
    }
  }
}
DETIP_NATIVE(sub_824C9018, meGameDigitalObjectsReassessCrateNumbering);

namespace {

// The first queued offer shown when it may be: one that auto saves waits until no save is held off and the data can be
// saved safely; once shown (appMainDigitalObjectsGiftData) the game is auto saved unless the offer says not to. A
// shown offer is done once the saving is over; a done one is freed and taken off the queue.
void TickOffer() {
  ds::dsList2_s& offers = Workspace()->offers;
  auto* const offer = reinterpret_cast<gameDigitalObjectsOffer_s*>(offers.base.get());
  if (offer->state == kOfferShown) {
    if (scene::scenePinataSavingIsActive() == 0) {
      offer->state = kOfferDone;
    }
  } else if (offer->state == kOfferQueued) {
    bool show = true;
    if ((offer->flags & kOfferNoAutosave) == 0) {
      if (scene::scenePinataSavingGetWorkspace()->saveBusy != 0) {
        show = false;
      } else {
        uint32_t safe = 0;
        uint32_t space = 0;
        support::supportPinataSaveGameCanSaveDataSafely(&safe, &space, nullptr, nullptr);
        show = safe != 0 && space != 0;
      }
    }
    if (show && offer->state != kOfferShown) {
      offer->state = kOfferShown;
      app::appMainDigitalObjectsGiftData(offer->data, offer->dataSize, offer->kind, offer->id, offer->name, offer->flags);
      if ((offer->flags & kOfferNoAutosave) == 0) {
        support::supportPinataSaveGameAutoSaveToDefaultSpot(kAutoSaveGarden, kAutoSaveProfile, 0, 0);
      }
    }
  }
  if (offer->state != kOfferDone) {
    return;
  }
  if (offer->data != nullptr) {
    gl::glMemFree(offer->data.get());
    offer->data = nullptr;
  }
  ds::dsList2RemoveBlock(&offers, offer);
}

}  // namespace

// gameDigitalObjectsTick(): the crates added since the last tick mailed to the host's mailbox (once the host has the
// mailbox stat; one a host made only while the guest's garden is played), then the first queued offer moved on when
// offers may be shown. The mail event carries the crate's data, by which the mail alert finds the crate again in the
// crate table.
void gameDigitalObjectsTick() {
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host != nullptr && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatMailbox, host) != 0) {
    gameDigitalObjectsWorkspace_s* workspace = Workspace();
    const uint32_t added = static_cast<uint32_t>(workspace->addedCount);
    workspace->addedCount = 0;
    const uint32_t count = workspace->crates.listSize;
    if (added != 0 && count >= added) {
      const uint32_t first = count - added;
      for (uint32_t index = 0; index < added; ++index) {
        const support::supportPinataCrate_s* const crate = CrateAt(first + index);
        if (player::playerInstGetJustForFunFlag() == 0 && crate->host != 0) {
          continue;
        }
        gameEventSendMail(0, crate->subject, crate->message, &crate->header.sentTime, crate->name, static_cast<uint32_t>(crate->sceneId), crate->data, crate->header.flags);
      }
    }
  }
  if (gameDigitalObjectsCanShowOffers() == 0) {
    return;
  }
  TickOffer();
}
DETIP_NATIVE(sub_824C8680, gameDigitalObjectsTick);

namespace {

// The player whose stats the crate counts for: the tutorial player while the tutorial or the just for fun game runs
// and there is one, else the local player.
player::playerInst_s* CratePlayer() {
  const player::playerInstWorkspace_s* const players = player::playerGetWorkspace();
  if ((players->tutorialFlag != 0 || players->justForFunFlag != 0) && players->tutorialPlayer != nullptr) {
    return players->tutorialPlayer;
  }
  return players->localPlayer;
}

// The post office award given the first time a crate arrives: the player's first crate stat set, and the host's award
// of that award's stats tested.
void GiveFirstCrateAward() {
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFirstCrate, CratePlayer()) != 0) {
    return;
  }
  char name[kAidNameSize] = {};
  uint8_t aid[8] = {};
  std::memcpy(name, kPostOfficeAward, sizeof(kPostOfficeAward));
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatFirstCrate, 1);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return;
  }
  award::awardManager_s* const awards = host->awMan;
  if (awards == nullptr) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = awards->awardListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    auto* const award = reinterpret_cast<award::awardInst_s*>(node);
    if (std::memcmp(award->id.aid, aid, sizeof(aid)) == 0) {
      award::meTestAward(awards, host, award);
      return;
    }
  }
}

}  // namespace

// gameDigtialObjectsAdd(data, size, header, name) (the original's spelling): a gift crate added to the table: its data
// unpacked to its create params (nothing is added when they do not unpack), the data, header and name copied in, the
// mail's subject and message and five params kept; then the crates renumbered and the post office award given on the
// first crate. Returns the new crate, or null for anything but a gift crate or data that does not unpack.
support::supportPinataCrate_s* gameDigtialObjectsAdd(const uint8_t* data, uint32_t size, const gameDigitalObjectsHeader_s* header, const uint8_t* name) {
  if (header->kind != kDigitalObjectKindCrate || header->giftKind != kDigitalObjectGift) {
    return nullptr;
  }
  support::supportPinataCrate_s* crate = nullptr;
  uint32_t pos = kDigitalObjectParamsBit;
  obj::objNetSyncCreateParams_s* const unpacked = obj::objNetSyncUnpackDOV2CreateParams(data, &pos, nullptr);
  if (unpacked != nullptr) {
    const auto* const params = reinterpret_cast<const CrateParamsView_s*>(unpacked);
    crate = static_cast<support::supportPinataCrate_s*>(ds::dsList2Insert(&Workspace()->crates));
    crate->dataSize = size;
    auto* const copy = static_cast<uint8_t*>(gl::glMemAlloc(size));
    crate->data = copy;
    if (size != 0 && copy != data) {
      std::memcpy(copy, data, size);
    }
    std::memcpy(&crate->header, header, sizeof(crate->header));
    std::memcpy(crate->name, name, sizeof(crate->name));
    CopyWide(crate->subject, support::kCrateFromChars, params->from, support::kCrateFromChars - 1);
    CopyWide(crate->message, support::kCrateMessageChars, params->message, support::kCrateMessageChars - 1);
    crate->cash = params->cash;
    crate->count = params->count;
    crate->sceneId = params->sceneId;
    crate->host = params->host;
    crate->topTag = params->topTag;
    gl::glMemFree(unpacked);
  }
  meGameDigitalObjectsReassessCrateNumbering();
  GiveFirstCrateAward();
  return crate;
}
DETIP_NATIVE(sub_824C8DC0, gameDigtialObjectsAdd);

namespace {

// The live messages: a visitor asks the host to place a delivered crate, and the host's answer.
constexpr uint32_t kMsgPlaceCrate = 469;
constexpr uint32_t kMsgPlaceCrateReply = 470;

// The crate a delivery places (tag 172, of class 10).
constexpr int32_t kTagCrate = 172;
constexpr int32_t kBudgetClassCrate = 10;

// The shop display box's speech when the garden has no room, and the player index of none.
constexpr uint32_t kSpeechNoRoom = 10;
constexpr int32_t kPlayerKeyCount = 9;
constexpr int32_t kNoPlayer = 12;

constexpr ml::mlRot_s kZeroRot = {0.0f, 0.0f, 0.0f};  // 0x8211A2EC

// Message 469 on the host: the crate's position read (in the active scene), and when the budget allows it the crate
// made from its version 2 create params, flagged (a gift too when the message says so), stamped with the sender's id
// and placed there (deleted when it does not fit). The sender is told whether the budget allowed it and whether it was
// placed. The unpack's extra bit count goes where the gift flag is read later, as on the guest.
void PlaceCrate(live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t offset) {
  uint32_t gift = 0;
  uint64_t senderId = 0;
  ml::mlVec pos = {};
  uint8_t* const buffer = net::GetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, &senderId, buffer, &gift, offset);
  uint32_t bit = 0;
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  bit += ml::mlNetPosXZCompressFrom(buffer, &pos, 0, scene, 0);
  uint32_t placed = 0;
  // The original inlines the space check for the crate here (budget::CheckTag runs its rules).
  const bool allowed = budget::CheckTag(kTagCrate, kBudgetClassCrate, budget::CheckFrom::kSpaceCheck) != 0;
  if (allowed) {
    bit += net::netPackPinataCompressBoolFrom(buffer, &gift, bit);
    obj::objNetSyncCreateParams_s* const params = obj::objNetSyncUnpackDOV2CreateParams(buffer, &bit, nullptr);
    obj::objInst_s* const made = params != nullptr ? obj::objNetSyncExecuteDOV2CreateParams(params) : nullptr;
    gl::glMemFree(params);
    if (made != nullptr) {
      auto* const crate = reinterpret_cast<avatar::avatarInst_s*>(made);
      gameDigitalObjectsStampPlacedCrate(crate, gift, senderId);
      placed = static_cast<uint32_t>(pinataobj::pinataobjPlaceHere(crate, &pos, &kZeroRot));
      if (placed != 0) {
        avatar::avatarPosSet(crate, &pos);
      } else {
        obj::objFactoryDeleteInst(made);
      }
    }
  }
  uint8_t* const reply = net::GetDataBuffer(0u);
  const uint32_t allowedBits = net::netPackPinataCompressBoolTo(reply, allowed ? 1u : 0u, 0u);
  const uint32_t placedBits = net::netPackPinataCompressBoolTo(reply, placed, allowedBits);
  live::liveSessionSendMessage(0, 1, static_cast<uint8_t>(sender->memberKeys[0]), 1, kMsgPlaceCrateReply, 4, nullptr, reply, placedBits + allowedBits);
  net::ReleaseDataBuffer(buffer);
  net::ReleaseDataBuffer(reply);
}

// Message 470 on the visitor: the cursor marker stops waiting. A placed crate is taken off the table (renumbered), the
// delivery ends and the game auto saves; a crate the budget refused has the shop display box say there is no room, as
// the player who carried it. Retail quirk: without a cursor the guest reads the marker at address 224; natively there
// is nothing to tell then.
void PlaceCrateReply(const uint8_t* msg, uint32_t offset) {
  uint32_t allowed = 0;
  uint32_t placed = 0;
  uint8_t* const buffer = net::GetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, nullptr, offset);
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &allowed, 0u);
  net::netPackPinataCompressBoolFrom(buffer, &placed, bits);
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  cursor::cursorInst_s* cursor = nullptr;
  app::appScene_s* const scene = garden->scene;
  if (scene != nullptr && scene->game != nullptr) {
    cursor = scene->game->cursorTargets.cursorShown;
  }
  cursor::cursorMarker_s* const marker = cursor != nullptr ? cursor->marker.get() : nullptr;
  if (marker == nullptr) {
    net::ReleaseDataBuffer(buffer);
    return;
  }
  cursor::cursorMarkerSetWaitingForLiveReply(marker, 0, 0);
  if (placed != 0) {
    ds::dsList2RemoveBlock(&Workspace()->crates, CrateAt(static_cast<uint32_t>(marker->delivery)));
    meGameDigitalObjectsReassessCrateNumbering();
    marker->delivery = -1;
    cursor::cursorMarkerShopExit(marker, 0);
    support::supportPinataSaveGameAutoSaveToDefaultSpot(0, 1, 0, 0);
  } else if (allowed == 0) {
    if (marker->shopBox == nullptr) {
      cursor::cursorMarkerInitShopDisplayBox(marker);
    }
    if (marker->shopBox != nullptr) {
      entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s* const shop = marker->shop;
      if (shop != nullptr) {
        const int8_t key = marker->cursor->sessionKey;
        const int8_t* const keys = player::playerMainGetKeys();
        int32_t player = 0;
        while (keys[player] != key) {
          if (++player >= kPlayerKeyCount) {
            player = kNoPlayer;
            break;
          }
        }
        pinataactor::pinataactorSpeechPhrase_s* const speech = entity::scenecontrol::meGetDisplayBoxSpeechForShortcutted(shop, kSpeechNoRoom, player);
        ui::ShopDisplayBox__SetAndShowSpeech(reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get()), speech);
      }
    }
  }
  net::ReleaseDataBuffer(buffer);
}

}  // namespace

// gameDigitalObjectsLiveMessageHandler(member, msg, offset, address, context): the inbox handler of the crate
// messages: 469 (with a sender) places a visitor's crate in this garden, 470 hands the visitor the host's answer.
// Returns 0.
uint32_t gameDigitalObjectsLiveMessageHandler(live::liveSessionUser_s* member, const uint8_t* msg, uint32_t offset, [[maybe_unused]] const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  uint32_t id = 0;
  net::netPackInstCompressFrom(platform::online::liveMsgsInstGetHeaderPack(), msg, &id, 0, offset);
  const uint32_t kind = id & 0xFFFFu;
  if (kind == kMsgPlaceCrate) {
    if (member != nullptr) {
      PlaceCrate(member, msg, offset);
    }
  } else if (kind == kMsgPlaceCrateReply) {
    PlaceCrateReply(msg, offset);
  }
  return 0;
}
DETIP_NATIVE(sub_824C92C8, gameDigitalObjectsLiveMessageHandler);

}  // namespace detip::native::game
