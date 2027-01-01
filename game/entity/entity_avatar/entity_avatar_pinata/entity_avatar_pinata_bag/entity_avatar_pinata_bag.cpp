// entity_avatar_pinata_bag, native: the bag the player places seeds, plants and other shop items from: its
// construction, its item list with their images, the display the items are shown on, its modes and tick and the
// messages it answers. (The placing itself is in entity_avatar_pinata_bag_place.cpp.)

#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

#include "core/native.h"
#include "game/anim/anim_event_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/worlds/world_bait.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "lib/crt/crt.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace bag;

namespace {

constexpr int32_t kDefIdBag = 24;  // objDefId_e of the class

constexpr char16_t kNoName[] = u"???";                 // 0x8212C4AC: the name of an empty slot
constexpr const char* kTexOverrideName = "";            // 0x820A0E08: the override of the model's unnamed texture

constexpr int32_t kJuiceOwnerDisplay = 3;  // the juice's owner word of a bag on display
constexpr int32_t kShopLimited = 41;
constexpr int32_t kFirstBagShop = 39;
constexpr int32_t kShopFeatured = 40;      // the shop whose items carry a tool callout
constexpr int32_t kKindTagGroup = 46;      // a bag of a tag group's tags
constexpr int32_t kKindSeeds = 28;         // sorted by the plant each seed grows
constexpr int32_t kClassSeed = 28;         // supportPinataTagClassify: a seed
constexpr int32_t kClassAnimal = 5;
constexpr int32_t kClassFruit = 17;
constexpr int32_t kClassProduce = 25;
constexpr int32_t kClassSweet = 35;
constexpr int32_t kClassVegetable = 36;
constexpr int32_t kFertiliserImageStep = 34;  // a fertiliser's image is the one of its tag plus this
constexpr uint32_t kBagDisplayScene = 8;
constexpr uint32_t kStatAnimal = 13;
constexpr uint32_t kStatPlant = 17;
constexpr uint32_t kRemoteUser = 0xFFFFFFFFu;

constexpr const char* kNameFertStand = "fertstand";          // 0x8212C460
constexpr const char* kNameBagStand = "bagstand";            // 0x8212C46C
constexpr const char* kNameFertPourInto = "fertpourinto";    // 0x8212C478
constexpr const char* kNameFertPour = "fertpour";            // 0x8212C488
constexpr const char* kNameBagPour = "bagpour";              // 0x8212C494
constexpr const char* kNameFertPourOutOf = "fertpouroutof";  // 0x8212C49C
constexpr const char* kNameBagOf = "Bag of %s";              // 0x8212C4B4

constexpr float kPourPoint = std::bit_cast<float>(0x3E800000u);   // 0x8212F904: 0.25
constexpr float kPourEnd = std::bit_cast<float>(0x3F7FBE77u);     // 0x821618F8: 0.999

constexpr int32_t kToolActionFertilise = 11;
constexpr uint16_t kAnimEventToolCallout = 62;
constexpr uint32_t kActionNone = 220;  // what a message without action data is taken as

constexpr uint32_t kMsgCallout = 11;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgBegin = 163;
constexpr uint32_t kMsgDisplayClosed = 243;
constexpr uint32_t kMsgGetName = 261;
constexpr uint32_t kMsgToolUse = 295;
constexpr uint32_t kMsgGetMode = 310;
constexpr uint32_t kMsgSetMode = 311;
constexpr uint32_t kMsgSetOwner = 631;

// What the display scene is opened with: the bag, and a word the scene reads.
struct DisplaySceneData {
  avatar::avatarInst_s* bag;
  uint32_t word;
};

// The messages the bag answers besides the support module's: 160 (an avatar gone), 243 (a display closed, the scene at
// +4), 261 (its name: the buffer at +4, its size at +8), 310 and 311 (its mode at +4, answered at +8) and 631 (its
// owner at +4).
struct AvatarMsg {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

struct SceneMsg {
  obj::objMsg_s head;
  Ptr<void> scene;
};

struct NameMsg {
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

struct ModeMsg {
  obj::objMsg_s head;
  int32_t mode;
  uint32_t handled;
};

struct OwnerMsg {
  obj::objMsg_s head;
  Ptr<cursor::cursorInst_s> owner;
};

bool OnDisplay(const avatar::avatarInst_s* inst) {
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
  return juice != nullptr && juice->owner == kJuiceOwnerDisplay;
}

// The owner's bag hold taken off, when this bag counts it.
void Uncount(entityAvatarPinataBagInst_s* part) {
  if (part->ownerCounted == 0) {
    return;
  }
  cursor::cursorInst_s* owner = part->owner;
  int32_t* held = cursor::cursorInstGetBagHeld(owner);
  if (*held != 0) {
    int32_t* count = cursor::cursorInstGetHoldCount(owner);
    const int32_t holds = *count;
    *held = 0;
    *count = holds - 1;
  }
  part->ownerCounted = 0;
}

// The added bag the next bag is made as (entityAvatarPinataBagSetOpening), 0 for the one its stats name.
int32_t g_openingBag = 0;

// The shop classes an added bag holds, in the order it lists them; none for the game's own bags.
std::span<const int32_t> AddedBagClasses(int32_t bag) {
  static constexpr int32_t kCandy[] = {kClassSweet};
  static constexpr int32_t kProduce[] = {kClassFruit, kClassVegetable, kClassProduce};
  switch (bag) {
    case kBagCandy:
      return kCandy;
    case kBagProduce:
      return kProduce;
    default:
      return {};
  }
}

// Whether the host has unlocked a usable tag in the shops.
bool IsUnlocked(int32_t tag) {
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return false;
  }
  player::playerInst_s* host = player::playerMainGetHost();
  const player::profileInst_s* profile = host != nullptr ? player::playerInstGetProfile(host) : nullptr;
  ui::uiGameShopUnlockablesManagerInst_s* unlocked = profile != nullptr ? player::profileInstGetUnlockablesManager(profile) : nullptr;
  return unlocked != nullptr && ui::uiGameShopUnlockablesManagerInstIsTagUnlocked(unlocked, tag) != 0;
}

// An added bag's items made: its classes one after the other, each sorted by price.
void InitAddedItems(avatarInst_s* inst, std::span<const int32_t> classes) {
  ds::dsList2_s& items = BagOf(inst)->items;
  for (const int32_t itemClass : classes) {
    const uint32_t before = items.listSize;
    for (const int32_t tag : tags::ClassTags(itemClass)) {
      entityAvatarPinataBag_meInitItem(inst, tag);
    }
    if (items.listSize > before) {
      crt::qsort(items.base.get() + items.blockSize * before, items.listSize - before, items.blockSize, entityAvatarPinataBag_meCompareItemPrices);
    }
  }
}

// The item list rotated so the item last chosen in the shop comes first: the items before it moved behind the rest.
void MoveFeaturedFirst(entityAvatarPinataBagInst_s* part) {
  ds::dsList2_s& items = part->items;
  const int32_t featured = *ui::uiGameGetLastBagItem(static_cast<uint32_t>(part->shop - kFirstBagShop));
  const uint32_t count = items.listSize;
  uint32_t index = 0;
  while (index < count && reinterpret_cast<const entityAvatarPinataBagItem_s*>(items.base.get() + items.blockSize * index)->tag != featured) {
    ++index;
  }
  if (index >= count || index == 0) {
    return;
  }
  uint8_t* base = items.base;
  uint8_t* top = items.top;
  const uint32_t itemSize = static_cast<uint32_t>(sizeof(entityAvatarPinataBagItem_s));
  const uint32_t before = index * itemSize;
  void* saved = gl::glMemAlloc(before);
  if (before != 0 && saved != base) {
    std::memcpy(saved, base, before);
  }
  std::memmove(base, base + before, (count - index) * itemSize);
  if (before != 0 && top - before != saved) {
    std::memcpy(top - before, saved, before);
  }
  gl::glMemFree(saved);
}

// The pour reached its point: a local owner's bag places the item once if it can (a fertiliser fertilises the area,
// anything else becomes its real avatar facing back to front; a client of a sub garden asks the host instead); a bag
// that cannot shows why.
void BagPour(avatarInst_s* inst) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  uint32_t can = 0;
  uint32_t rotate = 0;
  const uint32_t reason = meCanPlaceItem(inst, &can, &rotate, part->fromShop);
  const uint32_t fromShop = part->fromShop;
  if (can == 0 || (fromShop != 0 && rotate == 0)) {
    entityAvatarPinataBag_meShowPlaceReason(inst, reason, 1u);
    part->poured = 1;
    return;
  }
  const bool askHost = live::liveSessionInstIsClient(0u) != 0 && support::supportSceneIsThisASubGardenScene(inst->scene) == 0;
  entityAvatarPinataBagItem_s* item = part->currentItem;
  if (part->kind == kKindFertiliser) {
    cursor::cursorInst_s* owner = part->owner;
    stats::statsManagerUnit_s* unit = stats::meLoadStats(item->tag);
    const stats::statsAvatarFertiliser_s* data = StatsData<stats::statsAvatarFertiliser_s>(unit);
    StatsClose(unit);
    if (askHost) {
      cursor::cursorNetSyncSendToolAction(part->owner, kToolActionFertilise, nullptr, cursor::cursorInstGetPos(owner), nullptr, data->fertiliserEffectMask, data->catalystMask);
    } else {
      // The guest passes the fertiliser's masks in r6 and r7 and the owner in r8 (r5 is unread).
      support::supportPinataFertiliseArea(pinatajuice::JuiceOf(inst)->garden, &part->targetPos, 0u, data->fertiliserEffectMask, data->catalystMask, part->owner, part->fertiliseRadius);
    }
    entityAvatarPinataBag_meDebitPlayerForItem(part->currentItem->tag);
  } else if (askHost) {
    cursor::cursorMarkerNetSyncRequestBagUse(part->owner, item->tag, fromShop, part->trapBait);
    cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(part->owner), 1u, 1u);
  } else {
    entityAvatarPinataBag_meDebitPlayerForItem(item->tag);
    ml::mlVec pos{part->targetPos.x, 0.0f, part->targetPos.z};
    ml::mlRot_s rot{0.0f, part->targetRot.y + ml::kPi, 0.0f};
    avatarInst_s* target = cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(part->owner));
    entityAvatarPinataBag_meCreateRealAvatar(inst, inst->scene, &pos, &rot, part->currentItem->tag, part->fromShop, part->trapBait, target);
  }
  part->poured = 1;
}

