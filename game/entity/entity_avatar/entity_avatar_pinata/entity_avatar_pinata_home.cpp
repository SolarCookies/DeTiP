// entity_avatar_pinata_home, native: a pinata home: its class, its five beds and who sleeps in them, the juice's display
// of them, reserving a bed, the mating flag, its entrance's part in path finding, its door, the produce it makes and
// launches, destruction, moving it and its save.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_support.h"
#include "game/fx/fx.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/support/support_pinata_world.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace home;
namespace fpu = ml::fpu;

namespace {

using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;

// The bedding tag every bed starts with (statsAvatarHomeGetBedding, inlined) and the tag of a home that opens after
// entering.
constexpr int32_t kBedTag = 1842;
constexpr int32_t kTagOpensAfterEntering = 576;
constexpr int8_t kNoMatingUser = -2;

// The home's fx: the locator emitters at its fx locators (19), the produce flying from the produce locator (21).
constexpr uint32_t kFxLocator = 19;
constexpr uint16_t kLocatorProduce = 21;
constexpr int32_t kEmitterRestartFrames = 50;
constexpr uint32_t kRunTimeWpPyr = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;  // 5
constexpr uint32_t kRunTimeWpPyrScale = kRunTimeWpPyr | avatar::kRunTimeHasScale;  // 69

constexpr float kBedChoices = 5.0f;           // 0x820E6E90
constexpr float kDoorTime = 12.0f;            // 0x821613F4: how long the door waits after a request

// The hired help and the produce stats meCreateProduceHitFx sets.
constexpr int32_t kHiredHelpTag = 136;
constexpr uint32_t kStatHiredHelpProduce = 9208;

// The mode message 256 sets for a time of day in [from, to) (0x82BF7BD8).
struct ModeByTime {
  float from;
  int32_t mode;
  float to;
};

// The animations of the modes.
constexpr const char* kAnimClosed = "closed";
constexpr const char* kAnimOpenIn = "openin";
constexpr const char* kAnimOpenOut = "openout";
constexpr const char* kAnimInto = "into";
constexpr const char* kAnimOutOf = "outof";
constexpr const char* kAnimCloseIn = "closein";
constexpr const char* kAnimCloseOut = "closeout";
constexpr const char* kAnimProduce = "produce";
constexpr const char* kAnimDefault = "default";

// The produce search's spot (meCreateProduce's caller): between 16 and 64 of the home, room for 8.
constexpr int32_t kRegionGarden = 3;
constexpr float kSpotMinRadius = 16.0f;       // 0x8200843C
constexpr float kSpotMaxRadius = 64.0f;       // 0x821613F0
constexpr float kSpotSize = 8.0f;             // 0x82152408
constexpr uint32_t kEventNoProduce = 383;
constexpr uint32_t kEventNoProduceLine = 146;
constexpr int32_t kBudgetKindProduce = 25;
constexpr uint32_t kJuiceFlagProduce = 0x2000000;  // set on the produce a home makes

// The messages the home handles.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgSetScene = 44;
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneInsertDone = 173;
constexpr uint32_t kMsgSetModeByTime = 256;
constexpr uint32_t kMsgJuiceChanged = 260;
constexpr uint32_t kMsgOpenDoor = 265;
constexpr uint32_t kMsgDoorState = 266;
constexpr uint32_t kMsgCloseDoor = 267;
constexpr uint32_t kMsgEnterOrLeave = 268;
constexpr uint32_t kMsgDigOut = 279;
constexpr uint32_t kMsgReserveBeds = 287;
constexpr uint32_t kMsgCheckOut = 288;
constexpr uint32_t kMsgCheckVacancies = 289;
constexpr uint32_t kMsgDoorSwitch = 295;
constexpr uint32_t kMsgTellObservers = 317;
constexpr uint32_t kMsgAnimalLeft = 321;
constexpr uint32_t kMsgStartProducing = 358;
constexpr uint32_t kMsgMakeProduce = 359;
constexpr uint32_t kMsgGetEntrance = 360;
constexpr uint32_t kMsgGetQueue = 361;
constexpr uint32_t kMsgShake = 455;
constexpr uint32_t kMsgCanBePlaced = 479;
constexpr uint32_t kMsgObserved = 513;
constexpr uint32_t kMsgHomeMatingChanged = 674;  // to the ui system: the home at +4
constexpr uint16_t kAnimEventProduceLanded = 55;
constexpr uint32_t kSwitchClosed = 24;
constexpr uint32_t kSwitchOpen = 25;

// The live message ids the home handles.
constexpr uint16_t kLiveAnimalEntered = 194;
constexpr uint16_t kLiveResidentsRequest = 196;
constexpr uint16_t kLiveResidents = 197;
constexpr uint16_t kLiveMode = 198;

// The message layouts the home reads (guest offsets in the comments).
struct SceneMsg {  // 44: the scene at +4
  obj::objMsg_s head;
  Ptr<app::appScene_s> scene;
};

struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

struct TimeMsg {  // 256: the time of day at +4
  obj::objMsg_s head;
  float time;
};

struct DoorMsg {  // 265 open (inwards at +4, 1 at +8 when it will), 266 state (open, inwards, an event point), 267, 268
  obj::objMsg_s head;
  uint32_t first;
  uint32_t second;
  uint32_t third;
};

struct BedsMsg {  // 287 reserve (the beds, the animal, free at +12), 289 check vacancies (the same)
  obj::objMsg_s head;
  int32_t beds;
  Ptr<avatar::avatarInst_s> animal;
  uint32_t answer;
};

struct CheckOutMsg {  // 288: the animal, whether it had a bed at +8, leave at +12
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> animal;
  uint32_t hadBed;
  uint32_t leave;
};

// The animals' home strategy and the house blocks send and answer these as the shared support message layouts.
static_assert(offsetof(DoorMsg, first) == offsetof(support::supportPinataMsgGetIsOpen_s, open));
static_assert(sizeof(BedsMsg) == sizeof(support::supportPinataMsgHomeTakeIn_s) && offsetof(BedsMsg, animal) == offsetof(support::supportPinataMsgHomeTakeIn_s, animal) && offsetof(BedsMsg, answer) == offsetof(support::supportPinataMsgHomeTakeIn_s, answer));
static_assert(sizeof(CheckOutMsg) == sizeof(support::supportPinataMsgHomeCheckOut_s) && offsetof(CheckOutMsg, hadBed) == offsetof(support::supportPinataMsgHomeCheckOut_s, hadBed) && offsetof(CheckOutMsg, leave) == offsetof(support::supportPinataMsgHomeCheckOut_s, leave));

struct MakeProduceMsg {  // 359: the produce's tag, cancelled
  obj::objMsg_s head;
  int32_t tag;
  uint32_t cancelled;
};

struct MatingMsg {  // 674: the home
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> home;
};

// The home's own part and its juice's display.
pinatajuice::pinatajuiceDisplay_s& Display(avatarInst_s* avatar) {
  return JuiceOf(avatar)->display;
}

// Whether a bed cannot take a new sleeper: not usable (tag 1) or taken.
bool BedTaken(const entityAvatarPinataHomeInst_s* home, int32_t bed) {
  return home->bedTags[bed] == 1 || home->reservedBeds[bed].get() != nullptr;
}

// The door asked into `mode` once its timer of 12 seconds runs out.
void RequestDoor(entityAvatarPinataHomeInst_s* home, int32_t mode) {
  home->desiredMode = mode;
  home->doorTimer = kDoorTime;
}

// The local user's session key, -1 without a live user.
uint32_t LocalSessionKeyRaw() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupGetMember(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, 0u);
}

