// debug crate, native only (debug_crate.h).

#include "game/debug/debug_crate.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/app/app_scene_types.h"
#include "game/avatar/avatar.h"
#include "game/debug/debug_number.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/game/game_digitalobjects.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/pinatas/pinata_parts.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_crate_pending.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/ui/ui_system.h"
#include "game/xenontv/xenontv.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"
#include "platform/platform_win32.h"

namespace detip::native::debug {

namespace {

// The crate the player packs and sends (171), made as supportPinataCrateSendInstantly makes it, and its items.
constexpr int32_t kTagCrate = 171;
constexpr int32_t kTagReceivedCrate = 172;
constexpr ml::mlVec kOrigin{};
constexpr ml::mlRot_s kZeroRot{};
constexpr float kCrateScale = 1.0f;
constexpr float kCrateBlend = 0.5f;

constexpr uint32_t kMsgHatchEgg = 629;  // objMsgId_PinataObj_HatchEgg

// The header flags each kind's crate arrives with (game_digitalobjects.h, the crate table's +0x28).
constexpr uint32_t kFlagReturned = 0x2;
constexpr uint32_t kFlagSentToSelf = 0x10;

// The sender id a mystery crate names: anyone but the player.
constexpr uint64_t kOtherSender = 0x0009000000C0FFEEull;

// The names the crates arrive with: the subject the post office's name line shows.
constexpr char16_t kOwnSubject[] = u"My Crate";
constexpr char16_t kMysterySubject[] = u"Mystery";

enum class Kind { kReturned, kSelf, kMystery, kPacked, kPlaced, kStore, kOpen, kTake, kHatch };

constexpr std::pair<const char*, Kind> kKinds[] = {{"returned", Kind::kReturned}, {"self", Kind::kSelf}, {"mystery", Kind::kMystery}, {"packed", Kind::kPacked}, {"placed", Kind::kPlaced}, {"store", Kind::kStore}, {"open", Kind::kOpen}, {"take", Kind::kTake}, {"hatch", Kind::kHatch}};

// One crate to give: the second of the run (none: at once), its kind, the item's tag, how many, and the mod's custom
// variant they are (none: plain ones).
struct Gift {
  uint32_t second = 0;
  Kind kind = Kind::kReturned;
  int32_t tag = 0;
  uint32_t count = 0;
  std::string variant;
  std::vector<avatar::avatarInst_s*> made;  // the things for the store, which goes on once the scene has taken them in
  bool missingLogged = false;
};

struct Schedule {
  std::vector<Gift> gifts;     // still to give, in order of their seconds
  platform::Ticks start = 0;   // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

bool ReadKind(std::string_view text, Kind& kind) {
  for (const auto& [name, named] : kKinds) {
    if (text == name) {
      kind = named;
      return true;
    }
  }
  return false;
}

// One entry of the list: "[<second>:]<kind>:<tag>:<count>[:<variant>]". False when it does not read.
bool ReadEntry(std::string_view entry, Gift& gift) {
  std::vector<std::string_view> fields;
  for (size_t at = 0; at <= entry.size();) {
    const size_t end = std::min(entry.find(':', at), entry.size());
    fields.push_back(entry.substr(at, end - at));
    at = end + 1;
  }
  if (ReadNumber(fields.front(), gift.second)) {
    fields.erase(fields.begin());
  }
  if (fields.size() == 4) {
    gift.variant = fields.back();
    fields.pop_back();
  }
  return fields.size() == 3 && ReadKind(fields[0], gift.kind) && ReadNumber(fields[1], gift.tag) && ReadNumber(fields[2], gift.count) && gift.count != 0;
}

const char* KindName(Kind kind) {
  for (const auto& [name, named] : kKinds) {
    if (kind == named) {
      return name;
    }
  }
  return "";
}

// An avatar the test made, gone again as supportPinataCrateSendInstantly deletes its crate and content.
void DeleteInstance(avatar::avatarInst_s* avatar) {
  obj::objInst_s* const inst = &avatar->objectInstance;
  obj::objFactory_meCallDestructor(inst, inst->defId, nullptr);
  gl::glMemFree(avatar);
  obj::objFactoryInstanceCount() -= 1;
}

// The gift's things made in the scene, of its variant when it names one.
std::vector<avatar::avatarInst_s*> MakeItems(app::appScene_s* scene, const Gift& gift) {
  std::vector<avatar::avatarInst_s*> items;
  for (uint32_t made = 0; made < gift.count; ++made) {
    avatar::avatarInst_s* const item = spawn::spawn_supportPinataCreateGeneral(scene, &kOrigin, &kZeroRot, kCrateScale, gift.tag, kCrateBlend, 0u);
    if (item == nullptr) {
      break;
    }
    modding::pinatas::GiveMissingParts(item);
    if (!gift.variant.empty() && !modding::variants::VariantGiveTo(item, gift.variant)) {
      platform::LogWarn("debug: --give-crate: tag {} cannot be {}", gift.tag, gift.variant);
    }
    if (const modding::variants::Requirement* const variant = modding::variants::VariantWornBy(item); variant != nullptr && !variant->traits.resident) {
      support::supportPinataMsg_Send_SetResident(item, 1, 1);  // one a meal makes was a resident; one a trap caught is wild in its crate
    }
    items.push_back(item);
  }
  return items;
}

// The things made, then put in the store. False until the scene has taken them in at its next tick, as only then has a bone or a
// fruit the food source that packing it lets go.
bool PutInStore(app::appScene_s* scene, Gift& gift) {
  if (gift.made.empty()) {
    gift.made = MakeItems(scene, gift);
  }
  if (std::ranges::any_of(gift.made, [](const avatar::avatarInst_s* item) { return item->scene == nullptr; })) {
    return false;
  }
  uint32_t packed = 0;
  for (avatar::avatarInst_s* const item : gift.made) {
    packed += entity::scenecontrol::entitySceneControlPinataStorePackAvatar(item, 1u) != 0 ? 1u : 0u;
  }
  platform::LogInfo("debug: --give-crate store: {} of {} x tag {} in the store", packed, gift.count, gift.tag);
  return true;
}

void TakeFromStore(const Gift& gift) {
  auto* const store = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataStoreInst_s*>(garden::gardenMainGetGarden()->store.get());
  uint32_t taken = 0;
  for (uint32_t slot = 0; slot < store->numStoreSlots; ++slot) {
    auto* const items = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataStoreSlot_s*>(store->slotList.base + slot * store->slotList.blockSize);
    platform::LogInfo("debug: --give-crate take: the store's slot of class {} holds {} things", items->slotClass, items->itemCount);
    for (uint32_t i = 0; i < store->numItems && taken < gift.count;) {
      const auto* const item = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataStoreItem_s*>(items->itemList.base + i * items->itemList.blockSize);
      if (item->tag == gift.tag && entity::scenecontrol::entitySceneControlPinataStoreUnpackAvatar(store, slot, i, ui::uiSystemInstGetUserIndex()) != nullptr) {
        ++taken;  // the slot was sorted again: the same place holds the next one
      } else {
        ++i;
      }
    }
  }
  platform::LogInfo("debug: --give-crate take: {} of {} x tag {} taken out of the store", taken, gift.count, gift.tag);
}

// The garden's eggs of the tag told to hatch, as a pinata's ability to hatch one tells it (supportPinataSpecialAbilityUse).
void HatchEggs(app::appScene_s* scene, const Gift& gift) {
  uint32_t told = 0;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr && told < gift.count; node = node->nextPtr) {
    avatar::avatarInst_s* const egg = avatar::avatarInstFromListNode(node);
    if (egg->deleteListNode.prevPtr == nullptr && egg->_pinata.tag == gift.tag) {
      obj::objMsg_s hatch;
      obj::objMsgInit(&hatch, kMsgHatchEgg);
      actor::SendMsg(egg, &hatch);
      ++told;
    }
  }
  platform::LogInfo("debug: --give-crate hatch: {} of {} x tag {} told to hatch", told, gift.count, gift.tag);
}

// The things a crate holds as create params, made as the player's unpacking makes them. False while one of its things
// has no scene yet: the scene takes a made avatar in at its own next tick.
bool MakeCrateContents(avatar::avatarInst_s* crate) {
  const entity::entityAvatarPinataCrateStorage_s& storage = entity::CrateOf(crate)->storage;
  bool ready = true;
  for (uint32_t i = 0; i < storage.maxObj && storage.units != nullptr; ++i) {
    const entity::entityAvatarPinataCrateStorageUnit_s& unit = storage.units[i];
    if (unit.target == nullptr && unit.params != nullptr) {
      const avatar::avatarInst_s* const made = entity::entityAvatarPinataCrateStorageCreate(crate, i, crate->scene, 0u);
      platform::LogInfo("debug: --give-crate open: tag {}, held as create params, is {}", entity::entityAvatarPinataCrateStorageGetTag(crate, i), made != nullptr ? "made" : "refused");
      ready = ready && made == nullptr;
    } else if (unit.target != nullptr) {
      ready = ready && unit.target->scene != nullptr;
    }
  }
  return ready;
}

// Every crate of the garden opened. False until what they hold is in the scene; then to be called again.
bool OpenCrates(app::appScene_s* scene) {
  std::vector<avatar::avatarInst_s*> crates;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr == nullptr && (avatar->_pinata.tag == kTagCrate || avatar->_pinata.tag == kTagReceivedCrate)) {
      crates.push_back(avatar);
    }
  }
  bool ready = true;
  for (avatar::avatarInst_s* const crate : crates) {
    ready = MakeCrateContents(crate) && ready;
  }
  if (!ready) {
    return false;
  }
  for (avatar::avatarInst_s* const crate : crates) {
    const uint32_t things = entity::CrateOf(crate)->storage.numOfObj;
    platform::LogInfo("debug: --give-crate open: a crate of {} x tag {} is opened", things, things != 0 ? entity::entityAvatarPinataCrateStorageGetTag(crate, 0) : 0);
    entity::entityAvatarPinataCrateInstFinishedUnpack(crate);
  }
  platform::LogInfo("debug: --give-crate open: {} crates opened, {} received ones are in the crate table", crates.size(), support::supportPinataCrateTableGetCount());
  return true;
}