void Tick(avatarInst_s* inst) {
  entityAvatarPinataBag_meInstTick(inst);
}

}  // namespace

// BagDisplay_GetObjectFromHandle(handle): the XUI object of a bag display's handle. The original looks the BagDisplay
// and XuiScene classes up on the first call; the native scene lookup does that itself.
ui::uiBagDisplay_s* BagDisplay_GetObjectFromHandle(uint32_t handle) {
  return reinterpret_cast<ui::uiBagDisplay_s*>(ui::XuiClass_Scene__GetObjectFromHandle(handle));
}
DETIP_NATIVE(sub_82304F18, BagDisplay_GetObjectFromHandle);

// entityAvatarPinataBag_meGetSize(sizeInfo): a bag's instance and parameter sizes (4416 and 768 bytes on the guest).
void entityAvatarPinataBag_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataBagInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataBagParams_s>();
}
DETIP_NATIVE(sub_82304F90, entityAvatarPinataBag_meGetSize);

// entityAvatarPinataBagClassFuncGet(): the class's function table, the pinata avatar's with its own slots over it.
obj::objFunc_s* entityAvatarPinataBagClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataBagInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataBag_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataBag_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataBag_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataBag_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82304FA8, entityAvatarPinataBagClassFuncGet);