// Message 513 told to every avatar observing the home (the avatar's deflect ignore list). Retail quirk: an empty slot
// is removed only when the list's first block is null, and the walk then steps back onto the same slot.
void TellObservers(avatarInst_s* avatar) {
  ds::dsList_s* observers = avatar->_deflect.ignoreList;
  if (observers == nullptr) {
    return;
  }
  auto* first = reinterpret_cast<Ptr<avatarInst_s>*>(observers->base.get());
  auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(observers->top.get());
  HomeMsg_s msg = MakeMsg(kMsgObserved);
  for (Ptr<avatarInst_s>* entry = first; entry < end; ++entry) {
    avatarInst_s* observer = *entry;
    if (observer != nullptr) {
      SendMsg(observer, &msg.base);
    } else if (first == nullptr) {
      ds::dsListRemoveBlockQuick(observers, entry);
      --entry;
    }
  }
}

// The fx tables of the home's scene.
fx::fxNextGenSceneWorkspace_s* FxTables(avatarInst_s* avatar) {
  return &avatar->scene->fxNextGen;
}

// Whether the garden budget takes a produce of `tag`. meCreateProduce inlines gardenBudgetGetIsTagAvailable for it here,
// the same steps as the produce strategy's CanDo (budget::CheckTag runs its rules); the refusal is recorded when it
// does not fit.
bool BudgetTakesProduce(int32_t tag) {
  return budget::CheckTag(tag, kBudgetKindProduce, budget::CheckFrom::kTagAvailable) != 0;
}

// The pinata avatar's tick, the slot's own signature.
void Tick(avatarInst_s* avatar) {
  entityAvatarPinataHome_meInstTick(avatar);
}

}  // namespace

// entityAvatarPinataHome_meGetSize(sizeInfo): a home's instance and parameter sizes (4096 and 616 bytes on the guest).
void entityAvatarPinataHome_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataHomeInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_82345DE8, entityAvatarPinataHome_meGetSize);

// entityAvatarPinataHomeClassFuncGet(): the home's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataHomeClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataHomeInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataHomeClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82345E00, entityAvatarPinataHomeClassFuncGet);

// entityAvatarPinataHomeClassFuncInit(funcs): the pinata avatar's table with the home's functions over it: its size,
// constructor, destructor and messages, its tick and draw, the create (0) and version 1 (4) net sync sets, and version
// 2 (5) left to the pinata avatar's with no pack and unpack. The original fills the home's own table whatever it is
// given.
void entityAvatarPinataHomeClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataHomeInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataHome_meGetSize;
  objFuncs.constructor = ConstructSlot<entityAvatarPinataHome_meInstConstruct>;
  objFuncs.destructor = DestructSlot<entityAvatarPinataHome_meInstDestruct>;
  objFuncs.message = MessageSlot<entityAvatarPinataHome_meInstMessage>;
  table->avatar.tickX = Tick;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataHomeNetSyncPackCreate, _entityAvatarPinataHomeNetSyncUnpackCreate, _entityAvatarPinataHomeNetSyncGetCreateSize, _entityAvatarPinataHomeNetSyncGetCreateParamsSize, _entityAvatarPinataHomeNetSyncCreateExecute);
  // Version 1's params size is in the flower head's file on the guest (sub_823448B0).
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataHomeDOV1NetSyncPackCreate, _entityAvatarPinataHomeDOV1NetSyncUnpackCreate, _entityAvatarPinataHomeDOV1NetSyncGetCreateSize, _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataHomeDOV1NetSyncCreateExecute);
  // Version 2: no pack or unpack (nullsub_1), no size (Null, 825CE718), the fruit's params size (shared) and
  // j_pinataavatarDOV2NetSyncCreateExecute.
  obj::objNetSyncFunctionSet_s& dov2 = objFuncs.netsync[obj::kSetDOV2Create];
  dov2.netSyncPackGeneric = nullptr;
  dov2.netSyncUnpackGeneric = nullptr;
  dov2.netSyncGetGenericSize = nullptr;
  dov2.netSyncGetGenericParamsSize = _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize;
  dov2.netSyncGenericExecute = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute;
}
DETIP_NATIVE(sub_82345E60, entityAvatarPinataHomeClassFuncInit);

// entityAvatarPinataHome_meCheckVacancies(home, animal, needed): whether at least `needed` beds are usable and free.
uint32_t entityAvatarPinataHome_meCheckVacancies(avatarInst_s* home, [[maybe_unused]] avatarInst_s* animal, int32_t needed) {
  const entityAvatarPinataHomeInst_s* part = HomeOf(home);
  int32_t free = 0;
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    if (part->bedTags[bed] != 1 && part->reservedBeds[bed].get() == nullptr) {
      ++free;
    }
  }
  return free >= needed ? 1u : 0u;
}
DETIP_NATIVE(sub_82345F80, entityAvatarPinataHome_meCheckVacancies);

// entityAvatarPinataHomeCheckOut(home, animal, leave): every bed of the animal: emptied when it leaves (and, off a
// client, its leaving sent), and the juice's resident call told. Returns 1 when the animal had a bed.
uint32_t entityAvatarPinataHomeCheckOut(avatarInst_s* home, avatarInst_s* animal, uint32_t leave) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  uint32_t found = 0;
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    if (part->reservedBeds[bed].get() != animal) {
      continue;
    }
    if (leave != 0) {
      part->reservedBeds[bed] = nullptr;
      if (!IsClient()) {
        entityAvatarPinataHomeNetSyncSendAnimalLeft(home, animal);
      }
    }
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
    const pinatajuice::pinatajuiceResidentFunc callback = pinatajuice::pinatajuiceInstGetOnResident(juice);
    if (callback != nullptr) {
      callback(juice->avatar, animal, 0u);
    }
    found = 1;
  }
  return found;
}
DETIP_NATIVE(sub_82346028, entityAvatarPinataHomeCheckOut);

// meUpdateJuiceDisplayList(home): a home of type 0 or 1 that is not a decoy shows its usable beds in its juice's display
// (with the occupant getter); others show none.
void meUpdateJuiceDisplayList(avatarInst_s* home) {
  pinatajuice::pinatajuiceDisplay_s& display = Display(home);
  if (support::supportPinataObjIsDecoy(home) != 0 || stats::statsAvatarHomeGetType(CommonStats(home)) >= 2) {
    display.showList = 0;
    return;
  }
  display.showList = 1;
  pinatajuice::pinatajuiceInstSetDisplayOccupant(JuiceOf(home), entityAvatarPinataHomeGetBedOccupant);
  const entityAvatarPinataHomeInst_s* part = HomeOf(home);
  int32_t usable = 0;
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    if (part->bedTags[bed] != 1) {
      ++usable;
    }
  }
  display.maxListItems = usable;
}
DETIP_NATIVE(sub_823460C0, meUpdateJuiceDisplayList);

// entityAvatarPinataHome_meSetXZ(home, pos, pyr): the home moved and turned (each when given), its matrix rebuilt.
void entityAvatarPinataHome_meSetXZ(avatarInst_s* home, const ml::mlVec* pos, const ml::mlRot_s* pyr) {
  if (pos != nullptr) {
    avatar::avatarPosSet(home, pos);
  }
  if (pyr != nullptr) {
    avatar::avatarRotSetPYR(home, pyr);
  }
  avatar::avatarMtxBuild(home);
}
DETIP_NATIVE(sub_823475F0, entityAvatarPinataHome_meSetXZ);

// The home's two busy words the stork reads before he picks it for an egg (native only, unmarked): its mating room in
// use (+3832) and its egg position taken (+3836).
int32_t entityAvatarPinataHouseGetBusyA(const avatarInst_s* house) {
  return static_cast<int32_t>(HomeOf(house)->matingRoomBusy);
}

int32_t entityAvatarPinataHouseGetBusyB(const avatarInst_s* house) {
  return static_cast<int32_t>(HomeOf(house)->eggPositionUsed);
}

