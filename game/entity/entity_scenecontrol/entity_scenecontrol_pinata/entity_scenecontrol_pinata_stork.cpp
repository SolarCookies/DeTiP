// entity_scenecontrol_pinata_stork, native: the pinata stork scene controller. Romances ask Storkos for egg
// deliveries; he announces each, finds the parent, flies in with the egg, stays a while and flies home, and the
// delivered eggs are kept until they hatch.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"
#include "platform/platform_log.h"

namespace detip::native::entity::scenecontrol {

using namespace helperchars;

namespace {

using Delivery = entitySceneControlPinataStorkDelivery_s;

constexpr int32_t kTagStorkos = 385;  // Storkos: his tag, character and journal entry

constexpr int32_t kStrategyGoHome = 1096;
constexpr int32_t kStrategyLeaveHome = 1120;
constexpr int32_t kStrategyAtHome = 1217;

constexpr uint32_t kNoAlert = 0xFFFFFFFFu;
constexpr uint32_t kStaleAlert = 0xEEEEEEEEu;
constexpr uint32_t kMsgAlertViewed = 667;
constexpr uint32_t kLineDelivery = 63;
constexpr int32_t kTypePinata = 42;          // the object tag of a pinata
constexpr int32_t kTagIgnoredFirst = 986;   // the pinatas his deflect lets through
constexpr int32_t kTagIgnoredLast = 987;
constexpr uint32_t kBodyStateStorkos = 59;   // his body's initial state

constexpr float kEggX = 400.0f;        // 0x8210AA04
constexpr float kEggY = 200.0f;        // 0x8212D02C
constexpr float kEggScale = 0.5f;      // 0x820CC70C
constexpr float kStaySeconds = 60.0f;  // 0x821611C0

// The search flags of the parent he looks for (0x820DA098: 0x800, 4, 0).
constexpr scene::scenePinataSearchFlags_s kParentFilter{0x800u, 4u, 0u};

// The node types of the deliveries' save.
constexpr uint32_t kNodeLinkedListNode = 1003;
constexpr uint32_t kNodeGameIdComplete = 6001;
constexpr uint32_t kNodeDelivery = 40035;

// The garden's stork controller.
entitySceneControlPinataStorkInst_s* GardenStork(garden::gardenMain_s* garden) {
  return *garden::gardenMainGetStorkController(garden);
}

// A delivery as its list node and back (the node is its first member).
Delivery* DeliveryOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<Delivery*>(node);
}

// The deliveries of a list from its first node, each one freed.
void FreeDeliveryList(ds::dsLinkedListNode_s* sentinel) {
  for (ds::dsLinkedListNode_s* node = sentinel->nextPtr; node != nullptr; node = sentinel->nextPtr) {
    UnlinkNode(node);
    gl::glMemFree(node);
  }
}

// Whether an avatar's deflect already lets `avatar` through (its ignore list, Ptr blocks from base to top).
bool IsIgnored(const avatar::avatarInst_s* deflect, const avatar::avatarInst_s* avatar) {
  const ds::dsList_s* const ignored = deflect->_deflect.ignoreList;
  if (ignored == nullptr) {
    return false;
  }
  const uint8_t* const end = ignored->top;
  for (const uint8_t* entry = ignored->base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry)->get() == avatar) {
      return true;
    }
  }
  return false;
}

// His bundles started loading (the aid of his stats name).
void StartLoadingBundles(entitySceneControlPinataStorkInst_s* inst, int32_t netSync) {
  char name[kHelperNameBytes];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(kTagStorkos, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, &inst->bundles.unit, 0, netSync);
}

// meGetSize(sizeInfo): an instance is 696 bytes on the guest, its parameters 208.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataStorkInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_8240B2C0, meGetSize);

// meInstConstruct(inst): the stork with no Storkos, no mother and no alert becomes the stork controller. Always 1.
int32_t meInstConstruct(entitySceneControlPinataStorkInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->storkActor = nullptr;
  inst->storkHouse = nullptr;
  inst->alertHandle = kNoAlert;
  entitySceneControlPinataStorkController() = inst;
  return 1;
}
DETIP_NATIVE(sub_8240B360, meInstConstruct);

// meInstDestruct(inst): the bundles freed, the waiting deliveries and the hatching eggs freed with the delivery under
// way, and the stork controller forgotten.
void meInstDestruct(entitySceneControlPinataStorkInst_s* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  FreeDeliveryList(&inst->deliverySentinel);
  FreeDeliveryList(&inst->successfulDeliveries);
  Delivery* const delivery = inst->currentlyDelivering;
  if (delivery != nullptr) {
    gl::glMemFree(delivery);
  }
  entitySceneControlPinataStorkController() = nullptr;
}
DETIP_NATIVE(sub_8240B388, meInstDestruct);