// entityAvatarPinataBag_meInstConstruct(inst, params): a bag on display only stands (its stand anim); a real one takes
// its owner, kind, shop, effect, display height, anim speed, texture and texture override; a local owner's bag fills
// its items (returning 0 without any) and opens its display, then every real bag goes idle. Returns 1. The original
// reads the stats from guest address 0 on when there are none.
uint32_t entityAvatarPinataBag_meInstConstruct(avatarInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  const entityAvatarPinataBagParams_s* own = BagParamsOf(params);
  const stats::statsAvatarBag_s* stats = StatsData<stats::statsAvatarBag_s>(avatar_support::PinataAvatarOf(inst)->juice.statsUnit);
  part->kind = stats->contentsClass;
  std::memcpy(part->tagGroup, stats->contentsGroup, sizeof(part->tagGroup));
  if (OnDisplay(inst)) {
    PlayAnim(inst, part->kind == kKindFertiliser ? kNameFertStand : kNameBagStand);
    return 1;
  }
  cursor::cursorInst_s* owner = ui::uiSystemInstGetBagCursor();
  part->owner = owner;
  part->ownerRemote = cursor::cursorInstGetRemote(ui::uiSystemInstGetBagCursor());
  std::memcpy(part->fx, own->fx, sizeof(part->fx));
  part->targetPos = {};
  part->shop = g_openingBag != 0 ? g_openingBag : static_cast<int32_t>(stats->toolLevel);  // the bag's shop (native: or the added bag it is opened as)
  part->fromShop = 0;
  part->trapBait = 0;
  ds::dsList2ConstructX(&part->markers, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 8, 0);
  part->fertiliseRadius = own->fertiliseRadius;
  part->displayHeight = own->displayHeight;
  part->placeReason = 0;
  part->animSpeed = own->animSpeed;
  part->display = 0xFFFFFFFFu;
  part->placeTimer = 0.0f;
  part->ownerCounted = 0;
  part->bundleTag = kTagNone;
  part->hidden = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&part->loadUnit.unit);
  DisplaySceneData sceneData{inst, 0};
  if (part->kind == kKindFertiliser) {
    part->texOverride = nullptr;
  } else {
    part->texOverride = gl::glModelTexOverrideAlloc(inst->_model.draw, kTexOverrideName);
  }
  part->texture = asset::assetManOpen(own->texture);
  if (OwnerIsLocal(inst)) {
    if (entityAvatarPinataBag_meInitItems(inst) == 0) {
      return 0;
    }
    sceneData.word = 0;
    ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
    const uint32_t userIndex = cursor::cursorInstGetPadUser(part->owner);
    part->display = ui::uiXuiSystemOpenScene(system, kBagDisplayScene, &sceneData, userIndex, inst, 0u, kRemoteUser, 0u, 0u, 0u, 0u);
  }
  entityAvatarPinataBag_meSetMode(inst, kBagModeIdle);
  return 1;
}
DETIP_NATIVE(sub_82305040, entityAvatarPinataBag_meInstConstruct);