// entityAvatarPinataHomeGetBedOccupant(home, bed): who sleeps in the bed (not checked against the five).
avatarInst_s* entityAvatarPinataHomeGetBedOccupant(avatarInst_s* home, uint32_t bed) {
  return HomeOf(home)->reservedBeds[bed];
}
DETIP_NATIVE(sub_82347B70, entityAvatarPinataHomeGetBedOccupant);

// entityAvatarPinataHome_meInstDestruct(home): every pending game id patch up cancelled, the entrance's targets let
// go and its path object freed, the queue let go.
void entityAvatarPinataHome_meInstDestruct(avatarInst_s* home) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    if (part->bedPatchups[bed].get() != nullptr) {
      game::gameIdPatchupCancelTask(part->bedPatchups[bed]);
      part->bedPatchups[bed] = nullptr;
    }
  }
  if (part->producePatchup.get() != nullptr) {
    game::gameIdPatchupCancelTask(part->producePatchup);
    part->producePatchup = nullptr;
  }
  ds::dsList2Destruct(&part->entrance.inUse);  // inlined on the guest
  if (part->entrance.pathObject.get() != nullptr) {
    scene::scenePathObjectFree(part->entrance.pathObject);
    part->entrance.pathObject = nullptr;
  }
  ds::dsList2Destruct(&part->queue);  // inlined on the guest
}
DETIP_NATIVE(sub_82346330, entityAvatarPinataHome_meInstDestruct);

// entityAvatarPinataHome_meAffectAStar(home, blocks): the entrance and the home's occupancy cells (its stats', none
// without a juice or stats) block path finding or stop blocking it.
void entityAvatarPinataHome_meAffectAStar(avatarInst_s* home, uint32_t blocks) {
  support::supportPinataEntranceAffectAStar(&HomeOf(home)->entrance, blocks);
  uint32_t cells = 0;
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
  if (juice != nullptr) {
    const stats::statsManagerUnit_s* unit = juice->statsUnit;
    if (unit != nullptr && unit->common.get() != nullptr) {
      cells = stats::StatsAs<stats::statsAvatarHome_s>(unit->common.get())->avatarCommon.common.canConstrainAStarFreeSpace;
    }
  }
  pinataavatar::pinataAvatarAdjustOccupancy(home, blocks, cells);
}
DETIP_NATIVE(sub_82347AF8, entityAvatarPinataHome_meAffectAStar);

// entityAvatarPinataHomeReserveBed(home, animal): an animal without a bed here gets one, the first usable free bed from
// a random one on. A client of a running session that finds none asks the host for the residents instead. Once the
// animal has its bed the juice's resident call is told and, unless this is a client of a running session, its entering
// is sent. Retail quirk: when every bed is taken and no request is sent, the bed the search stopped at is given to the
// animal anyway, over its sleeper.
void entityAvatarPinataHomeReserveBed(avatarInst_s* home, avatarInst_s* animal) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    if (part->reservedBeds[bed].get() == animal) {
      return;
    }
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * 1664525u + 1013904223u;
  *seed = next;
  const float unit = std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
  int32_t bed = fpu::ConvertToInt32TowardZero(unit * kBedChoices);
  for (int32_t tries = 0; tries <= 5 && BedTaken(part, bed); ++tries) {
    if (bed == 4) {
      bed = -1;
    }
    ++bed;
  }
  if (BedTaken(part, bed)) {
    const platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
    if (session != nullptr && platform::online::liveSessionInstGetState(session) != 0 && platform::online::liveSessionInstGetWord492(session) != 0 && platform::online::liveSessionInstGetIsHost(session) == 0) {
      entityAvatarPinataHomeNetSyncSendResidentsRequest(home);
      return;
    }
  }
  part->reservedBeds[bed] = animal;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
  const pinatajuice::pinatajuiceResidentFunc callback = pinatajuice::pinatajuiceInstGetOnResident(juice);
  if (callback != nullptr) {
    callback(juice->avatar, animal, 1u);
  }
  if (MaySend()) {
    entityAvatarPinataHomeNetSyncSendAnimalEntered(home, animal);
  }
}
DETIP_NATIVE(sub_82347B80, entityAvatarPinataHomeReserveBed);

// entityAvatarPinataHomeSetMatingByUser(home, byUser, controller): whether the user set the home mating (its low byte
// kept), and its mating scene controller's id (cleared without one); the ui system is told (message 674).
void entityAvatarPinataHomeSetMatingByUser(avatarInst_s* home, uint32_t byUser, const obj::gameIdComplete_s* controller) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  part->matingUser = static_cast<int8_t>(byUser);
  if (controller != nullptr) {
    CopyGameId(&part->mateControllerId, controller);
  } else {
    ClearGameId(&part->mateControllerId);
  }
  MatingMsg msg{};
  obj::objMsgInit(&msg.head, kMsgHomeMatingChanged);
  msg.home = home;
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_82347D60, entityAvatarPinataHomeSetMatingByUser);

// entityAvatarPinataHomeGetMatingSceneControllerId(home, out): 0 when the home has no mating scene controller, else its
// id copied to out and 1.
uint32_t entityAvatarPinataHomeGetMatingSceneControllerId(const avatarInst_s* home, obj::gameIdComplete_s* out) {
  const entityAvatarPinataHomeInst_s* part = HomeOf(home);
  if (part->mateControllerId.id == 0) {
    return 0;
  }
  CopyGameId(out, &part->mateControllerId);
  return 1;
}
DETIP_NATIVE(sub_82347E18, entityAvatarPinataHomeGetMatingSceneControllerId);

// entityAvatarPinataHome_meStartLocatorEmitter(home): the stats' emitter (when it has one) started at each of the
// home's first two fx locators (19), scaled by its size; each handle kept (-1 when the asset is missing). When the
// second emitter did not start, the emitters are tried again in 50 frames.
void entityAvatarPinataHome_meStartLocatorEmitter(avatarInst_s* home) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  const uint8_t* aid = Stats(home)->locatorEmitterAid;
  if (std::bit_cast<uint64_t>(Stats(home)->locatorEmitterAid) == 0) {
    return;
  }
  Ptr<const db::dbLocatorUnit_s> cursor = nullptr;
  ml::mlVec pos;
  ml::mlRot_s dir;
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  for (uint32_t emitter = 0; fx::fxNextGenAvatarGetLocator(home, &pos, &dir, kFxLocator, &cursor) != 0 && emitter < kHomeLocatorEmitters; ++emitter) {
    runTime->flags = kRunTimeWpPyr;
    runTime->wp = pos;
    runTime->pyr = dir;
    runTime->flags = kRunTimeWpPyrScale;
    runTime->scale = home->_model.scale.z * home->scale.z;
    fx::fxNextGenSceneWorkspace_s* fxTables = FxTables(home);
    const void* opened = asset::assetManOpen_821D1CD0(aid);
    int32_t handle = -1;
    if (opened != nullptr) {
      const fx::fxNextGenOpCode_s* data = static_cast<const fx::fxNextGenOpCode_s*>(opened);
      fx::fxNextGenEmitterOpcodeReExecEmitter(fxTables, nullptr, &data, nullptr, nullptr, nullptr, runTime);
      asset::assetManCloseUnitX(asset::meFindUnitByData(opened));
      handle = fxTables->lastHandle;
    }
    part->locatorFx[emitter] = handle;
    if (emitter == 1 && part->locatorFx[1] == -1) {
      part->emitterRestart = kEmitterRestartFrames;
    }
  }
}
DETIP_NATIVE(sub_82347EB8, entityAvatarPinataHome_meStartLocatorEmitter);