// meInstMessage(inst, msg): 163 makes this the garden's stork and sends any Storkos home to wait; 167 forgets it; 173
// forgets a stale alert (0xEEEEEEEE) and, while loading, starts his bundles loading; 253 hands over a new avatar:
// Storkos himself is unlocked, given the egg to carry and his stay, and may not be picked up, petted or (17); a pinata
// of tag 986 or 987 is added to the deflect ignore list of the avatar at Storkos's +672 (see the pending accessor). 160
// and 316 forget a removed avatar in his fields, eggs and deliveries; 317 forgets Storkos. Then the scene controller's
// handling.
void meInstMessage(entitySceneControlPinataStorkInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kHelperMsgSceneBegin: {
      garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
      Ptr<entitySceneControlPinataStorkInst_s>* const slot = garden::gardenMainGetStorkController(garden);
      if (slot->get() != inst) {
        *slot = inst;
      }
      entitySceneControlPinataStorkInst_s* const stork = *slot;
      avatar::avatarInst_s* const storkos = stork->storkActor;
      stork->subState = kStorkWaiting;
      if (storkos != nullptr) {
        scene::sceneAvatarRemoveInstX(storkos);
        stork->storkActor = nullptr;
      }
      break;
    }
    case kHelperMsgSceneEnd: {
      *garden::gardenMainGetStorkController(ControllerGarden(&inst->base)) = nullptr;
      avatar::avatarInst_s* const storkos = inst->storkActor;
      if (storkos != nullptr) {
        scene::sceneAvatarRemoveInstX(storkos);
        inst->storkActor = nullptr;
      }
      break;
    }
    case kHelperMsgServiceToggle:
      if (inst->alertHandle == kStaleAlert) {
        inst->alertHandle = kNoAlert;
      }
      if (inst->subState == kStorkLoading) {
        StartLoadingBundles(inst, 0);
      }
      break;
    case kHelperMsgArrived: {
      avatar::avatarInst_s* const avatar = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (avatar->_pinata.tag == kTagStorkos) {
        support::supportPinataMsg_Send_JournalEntryUnlock(kTagStorkos);
        entitySceneControlPinataStork_meCreateEgg(inst);
        avatar::avatarInst_s* const storkos = inst->storkActor;
        inst->subState = kStorkDelivering;
        inst->goHomeTimer = kStaySeconds;
        support::supportPinataMsg_Send_AbilityModify(storkos, 3, 0);
        support::supportPinataMsg_Send_AbilityModify(inst->storkActor, 4, 0);
        support::supportPinataMsg_Send_AbilityModify(inst->storkActor, 17, 0);
        break;
      }
      // A pinata of tags 986 and 987 arriving was meant to join Storkos's deflect ignore list, as meSpawnStorkos adds
      // those already there. Retail reads the avatar through the controller's +0x2A0 twice: Storkos, then his own
      // +0x2A0, which lies in his matrix (the basis's second row's x, the basis at guest +0x290), and reads that
      // "avatar's" ignore list at +0x180 without a null check. An upright Storkos gives 0.0 there, so the guest reads
      // address 0x180; any other value is a float's bits. No real avatar's ignore list is ever extended, so natively
      // the branch changes nothing.
      break;
    }
    case kHelperMsgAvatarRemoved: {
      avatar::avatarInst_s* const removed = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (inst->storkActor.get() == removed) {
        inst->storkActor = nullptr;
      } else if (inst->storkHouse.get() == removed) {
        inst->storkHouse = nullptr;
      }
      entitySceneControlPinataStork_meCheckForEggsHatching(inst, removed);
      entitySceneControlPinataStork_meCheckDeliveriesForRemovedAvatar(inst, removed);
      break;
    }
    case kHelperMsgAvatarGone: {
      avatar::avatarInst_s* const removed = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (inst->storkActor.get() == removed) {
        inst->storkActor = nullptr;
      }
      entitySceneControlPinataStork_meCheckForEggsHatching(inst, removed);
      entitySceneControlPinataStork_meCheckDeliveriesForRemovedAvatar(inst, removed);
      break;
    }
    case kHelperMsgAvatarGoneToo:
      if (inst->storkActor.get() == AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar.get()) {
        inst->storkActor = nullptr;
      }
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_8240B470, meInstMessage);