// entityAvatarPinataBag_meInstDestruct(inst): everything the bag holds let go (a bag on display holds nothing): the
// owner's count, the texture override and texture, every item's image (waiting for those still loading), the item
// list, the loaded bundles, the hidden avatar and the cursor marker's tints.
void entityAvatarPinataBag_meInstDestruct(avatarInst_s* inst) {
  if (OnDisplay(inst)) {
    return;
  }
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  part->currentItem = nullptr;
  Uncount(part);
  gl::glModelTexOverride_s* texOverride = part->texOverride;
  if (texOverride != nullptr) {
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0u);
    gl::glMemFree(texOverride);
    part->texOverride = nullptr;
  }
  if (part->texture != nullptr) {
    asset::assetManCloseData(part->texture);
    part->texture = nullptr;
  }
  auto* end = reinterpret_cast<entityAvatarPinataBagItem_s*>(part->items.top.get());
  for (auto* item = reinterpret_cast<entityAvatarPinataBagItem_s*>(part->items.base.get()); item < end; ++item) {
    static constexpr uint8_t kNoAid[avatar::kAidSize] = {};
    while (std::memcmp(item->pending, kNoAid, sizeof(kNoAid)) != 0) {
      fs::fsTick();
    }
    if (item->texture != nullptr) {
      asset::assetManCloseData(item->texture);
      item->texture = nullptr;
      std::memset(item->pending, 0, sizeof(item->pending));
    }
  }
  ds::dsList2Destruct(&part->items);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
  if (part->hidden != nullptr) {
    scene::sceneAvatarRemoveInstX(part->hidden);
    part->hidden = nullptr;
  }
  ClearMarkers(inst);
  ds::dsList2Destruct(&part->markers);
}
DETIP_NATIVE(sub_82305300, entityAvatarPinataBag_meInstDestruct);

// entityAvatarPinataBag_meInitItems(inst): the item list made and filled: a tag group bag (kind 46) from its group's
// tags, any other from its kind's tags, a mod's among them; none is 0. Then the items sorted (seeds by plant, the rest by price),
// the shop's featured tag moved to the front, and the first item shown. Returns 1. Natively a bag the More Bags setting
// adds is filled from its own classes.
uint32_t entityAvatarPinataBag_meInitItems(avatarInst_s* inst) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  ds::dsList2_s& items = part->items;
  ds::dsList2ConstructX(&items, static_cast<int32_t>(sizeof(entityAvatarPinataBagItem_s)), 10, 0);
  const int32_t kind = part->kind;
  const std::span<const int32_t> addedClasses = AddedBagClasses(part->shop);  // native only: the bags More Bags adds
  if (!addedClasses.empty()) {
    InitAddedItems(inst, addedClasses);
  } else if (kind != kKindTagGroup) {
    for (const int32_t tag : tags::ClassTags(kind)) {
      entityAvatarPinataBag_meInitItem(inst, tag);
    }
  } else if (part->shop == kShopLimited && modding::worlds::IsBaitOnlyWorld()) {  // native only: a mod's world with its own bait
    for (const int32_t tag : modding::worlds::BaitsHere()) {
      entityAvatarPinataBag_meInitItem(inst, tag);
    }
  } else {
    support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroupOpenAssetEx(part->tagGroup, 1u);
    const uint32_t count = group->tagGroup.listSize;
    for (uint32_t i = 0; i < count; ++i) {
      const auto* entry = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(group->tagGroup.base.get() + group->tagGroup.blockSize * i);
      entityAvatarPinataBag_meInitItem(inst, entry->value);  // the entry's tag (+4)
    }
    --group->referenceCount;
    if (part->shop == kShopLimited) {
      for (const int32_t tag : modding::worlds::BaitsHere()) {  // native only: the baits of a mod's world that no bag sells
        entityAvatarPinataBag_meInitItem(inst, tag);
      }
    }
  }
  if (items.top.get() == items.base.get()) {
    return 0;
  }
  uint8_t* base = items.base;
  if (addedClasses.empty() && items.top.get() > base) {
    crt::CompareFunc compare = part->kind == kKindSeeds ? entityAvatarPinataBag_meCompareItems : entityAvatarPinataBag_meCompareItemPrices;
    crt::qsort(base, items.listSize, items.blockSize, compare);
  }
  MoveFeaturedFirst(part);
  part->currentItem = reinterpret_cast<entityAvatarPinataBagItem_s*>(items.base.get());
  entityAvatarPinataBag_meSetModelColourDisplacement(inst, reinterpret_cast<entityAvatarPinataBagItem_s*>(items.base.get()));
  return 1;
}
DETIP_NATIVE(sub_82305470, entityAvatarPinataBag_meInitItems);