// entityAvatarPinataHome_meTickProduceFlyFx(home): the produce flying out of the home rises (or falls) by its stats'
// speed, its fx following. Risen to its stats' height, the fx ends and the produce lands; fallen to where it lands, it
// stays there, its hit fx plays and the fly fx ends. Frame rate fix (stage 1's): the original moves it the speed each
// frame, so above 30 fps it flew faster; the fix moves it the speed per console frame of the frame's time.
void entityAvatarPinataHome_meTickProduceFlyFx(avatarInst_s* home) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  entityAvatarPinataHomeProduce_s& produce = part->produce;
  if (produce.flyFxHandle == -1) {
    return;
  }
  const stats::statsAvatarHome_s* stats = Stats(home);
  float speed = stats->produceShed.initialVelocity;
  if (produce.goingUp == 0) {
    speed = -speed;
  }
  if (frame_rate::Enabled()) {
    speed *= frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  }
  produce.flyPos.y += speed;
  fx::fxNextGenEmitter_s* fx = produce.flyFx;
  fx->basePos = produce.flyPos;
  if (produce.goingUp != 0) {
    if (produce.flyPos.y < stats->produceShed.maxFXHeight) {
      return;
    }
    if (produce.flyFxHandle != -1) {
      StopFlyFx(part);
    }
    entityAvatarPinataHome_meCreateProduceFlyFx(home, 0u);
    return;
  }
  const float landing = produce.groundYPos;
  if (produce.flyPos.y > landing) {
    return;
  }
  produce.flyPos.y = landing;
  entityAvatarPinataHome_meCreateProduceHitFx(home, &produce.flyPos);
  if (produce.flyFxHandle != -1) {
    StopFlyFx(part);
  }
}
DETIP_NATIVE(sub_82348208, entityAvatarPinataHome_meTickProduceFlyFx);

// entityAvatarPinataHome_meInstConstruct(home, params, serialising): no vertex path, no game id patch ups, no locator
// emitters and no produce fx; a home of tag 576 opens after entering; five beds of the bedding tag; the juice's impact,
// set XZ and A* calls and its bed display; no mating user (-2). A home made fresh (not read in) gets its entrance and
// its queue. It starts closed with no mating scene controller. Returns 1.
uint32_t entityAvatarPinataHome_meInstConstruct(avatarInst_s* home, [[maybe_unused]] const obj::objParams_s* params, int32_t serialising) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  for (uint32_t i = 0; i < kHomeVertexPathIndices; ++i) {
    part->vertexPathAStarIndices[i] = -1;
  }
  part->vertexPathAStarNumIndices = 0;
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    part->bedPatchups[bed] = nullptr;
    ClearGameId(&part->bedPatchupIds[bed]);
  }
  part->producePatchup = nullptr;
  part->hasOpenDoorEventPoint = 0;
  part->locatorFx[0] = -1;
  part->locatorFx[1] = -1;
  part->produce.flyFxHandle = -1;
  if (tags::BehaviourTag(home->_pinata.tag) == kTagOpensAfterEntering) {
    part->openAfterEntering = 1;
  }
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    part->bedTags[bed] = kBedTag;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
  if (juice != nullptr) {
    juice->onImpact = meOnImpact_4;
    pinatajuice::pinatajuiceInstSetOnImpactHard(juice, meOnImpact_4);
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, entityAvatarPinataHome_meSetXZ);
    pinatajuice::pinatajuiceInstSetAdjustOccupancy(juice, entityAvatarPinataHome_meAffectAStar);
  }
  meUpdateJuiceDisplayList(home);
  part->matingUser = kNoMatingUser;
  if (serialising == 0) {
    part->entrance.avatar = home;
    ds::dsList2ConstructX(&part->entrance.inUse, static_cast<int32_t>(sizeof(support::supportPinataEntranceEntry_s)), 10, 0);
    ds::dsList2ConstructX(&part->queue, static_cast<int32_t>(sizeof(support::supportPinataQueueEntry_s)), 8, 0);
  }
  entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
  ClearGameId(&part->mateControllerId);
  return 1;
}
DETIP_NATIVE(sub_823461A0, entityAvatarPinataHome_meInstConstruct);

// entityAvatarPinataHome_meInstTick(home): the door timer counted down to 0 (held at 0 for a home that opens after
// entering). The door follows its mode: a closed door opens when asked or when something stands in its trigger
// volume, an open one closes when asked or when its volume is empty, the animations of opening, closing and going in
// and out run to their end; while producing, the produce flies until it is made. The emitters restart when their delay
// runs out and follow their locators, and it ticks as a pinata avatar.
void entityAvatarPinataHome_meInstTick(avatarInst_s* home) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  if (part->openAfterEntering == 0) {
    if (std::bit_cast<uint32_t>(part->doorTimer) != 0) {
      const float left = part->doorTimer - home->_timer.secs;
      part->doorTimer = std::max(left, 0.0f);
    }
  } else {
    part->doorTimer = 0.0f;
  }
  switch (part->mode) {
    case kHomeModeClosed:
      if (!IsClient()) {
        if (part->desiredMode == kHomeModeOpen) {
          part->openInwards = part->desiredOpenInwards;
          entityAvatarPinataHomeSetMode(home, kHomeModeOpening);
        } else if (part->hasOpenDoorEventPoint == 0 && !(part->doorTimer > 0.0f)) {
          const ds::dsList2_s* group = support::meOpenAvatarHitGroup(home);
          if (support::supportPinataAvatarTriggerVolumeIsEmpty(home, group) == 0) {
            part->openInwards = 1;
            entityAvatarPinataHomeSetMode(home, kHomeModeOpening);
          }
        }
      }
      break;
    case kHomeModeOpening:
    case kHomeModeInto:
    case kHomeModeOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(home, 1u) != 0) {
        entityAvatarPinataHomeSetMode(home, kHomeModeOpen);
      }
      break;
    case kHomeModeOpen:
      if (!IsClient()) {
        if (part->desiredMode == kHomeModeClosed) {
          entityAvatarPinataHomeSetMode(home, kHomeModeClosing);
        } else if (!(part->doorTimer > 0.0f)) {
          const ds::dsList2_s* group = support::meOpenAvatarHitGroup(home);
          if (support::supportPinataAvatarTriggerVolumeIsEmpty(home, group) != 0) {
            part->desiredMode = kHomeModeNone;
            entityAvatarPinataHomeSetMode(home, kHomeModeClosing);
          }
        }
      }
      break;
    case kHomeModeClosing:
    case kHomeModeMakeProduce:
      if (avatar::avatarAnimIsStreamAtEnd(home, 1u) != 0) {
        entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
      }
      break;
    case kHomeModeLaunchProduce:
      if (!IsClient() && part->produce.madeProduce != 0) {
        part->produce.madeProduce = 0;
        entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
      } else {
        entityAvatarPinataHome_meTickProduceFlyFx(home);
      }
      break;
    default:
      break;
  }
  // Frame rate fix: the original counts the wait down every frame; every console frame here.
  const int32_t restart = part->emitterRestart;
  if (restart > 0 && frame_rate::ConsoleFrameDue()) {
    const int32_t left = restart - 1;
    part->emitterRestart = left;
    if (left <= 0) {
      entityAvatarPinataHome_meStartLocatorEmitter(home);
    }
  }
  Ptr<const db::dbLocatorUnit_s> cursor = nullptr;
  ml::mlVec pos;
  ml::mlRot_s dir;
  fx::fxNextGenSceneWorkspace_s* fxTables = FxTables(home);
  for (uint32_t emitter = 0; emitter < kHomeLocatorEmitters; ++emitter) {
    const int32_t handle = part->locatorFx[emitter];
    if (handle == -1) {
      continue;
    }
    fx::fxNextGenEmitter_s* fx = FxEmitter(fxTables, handle);
    if (fx::fxNextGenAvatarGetLocator(home, &pos, &dir, kFxLocator, &cursor) == 0) {
      continue;
    }
    fx->basePos = pos;
    fx->rot = dir;
  }
  pinataavatar::pinataavatarInstTick(home);
}
DETIP_NATIVE(sub_82346438, entityAvatarPinataHome_meInstTick);