// meSpawnStorkos(inst) (IDA: rex_spawn_storkos): Storkos spawned at an unused spawn point of the hubs his entry point
// allows, made the controller's own, his hub marked in use, not a resident, his approach garden mode 1, his strategy
// 1120 and his body's initial state 59. Every tag 986 and 987 pinata the class search finds (class 13, meFindClose)
// is then added to his deflect's ignore list unless it is there already. 0 when he could not be spawned, else 1.
uint32_t meSpawnStorkos(entitySceneControlPinataStorkInst_s* inst) {
  constexpr int32_t kClassSearched = 13;
  constexpr uint32_t kSearchAll = 2048;  // the class mask of the search
  app::appScene_s* const scene = inst->base.scene;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  uint8_t aid[obj::kAidSize];
  uint8_t allowed[256];
  // The original leaves the position as its stack held it when no spawn point is found; natively it starts at 0.
  ml::mlVec pos{0.0f, 0.0f, 0.0f};
  int32_t hub = 0;
  garden::meFindEntryPointAsset(aid, kTagStorkos);
  if (AllowedSpawnHubs(aid, allowed)) {
    garden::gardenWayPointsGetUnusedSpawnPoint(garden, allowed, &pos, &hub, 1, kTagStorkos, 0);
  }
  avatar::avatarInst_s* const storkos = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &kZeroRot, kTagStorkos, 0u, 0, 1.0f, 1.0f);
  inst->storkActor = storkos;
  if (storkos == nullptr) {
    return 0;
  }
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(storkos);
  SetJuiceController(storkos, &inst->base);
  garden::gardenWayPointsSetHubInUse(garden, hub, AvatarIdNumber(inst->storkActor), 1);
  support::supportPinataMsg_Send_SetResident(inst->storkActor, 0, 1);
  entity::entityStrategyPinataAnimalSetApproachGardenMode(strategy, 1);
  const int32_t searchedClass = kClassSearched;
  AsActorStrategy(AnimalStrategy(inst->storkActor))->initialStrategyId = static_cast<uint32_t>(kStrategyLeaveHome);
  BodyOf(inst->storkActor)->_state.initialStateId = kBodyStateStorkos;
  const scene::scenePinataSearchFlags_s classes{kSearchAll, 0, 0};
  avatar::avatarInst_s* const searcher = inst->storkActor;
  ds::dsList2_s found;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  // The search macro's class path (the class word is 13, never 46, the tag path's marker): animals only when the class
  // is of type 1.
  const uint32_t classOnly = scene::scenePinataClassType(searchedClass) == 1 ? 1u : 0u;
  scene::meFindClose(scene, searcher, nullptr, classOnly, scene::meMatchPinataClass, &searchedClass, &classes, 0, 0.0f, nullptr, 1, nullptr, nullptr, &found);
  for (uint8_t* entry = found.base; entry < found.top.get(); entry += found.blockSize) {
    avatar::avatarInst_s* const avatar = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
    const int32_t tag = avatar->_pinata.tag;
    if (tag < kTagIgnoredFirst || tag > kTagIgnoredLast) {
      continue;
    }
    avatar::avatarInst_s* const deflect = inst->storkActor;
    if (!IsIgnored(deflect, avatar)) {
      avatar::avatarDeflectAddIgnoreAvatar(deflect, avatar);
    }
  }
  ds::dsList2Destruct(&found);
  return 1;
}
DETIP_NATIVE(sub_8240C1A0, meSpawnStorkos);