// The gift's crate made in the scene, packed, written as sent data, deleted again and its data added to the crate
// table as a received gift (logged). False when the scene could not make the crate.
bool GiveCrate(app::appScene_s* scene, Gift& gift) {
  if (!tags::IsTag(gift.tag)) {
    platform::LogWarn("debug: --give-crate {}: there is no tag {} (the game's and the mods' tags are 1 to {}); no crate given", KindName(gift.kind), gift.tag, tags::End() - 1);
    return true;
  }
  if (gift.kind == Kind::kStore) {
    return PutInStore(scene, gift);
  }
  if (gift.kind == Kind::kTake) {
    TakeFromStore(gift);
    return true;
  }
  if (gift.kind == Kind::kHatch) {
    HatchEggs(scene, gift);
    return true;
  }
  if (gift.kind == Kind::kOpen) {
    return OpenCrates(scene);
  }
  avatar::avatarInst_s* const crate = spawn::spawn_supportPinataCreateGeneralEx(scene, &kOrigin, &kZeroRot, kTagCrate, 0u, 0u, kCrateScale, kCrateBlend);
  if (crate == nullptr) {
    return false;
  }
  entity::entityAvatarPinataCrateInst_s* const part = entity::CrateOf(crate);
  const char16_t* const subject = gift.kind == Kind::kMystery ? kMysterySubject : kOwnSubject;
  libcmt::wcsncpy_s(part->from, entity::kCrateFromLength, subject, entity::kCrateFromLength - 1);
  const std::vector<avatar::avatarInst_s*> items = MakeItems(scene, gift);
  for (avatar::avatarInst_s* const item : items) {
    entity::entityAvatarPinataCrateStorageAdd(crate, item, nullptr, nullptr);
  }
  const uint32_t packed = part->storage.numOfObj;
  if (gift.kind == Kind::kPacked) {
    platform::LogInfo("debug: --give-crate packed: a crate of {} x tag {} ({} packed) is in the garden", gift.count, gift.tag, packed);
    return true;
  }
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  uint32_t size = 0;
  uint32_t flags = 0;
  if (gift.kind == Kind::kReturned) {
    flags = kFlagReturned;
  } else if (gift.kind == Kind::kSelf) {
    flags = kFlagSentToSelf;
  }
  uint8_t* const data = xenontv::xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(user, &crate->objectInstance, 0u, &size, flags);
  DeleteInstance(crate);
  for (avatar::avatarInst_s* const item : items) {
    DeleteInstance(item);
  }
  auto* const header = reinterpret_cast<game::gameDigitalObjectsHeader_s*>(data);
  if (gift.kind == Kind::kMystery) {
    header->senderId = kOtherSender;
  }
  platform::SystemTime_s arrived{};
  platform::SystemTimeGet(&arrived);
  *game::gameDigitalObjectsGetAddedCount() += 1;
  support::supportPinataCrate_s* const added = game::gameDigtialObjectsAdd(data, size, header, reinterpret_cast<const uint8_t*>(&arrived));
  gl::glMemFree(data);
  if (gift.kind == Kind::kPlaced && added != nullptr) {
    game::gameDigitalObjectsDeliver(added);
    game::gameDigitalObjectsClearList();
    platform::LogInfo("debug: --give-crate placed: a crate of {} x tag {} ({} packed) is in the garden as it was sent", gift.count, gift.tag, packed);
    return true;
  }
  platform::LogInfo("debug: --give-crate {}: a crate of {} x tag {} ({} packed) {}", KindName(gift.kind), gift.count, gift.tag, packed, added != nullptr ? "is in the crate table" : "did not unpack and was not added");
  return true;
}

}  // namespace