namespace {

// Mode 8 of entityAvatarPinataHomeSetMode, on the host: the produce made at a free spot near the home (searched in the
// garden region of its scene) and, when it was, the produce animation plays (its mode sent when hosting); without the
// animation the produce is removed again. Without a produce a character says so (event 383, line 146). Both of those
// close the home.
void MakeProduce(avatarInst_s* home, int32_t mode) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  part->produce.produceAvatar = nullptr;
  app::appScene_s* scene = home->scene;
  ml::mlVec pos;
  avatar::avatarPosGet(home, &pos);
  const app::appScene_s* gardenScene = garden::gardenMainGetScene(scene->game->garden);
  const ds::dsList2_s& regions = gardenScene->region.regionList;
  const scene::sceneRegion_s* region = nullptr;
  const auto* end = reinterpret_cast<const scene::sceneRegion_s*>(regions.top.get());
  for (const auto* entry = reinterpret_cast<const scene::sceneRegion_s*>(regions.base.get()); entry < end; ++entry) {
    if (static_cast<int32_t>(entry->regionId) == kRegionGarden) {
      region = entry;
      break;
    }
  }
  if (scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(&scene->aStar, nullptr, &pos, kSpotMinRadius, kSpotMaxRadius, kSpotSize, region, nullptr, &pos, 0u, 0u, kSpotSize, nullptr, 0, 0) != 0) {
    entityAvatarPinataHome_meCreateProduce(home, &pos);
  }
  if (part->produce.produceAvatar.get() == nullptr) {
    game::gameEventSendCharacterFromTable(kEventNoProduce, kEventNoProduceLine, home, nullptr, nullptr, 1u);
    entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
    return;
  }
  if (PlayAnim(home, kAnimProduce)) {
    if (IsHosting()) {
      entityAvatarPinataHomeNetSyncSendMode(home, mode, part->produce.produceAvatar);
    }
    return;
  }
  scene::sceneAvatarRemoveInstX(part->produce.produceAvatar);
  part->produce.produceAvatar = nullptr;
  entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
}

}  // namespace

// entityAvatarPinataHomeSetMode(home, mode): a client leaving the produce launch ends its fly fx. The home into its
// mode: closed plays its animation (a request to close is met); opening plays the open animation of its side, or of
// the other side (which it then opens to), and is open when it has neither; open meets a request to open; going in,
// going out and closing play theirs and end open or closed without; making produce is MakeProduce; launching it starts
// its fly fx. Outside a session, or as its host, the modes that animate (2, 4, 5, 6 and 9) are sent.
void entityAvatarPinataHomeSetMode(avatarInst_s* home, int32_t mode) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  if (part->mode == kHomeModeLaunchProduce && IsClient() && part->produce.flyFxHandle != -1) {
    StopFlyFx(part);
  }
  part->mode = mode;
  bool send = false;
  switch (mode) {
    case kHomeModeClosed:
      if (part->desiredMode == kHomeModeClosed) {
        part->desiredMode = kHomeModeNone;
      }
      avatar::avatarAnimTableSetAnimSafe(home, kAnimClosed, nullptr);
      break;
    case kHomeModeOpening: {
      const bool inwards = part->openInwards != 0;
      if (!PlayAnim(home, inwards ? kAnimOpenIn : kAnimOpenOut)) {
        part->openInwards = inwards ? 0u : 1u;
        if (!PlayAnim(home, inwards ? kAnimOpenOut : kAnimOpenIn)) {
          entityAvatarPinataHomeSetMode(home, kHomeModeOpen);
        }
      }
      send = true;
      break;
    }
    case kHomeModeOpen:
      if (part->desiredMode == kHomeModeOpen) {
        part->desiredMode = kHomeModeNone;
      }
      break;
    case kHomeModeInto:
    case kHomeModeOutOf:
      if (!PlayAnim(home, mode == kHomeModeInto ? kAnimInto : kAnimOutOf)) {
        entityAvatarPinataHomeSetMode(home, kHomeModeOpen);
      }
      send = true;
      break;
    case kHomeModeClosing:
      if (!PlayAnim(home, part->openInwards != 0 ? kAnimCloseIn : kAnimCloseOut)) {
        entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
      }
      send = true;
      break;
    case kHomeModeMakeProduce:
      if (!IsClient()) {
        MakeProduce(home, mode);
        return;
      }
      break;
    case kHomeModeLaunchProduce:
      if (home->scene.get() != nullptr) {
        entityAvatarPinataHome_meCreateProduceFlyFx(home, 0u);
      }
      send = true;
      break;
    default:
      break;
  }
  if (MaySend() && send) {
    entityAvatarPinataHomeNetSyncSendMode(home, mode, nullptr);
  }
}
DETIP_NATIVE(sub_82347650, entityAvatarPinataHomeSetMode);

// entityAvatarPinataHome_meCreateProduceFlyFx(home, landing): unless it already flies, the produce's fly fx started.
// When it is not landing the produce turns: rising, it starts at the home's produce locator (21); falling, above the
// produce (or the home) at its stats' height. The fx starts where the produce is, its handle and emitter kept.
void entityAvatarPinataHome_meCreateProduceFlyFx(avatarInst_s* home, uint32_t landing) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  entityAvatarPinataHomeProduce_s& produce = part->produce;
  if (produce.flyFxHandle != -1) {
    return;
  }
  const db::dbLocator_s* locators = home->_model.model->runtime->locators;
  const db::dbLocatorUnit_s* locator = nullptr;
  const db::dbLocatorUnit_s* units = db::LocatorUnits(locators);
  for (uint32_t i = 0; i < locators->numLocators; ++i) {
    if (units[i].id == kLocatorProduce) {
      locator = &units[i];
      break;
    }
  }
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  fx::fxNextGenSceneWorkspace_s* fxTables = FxTables(home);
  const stats::statsAvatarHome_s* stats = Stats(home);
  if (landing == 0) {
    const uint32_t rising = produce.goingUp == 0 ? 1u : 0u;
    produce.goingUp = rising;
    if (rising != 0) {
      avatar::avatarMtxBuild(home);
      const ml::mlMtx44 matrix = home->_mtx.basis;
      model::modelInst_s* draw = home->_model.draw;
      const anim::animPose_s* pose = draw != nullptr ? gl::glModelGetPose(draw) : nullptr;
      db::dbLocatorGetPosition(locator, &matrix, pose, &produce.flyPos);
    } else {
      avatarInst_s* source = produce.produceAvatar.get() != nullptr ? produce.produceAvatar.get() : home;
      ml::mlVec pos;
      avatar::avatarPosGet(source, &pos);
      produce.flyPos = pos;
      produce.flyPos.y = stats->produceShed.maxFXHeight;
    }
  }
  const uint32_t flags = runTime->flags;
  runTime->wp = produce.flyPos;
  runTime->pyr.p = 0.0f;
  runTime->flags = flags | kRunTimeWpPyrScale;
  runTime->pyr.y = 0.0f;
  runTime->pyr.r = 0.0f;
  runTime->scale = 1.0f;
  const int32_t handle = fx::fxNextGenSceneExecAsset(fxTables, stats->produceShed.produceFlyEmitterAid, runTime);
  produce.flyFxHandle = handle;
  if (handle != -1) {
    produce.flyFx = FxEmitter(fxTables, handle);
  }
}
DETIP_NATIVE(sub_82348028, entityAvatarPinataHome_meCreateProduceFlyFx);