// meInstTick(inst): the clock steps on and the net sync ticks. Then: while loading, once the bundles are in and
// Storkos is spawned, the bundles go and his journal entry is unlocked; while waiting, the next delivery (when there
// is one) starts his bundles loading; while delivering, once the delivery is done (or he goes home) his stay runs down
// by his own clock and then, unless view 0 sees him (+432 bit 0), he flies home; outside his home strategies he keeps
// trying to go home.
void meInstTick(entitySceneControlPinataStorkInst_s* inst) {
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
  const uint32_t state = static_cast<uint32_t>(inst->subState);
  if (state < 1) {
    if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) != 0 && meSpawnStorkos(inst) != 0) {
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
      support::supportPinataMsg_Send_JournalEntryUnlock(kTagStorkos);
      inst->subState = kStorkSpawned;
    }
    return;
  }
  if (state == static_cast<uint32_t>(kStorkWaiting)) {
    garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
    if (GardenStork(garden)->deliverySentinel.nextPtr.get() == nullptr || entitySceneControlPinataStorkGetNextDelivery(garden) == 0) {
      return;
    }
    inst->subState = kStorkLoading;
    StartLoadingBundles(inst, 1);
    return;
  }
  if (state != static_cast<uint32_t>(kStorkDelivering)) {
    return;
  }
  avatar::avatarInst_s* const storkos = inst->storkActor;
  const int32_t strategy = StrategyId(AnimalStrategy(storkos));
  if (strategy == kStrategyGoHome || inst->currentlyDelivering.get() == nullptr) {
    if (std::bit_cast<uint32_t>(inst->goHomeTimer) != 0) {
      const float left = inst->goHomeTimer - storkos->_timer.secs;
      inst->goHomeTimer = std::max(left, 0.0f);
    }
    if (!(inst->goHomeTimer > 0.0f) && (inst->storkActor->_draw.visibilityFlags & 1u) == 0) {
      BodyFlag(BodyOf(inst->storkActor), kBodyAtHome) = 1;
      entitySceneControlPinataStorkAtHomeInit(inst->storkActor);
    }
  }
  if (strategy != kStrategyGoHome && strategy != kStrategyLeaveHome && strategy != kStrategyAtHome) {
    // Retail quirk: Storkos is read again with no null test, though the home init above may have removed him.
    support::supportPinataHelperTryToGoHome(AnimalStrategy(inst->storkActor));
  }
}
DETIP_NATIVE(sub_8240B9D8, meInstTick);

// One delivery of a list read: the stream's next delivery node found, a cleared delivery allocated and begun. The
// delivery, or null when the stream has no more (no allocation then).
Delivery* ReadDelivery(serialise::serialiseStream_s* stream, const char* name) {
  serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeDelivery, name, 1);
  if (node == nullptr) {
    return nullptr;
  }
  auto* const delivery = static_cast<Delivery*>(gl::glMemAllocCleared(sizeof(Delivery)));
  serialise::serialiseStreamReadBeginStructureX2(stream, node, delivery, name, kNodeDelivery);
  return delivery;
}

// A delivery written as a structure of the list.
void WriteDelivery(serialise::serialiseStream_s* stream, Delivery* delivery, const char* name) {
  serialise::serialiseStreamWriteBeginStructureX(stream, delivery, name, kNodeDelivery, 1);
  entitySceneControlPinataStorkDelivery_Serialise(stream, delivery);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// A list of deliveries behind its sentinel node (the dsLinkedList serialise macro): the sentinel as a member, then the
// deliveries as a loop of structures. A write stream walks the list from the sentinel; a read stream takes deliveries
// while the stream's next node is one. Retail quirk: neither path links the deliveries it reads (the registered node
// pointers restore the links), and on a read stream that is not a read one the last delivery read is written again.
void SerialiseDeliveryList(serialise::serialiseStream_s* stream, ds::dsLinkedListNode_s* sentinel, const char* sentinelName, const char* name) {
  using namespace serialise;
  SerialiseMember(stream, sentinel, sentinelName, kNodeLinkedListNode, 1, [&] { ds::dsLinkedListNode_Serialise(stream, sentinel); });
  const uint32_t type = stream->streamType;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    ds::dsLinkedListNode_s* node = sentinel->nextPtr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; node != nullptr; node = node->nextPtr) {
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        Delivery* const read = ReadDelivery(stream, name);
        if (read != nullptr) {
          entitySceneControlPinataStorkDelivery_Serialise(stream, read);
          serialiseStreamRW_EndStructureX2(stream);
        }
      } else {
        WriteDelivery(stream, DeliveryOf(node), name);
      }
    }
  } else {
    Delivery* delivery = nullptr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    while ((serialiseStreamReadGetNodeType(stream) & 0xFFFFu) == kNodeDelivery) {
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        Delivery* const read = ReadDelivery(stream, name);
        if (read != nullptr) {
          delivery = read;
          entitySceneControlPinataStorkDelivery_Serialise(stream, delivery);
          serialiseStreamRW_EndStructureX2(stream);
        }
      } else if (delivery != nullptr) {
        WriteDelivery(stream, delivery, name);
      }
    }
  }
  stream->isSerialisingLoop = 0;
  serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// The stork controller while there is one (the guest word at 0x83DBE09C). Native only, unmarked.
entitySceneControlPinataStorkInst_s*& entitySceneControlPinataStorkController() {
  static entitySceneControlPinataStorkInst_s* controller = nullptr;
  return controller;
}

// entitySceneControlPinataStorkClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataStorkClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_8240B2D8, entitySceneControlPinataStorkClassFuncGet);

// entitySceneControlPinataStorkRequestEggDelivery(garden, tag, parent, parentId, otherParentId, variantFlag, variant,
// flag): a new delivery of an egg of `tag` from `parent` (its tag and game id number kept) and the two parents' game
// ids joins the end of the stork's waiting deliveries. Returns its id, the stork's delivery count. Native only: babyTag,
// the mod species the egg hatches (entityAvatarPinataEggSpeciesOf), kept with the delivery because the parents may be
// gone when the egg is made.
int32_t entitySceneControlPinataStorkRequestEggDelivery(garden::gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* parent, const obj::gameIdComplete_s* parentId, const obj::gameIdComplete_s* otherParentId, uint32_t variantFlag, int32_t variant, uint32_t flag, int32_t babyTag) {
  auto* const delivery = static_cast<Delivery*>(gl::glMemAlloc(sizeof(Delivery)));
  entitySceneControlPinataStorkInst_s* const stork = GardenStork(garden);
  ++stork->deliveryRef;
  delivery->deliveryRef = GardenStork(garden)->deliveryRef;
  delivery->homeTag = parent->_pinata.tag;
  delivery->homeUniqueId = AvatarIdNumber(parent);
  delivery->eggTag = tag;
  delivery->isTwin = flag;
  delivery->babyTag = babyTag;
  if (&delivery->eggParents[0] != parentId) {
    delivery->eggParents[0] = *parentId;
  }
  if (&delivery->eggParents[1] != otherParentId) {
    delivery->eggParents[1] = *otherParentId;
  }
  delivery->eggIsWildcardOpportunity = variantFlag;
  delivery->eggWildcardSwitchId = variant;
  delivery->eggTag = tag;
  ds::dsLinkedListNode_s* last = &GardenStork(garden)->deliverySentinel;
  while (last->nextPtr.get() != nullptr) {
    last = last->nextPtr;
  }
  last->nextPtr = &delivery->node;
  delivery->node.prevPtr = last;
  delivery->node.nextPtr = nullptr;
  return delivery->deliveryRef;
}
DETIP_NATIVE(sub_8240BBB8, entitySceneControlPinataStorkRequestEggDelivery);