bool debugCrateConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Gift gift;
    if (!ReadEntry(list.substr(at, end - at), gift)) {
      wanted.gifts.clear();
      return false;
    }
    wanted.gifts.push_back(gift);
    at = end + 1;
  }
  std::stable_sort(wanted.gifts.begin(), wanted.gifts.end(), [](const Gift& a, const Gift& b) { return a.second < b.second; });
  return true;
}

void debugCrateTick() {
  Schedule& wanted = Wanted();
  if (wanted.gifts.empty()) {
    return;
  }
  // The main garden in play and made after its background: the title's garden is a main garden scene too, but only a
  // preview without its labels, which packing the crate reads (the original's packing reads them the same way).
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene != nullptr && support::supportSceneIsThisTheMainGardenScene(scene) == 0) {
    scene = nullptr;
  }
  const garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (scene != nullptr && (scene->mode != app::kSceneModePlay || garden == nullptr || garden::gardenMainGetLabels(garden) == nullptr)) {
    scene = nullptr;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --plant-seed's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  bool given = false;
  while (!wanted.gifts.empty() && elapsed >= static_cast<platform::Ticks>(wanted.gifts.front().second) * platform::kTicksPerSecond) {
    Gift& gift = wanted.gifts.front();
    if (given && gift.kind == Kind::kOpen) {
      return;  // the crates given in this frame are only in the scene from the next one
    }
    if (scene == nullptr || !GiveCrate(scene, gift)) {
      if (!gift.missingLogged) {
        platform::LogInfo("debug: --give-crate {}: the main garden is not up to make the crate in yet; trying again each frame", KindName(gift.kind));
        gift.missingLogged = true;
      }
      return;
    }
    wanted.gifts.erase(wanted.gifts.begin());
    given = true;
  }
}

}  // namespace detip::native::debug