// entityAvatarPinataHome_meCreateProduceHitFx(home, pos): the produce landed at pos: its hit fx plays there (left to
// end on its own), the produce shows again and is forgotten. A hired help sleeping in the home sets player stat 9208;
// off a client, the produce of tag 680, 681 or 682 sets its stats. The produce is made.
void entityAvatarPinataHome_meCreateProduceHitFx(avatarInst_s* home, const ml::mlVec* pos) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  const stats::statsAvatarHome_s* stats = Stats(home);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  fx::fxNextGenSceneWorkspace_s* fxTables = FxTables(home);
  runTime->flags = kRunTimeWpPyrScale;
  runTime->wp = *pos;
  runTime->pyr = {};
  runTime->scale = 1.0f;
  const int32_t handle = fx::fxNextGenSceneExecAsset(fxTables, stats->produceShed.produceHitEmitterAid, runTime);
  if (handle != -1) {
    fx::fxNextGenEmitter_s* fx = FxEmitter(fxTables, handle);
    fx->flags |= fx::kEmitterDeleteWhenDone;
  }
  support::supportPinataMsg_Send_HideProduce(part->produce.produceAvatar, 0u);
  part->produce.produceAvatar = nullptr;
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    const avatarInst_s* occupant = part->reservedBeds[bed];
    if (occupant != nullptr && occupant->_pinata.tag == kHiredHelpTag) {
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatHiredHelpProduce, 1u);
      break;
    }
  }
  if (!IsClient()) {
    // The produce tags and the stats they set: one stat, then one for the player.
    struct ProduceStats {
      int32_t tag;
      uint32_t stat;
      uint32_t playerStat;
    };
    constexpr ProduceStats kProduceStats[] = {{680, 9091, 9327}, {681, 9092, 9326}, {682, 9093, 9325}};
    const int32_t tag = part->produce.produceTag;
    for (const ProduceStats& entry : kProduceStats) {
      if (tag == entry.tag) {
        support::supportPinataMsg_Send_SetClearPlayerStat(entry.stat, 1u);
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(entry.playerStat);  // the guest also passes 1 in r4, unread
        break;
      }
    }
  }
  part->produce.madeProduce = 1;
}
DETIP_NATIVE(sub_82348368, entityAvatarPinataHome_meCreateProduceHitFx);

// entityAvatarPinataHome_meCreateProduce(home, pos): on the host, when the garden budget takes the produce of the
// home's produce tag, it is made at pos (hidden until it lands) and kept as the produce in flight; its juice gets the
// produce flag, sent to the session when hosting.
void entityAvatarPinataHome_meCreateProduce(avatarInst_s* home, const ml::mlVec* pos) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  if (IsClient()) {
    return;
  }
  if (!BudgetTakesProduce(part->produce.produceTag)) {
    return;
  }
  avatarInst_s* produce = spawn::spawn_supportPinataCreateGeneralEx(home->scene, pos, nullptr, part->produce.produceTag, nullptr, 0u, 1.0f, 1.0f);
  part->produce.produceAvatar = produce;
  support::supportPinataMsg_Send_HideProduce(produce, 1u);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(part->produce.produceAvatar);
  const uint32_t flags = juice->props;
  const uint32_t marked = flags | kJuiceFlagProduce;
  if (marked == flags) {
    return;
  }
  juice->props = marked;
  if (!IsHosting()) {
    return;
  }
  avatarInst_s* owner = juice->avatar;
  if (owner->scene.get() != nullptr) {
    pinatajuice::pinatajuiceNetSyncSendProperty(owner, marked);
  }
}
DETIP_NATIVE(sub_823484F8, entityAvatarPinataHome_meCreateProduce);

namespace {

// dbVertexPathEvent_WalkIntoHome_e: the event point where a pinata walking in waits for the door to open.
constexpr uint16_t kEventWaitForDoorOpen = 1;

// Message 163: the default animation, and the open door event point found among the model's vertex path's event nodes
// (one on a walk into home path with the event WaitForDoorOpen); the locator emitters start.
void OnBegin(avatarInst_s* home) {
  avatar::avatarAnimTableSetAnimSafe(home, kAnimDefault, nullptr);
  model::modelInst_s* draw = home->_model.draw;
  if (draw != nullptr) {
    const db::dbVertexPath_s* path = gl::glModelGetDbVertexPath(draw);
    if (path != nullptr) {
      for (int32_t i = 0; i < path->eventPointNodeIdxListSize; ++i) {
        const db::dbVertexPathNode_s& node = path->vertexNodeList[path->eventPointNodeIdxList[i]];
        if (node.pathType == db::kVertexPathTypeWalkIntoHome && node.eventId == kEventWaitForDoorOpen) {
          HomeOf(home)->hasOpenDoorEventPoint = 1;
        }
      }
    }
  }
  entityAvatarPinataHome_meStartLocatorEmitter(home);
}

// Message 167, the scene ending: the locator emitters left to die out, the entrance told, the fly fx ended and the
// produce in flight removed.
void OnSceneEnd(avatarInst_s* home) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  for (uint32_t emitter = 0; emitter < kHomeLocatorEmitters; ++emitter) {
    const int32_t handle = part->locatorFx[emitter];
    if (handle == -1) {
      continue;
    }
    EndEmitter(FxEmitter(FxTables(home), handle));
    part->locatorFx[emitter] = -1;
  }
  support::supportPinataEntranceOnSceneEnd(&part->entrance);
  if (part->produce.flyFxHandle != -1) {
    StopFlyFx(part);
  }
  avatarInst_s* produce = part->produce.produceAvatar;
  if (produce != nullptr) {
    scene::sceneAvatarRemoveInstX(produce);
    part->produce.produceAvatar = nullptr;
  }
}

// Message 279: the home dug into its garden's diggable surface: set on the ground, the ground under it dug out to its
// interact radius plus its stats' dig radius and, on the host, its mould pressed in.
void DigOut(avatarInst_s* home, diggablesurface::diggablesurfaceInst_s* surface) {
  ml::mlVec pos;
  float radius;
  avatar::avatarPosGet(home, &pos);
  pos.y = 0.0f;
  avatar::avatarPosSet(home, &pos);
  avatar::avatarMtxBuild(home);
  support::supportPinataAvatarGetInteractPosAndRadius(home, &pos, &radius, 1u);
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
  const stats::statsAvatarHome_s* shapeStats = nullptr;
  if (juice != nullptr && juice->statsUnit.get() != nullptr) {
    shapeStats = stats::StatsAs<stats::statsAvatarHome_s>(juice->statsUnit->common.get());
  }
  // The dig radius goes through a 64 bit integer, of which the low word is taken as unsigned. (Without stats the
  // original reads guest address 840.)
  const uint32_t digRadius = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(shapeStats->soilSkirtRadius));
  const float reach = static_cast<float>(digRadius) + radius;
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &pos, reach, 0.0f, 0.0f, 3u, 1u, 0u, 0u, 1u, 1u);
  if (IsClient()) {
    return;
  }
  const db::dbModel_s* model = home->_model.model;
  if (model == nullptr) {
    return;
  }
  const auto* geometry = static_cast<const db::dbMoldGeometry_s*>(model->runtime->unit19.get());
  if (geometry != nullptr) {
    diggablesurface::diggablesurfaceInstApplyMoldGeometry(surface, geometry, &home->_mtx.basis, home, 0u);
  }
}

// The garden's diggable surface for message 279: through the juice's garden (when the juice's owner is 0) to the garden
// object; null when any step is missing.
diggablesurface::diggablesurfaceInst_s* DigSurface(avatarInst_s* home) {
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
  if (juice == nullptr || juice->owner != 0) {
    return nullptr;
  }
  const garden::gardenMain_s* holder = juice->garden;
  if (holder == nullptr) {
    return nullptr;
  }
  return garden::gardenMainGetLinkedDiggableSurface(holder);
}