// entityAvatarPinataBag_meInitItem(inst, tag): a usable tag the host has unlocked added to the bag (a limited shop
// leaves some out, just for fun mode leaves out hidden seeds), with its fertiliser colours, and its image loaded in the
// background.
void entityAvatarPinataBag_meInitItem(avatarInst_s* inst, int32_t tag) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  if (!IsUnlocked(tag) && !modding::worlds::IsBaitHere(tag)) {
    return;
  }
  if (part->shop == kShopLimited && support::supportPinataScriptIsShopTagAllowed(tag) != 0) {
    return;
  }
  if (player::playerInstGetJustForFunFlag() != 0 && support::supportPinataTagClassify(tag) == kClassSeed) {
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const uint32_t hiddenSeed = static_cast<uint32_t>(StatsData<stats::statsAvatarSeed_s>(unit)->isWeed);
    StatsClose(unit);
    if (hiddenSeed != 0) {
      return;
    }
  }
  auto* item = static_cast<entityAvatarPinataBagItem_s*>(ds::dsList2Insert(&part->items));
  item->tag = tag;
  item->tagClass = support::supportPinataTagClassify(tag);
  item->texture = nullptr;
  std::memset(item->pending, 0, sizeof(item->pending));
  int32_t imageTag = tag;
  if (part->kind == kKindFertiliser) {
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const stats::statsAvatarFertiliser_s* data = StatsData<stats::statsAvatarFertiliser_s>(unit);
    imageTag = tags::BehaviourTag(tag) + kFertiliserImageStep;
    item->colour = static_cast<uint8_t>(data->colour);
    item->colourBits = static_cast<uint8_t>(data->switchId);
    StatsClose(unit);
  } else {
    item->colour = 0;
    item->colourBits = 0;
  }
  uint8_t aid[avatar::kAidSize];
  if (ui::uiGameGetImageFromTag(imageTag, aid) == 0) {
    return;
  }
  std::memcpy(item->pending, aid, sizeof(aid));
  asset::assetManOpenAsync(aid, inst, entityAvatarPinataBag_meOnItemImageLoaded);
}
DETIP_NATIVE(sub_823056C8, entityAvatarPinataBag_meInitItem);

// entityAvatarPinataBag_meOnItemImageLoaded(inst, aid, data) (name proposed): an item's image arrived: kept by the item
// that waited for it (its display slot told, and the bag redrawn when it shows that item), closed when no item did.
void entityAvatarPinataBag_meOnItemImageLoaded(void* bag, const uint8_t* aid, void* data) {
  auto* inst = static_cast<avatarInst_s*>(bag);
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  uint32_t index = 0;
  auto* item = reinterpret_cast<entityAvatarPinataBagItem_s*>(part->items.base.get());
  auto* end = reinterpret_cast<entityAvatarPinataBagItem_s*>(part->items.top.get());
  for (; item < end; ++item, ++index) {
    if (std::memcmp(item->pending, aid, avatar::kAidSize) == 0) {
      break;
    }
  }
  if (!(item < end)) {
    asset::assetManCloseData(data);
    return;
  }
  item->texture = data;
  std::memset(item->pending, 0, sizeof(item->pending));
  ui::uiBagDisplay_s* const display = static_cast<int32_t>(part->display) != -1 ? Display(inst) : nullptr;
  if (display != nullptr) {
    ui::BagDisplay__RefreshItem(display, index);
  }
  if (part->currentItem.get() == item) {
    entityAvatarPinataBag_meSetModelColourDisplacement(inst, item);
  }
}
DETIP_NATIVE(sub_82307728, entityAvatarPinataBag_meOnItemImageLoaded);

