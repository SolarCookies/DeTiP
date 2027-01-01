// photo_crates, native only: the packed crates in a photo's PNG. See photo_crates.h.

#include "game/photos/photo_crates.h"

#include <cstring>
#include <memory>

#include "game/app/app_scene_types.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_linkedlist.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_tags.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/game/game_digitalobjects.h"
#include "game/game/game_digitalobjects/game_digitalobjects_tags.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_guard.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_crate_pending.h"
#include "game/tags/tags_bytes.h"
#include "game/ui/ui_system.h"
#include "game/xenontv/xenontv.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"
#include "platform/platform_win32.h"

namespace detip::native::photos {

namespace {

constexpr uint32_t kVersion = 1;

// The crate the player packs and the one a received crate becomes.
constexpr int32_t kTagCrate = 171;
constexpr int32_t kTagReceivedCrate = 172;
constexpr uint32_t kDefIdCrate = 45;  // obj_def.cpp's table

// What a crate that holds no accessory has in its place: nothing, or coins.
constexpr int32_t kTagNone = 1;
constexpr int32_t kTagCoins = 2148;

// More than any crate the game packs, and far less than could hold up the game.
constexpr uint32_t kMaxCrates = 32;
constexpr size_t kMaxCrateBytes = 0x8000;

// A crate to pack a captured pinata in, made as the game makes one to send.
constexpr ml::mlVec kOrigin{};
constexpr ml::mlRot_s kZeroRot{};
constexpr float kCrateScale = 1.0f;
constexpr float kCrateBlend = 0.5f;

struct FreeMemory {
  void operator()(void* memory) const { gl::glMemFree(memory); }
};

// A crate as it goes into a photo while this lives: no coins, as a picture can be opened by any number of players, the
// player's name when it has none yet, and the things it still holds as they were sent to the player made, as sending the
// crate on makes them (entityAvatarPinataCrateInstSend).
class ShownCrate {
 public:
  explicit ShownCrate(avatar::avatarInst_s* crate) : crate_(crate), part_(entity::CrateOf(crate)), cash_(part_->cash), named_(part_->from[0] != 0) {
    garden::gardenBudget_s* budget = garden::gardenBudgetGet();
    garden::gardenBudgetSetExceptionState(budget, 1);
    entity::entityAvatarPinataCrateCreateAllThoseThatAreJustParams(crate_);
    garden::gardenBudgetSetExceptionState(budget, 0);
    part_->cash = 0;
    if (!named_) {
      const std::string name = platform::online::GetGamertag(ui::uiSystemInstGetUserIndex());
      for (size_t i = 0; i < name.size() && i + 1 < entity::kCrateFromLength; ++i) {
        part_->from[i] = static_cast<uint8_t>(name[i]);
      }
    }
  }
  ~ShownCrate() {
    if (!named_) {
      std::memset(part_->from, 0, sizeof(part_->from));
    }
    part_->cash = cash_;
    entity::entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams(crate_);
  }
  ShownCrate(const ShownCrate&) = delete;
  ShownCrate& operator=(const ShownCrate&) = delete;