// Message 295: a door switch flipped (its action 24 closed or 25 open); the door asked to open or close and the switch
// turned over, both marked done.
void FlipDoorSwitch(entityAvatarPinataHomeInst_s* part, support::supportPinataMsgAction_s* msg) {
  support::supportPinataActionExec_s* doorSwitch = msg->action;
  if (doorSwitch == nullptr) {
    return;
  }
  const uint32_t state = doorSwitch->action;
  if (state == kSwitchClosed) {
    RequestDoor(part, kHomeModeOpen);
    doorSwitch->action = kSwitchOpen;
  } else if (state == kSwitchOpen) {
    RequestDoor(part, kHomeModeClosed);
    doorSwitch->action = kSwitchClosed;
  } else {
    return;
  }
  doorSwitch->unknown_0C = 1;
  msg->answer = 1;
}

}  // namespace

// entityAvatarPinataHome_meInstMessage(home, msg): an avatar removed leaves the queue, the entrance hears every
// message; then the home's own: the produce landing, the scene, its live messages, the begin and the scene's end, the
// mating user, the mode for the time of day, the juice changing, the door's requests and state, the dig into the
// garden, the beds, the door switch, its observers, the produce, its entrance and queue, the shake and the placing
// check. All but those returning their own result end in the pinata avatar's handler. (The live handlers and the
// display update return nothing; the original returns what they leave in r3, natively 0.)
uint32_t entityAvatarPinataHome_meInstMessage(avatarInst_s* home, obj::objMsg_s* msg) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  ds::dsList2_s* queue = &part->queue;
  if (msg->id == kMsgAvatarRemoved) {
    const avatarInst_s* avatar = reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar;
    auto* end = reinterpret_cast<support::supportPinataQueueEntry_s*>(queue->top.get());
    for (auto* entry = reinterpret_cast<support::supportPinataQueueEntry_s*>(queue->base.get()); entry < end; ++entry) {
      if (entry->avatar.get() == avatar) {
        ds::dsList2RemoveBlock(queue, entry);
        break;
      }
    }
  }
  support::supportPinataEntranceMessage(&part->entrance, msg);
  switch (msg->id) {
    case kMsgAnimEvent:
      if (reinterpret_cast<avatar::avatarAnimEventMsg_s*>(msg)->event->eventId == kAnimEventProduceLanded && part->mode == kHomeModeMakeProduce) {
        entityAvatarPinataHomeSetMode(home, kHomeModeLaunchProduce);
      }
      break;
    case kMsgSetScene: {
      support::supportPinataEntranceOnSceneInsert(&part->entrance, reinterpret_cast<SceneMsg*>(msg)->scene);
      pinataavatar::_pinataavatarMessageHandler(home, msg);
      support::supportPinataTargetUpdateGroup(&home->scene->game->targets, pinataavatar::pinataavatarInstGetTargetGroup(home), 1u);
      return 0;  // the original returns supportPinataTargetUpdateGroup's r3
    }
    case kMsgLive: {
      auto* live = reinterpret_cast<LiveMsg*>(msg);
      switch (live->id) {
        case kLiveAnimalEntered:
          entityAvatarPinataHomeNetSyncHandleAnimalEntered(home, live->msg, live->offset);
          return 0;
        case kLiveResidentsRequest:
          entityAvatarPinataHomeNetSyncHandleResidentsRequest(home, live->msg, live->offset);
          return 0;
        case kLiveResidents:
          entityAvatarPinataHomeNetSyncHandleResidents(home, live->msg, live->offset);
          return 0;
        case kLiveMode:
          entityAvatarPinataHomeNetSyncHandleMode(home, live->msg, live->offset);
          return 0;
        default:
          break;
      }
      break;
    }
    case kMsgAvatarRemoved: {
      avatarInst_s* avatar = reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar;
      entityAvatarPinataHomeCheckOut(home, avatar, 1u);
      if (avatar == part->produce.produceAvatar.get()) {
        part->produce.produceAvatar = nullptr;
      }
      break;
    }
    case kMsgBegin:
      OnBegin(home);
      break;
    case kMsgSceneEnd:
      OnSceneEnd(home);
      break;
    case kMsgSceneInsertDone: {
      const int8_t user = part->matingUser;
      if (user != -1 && user != 0) {
        part->matingUser = kNoMatingUser;
      } else {
        part->matingUser = static_cast<int8_t>(LocalSessionKeyRaw());
      }
      entityAvatarPinataHome_meStartLocatorEmitter(home);
      if (part->mode == kHomeModeLaunchProduce && part->produce.madeProduce == 0) {
        entityAvatarPinataHome_meCreateProduceFlyFx(home, 1u);
      }
      break;
    }
    case kMsgSetModeByTime: {
      static constexpr ModeByTime kModeByTime = {0.0f, kHomeModeClosed, 1.0f};  // 0x82BF7BD8: closed from 0 to 1
      const float time = reinterpret_cast<TimeMsg*>(msg)->time;
      if (!(time < kModeByTime.from) && time < kModeByTime.to) {
        entityAvatarPinataHomeSetMode(home, kModeByTime.mode);
      }
      break;
    }
    case kMsgJuiceChanged:
      pinataavatar::_pinataavatarMessageHandler(home, msg);
      meUpdateJuiceDisplayList(home);
      return 0;
    case kMsgOpenDoor: {
      auto* door = reinterpret_cast<DoorMsg*>(msg);
      if (part->mode < kHomeModeStartProducing || part->mode > kHomeModeLaunchProduce) {
        RequestDoor(part, kHomeModeOpen);
        part->desiredOpenInwards = door->first;
        door->second = 1;
      }
      break;
    }
    case kMsgDoorState: {
      auto* door = reinterpret_cast<DoorMsg*>(msg);
      if (part->openAfterEntering != 0) {
        door->first = 1;
      } else {
        door->first = part->mode == kHomeModeOpen ? 1u : 0u;
      }
      door->second = part->openInwards;
      door->third = part->hasOpenDoorEventPoint;
      break;
    }
    case kMsgCloseDoor:
      RequestDoor(part, kHomeModeClosed);
      reinterpret_cast<DoorMsg*>(msg)->first = 1;
      break;
    case kMsgEnterOrLeave: {
      auto* door = reinterpret_cast<DoorMsg*>(msg);
      part->doorTimer = kDoorTime;
      entityAvatarPinataHomeSetMode(home, door->first != 0 ? kHomeModeOutOf : kHomeModeInto);
      door->second = 1;
      break;
    }
    case kMsgDigOut: {
      diggablesurface::diggablesurfaceInst_s* surface = DigSurface(home);
      if (surface != nullptr) {
        DigOut(home, surface);
      }
      break;
    }
    case kMsgReserveBeds: {
      auto* beds = reinterpret_cast<BedsMsg*>(msg);
      const int32_t count = beds->beds;
      avatarInst_s* animal = beds->animal;
      if (count != 0) {
        if (entityAvatarPinataHome_meCheckVacancies(home, animal, count) == 0) {
          beds->answer = 0;
          break;
        }
        for (int32_t left = count; left > 0; --left) {
          entityAvatarPinataHomeReserveBed(home, animal);
        }
      }
      beds->answer = 1;
      break;
    }
    case kMsgCheckOut: {
      auto* checkOut = reinterpret_cast<CheckOutMsg*>(msg);
      checkOut->hadBed = entityAvatarPinataHomeCheckOut(home, checkOut->animal, checkOut->leave);
      break;
    }
    case kMsgCheckVacancies: {
      auto* beds = reinterpret_cast<BedsMsg*>(msg);
      beds->answer = entityAvatarPinataHome_meCheckVacancies(home, beds->animal, beds->beds);
      break;
    }
    case kMsgDoorSwitch:
      FlipDoorSwitch(part, reinterpret_cast<support::supportPinataMsgAction_s*>(msg));
      break;
    case kMsgTellObservers:
      TellObservers(home);
      break;
    case kMsgAnimalLeft:
      entityAvatarPinataHomeCheckOut(home, reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar, 1u);
      break;
    case kMsgStartProducing:
      entityAvatarPinataHomeSetMode(home, kHomeModeStartProducing);
      break;
    case kMsgMakeProduce: {
      auto* make = reinterpret_cast<MakeProduceMsg*>(msg);
      if (make->cancelled != 0) {
        entityAvatarPinataHomeSetMode(home, kHomeModeClosed);
      } else {
        part->produce.produceTag = make->tag;
        entityAvatarPinataHomeSetMode(home, kHomeModeMakeProduce);
      }
      break;
    }
    case kMsgGetEntrance:
      reinterpret_cast<support::supportPinataMsgPointer_s*>(msg)->pointer = &part->entrance;
      break;
    case kMsgGetQueue:
      reinterpret_cast<support::supportPinataMsgPointer_s*>(msg)->pointer = queue;
      break;
    case kMsgShake:
      TellObservers(home);
      support::supportPinataMsg_Send_ShakeAttachedObject(home, &part->reservedBeds[0], &part->reservedBeds[kHomeBeds]);
      break;
    case kMsgCanBePlaced:
      if (reinterpret_cast<support::supportPinataMsgCanBePlaced_s*>(msg)->placeable != 0) {
        const uint32_t placed = support::supportPinataAvatarPathHandleCanBePlacedMsg(home, msg, nullptr);
        if (placed == 0) {
          return placed;
        }
      }
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(home, msg);
}
DETIP_NATIVE(sub_82346700, entityAvatarPinataHome_meInstMessage);

