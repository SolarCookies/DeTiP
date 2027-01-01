#pragma once

// net_sync bif, native: what the bif (the plants and their parts) net syncs share (stage 1 game/net/net_sync/
// net_sync_support.h, net_sync_bif_common.h and net_sync_bif/net_sync_bif_parts.h): the bif net sync workspace's
// packs, the parts' create params, the ways every part's create pack goes, and a whole bif packed for the network.
//
// Each part has three versions, the live one and the version 1 and 2 dynamic object (DO) ones, with packs of their own.
// A part's create params start with the object net sync's own (objNetSyncCreateParams_s) and the scene, fully grown and
// stunted every part takes (40 bytes on the guest); its own fields follow. Their sizes are the native structs'.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/bif/bif_types.h"
#include "game/net/net_pack.h"
#include "game/net/net_types.h"
#include "game/obj/obj_types.h"
#include "game/tags/tags_raw.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::entity::plant {

struct plantBifParams_s;  // a bif's create params: the part count, the parts' create params after it

}  // namespace detip::native::entity::plant

namespace detip::native::support {

struct supportPinataAvatarProducePoint_s;  // a producer's produce points (support_pinata_avatar_types.h)

}  // namespace detip::native::support

namespace detip::native::platform::online {

struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::net {

// ---------------------------------------------------------------------------------------------------------------------
// The packs
// ---------------------------------------------------------------------------------------------------------------------

// The bif net sync workspace (0x83DBE650 on the guest). The part classes' inits set up their own packs, netSyncBifInit
// and netSyncDOV2BifInit the headers, anims and produce point generic packs, gameLiveMainInit the live and version 2
// part packs; the version 1 headers, anims, parts and produce point generic packs are set up by nothing in the retail
// build.
struct netSyncBifWorkspace_s {
  netPackInst_s anim;
  netPackInst_s bud;
  netPackInst_s dov1Anim;
  netPackInst_s dov1Bud;
  netPackInst_s dov1GroupBranch;
  netPackInst_s dov1Head;
  netPackInst_s dov1Part;
  netPackInst_s dov1ProdPoint;
  netPackInst_s dov1ProdPointGeneric;
  netPackInst_s dov1ProdPointGenericAvatar;
  netPackInst_s dov2Anim;
  netPackInst_s dov2Bud;
  netPackInst_s dov2GroupBranch;
  netPackInst_s dov2Head;
  netPackInst_s dov2Part;
  netPackInst_s dov2ProdPoint;
  netPackInst_s dov2ProdPointGeneric;
  netPackInst_s dov2ProdPointGenericAvatar;
  netPackInst_s dov2VegBoost;
  netPackInst_s dov2Vegetable;
  netPackInst_s dov1VegBoost;
  netPackInst_s dov1Vegetable;
  netPackInst_s groupBranch;
  netPackInst_s head;
  netPackInst_s part;
  netPackInst_s prodPoint;
  netPackInst_s prodPointGeneric;
  netPackInst_s vegBoost;
  netPackInst_s vegetable;
  netPackInst_s header;
  netPackInst_s unknown_830;
  netPackInst_s dov1Header;
  netPackInst_s unknown_850;
  netPackInst_s dov2Header;
  netPackInst_s dov2Catalyst;
};

netSyncBifWorkspace_s* netSyncBifGetWorkspace();

// ---------------------------------------------------------------------------------------------------------------------
// The create params
// ---------------------------------------------------------------------------------------------------------------------

// The object net sync properties bit a part made only for its params gets.
inline constexpr uint32_t kCreateForParamsOnly = 0x100;

// Every part's create params start with these (40 bytes on the guest).
struct netSyncBifPartCreateParams_s {
  obj::objNetSyncCreateParams_s generic;  // its properties take kCreateForParamsOnly
  Ptr<app::appScene_s> scene;
  uint32_t isFullyGrown;
  uint32_t isStunted;
};

// An anim's create fields: the anim state bifAnimStateRestore takes (its unknown_28 carries the anim's stream index),
// and the live version's extra word, the anim's cycle duration scale.
struct netSyncBifAnimCreateParams_s {
  bif::bifAnimState_s state;
  float cycleDurationScale;
};

// A head's own create fields: mode, sub mode, three timers and the anim index, then whether it has a foodsource and
// whether it is enabled.
struct netSyncBifHeadCreateFields_s {
  int32_t mode;
  int32_t subMode;
  float timers[3];
  uint32_t animIndex;
  uint32_t hasFoodSource;
  uint32_t foodSourceEnabled;
};

// A head's live create params (128 bytes on the guest) and its dynamic object ones (120).
struct netSyncBifHeadCreateParams_s {
  netSyncBifPartCreateParams_s part;
  netSyncBifAnimCreateParams_s anim;
  uint32_t unknown_5C;
  netSyncBifHeadCreateFields_s fields;
};

struct netSyncBifDOHeadCreateParams_s {
  netSyncBifPartCreateParams_s part;
  bif::bifAnimState_s anim;
  netSyncBifHeadCreateFields_s fields;
};

// A bud's create params (64 bytes on the guest): its mode, previous mode, received catalyst, whether it has an avatar
// and the avatar's game id.
struct netSyncBifBudCreateParams_s {
  netSyncBifPartCreateParams_s part;
  int32_t mode;
  int32_t prevMode;
  uint32_t receivedCatalyst;
  uint32_t hasAvatar;
  obj::gameIdComplete_s avatarId;
  uint8_t unknown_3E[2];
};

// A group branch's live create params (136 bytes on the guest) and its dynamic object ones (120).
struct netSyncBifGroupBranchCreateParams_s {
  netSyncBifPartCreateParams_s part;
  netSyncBifAnimCreateParams_s anim;
  uint32_t unknown_5C;
  float progressToCatchUpTo;
  int32_t mode;
  int32_t prevMode;
  int32_t progressStage;
  uint8_t unknown_70[12];
  uint32_t needsCatalyst;
  uint32_t receivedCatalyst;
  float hiddenSpeed;
};

struct netSyncBifDOGroupBranchCreateParams_s {
  netSyncBifPartCreateParams_s part;
  bif::bifAnimState_s anim;
  float progressToCatchUpTo;
  int32_t mode;
  int32_t prevMode;
  int32_t progressStage;
  uint8_t unknown_68[16];
};

// A produce point's live generic create fields and its part's create params (76 bytes on the guest).
struct netSyncBifProdPointGenericParams_s {
  float growthDuration;
  float delayDuration;
  float delayTimer;
  int32_t locatorCount;
  uint32_t unknown_10;
  uint32_t selfProduce;
  int32_t tag;
};

struct netSyncBifProdPointCreateParams_s {
  netSyncBifPartCreateParams_s part;
  netSyncBifProdPointGenericParams_s generic;
  int32_t mode;
  float immaturityTimer;
};

// A produce point's dynamic object generic create fields: the fields, then per locator whether it has a produce and
// the produce's game id (room for 15 locators), and its part's create params (232 bytes on the guest).
inline constexpr uint32_t kProdPointMaxLocators = 15;

struct netSyncBifDOProdPointGenericParams_s {
  float growthDuration;
  float delayDuration;
  float delayTimer;
  int32_t locatorCount;
  int32_t activeCount;
  int32_t pausedRefCount;
  uint32_t selfProduce;
  int32_t tag;
  uint32_t hasAvatar[kProdPointMaxLocators];
  obj::gameIdComplete_s avatarIds[kProdPointMaxLocators];
  uint8_t unknown_B6[2];
};

struct netSyncBifDOProdPointCreateParams_s {
  netSyncBifPartCreateParams_s part;
  netSyncBifDOProdPointGenericParams_s generic;
  int32_t mode;
  float immaturityTimer;
};

// A vegetable boost's or a vegetable's create params (44 bytes on the guest): its mode.
struct netSyncBifValueCreateParams_s {
  netSyncBifPartCreateParams_s part;
  int32_t value;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(netSyncBifPartCreateParams_s) == 40 && sizeof(netSyncBifHeadCreateParams_s) == 128 && sizeof(netSyncBifDOHeadCreateParams_s) == 120);
static_assert(sizeof(netSyncBifBudCreateParams_s) == 64 && sizeof(netSyncBifGroupBranchCreateParams_s) == 136 && sizeof(netSyncBifDOGroupBranchCreateParams_s) == 120);
static_assert(sizeof(netSyncBifProdPointCreateParams_s) == 76 && sizeof(netSyncBifDOProdPointCreateParams_s) == 232 && sizeof(netSyncBifValueCreateParams_s) == 44);
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The part classes' net sync functions, and the versions of a whole bif
// ---------------------------------------------------------------------------------------------------------------------

// One bif part class's net sync functions (netSyncBifClassFunctions_s, 12 bytes on the guest): its pack init, its
// create params' size, and whether it packs.
struct netSyncBifClassFunctions_s {
  void (*init)();
  uint32_t (*getCreateParamsSize)(const obj::objNetSyncCreateParams_s* params);
  uint32_t canPack;
};

// The bif part classes, by tag from 90.
inline constexpr int32_t kFirstBifClass = 90;
inline constexpr uint32_t kBifClassCount = 9;

// What one version of the bif net sync uses: the header pack (the bits of the whole, then the part count), the part
// pack that sends a part's size and definition id, the object net sync set the parts pack and make themselves with,
// and the part classes.
struct netSyncBifVersion_s {
  netPackInst_s* header;
  uint32_t countIndex;
  netPackInst_s* partPack;
  uint32_t defIdIndex;
  uint32_t set;
  const netSyncBifClassFunctions_s* classes;
};

const netSyncBifClassFunctions_s* netSyncBifGetClassFunctions();
const netSyncBifClassFunctions_s* netSyncDOV1BifGetClassFunctions();
const netSyncBifClassFunctions_s* netSyncDOV2BifGetClassFunctions();

// net_sync_bif_common, inlined in every version: a bif's parts packed, unpacked and made, and their size.
void netSyncBifCommonInitClasses(const netSyncBifClassFunctions_s* classes);
void netSyncBifCommonPack(const netSyncBifVersion_s& version, avatar::avatarInst_s* obj, uint8_t* buffer, uint32_t* offset);
uint8_t* netSyncBifCommonUnpackHeader(const netSyncBifVersion_s& version, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncBifCommonUnpackTotal(entity::plant::plantBifParams_s* params);
void netSyncBifCommonExecute(const netSyncBifVersion_s& version, avatar::avatarInst_s* obj, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncBifCommonGetSizeInBits(const netSyncBifVersion_s& version, bif::bifPartInst_s* trunk, uint32_t bits);

// The part count at the start of a bif's create params, and where the parts' create params start (after the count, at
// the alignment a part's create params need; just past the count on the guest).
uint32_t& netSyncBifParamsCount(entity::plant::plantBifParams_s* params);
uint8_t* netSyncBifParamsFirstPart(entity::plant::plantBifParams_s* params);

// ---------------------------------------------------------------------------------------------------------------------
// The functions, by stage 1 file
// ---------------------------------------------------------------------------------------------------------------------

// net_sync_bif.cpp, net_sync_dobif.cpp, net_sync_dov2bif.cpp
uint32_t _netSyncBifVegetableGetCreateSize(const obj::objInst_s* obj);
void _netSyncBifVegetablePackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _netSyncBifVegetableUnpackCreate(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncBifInit();
void netSyncBifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void netSyncBifUnpack(obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncBifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncBifGetSizeInBits(const avatar::avatarInst_s* avatar);
void netSyncBifSendCatalystMsg(avatar::avatarInst_s* flora, uint32_t catalystMask, int32_t growthStage);
uint32_t netSyncBifHandleCatalystMsg(avatar::avatarInst_s* flora, const platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t netSyncBifSendPoisoned(avatar::avatarInst_s* flora, avatar::avatarInst_s* poisoner);
uint32_t netSyncBifHandlePoisoned(avatar::avatarInst_s* flora, const platform::online::liveMsg_s* msg, uint32_t offset);
void netSyncDOV1BifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void netSyncDOV1BifUnpack(obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncDOV1BifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncDOV1BifGetSizeInBits(const avatar::avatarInst_s* avatar);
void netSyncDOV2BifInit();
void netSyncDOV2BifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void netSyncDOV2BifUnpack(obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncDOV2BifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncDOV2BifGetSizeInBits(const avatar::avatarInst_s* avatar);
// Native only: the mod tags in the unpacked version 2 bif part at `bifAt` of a flora's create params noted: what each
// produce point grows (docs/native_tags.md 3.9).
void netSyncDOV2BifNoteTags(const uint8_t* params, size_t bifAt, tags::RawTags* found);

// The anims (net_sync_bif_anim.cpp, _doanim.cpp, _dov2anim.cpp)
void _netSyncBifAnimPackCreate(bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete);
void _netSyncBifAnimUnpackCreate(netSyncBifAnimCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void _netSyncBifDOV1AnimPackCreate(bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete);
void _netSyncBifDOV1AnimUnpackCreate(bif::bifAnimState_s* params, const uint8_t* buffer, uint32_t* offset);
void _netSyncBifDOV2AnimPackCreate(bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete);
void _netSyncBifDOV2AnimUnpackCreate(bif::bifAnimState_s* params, const uint8_t* buffer, uint32_t* offset);

// The parts (net_sync_bif_part.cpp, _dopart.cpp, _dov2part.cpp)
uint32_t _netSyncBifPartGetCreateSize(const obj::objInst_s* obj);
void _netSyncBifPartPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _netSyncBifPartUnpackCreate(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _netSyncBifPartCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
uint32_t _netSyncBifDOV1PartGetCreateSize(const obj::objInst_s* obj);
void _netSyncBifDOV1PartPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _netSyncBifDOV1PartUnpackCreate(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _netSyncBifDOV2PartGetCreateSize(const obj::objInst_s* obj);
void _netSyncBifDOV2PartPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _netSyncBifDOV2PartUnpackCreate(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);

// The part packs every part class's create pack goes through (bifparts, inlined).
uint32_t BifPartAnimComplete(const bif::bifPartInst_s* part, const bif::bifAnim_s* anim);
void BifAnimPackCreate(const netPackInst_s* pack, bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete, bool withExtra);
void BifAnimUnpackCreate(const netPackInst_s* pack, bif::bifAnimState_s* state, float* extra, const uint8_t* buffer, uint32_t* offset);
void BifPartPackCreate(const netPackInst_s* pack, const bif::bifPartInst_s* part, uint8_t* buffer, uint32_t* offset);
void BifPartUnpackCreate(const netPackInst_s* pack, netSyncBifPartCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void BifPackOne(const netPackInst_s* pack, const void* field, uint8_t* buffer, uint32_t* offset);
void BifUnpackOne(const netPackInst_s* pack, void* field, const uint8_t* buffer, uint32_t* offset);

// The part classes' create packs, by stage 1 file. Each has a GetCreateSize(obj), PackCreate(obj, buffer, offset),
// UnpackCreate(obj, params, buffer, offset) and CreateExecute(obj, params), and its version's pack init; a few have
// their create params' size.
#define DETIP_NET_SYNC_BIF_PART(Name)                                                                                   \
  uint32_t _netSyncBif##Name##GetCreateSize(const obj::objInst_s* obj);                                                \
  void _netSyncBif##Name##PackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);                          \
  void _netSyncBif##Name##UnpackCreate(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
DETIP_NET_SYNC_BIF_PART(Bud)
DETIP_NET_SYNC_BIF_PART(DOV1Bud)
DETIP_NET_SYNC_BIF_PART(DOV2Bud)
DETIP_NET_SYNC_BIF_PART(Head)
DETIP_NET_SYNC_BIF_PART(DOV1Head)
DETIP_NET_SYNC_BIF_PART(DOV2Head)
DETIP_NET_SYNC_BIF_PART(GroupBranch)
DETIP_NET_SYNC_BIF_PART(DOV1GroupBranch)
DETIP_NET_SYNC_BIF_PART(DOV2GroupBranch)
DETIP_NET_SYNC_BIF_PART(ProdPoint)
DETIP_NET_SYNC_BIF_PART(DOV1ProdPoint)
DETIP_NET_SYNC_BIF_PART(DOV2ProdPoint)
DETIP_NET_SYNC_BIF_PART(VegBoost)
DETIP_NET_SYNC_BIF_PART(DOV1VegBoost)
DETIP_NET_SYNC_BIF_PART(DOV2VegBoost)
DETIP_NET_SYNC_BIF_PART(DOV1Vegetable)
DETIP_NET_SYNC_BIF_PART(DOV2Vegetable)
#undef DETIP_NET_SYNC_BIF_PART

void netSyncBifBudInit();
void netSyncBifDOV1BudInit();
void netSyncBifDOV2BudInit();
void netSyncBifHeadInit();
void netSyncBifDOV1HeadInit();
void netSyncBifDOV2HeadInit();
void netSyncBifGroupBranchInit();
void netSyncBifDOV1GroupBranchInit();
void netSyncBifDOV2GroupBranchInit();
void netSyncBifProdPointInit();
void netSyncBifDOV1ProdPointInit();
void netSyncBifDOV2ProdPointInit();
void netSyncBifVegBoostInit();
void netSyncBifDOV1VegBoostInit();
void netSyncBifDOV2VegBoostInit();
void netSyncBifVegetableInit();
void netSyncBifDOV1VegetableInit();
void netSyncBifDOV2VegetableInit();

uint32_t _netSyncBifBudGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _netSyncBifDOV1HeadGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _netSyncBifGroupBranchGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _netSyncBifProdPointGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _netSyncBifDOV1ProdPointGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

obj::objInst_s* _netSyncBifBudCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV1BudCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV2BudCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
void netSyncBifBudPatchUpBudAvatarCallback(avatar::avatarInst_s* budAvatar, const obj::gameIdComplete_s* gameId, void* budRaw);
obj::objInst_s* _netSyncBifHeadCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV1HeadCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV1GroupBranchCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV2GroupBranchCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifProdPointCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV2ProdPointCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifVegBoostCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifDOV2VegBoostCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _netSyncBifVegetableCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);

void netSyncBifProdPointGenericPack(support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset);
void netSyncBifDOV1ProdPointGenericPack(support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset);
void netSyncBifDOV1ProdPointGenericUnpack(netSyncBifDOProdPointGenericParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncBifDOV2ProdPointGenericPack(support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset);
void netSyncBifDOV2ProdPointGenericUnpack(netSyncBifDOProdPointGenericParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncBifDOV2ProdPointGenericExecute(support::supportPinataAvatarProducePoint_s* prodPoint, netSyncBifDOProdPointGenericParams_s* params, app::appScene_s* scene, int32_t createForParams);

// The part helpers of the dynamic object produce points and buds (bifparts, inlined).
uint32_t BifDOProdPointGetCreateSize(const netPackInst_s* pack, const netPackInst_s* genericPack, const netPackInst_s* avatarPack, const bif::bifPartProdPointInst_s* part);
void BifDOProdPointGenericPack(const netPackInst_s* pack, const netPackInst_s* avatarPack, support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset);
void BifDOProdPointGenericUnpack(const netPackInst_s* pack, const netPackInst_s* avatarPack, netSyncBifDOProdPointGenericParams_s* params, const uint8_t* buffer, uint32_t* offset);
void BifProdPointPackCreate(const netPackInst_s* pack, const bif::bifPartProdPointInst_s* part, uint8_t* buffer, uint32_t* offset);
uint32_t BifBudGetCreateSize(const netPackInst_s* pack, const bif::bifPartGroupBudInst_s* bud);
void BifBudPackCreate(const netPackInst_s* pack, const bif::bifPartGroupBudInst_s* bud, uint8_t* buffer, uint32_t* offset);
void BifBudUnpackCreate(const netPackInst_s* pack, netSyncBifBudCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void BifBudCopyIds(bif::bifPartGroupBudInst_s* bud, const netSyncBifBudCreateParams_s* params);
bool BifDOBudGrowAvatar(bif::bifPartGroupBudInst_s* bud, const netSyncBifBudCreateParams_s* params);
void BifHeadPackFields(const netPackInst_s* pack, const bif::bifPartHeadInst_s* head, uint8_t* buffer, uint32_t* offset);
void BifHeadUnpackFields(const netPackInst_s* pack, netSyncBifHeadCreateFields_s* fields, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* BifHeadCreateExecute(bif::bifPartHeadInst_s* head, netSyncBifPartCreateParams_s* params, const bif::bifAnimState_s* state, const netSyncBifHeadCreateFields_s* fields, const float* cycleDurationScale);
uint32_t BifHeadHasFoodSource(const bif::bifPartHeadInst_s* head);
uint32_t BifHeadFoodSourceEnabled(const bif::bifPartHeadInst_s* head);

}  // namespace detip::native::net