// entityAvatarPinataBagUpdateDisplay(inst, index): the name the display shows for item index: none for an empty slot,
// and outside just for fun mode a seed's name only once the player has the stat its plant needs. (The IDA name says
// update; the function returns the name.)
const char16_t* entityAvatarPinataBagUpdateDisplay(avatarInst_s* inst, uint32_t index) {
  const ds::dsList2_s& items = BagOf(inst)->items;
  const auto* item = reinterpret_cast<const entityAvatarPinataBagItem_s*>(items.base.get() + items.blockSize * index);
  const int32_t tag = item->tag;
  if (tag == kTagNone) {
    return kNoName;
  }
  if (support::supportPinataTagClassify(tag) != kClassSeed) {
    return pinataobj::pinataobjGetLocName(tag);
  }
  if (player::playerInstGetJustForFunFlag() == 0) {
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const stats::statsAvatarSeed_s* data = StatsData<stats::statsAvatarSeed_s>(unit);
    const int32_t plant = data->produceDb;
    --unit->refCount;
    const uint32_t stat = support::supportPinataTagClassify(plant) == kClassAnimal ? kStatAnimal : kStatPlant;
    if (support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, plant, player::playerInstGetCurrentPlayer()) == 0) {
      return kNoName;
    }
  }
  return pinataobj::pinataobjGetLocName(item->tag);
}
DETIP_NATIVE(sub_82306308, entityAvatarPinataBagUpdateDisplay);

// entityAvatarPinataBag_meSetModelColourDisplacement(inst, item): the bag shows item: a fertiliser bag displaces its
// model's colour to the item's target and takes its flag bits, any other bag puts the item's image (or its own
// texture) in its texture override.
void entityAvatarPinataBag_meSetModelColourDisplacement(avatarInst_s* inst, const entityAvatarPinataBagItem_s* item) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  if (part->kind == kKindFertiliser) {
    model::modelInst_s* model = inst->_model.draw;
    if (model == nullptr) {
      return;
    }
    gl::glModelSetColourDisplacementInBaseTargetFormat(model, 0u, item->colour, 1.0f);
    uint8_t* switches = gl::glModelGetSwitchStates(model);
    *switches = static_cast<uint8_t>((*switches & 0xFCu) | item->colourBits);
    return;
  }
  void* texture = item->texture;
  gl::glModelTexOverride_s* texOverride = part->texOverride;
  if (texture == nullptr) {
    texture = part->texture;
  }
  gl::glModelTexOverrideReplaceTexture(texOverride, texture, 0u);
  gl::glModelTexOverrideUpdate(texOverride, 0.0f);
}
DETIP_NATIVE(sub_82307178, entityAvatarPinataBag_meSetModelColourDisplacement);

// entityAvatarPinataBag_meSetMode(inst, mode): leaving idle a local owner's display buttons go off and the owner counts
// the bag; leaving pouring the shop and bait flags clear. A bag that is not fertiliser skips the asked and done modes
// (asked pours, done is idle). Entering idle the buttons come back and the owner stops counting the bag; each mode then
// plays its anim (stand, pour into, pour, pour out of), the pour at the bag's anim speed.
void entityAvatarPinataBag_meSetMode(avatarInst_s* inst, int32_t mode) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  const int32_t old = part->mode;
  if (mode == old) {
    return;
  }
  if (old == kBagModeIdle) {
    if (OwnerIsLocal(inst)) {
      ui::uiBagDisplay_s* display = Display(inst);
      if (display != nullptr) {
        display->showButtons = 0;
        ui::BagDisplay__SetButtonsEnabled(display->list, 0u);
      }
      if (part->kind != kKindFertiliser) {
        cursor::cursorInst_s* owner = part->owner;
        int32_t* held = cursor::cursorInstGetBagHeld(owner);
        if (*held == 0) {
          int32_t* count = cursor::cursorInstGetHoldCount(owner);
          const int32_t holds = *count;
          *held = 1;
          *count = holds + 1;
        }
        part->ownerCounted = 1;
      }
    }
  } else if (old == kBagModePouring) {
    part->fromShop = 0;
    part->trapBait = 0;
  }
  const int32_t kind = part->kind;
  part->mode = mode;
  if (kind != kKindFertiliser) {
    if (mode == kBagModeAsked) {
      part->mode = kBagModePouring;
    } else if (mode == kBagModeDone) {
      part->mode = kBagModeIdle;
    }
  }
  switch (part->mode) {
    case kBagModeIdle:
      if (OwnerIsLocal(inst)) {
        ui::uiBagDisplay_s* display = Display(inst);
        if (display != nullptr) {
          display->showButtons = 1;
          ui::BagDisplay__SetButtonsEnabled(display->list, 1u);
        }
        Uncount(part);
      }
      PlayAnim(inst, part->kind == kKindFertiliser ? kNameFertStand : kNameBagStand);
      break;
    case kBagModeAsked:
      entityAvatarPinataBag_meSetCalloutFromTag(inst, part->currentItem->tag);
      PlayAnim(inst, kNameFertPourInto);
      break;
    case kBagModePouring:
      if (kind == kKindFertiliser) {
        PlayAnim(inst, kNameFertPour);
      } else {
        PlayAnim(inst, kNameBagPour);
        const float time = avatar::avatarAnimGetStreamDefaultCycleTime(inst);
        if (inst->_anim.mixer != nullptr) {
          avatar::animMixerSetStreamCycleTime(inst->_anim.mixer, 0u, time / part->animSpeed);
        }
      }
      part->poured = 0;
      break;
    case kBagModeDone:
      PlayAnim(inst, kNameFertPourOutOf);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82305C48, entityAvatarPinataBag_meSetMode);