// entitySceneControlPinataStorkGetNextDelivery(garden): the first waiting delivery taken off the list and started (1)
// once any alert of the last one has been seen: Storkos announces it (line 63, said and sent) and, when that raises no
// alert, the parent is found among the scene's avatars by its game id number and tag, or else as the closest pinata of
// its tag to the mother. A delivery without a parent is dropped (0).
uint32_t entitySceneControlPinataStorkGetNextDelivery(garden::gardenMain_s* garden) {
  entitySceneControlPinataStorkInst_s* const stork = GardenStork(garden);
  ds::dsLinkedListNode_s* const first = stork->deliverySentinel.nextPtr;
  app::appScene_s* const scene = stork->base.scene;
  if (first == nullptr) {
    return 0;
  }
  Delivery* const delivery = DeliveryOf(first);
  if (delivery->eggTag == tags::kNullTag) {
    // Native only: a delivery saved with a mod that is missing now has no egg to bring.
    platform::LogInfo("stork: a delivery's egg belongs to a mod that is missing; the delivery is dropped");
    UnlinkNode(&delivery->node);
    gl::glMemFree(delivery);
    return 0;
  }
  if (stork->alertHandle != kNoAlert && ui::uiGameAlertCheckViewed(stork->alertHandle) != 0) {
    const uint32_t alert = stork->alertHandle;
    struct {
      obj::objMsg_s header;
      uint32_t alert;
    } msg{};
    obj::objMsgInit(&msg.header, kMsgAlertViewed);
    msg.alert = alert;
    ui::uiSystemMessageHandler(&msg);
    stork->alertHandle = kNoAlert;
  }
  if (stork->alertHandle != kNoAlert) {
    return 0;
  }
  entitySceneControlPinataStorkInst_s* const announcer = GardenStork(garden);
  announcer->alertHandle = game::gameEventSendCharacterFromTableEx(kTagStorkos, kLineDelivery, kNoAlert, 0, ControllerObject(&announcer->base), 0, 0, 0, nullptr, 0, 0, 0, 0, kNoAlert, 0, kNoAlert);
  game_event::gameEventNetSyncSendCharacterEvent(kNoAlert, kTagStorkos, kLineDelivery, static_cast<avatar::avatarInst_s*>(nullptr), ControllerObject(&announcer->base), static_cast<avatar::avatarInst_s*>(nullptr));
  if (announcer->alertHandle != kNoAlert) {
    return 0;
  }
  // The scene's avatars, each linked by its avatarListNode; avatars taken out of the scene are skipped.
  const auto avatarOf = [](ds::dsLinkedListNode_s* node) {
    return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatar::avatarInst_s, avatarListNode));
  };
  const auto nextLive = [&avatarOf](ds::dsLinkedListNode_s* node) {
    while (node != nullptr && avatar::avatarInstGetIsRemoved(avatarOf(node)) != 0) {
      node = node->nextPtr;
    }
    return node;
  };
  bool found = true;
  bool matched = false;
  for (ds::dsLinkedListNode_s* node = nextLive(scene::sceneMainGetAvatarNodes(scene)); node != nullptr; node = nextLive(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatarOf(node);
    if (AvatarIdNumber(avatar) == delivery->homeUniqueId) {
      if (avatar->_pinata.tag == delivery->homeTag) {
        delivery->homeAvatar = avatar;
        matched = true;
      }
      break;
    }
  }
  if (!matched) {
    avatar::avatarInst_s* const mother = GardenStork(garden)->storkHouse;
    ml::mlVec pos;
    if (mother != nullptr) {
      avatar::avatarPosGet(mother, &pos);
    } else {
      pos = {};
    }
    avatar::avatarInst_s* const parent = scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &pos, delivery->homeTag, 0, nullptr, &kParentFilter, 0, 0.0f);
    if (parent != nullptr) {
      delivery->homeAvatar = parent;
    } else {
      found = false;
    }
  }
  UnlinkNode(&delivery->node);
  if (!found) {
    gl::glMemFree(delivery);
    return 0;
  }
  GardenStork(garden)->currentlyDelivering = delivery;
  GardenStork(garden)->hasDeliveredOne = 1;
  return 1;
}
DETIP_NATIVE(sub_8240BD08, entitySceneControlPinataStorkGetNextDelivery);

// entitySceneControlPinataStork_meCreateEgg(stork): the egg of the delivery under way is created high over the garden
// at half size (with the delivery's wildcard and twin flags), the delivery remembers it, each parent of a pinata game
// id (object tag 42) becomes its parent and it its child, and Storkos carries it. Natively a delivery whose egg cannot
// be made (its mod is missing) has none, which Storkos's strategy ends by flying home.
void entitySceneControlPinataStork_meCreateEgg(entitySceneControlPinataStorkInst_s* inst) {
  const ml::mlVec pos{kEggX, kEggY, 0.0f};
  avatar::avatarInst_s* const egg = spawn::spawn_supportPinataCreateGeneral(inst->base.scene, &pos, &kZeroRot, kEggScale, inst->currentlyDelivering->eggTag, 0.0f, 0u);
  if (egg == nullptr) {
    platform::LogWarn("stork: the egg of tag {} could not be made; Storkos has none to bring", inst->currentlyDelivering->eggTag);
    return;
  }
  Delivery* const delivery = inst->currentlyDelivering;
  if (delivery->babyTag >= tags::kFirstModTag) {
    entity::EggOf(egg)->babyTag = delivery->babyTag;
  }
  if (delivery->eggIsWildcardOpportunity != 0) {
    *entity::entityAvatarPinataEggIsWildcard(egg) = 1;
    *entity::entityAvatarPinataEggWildcardSwitchId(egg) = delivery->eggWildcardSwitchId;
  }
  if (inst->currentlyDelivering->isTwin != 0) {
    *entity::entityAvatarPinataEggIsTwin(egg) = 1;
  }
  inst->currentlyDelivering->eggUniqueId = AvatarIdNumber(egg);
  inst->currentlyDelivering->eggAvatar = egg;
  for (const obj::gameIdComplete_s& parentId : inst->currentlyDelivering->eggParents) {
    if (parentId.id == 0) {
      continue;
    }
    avatar::avatarInst_s* const parent = game::gameIdFindOwner(&parentId, 1, 1);
    if (parent == nullptr || static_cast<int32_t>(parent->objectInstance.tag) != kTypePinata) {
      continue;
    }
    pinatajuice::pinatajuiceAddRelationship(JuiceOf(egg), 3, nullptr, parent);
    pinatajuice::pinatajuiceAddRelationship(JuiceOf(parent), 0, egg, nullptr);
  }
  entitySceneControlPinataStorkInst_s* const stork = GardenStork(AvatarGarden(inst->storkActor));
  support::supportMsg_Send_AvatarAttach(stork->currentlyDelivering->eggAvatar, stork->storkActor);
}
DETIP_NATIVE(sub_8240BF68, entitySceneControlPinataStork_meCreateEgg);