// entityAvatarPinataHomeInst_Serialise(stream, home): a home: its list node, last waypoint and rotation, the door, its
// beds and their tags (as loops), its entrance and queue, the mating user, the produce block (its tag, fly position,
// produce, whether it rises, where it lands and whether it is made), the mating scene controller and the vertex path's
// count. The locator emitters, the restart delay and the fly fx are not saved: a read clears them.
int32_t entityAvatarPinataHomeInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* home) {
  using namespace serialise;
  constexpr uint32_t kNodeListNode = 1003;
  constexpr uint32_t kNodeVec = 1014;
  constexpr uint32_t kNodeRot = 1011;
  constexpr uint32_t kNodeEntrance = 0xFFFFB402u;  // -19454
  constexpr uint32_t kNodeQueue = 0xFFFFB406u;     // -19450
  constexpr uint32_t kNodeProduce = 19;
  constexpr uint32_t kNodeGameId = 6001;
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  const bool reading = stream->streamType == kStreamRead;
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataHomeInst_s>());
  RWStructure(stream, &part->listNode, "listNode", kNodeListNode, 1u, ds::dsLinkedListNode_Serialise);
  RWStructure(stream, &part->lastWp, "lastWp", kNodeVec, 1u, ml::mlVec_Serialise);
  RWStructure(stream, &part->lastPyr, "lastPYR", kNodeRot, 1u, ml::mlRot_Serialise);
  RWFloat(stream, &part->doorTimer, "doorTimer");
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->desiredMode, "desiredMode");
  RWBool(stream, &part->openInwards, "openInwards");
  RWBool(stream, &part->desiredOpenInwards, "desiredOpenInwards");
  RWBool(stream, &part->openAfterEntering, "openAfterEntering");
  RWBool(stream, &part->matingRoomBusy, "matingRoomBusy");
  RWBool(stream, &part->eggPositionUsed, "eggPositionUsed");
  RWBool(stream, &part->hasOpenDoorEventPoint, "hasOpenDoorEventPoint");
  for (uint32_t emitter = 0; emitter < kHomeLocatorEmitters; ++emitter) {
    part->locatorFx[emitter] = reading ? -1 : part->locatorFx[emitter];
  }
  part->emitterRestart = reading ? 0 : part->emitterRestart;
  serialiseStreamSetIsSerialisingLoop(stream, 1u);
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    RWPointer(stream, &part->reservedBeds[bed], "reservedBeds");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 1u);
  for (uint32_t bed = 0; bed < kHomeBeds; ++bed) {
    RWTagLeaveSuccess(stream, &part->bedTags[bed], "bedTags");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0u);
  RWStructure(stream, &part->entrance, "entrance", kNodeEntrance, 1u, support::supportPinataEntrance_Serialise);
  RWStructure(stream, &part->queue, "queue", kNodeQueue, 1u, support::supportPinataQueue_Serialise);
  RWByte(stream, reinterpret_cast<uint8_t*>(&part->matingUser), "matingUser");
  entityAvatarPinataHomeProduce_s& produce = part->produce;
  if (serialiseStreamRW_BeginStructureX(stream, &produce, "_produce", kNodeProduce, 0u) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataHomeProduce_s)));
    RWTagLeaveSuccess(stream, &produce.produceTag, "produceTag");
    produce.flyFx = reading ? nullptr : produce.flyFx.get();
    produce.flyFxHandle = reading ? -1 : produce.flyFxHandle;
    RWStructure(stream, &produce.flyPos, "flyPos", kNodeVec, 1u, ml::mlVec_Serialise);
    RWPointer(stream, &produce.produceAvatar, "produceAvatar");
    RWBool(stream, &produce.goingUp, "goingUp");
    RWFloat(stream, &produce.groundYPos, "groundYPos");
    RWBool(stream, &produce.madeProduce, "madeProduce");
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialiseStreamRW_Failed(stream, &produce, static_cast<uint32_t>(sizeof(entityAvatarPinataHomeProduce_s)));
  }
  RWStructure(stream, &part->mateControllerId, "mateControllerId", kNodeGameId, 1u, game::gameIdComplete_Serialise);
  RWInt(stream, &part->vertexPathAStarNumIndices, "vertexPathAStarNumIndices");
  return 1;
}
DETIP_NATIVE(sub_823489A8, entityAvatarPinataHomeInst_Serialise);

// The home's fields the scene controls read and write inline (native only, unmarked).
uint32_t* entityAvatarPinataHomeGetMating(avatarInst_s* home) {
  return &HomeOf(home)->matingRoomBusy;
}

void entityAvatarPinataHomeClearMatingMarks(avatarInst_s* home) {
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  part->matingUser = kNoMatingUser;
  part->mateControllerId.id = 0;
  part->mateControllerId.key = 0xFF;
  part->mateControllerId.unknown_03 = 0;
  part->mateControllerId.save = 0;
}

stats::statsManagerUnit_s* entityAvatarPinataHomeGetStatsUnit(const avatarInst_s* home) {
  return avatar_support::PinataAvatarOf(home)->juice.statsUnit;
}

// entityAvatarPinataGetStats(avatar): a pinata avatar's stats (its juice's stats unit at +2468, the unit's +0), null
// without a unit. Read inline by the strategies.
stats::statsCommon_s* entityAvatarPinataGetStats(avatarInst_s* avatar) {
  stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit;
  return unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr;
}

avatarInst_s* entityAvatarPinataHomeGetResident(const avatarInst_s* home, uint32_t index) {
  return HomeOf(home)->reservedBeds[index];
}

uint32_t entityAvatarPinataHomeGetDoorTimerWord(const avatarInst_s* home) {
  return std::bit_cast<uint32_t>(HomeOf(home)->doorTimer);
}

uint32_t* entityAvatarPinataHomeGetMatingRoomBusy(avatarInst_s* home) {
  return &HomeOf(home)->matingRoomBusy;
}

uint32_t* entityAvatarPinataHomeGetEggPositionUsed(avatarInst_s* home) {
  return &HomeOf(home)->eggPositionUsed;
}

// A home's target nodes (+4052, the A star indices of its vertex path, which its target group's update fills) and their
// count (+4092). The target update reads them inline for every avatar of the home class (18).
int32_t* entityAvatarPinataGetTargetNodes(avatarInst_s* avatar) {
  return HomeOf(avatar)->vertexPathAStarIndices;
}

uint32_t* entityAvatarPinataGetTargetNodeCount(avatarInst_s* avatar) {
  return &HomeOf(avatar)->vertexPathAStarNumIndices;
}

}  // namespace detip::native::entity