// entityAvatarPinataBag_meInstTick(inst): by mode: asked waits for its pour into anim to end (then pours), pouring
// places the item at its point and ends at the anim's end (done), done goes idle at its anim's end; then for a local
// owner the place ability, the display's place over the target and the hidden avatar; then the pinata avatar's tick.
void entityAvatarPinataBag_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  const int32_t mode = part->mode;
  if (mode == kBagModeAsked) {
    if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
      entityAvatarPinataBag_meSetMode(inst, kBagModePouring);
    }
  } else if (mode == kBagModePouring) {
    if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0u, kPourPoint) != 0 && part->poured == 0 && OwnerIsLocal(inst)) {
      BagPour(inst);
    }
    if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0u, kPourEnd) != 0) {
      entityAvatarPinataBag_meSetMode(inst, kBagModeDone);
    }
  } else if (mode == kBagModeDone) {
    if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0u, kPourEnd) != 0) {
      entityAvatarPinataBag_meSetMode(inst, kBagModeIdle);
    }
  }
  if (OwnerIsLocal(inst)) {
    entityAvatarPinataBag_meUpdatePlaceAbility(inst);
    ui::uiBagDisplay_s* display = Display(inst);
    if (display != nullptr) {
      const float height = part->displayHeight + part->targetPos.y;
      ml::mlVec pos{part->targetPos.x, height, part->targetPos.z};
      ui::BagDisplay___MeSetButtonPosition(display, &pos);
    }
    entityAvatarPinataBag_meCreateHiddenAvatar(inst);
  }
  pinataavatar::pinataavatarInstTick(inst);
}
DETIP_NATIVE(sub_82306428, entityAvatarPinataBag_meInstTick);