// entitySceneControlPinataStorkAtHomeInit(avatar): Storkos is home: in the enter and exit test scene he is removed;
// else the delivery under way is over (its egg removed when it was never handed on, the delivery freed), the stork is
// waiting again and Storkos is removed.
void entitySceneControlPinataStorkAtHomeInit(avatar::avatarInst_s* avatar) {
  garden::gardenMain_s* const garden = AvatarGarden(avatar);
  if (TestEnterExitScene()) {
    RemoveAvatar(avatar);
    return;
  }
  entitySceneControlPinataStorkInst_s* const stork = GardenStork(garden);
  if (stork->currentlyDelivering.get() != nullptr) {
    avatar::avatarInst_s* const egg = stork->currentlyDelivering->eggAvatar;
    if (egg != nullptr) {
      scene::sceneAvatarRemoveInstX(egg);
      GardenStork(garden)->currentlyDelivering->eggAvatar = nullptr;
    }
    entitySceneControlPinataStorkInst_s* const owner = GardenStork(AvatarGarden(avatar));
    gl::glMemFree(owner->currentlyDelivering);
    owner->currentlyDelivering = nullptr;
  }
  avatar::avatarInst_s* const storkos = stork->storkActor;
  stork->subState = kStorkWaiting;
  if (storkos != nullptr) {
    scene::sceneAvatarRemoveInstX(storkos);
    stork->storkActor = nullptr;
  }
}
DETIP_NATIVE(sub_8240C0B0, entitySceneControlPinataStorkAtHomeInit);

// entitySceneControlPinataStork_meCheckForEggsHatching(stork, avatar): the delivered eggs whose egg is the avatar (by
// game id number) are done and freed.
void entitySceneControlPinataStork_meCheckForEggsHatching(entitySceneControlPinataStorkInst_s* inst, avatar::avatarInst_s* avatar) {
  ds::dsLinkedListNode_s* node = inst->successfulDeliveries.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* const hatched = node;
    node = hatched->nextPtr;
    if (DeliveryOf(hatched)->eggUniqueId != AvatarIdNumber(avatar)) {
      continue;
    }
    UnlinkNode(hatched);
    gl::glMemFree(hatched);
  }
}
DETIP_NATIVE(sub_8240C4F8, entitySceneControlPinataStork_meCheckForEggsHatching);

// entitySceneControlPinataStork_meCheckDeliveriesForRemovedAvatar(stork, avatar): a removed avatar is no longer the egg
// or the parent of the delivery under way, of a waiting one or of a hatching one.
void entitySceneControlPinataStork_meCheckDeliveriesForRemovedAvatar(entitySceneControlPinataStorkInst_s* inst, avatar::avatarInst_s* avatar) {
  const auto forget = [avatar](Delivery* delivery) {
    if (delivery->eggAvatar.get() == avatar) {
      delivery->eggAvatar = nullptr;
    }
    if (delivery->homeAvatar.get() == avatar) {
      delivery->homeAvatar = nullptr;
    }
  };
  if (inst->currentlyDelivering.get() != nullptr) {
    forget(inst->currentlyDelivering);
  }
  for (ds::dsLinkedListNode_s* node = inst->deliverySentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    forget(DeliveryOf(node));
  }
  for (ds::dsLinkedListNode_s* node = inst->successfulDeliveries.nextPtr; node != nullptr; node = node->nextPtr) {
    forget(DeliveryOf(node));
  }
}
DETIP_NATIVE(sub_8240C580, entitySceneControlPinataStork_meCheckDeliveriesForRemovedAvatar);