 private:
  avatar::avatarInst_s* crate_;
  entity::entityAvatarPinataCrateInst_s* part_;
  uint32_t cash_;
  bool named_;
};

game::gameDigitalObjectsHeader_s HeaderOf(const std::vector<uint8_t>& data) {
  game::gameDigitalObjectsHeader_s header;
  std::memcpy(&header, data.data(), sizeof(header));
  return header;
}

// The header without what only the sender's own game needs: the account id and the kind of sending.
void MakeAnonymous(std::vector<uint8_t>* data) {
  game::gameDigitalObjectsHeader_s header = HeaderOf(*data);
  header.senderId = 0;
  header.flags = 0;
  std::memcpy(data->data(), &header, sizeof(header));
}

PhotoCrate Pack(avatar::avatarInst_s* crate) {
  const ShownCrate shown(crate);
  uint32_t size = 0;
  const std::unique_ptr<uint8_t, FreeMemory> sent(xenontv::xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(ui::uiSystemInstGetUserIndex(), &crate->objectInstance, 0u, &size, 0u));
  PhotoCrate packed;
  packed.data.assign(sent.get(), sent.get() + size);
  MakeAnonymous(&packed.data);
  packed.tags = tags::PackedTags(packed.data.data(), game::kDigitalObjectParamsBit);
  return packed;
}

// Why a crate from a picture is not one the game could have packed; null when it could. The data has kGuardPadding bytes
// after the crate's `size`.
const char* WhyRefused(const std::vector<uint8_t>& padded, size_t size) {
  const game::gameDigitalObjectsHeader_s header = HeaderOf(padded);
  if (header.kind != game::kDigitalObjectKindCrate || header.giftKind != game::kDigitalObjectGift) {
    return "it is no crate";
  }
  const obj::objNetSyncGuard guard(static_cast<uint32_t>(size * 8), kDefIdCrate);
  uint32_t bit = game::kDigitalObjectParamsBit;
  const std::unique_ptr<obj::objNetSyncCreateParams_s, FreeMemory> params(obj::objNetSyncUnpackDOV2CreateParams(padded.data(), &bit, nullptr));
  if (guard.Refusal() != nullptr) {
    return guard.Refusal();
  }
  if (params == nullptr) {
    return "it does not unpack";
  }
  return entity::CrateParamsCanBeMade(params.get()) ? nullptr : "it holds a thing that cannot be made";
}

// A crate read and checked, ready for the game to make: its data, with kGuardPadding bytes after the crate's `size`.
struct Checked {
  std::vector<uint8_t> data;
  size_t size = 0;
};

// Whether every tag noted for a crate lies in its message, so that its number now can be written there.
bool TagsAreInside(const PhotoCrate& crate) {
  const size_t bits = crate.data.size() * 8;
  for (const tags::RawTag& tag : crate.tags) {
    if (tag.at < game::kDigitalObjectParamsBit || tag.at > bits - net::kTagEntryBits) {
      return false;
    }
  }
  return true;
}

// None (logged) when it is refused.
std::optional<Checked> Check(const PhotoCrate& crate) {
  Checked checked{crate.data, crate.data.size()};
  const char* refusal = nullptr;
  if (checked.size <= sizeof(game::gameDigitalObjectsHeader_s) || checked.size > kMaxCrateBytes) {
    refusal = "it is not of a crate's size";
  } else if (!TagsAreInside(crate)) {
    refusal = "a mod's thing is noted outside it";
  } else {
    MakeAnonymous(&checked.data);
    tags::RestorePacked(checked.data.data(), checked.size, crate.tags);
    checked.data.resize(checked.size + obj::kGuardPadding);
    refusal = WhyRefused(checked.data, checked.size);
  }
  if (refusal != nullptr) {
    platform::LogWarn("photos: a crate in a picture is refused: {}", refusal);
    return std::nullopt;
  }
  return checked;
}

}  // namespace

bool IsSharedCrate(const avatar::avatarInst_s* avatar) {
  if (avatar->_pinata.tag != kTagCrate && avatar->_pinata.tag != kTagReceivedCrate) {
    return false;
  }
  const entity::entityAvatarPinataCrateInst_s* const crate = entity::CrateOf(avatar);
  const bool closed = crate->mode == entity::kCrateModeReceived || crate->mode == entity::kCrateModeReady;
  const bool holdsAccessory = crate->accessory.tag != kTagNone && crate->accessory.tag != kTagCoins;
  return closed && (crate->storage.numOfObj != 0 || holdsAccessory);
}

std::vector<PhotoCrate> PackCrates(std::span<avatar::avatarInst_s* const> crates) {
  std::vector<PhotoCrate> packed;
  for (avatar::avatarInst_s* const crate : crates) {
    PhotoCrate one = Pack(crate);
    if (packed.size() == kMaxCrates || one.data.size() > kMaxCrateBytes) {
      platform::LogWarn("photos: a crate of {} bytes is not put in the photo; {} are already in it", one.data.size(), packed.size());
      continue;
    }
    packed.push_back(std::move(one));
  }
  return packed;
}

std::vector<uint8_t> WriteCrates(const std::vector<PhotoCrate>& crates) {
  std::vector<uint8_t> chunk;
  tags::bytes::Put32(chunk, kVersion);
  tags::bytes::Put32(chunk, static_cast<uint32_t>(crates.size()));
  for (const PhotoCrate& crate : crates) {
    tags::bytes::PutBlock(chunk, crate.data);
    tags::AppendRawTags(chunk, crate.tags);
  }
  return chunk;
}

std::optional<std::vector<PhotoCrate>> ReadCrates(std::span<const uint8_t> chunk) {
  const uint8_t* at = chunk.data();
  const uint8_t* const end = at + chunk.size();
  uint32_t version = 0;
  uint32_t count = 0;
  if (!tags::bytes::Get32(at, end, &version) || version != kVersion || !tags::bytes::Get32(at, end, &count) || count > kMaxCrates) {
    return std::nullopt;
  }
  std::vector<PhotoCrate> crates(count);
  for (PhotoCrate& crate : crates) {
    if (!tags::bytes::GetBlock(at, end, &crate.data) || !tags::ReadRawTags(at, end, &crate.tags)) {
      return std::nullopt;
    }
  }
  return crates;
}

std::string MissingMod(const PhotoCrate& crate) {
  return tags::MissingOwnKey(crate.tags);
}

PhotoCrate PackAlone(app::appScene_s* scene, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* const crate = spawn::spawn_supportPinataCreateGeneralEx(scene, &kOrigin, &kZeroRot, kTagCrate, 0u, 0u, kCrateScale, kCrateBlend);
  entity::entityAvatarPinataCrateStorageAdd(crate, avatar, nullptr, nullptr);
  PhotoCrate packed = Pack(crate);
  FreeCrate(crate);
  return packed;
}

avatar::avatarInst_s* MakeCrate(const PhotoCrate& crate, app::appScene_s* scene, const ml::mlVec& at) {
  std::optional<Checked> checked = Check(crate);
  if (!checked) {
    return nullptr;
  }
  scene::sceneObjInsertAvatars(&scene->obj, scene);  // what waits already, so that only the crate does after this
  support::supportPinataCrate_s delivery{};
  delivery.header = HeaderOf(checked->data);
  delivery.data = checked->data.data();
  avatar::avatarInst_s* const made = game::gameDigitalObjectsDeliver(&delivery);
  if (made == nullptr) {
    return nullptr;
  }
  ds::Unlink(&made->avatarListNode);
  ds::Unlink(&made->netsyncUpdateListNode);
  entity::_entityAvatarPinataCrateInstSetMode(made, entity::kCrateModeReceived);
  avatar::avatarPosSet(made, &at);
  avatar::avatarMtxBuild(made);
  return made;
}

std::optional<PhotoCrate> PackRest(avatar::avatarInst_s* crate) {
  return IsSharedCrate(crate) ? std::optional<PhotoCrate>(Pack(crate)) : std::nullopt;
}

void FreeCrate(avatar::avatarInst_s* crate) {
  obj::objFactory_meCallDestructor(&crate->objectInstance, crate->objectInstance.defId, nullptr);
  gl::glMemFree(crate);
  obj::objFactoryInstanceCount() -= 1;
}

bool DeliverCrate(const PhotoCrate& crate) {
  const std::optional<Checked> checked = Check(crate);
  if (!checked) {
    return false;
  }
  platform::SystemTime_s arrived{};
  platform::SystemTimeGet(&arrived);
  const game::gameDigitalObjectsHeader_s header = HeaderOf(checked->data);
  *game::gameDigitalObjectsGetAddedCount() += 1;
  return game::gameDigtialObjectsAdd(checked->data.data(), static_cast<uint32_t>(checked->size), &header, reinterpret_cast<const uint8_t*>(&arrived)) != nullptr;
}

}  // namespace detip::native::photos