// entityAvatarPinataBag_meInstMessage(inst, msg): the bag's messages, each passed on to the pinata avatar's handler:
// begin (163) sets the target and (for a remote owner's bag) its texture, and adds the bag to the owner's tool list; 160
// forgets an avatar that went (the hidden one, or a marked one); 243 forgets a closed display; 11 asks the owner's tool
// callout for an item of the featured shop; 261 names the bag ("Bag of %s"); 295 answers a tool use (asked, from the
// shop or as trap bait) unless the owner's marker is busy; 310 reports the mode and 311 sets it; 631 sets the owner.
// Returns the pinata avatar handler's answer (a remote owner's 11 returns objIdIsLocal's answer before it).
uint32_t entityAvatarPinataBag_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  switch (msg->id) {
    case kMsgBegin: {
      entityAvatarPinataBagSetTargetEx(inst, &part->targetPos, &part->targetRot, 1u);
      if (!OwnerIsLocal(inst) && part->kind != kKindFertiliser) {
        gl::glModelTexOverrideReplaceTexture(part->texOverride, part->texture, 0u);
        gl::glModelTexOverrideUpdate(part->texOverride, 0.0f);
      }
      cursor::cursorTool_s* tool = cursor::cursorInstGetTool(part->owner);
      cursor::cursorTarget_s* list = cursor::cursorInstGetTarget(cursor::cursorToolGetCursor(tool));
      if (list != nullptr) {
        cursor::cursorTargetToolListAddAvatar(list, cursor::cursorToolGetAvatar(tool));
      }
      break;
    }
    case kMsgAvatarGone: {
      avatarInst_s* avatar = reinterpret_cast<const AvatarMsg*>(msg)->avatar;
      if (avatar == part->hidden.get()) {
        part->hidden = nullptr;
        break;
      }
      auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(part->markers.top.get());
      for (auto* entry = reinterpret_cast<Ptr<avatarInst_s>*>(part->markers.base.get()); entry < end; ++entry) {
        if (entry->get() == avatar) {
          ds::dsList2RemoveBlock(&part->markers, entry);
          break;
        }
      }
      break;
    }
    case kMsgDisplayClosed:
      if (ui::uiXuiSceneGetHandle(reinterpret_cast<const SceneMsg*>(msg)->scene) == part->display) {
        part->display = 0xFFFFFFFFu;
      }
      break;
    case kMsgCallout: {
      const auto* event = reinterpret_cast<const support::supportPinataMsgAnimationEvent_s*>(msg)->event.get();
      cursor::cursorInst_s* owner = part->owner;
      if (event->eventId != kAnimEventToolCallout || part->shop != kShopFeatured || owner == nullptr) {
        break;
      }
      const obj::gameIdComplete_s& id = CursorObj(owner)->_id.complete;
      const uint32_t local = obj::objIdIsLocal(id.key, id.save);
      if (static_cast<int8_t>(local) != -1) {
        // Retail quirk: a remote owner's bag returns objIdIsLocal's answer without passing the message on.
        return local;
      }
      const int32_t tag = part->currentItem->tag;
      // The event is an animEvent_TriggerCallout record (game/anim/anim_event_types.h): its callout's name.
      const int32_t callout = avatar::avatarCalloutIdGetId(anim::animEventAs<anim::animEvent_TriggerCallout_Structure_s>(event)->extra.calloutId);
      cursor::cursorNetSyncSendBagCallout(owner, callout, tag);
      break;
    }
    case kMsgGetName: {
      auto* name = reinterpret_cast<NameMsg*>(msg);
      const stats::statsCommon_s* stats = StatsData(avatar_support::PinataAvatarOf(inst)->juice.statsUnit);
      // Without stats the original prints from guest address 4; natively nothing.
      libcmt::sprintf_s(name->buffer, name->size, kNameBagOf, stats != nullptr ? stats->name : "");
      break;
    }
    case kMsgToolUse: {
      auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
      cursor::cursorInst_s* owner = part->owner;
      const support::supportPinataActionExec_s* tool = action->action;
      if (owner != nullptr && cursor::cursorMarkerGetBusy(cursor::cursorInstGetMarker(owner)) != 0) {
        action->answer = 1;
        break;
      }
      const uint32_t kind = tool != nullptr ? tool->action : kActionNone;
      if (kind != 12 && kind != 13 && kind != 27 && kind != 175) {
        break;
      }
      if (static_cast<int32_t>(tool->action) == 13) {
        part->fromShop = 1;
      } else if (static_cast<int32_t>(tool->action) == 175) {
        part->trapBait = 1;
      }
      entityAvatarPinataBag_meSetMode(inst, kBagModeAsked);
      action->answer = 1;
      break;
    }
    case kMsgGetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->handled = 1;
      mode->mode = part->mode;
      break;
    }
    case kMsgSetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->handled = 1;
      entityAvatarPinataBag_meSetMode(inst, mode->mode);
      break;
    }
    case kMsgSetOwner:
      part->owner = reinterpret_cast<const OwnerMsg*>(msg)->owner;
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_82306790, entityAvatarPinataBag_meInstMessage);

// entityAvatarPinataBagSetOpening(bag): the bag made next opened as one of the bags More Bags adds, 0 for its own. Set by
// the tool round the making of its bag.
void entityAvatarPinataBagSetOpening(int32_t bag) {
  g_openingBag = bag;
}

// entityAvatarPinataBagHasItems(bag): whether the host has unlocked anything the added bag holds.
bool entityAvatarPinataBagHasItems(int32_t bag) {
  for (const int32_t itemClass : AddedBagClasses(bag)) {
    for (const int32_t tag : tags::ClassTags(itemClass)) {
      if (IsUnlocked(tag)) {
        return true;
      }
    }
  }
  return false;
}

// The bag's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first bag is made.
void entityAvatarPinataBagInstall() {
  obj::objDefSetClassFuncGet(kDefIdBag, entityAvatarPinataBagClassFuncGet);
}

}  // namespace detip::native::entity