// entitySceneControlPinataStorkDelivery_Serialise(stream, delivery): a delivery (56 bytes on the guest): its list node,
// deliveryRef, the two eggParents (a loop), eggTag, eggAvatar, eggIsWildcardOpportunity, eggWildcardSwitchId, homeTag,
// homeAvatar, homeUniqueId, eggUniqueId and isTwin. Native only: the mod species it hatches, written when there is one.
int32_t entitySceneControlPinataStorkDelivery_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStorkDelivery_s* delivery) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Delivery));
  SerialiseMember(stream, &delivery->node, "node", kNodeLinkedListNode, 1, [&] { ds::dsLinkedListNode_Serialise(stream, &delivery->node); });
  RWInt(stream, &delivery->deliveryRef, "deliveryRef");
  stream->isSerialisingLoop = 1;
  for (obj::gameIdComplete_s& parent : delivery->eggParents) {
    SerialiseMember(stream, &parent, "eggParents", kNodeGameIdComplete, 1, [&] { game::gameIdComplete_Serialise(stream, &parent); });
  }
  stream->isSerialisingLoop = 0;
  RWTagLeaveSuccess(stream, &delivery->eggTag, "eggTag");
  RWPointer(stream, &delivery->eggAvatar, "eggAvatar");
  RWBool(stream, &delivery->eggIsWildcardOpportunity, "eggIsWildcardOpportunity");
  RWInt(stream, &delivery->eggWildcardSwitchId, "eggWildcardSwitchId");
  RWTagLeaveSuccess(stream, &delivery->homeTag, "homeTag");
  RWPointer(stream, &delivery->homeAvatar, "homeAvatar");
  RWShort(stream, &delivery->homeUniqueId, "homeUniqueId");
  RWShort(stream, &delivery->eggUniqueId, "eggUniqueId");
  RWBool(stream, &delivery->isTwin, "isTwin");
  if (serialiseStreamRW_IsReadStream(stream) != 0 || delivery->babyTag >= tags::kFirstModTag) {
    RWTagLeaveSuccess(stream, &delivery->babyTag, "babyTag");
  }
  return 1;
}
DETIP_NATIVE(sub_8240CDE8, entitySceneControlPinataStorkDelivery_Serialise);

// entitySceneControlPinataStorkInst_Serialise(stream, inst): the inst (696 bytes on the guest): the waiting deliveries
// and the successful ones (each a list behind its sentinel), the delivery under way (a read stream makes it again),
// then deliveryRef, hasDeliveredOne, hasShownHomeRemovedPip, hasShownDeliveryCancelledPip, storkActor, storkHouse,
// alertHandle, subState and goHomeTimer.
int32_t entitySceneControlPinataStorkInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStorkInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataStorkInst_s));
  SerialiseDeliveryList(stream, &inst->deliverySentinel, "deliverySentinel_sentinel", "deliverySentinel");
  SerialiseDeliveryList(stream, &inst->successfulDeliveries, "successfulDeliveries_sentinel", "successfulDeliveries");
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    Delivery* const delivery = ReadDelivery(stream, "currentlyDelivering");
    if (delivery != nullptr) {
      inst->currentlyDelivering = delivery;
      entitySceneControlPinataStorkDelivery_Serialise(stream, delivery);
      serialiseStreamRW_EndStructureX2(stream);
    }
  } else {
    Delivery* const delivery = inst->currentlyDelivering;
    if (delivery != nullptr) {
      WriteDelivery(stream, delivery, "currentlyDelivering");
    }
  }
  RWInt(stream, &inst->deliveryRef, "deliveryRef");
  RWBool(stream, &inst->hasDeliveredOne, "hasDeliveredOne");
  RWBool(stream, &inst->hasShownHomeRemovedPip, "hasShownHomeRemovedPip");
  RWBool(stream, &inst->hasShownDeliveryCancelledPip, "hasShownDeliveryCancelledPip");
  RWPointer(stream, &inst->storkActor, "storkActor");
  RWPointer(stream, &inst->storkHouse, "storkHouse");
  serialiseStreamRW_XuiHandleX(stream, &inst->alertHandle, "alertHandle");
  RWIntLeaveSuccess(stream, &inst->subState, "subState");
  RWFloat(stream, &inst->goHomeTimer, "goHomeTimer");
  return 1;
}
DETIP_NATIVE(sub_8240C628, entitySceneControlPinataStorkInst_Serialise);

// entitySceneControlPinataStorkWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// storkControllerInst.
int32_t entitySceneControlPinataStorkWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStorkWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataStorkWorkspace_s));
  RWPointer(stream, &workspace->storkControllerInst, "storkControllerInst");
  return 1;
}
DETIP_NATIVE(sub_8240D1B8, entitySceneControlPinataStorkWorkspace_Serialise);

// The stork's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataStorkInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataStork, entitySceneControlPinataStorkClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataStork), serialise::SerialiseFuncOf<entitySceneControlPinataStorkInst_s, entitySceneControlPinataStorkInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
