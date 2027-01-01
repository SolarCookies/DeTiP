// entity_avatar_pinata_bifplant_netsync, native: the plant's net sync: its pack instances, its create message (packed,
// unpacked and executed) and the messages a plant sends and answers (impacts, the venus flytrap's attacks, mature
// vegetables, kills).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_net.h"
#include "game/net/net_pack_init.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

using platform::online::netPackEntry_s;
using platform::online::netPackBifPlantEntries;

// The plant's pack instances (0x83A58764 version 1, +16 version 2, +32 the live create, +48 the kill).
struct BifPlantPacks {
  netPackInst_s dov1;
  netPackInst_s dov2;
  netPackInst_s create;
  netPackInst_s kill;
};

BifPlantPacks& Packs() {
  static BifPlantPacks packs{};
  return packs;
}

// The pinata pack workspace's packs the messages use: the bool pack (+80), an impact's kind (+224) and strength (+256),
// a bif part's uid (+384) and the flytrap's attack kind (+464).
constexpr uint32_t kPackImpactKind = 224;
constexpr uint32_t kPackImpactStrength = 256;
constexpr uint32_t kPackUid = 384;
constexpr uint32_t kPackAttack = 464;

constexpr uint32_t kVersionLive = 0;

constexpr uint32_t kMsgBifPartImpact = 467;

constexpr uint32_t kAttackEat = 2;
constexpr uint32_t kAttackBite = 32;
constexpr uint32_t kAttackStart = 64;

// The live messages the plant sends.
constexpr uint32_t kMsgProjectileImpact = 168;
constexpr uint32_t kMsgFlytrapEat = 170;
constexpr uint32_t kMsgFlytrapAttack = 171;
constexpr uint32_t kMsgFlytrapClearTarget = 172;
constexpr uint32_t kMsgMatureVegetable = 173;

constexpr int32_t kStageMature = 4;
constexpr int32_t kModeNotCreated = 7;  // a plant sent in this mode is not made here
constexpr uint32_t kSurfaceQuery = 25;
constexpr uint32_t kSeedMode = 4;
constexpr float kSeedTime = 6.0f;       // 0x821319B0
constexpr float kSwayRest = 0.0f;       // 0x8215C724
constexpr float kFullBite = 1.0f;       // 0x8215C734

// The live create's params (the guest's unpacked bytes): the pinata avatar's part (_pinataavatarNetSyncGetCreateParamsSize,
// 82515310: 304 bytes; the scene state at +28, whether the plant's part was sent at +180), then the plant's.
constexpr uint32_t kPinataAvatarParamsSize = 304;
constexpr uint32_t kParamsSceneState = 28;
constexpr uint32_t kParamsHasBif = 180;

struct plantNetSyncCreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  uint32_t bifBits;                               // +0x130 entry 7
  int32_t mode;                                   // +0x134 entry 0
  int32_t wantedMode;                             // +0x138 entry 1
  int32_t prevMode;                               // +0x13C entry 2
  uint32_t isPastGrowthSpurt;                     // +0x140 entry 3
  uint32_t isPermanentlyHappy;                    // +0x144 the first flag
  uint32_t receivedBoostFertiliser;               // +0x148 the second flag
  int32_t numCatalystsAdded;                      // +0x14C entry 5
  int32_t curGrowthStage;                         // +0x150 entry 4
  uint32_t lifespanValid;                         // +0x154
  plant::plantLifespanSync_s lifespan;            // +0x158
  uint32_t hasLevel;                              // +0x170 entry 6
  float level;                                    // +0x174
  uint32_t watered;                               // +0x178 entry 8
  int32_t maturity;                               // +0x17C entry 9
  uint32_t planted;                               // +0x180 entry 10
  plant::plantBifParams_s bif;                    // +0x184
};

int32_t ReadParamsWord(const plantNetSyncCreateParams_s* params, uint32_t offset) {
  int32_t value;
  std::memcpy(&value, params->pinataavatar + offset, sizeof(value));
  return value;
}

// The game id at the start of the create params (objNetSyncCreateParams_s).
const obj::objNetSyncCreateParams_s* Generic(const plantNetSyncCreateParams_s* params) {
  return reinterpret_cast<const obj::objNetSyncCreateParams_s*>(params);
}

// A message of the plant's game id and, when given, another avatar's, sent to every member of the running session.
void SendIds(avatarInst_s* plant, avatarInst_s* other, uint32_t messageId) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, plant);
  uint32_t bits = kGameIdBits;
  if (other != nullptr) {
    net::netPackCommonAvatarTo(buffer, &other->objectInstance._id.complete, kGameIdBits, 1u);
    bits = kGameIdBits * 2;
  }
  SendToSessionMembers(messageId, buffer, bits);
  ReleaseDataBuffer(buffer);
}

// The sway state a created plant starts in: reason 4 for kinds 4, 9 and 12, reason 2 for kind 14, its blend timer then
// 0. The kind is the plant's wanted mode for a plant sent in mode 11, its previous mode in modes 18 and 19, else its
// mode (which the create has just set to 0).
void ResetCreatedSway(entityAvatarPinataBifPlantInst_s* part, const plantNetSyncCreateParams_s* params) {
  const int32_t sent = params->mode;
  int32_t kind = 0;
  if (sent == 11) {
    kind = part->wantedMode;
  } else if (sent > 17 && sent <= 19) {
    kind = part->prevMode;
  } else {
    kind = part->mode;
  }
  switch (static_cast<uint32_t>(kind) - 4u) {
    case 0:
    case 5:
    case 8:
      plant::SetColourTarget(&part->colourDisp, 4);
      break;
    case 10:
      plant::SetColourTarget(&part->colourDisp, 2);
      break;
    default:
      return;
  }
  part->colourDisp.blendTimer = kSwayRest;
}

}  // namespace

// The plant's pack instances (native only).
netPackInst_s* entityAvatarPinataBifPlantGetDOV1Pack() {
  return &Packs().dov1;
}

netPackInst_s* entityAvatarPinataBifPlantGetDOV2Pack() {
  return &Packs().dov2;
}

netPackInst_s* entityAvatarPinataBifPlantGetCreatePack() {
  return &Packs().create;
}

netPackInst_s* entityAvatarPinataBifPlantGetKillPack() {
  return &Packs().kill;
}

// What entityAvatarPinataBifPlantInstInitDataTable does (native only): the create's 11 entries, the kill's one,
// version 1's 13 and version 2's 14.
void entityAvatarPinataBifPlantNetSyncInitPacks() {
  BifPlantPacks& packs = Packs();
  net::InitPack(&packs.create, platform::online::netPackGetBifPlantEntries(netPackBifPlantEntries::kCreate), 11);
  net::InitPack(&packs.kill, platform::online::netPackGetBifPlantEntries(netPackBifPlantEntries::kKill), 1);
  net::InitPack(&packs.dov1, platform::online::netPackGetBifPlantEntries(netPackBifPlantEntries::kDOV1Create), 13);
  net::InitPack(&packs.dov2, platform::online::netPackGetBifPlantEntries(netPackBifPlantEntries::kDOV2Create), 14);
}

// _entityAvatarPinataBifPlantNetSyncPackCreate(inst, buffer, offset): the two flags (isPermanentlyHappy and
// receivedBoostFertiliser set) in two bits ahead of everything; for a plant that is sent (its net sync not new) then the
// bif parts after room for the plant's pack, the plant's fields (with the bits the bif parts took, the water level flag
// and whether it is happy), the water level and the lifespan.
void _entityAvatarPinataBifPlantNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(avatar);
  netPackInst_s* pack = entityAvatarPinataBifPlantGetCreatePack();
  netPackInst_s* boolPack = platform::online::netPackGetFlagPack();
  uint32_t hasLevel = 1;
  const uint32_t start = *offset;
  *offset = start + 2u;
  const bool sent = (avatar->objectInstance._netsync.properties & obj::kNetSyncNew) == 0;
  uint32_t scratch = part->isPermanentlyHappy != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(boolPack, buffer, &scratch, 0u, start);
  uint32_t at = start + FirstEntryBits(boolPack);
  scratch = part->receivedBoostFertiliser != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(boolPack, buffer, &scratch, 0u, at);
  at += FirstEntryBits(boolPack);
  if (!sent) {
    return;
  }
  const uint32_t bifStart = *offset + plant::PackBits(pack);
  *offset = bifStart;
  net::netSyncBifPack(avatar, buffer, offset);
  scratch = *offset - bifStart;
  platform::online::netPackInstCompressTo(pack, buffer, &part->mode, 0u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->wantedMode, 1u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->prevMode, 2u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->isPastGrowthSpurt, 3u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->curGrowthStage, 4u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->numCatalystsAdded, 5u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &hasLevel, 6u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &scratch, 7u, at);
  scratch = part->isHappy != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(pack, buffer, &scratch, 8u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->maturity, 9u, at);
  platform::online::netPackInstCompressTo(pack, buffer, &part->treatSurfaceAsExcluded, 10u, at);
  if (hasLevel != 0) {
    netPackInst_s* levelPack = platform::online::netPackPinataGetLevelPack(kVersionLive);
    const float level = part->watermeter.level;
    platform::online::netPackInstCompressTo(levelPack, buffer, &level, 0u, *offset);
    *offset += plant::PackBits(levelPack);
  }
  bif::bifLifespanNetSyncCompressTo(&part->lifespan, buffer, offset);
}
DETIP_NATIVE(sub_8230F238, _entityAvatarPinataBifPlantNetSyncPackCreate);

// _entityAvatarPinataBifPlantNetSyncUnpackCreate(obj, params, buffer, offset): the two flags, then for a plant that
// was sent its fields, the bif parts, the water level when it was sent and the lifespan (marked valid).
void _entityAvatarPinataBifPlantNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<plantNetSyncCreateParams_s*>(params);
  netPackInst_s* pack = entityAvatarPinataBifPlantGetCreatePack();
  *offset += net::netPackPinataCompressBoolFrom(buffer, &create->isPermanentlyHappy, *offset);
  *offset += net::netPackPinataCompressBoolFrom(buffer, &create->receivedBoostFertiliser, *offset);
  if (ReadParamsWord(create, kParamsHasBif) == 0) {
    return;
  }
  platform::online::netPackInstCompressFrom(pack, buffer, &create->mode, 0u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->wantedMode, 1u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->prevMode, 2u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->isPastGrowthSpurt, 3u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->curGrowthStage, 4u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->numCatalystsAdded, 5u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->hasLevel, 6u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->bifBits, 7u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->watered, 8u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->maturity, 9u, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->planted, 10u, *offset);
  *offset += plant::PackBits(pack);
  net::netSyncBifUnpack(inst, &create->bif, buffer, offset);
  if (create->hasLevel != 0) {
    netPackInst_s* levelPack = platform::online::netPackPinataGetLevelPack(kVersionLive);
    platform::online::netPackInstCompressFrom(levelPack, buffer, &create->level, 0u, *offset);
    *offset += plant::PackBits(levelPack);
  }
  create->lifespanValid = 1;
  bif::bifLifespanNetSyncCompressFrom(&create->lifespan, buffer, offset);
}
DETIP_NATIVE(sub_8230F490, _entityAvatarPinataBifPlantNetSyncUnpackCreate);

// _entityAvatarPinataBifPlantNetSyncExecuteCreate(obj, params): the pinata avatar made. Without the scene the params
// name, or for a plant sent in mode 7, the create is put off on the joining box's scene record and null returned.
// Otherwise the plant takes the first flag and its preferred surfaces, and when it was sent: mode 0 and its fields, the
// water level, the lifespan, its sway, its bif parts, the planted flag and the surface it stands on, then the sent mode
// (and the lifespan once more, after the mode). Returns the plant.
obj::objInst_s* _entityAvatarPinataBifPlantNetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<plantNetSyncCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  app::appScene_s* scene = appSceneGetSceneInState(ReadParamsWord(create, kParamsSceneState));
  if (scene == nullptr || create->mode == kModeNotCreated) {
    avatar::netsync::avatarNetSyncScene_s* waiting = avatar::avatarNetSyncGetSceneFromParams(Generic(create)->gameId.key);
    if (waiting != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(waiting, params);
    }
    return nullptr;
  }
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(avatar);
  part->isPermanentlyHappy = create->isPermanentlyHappy;
  entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar);
  if (ReadParamsWord(create, kParamsHasBif) == 0) {
    return made;
  }
  part->mode = 0;
  part->wantedMode = create->wantedMode;
  part->prevMode = create->prevMode;
  part->isPastGrowthSpurt = create->isPastGrowthSpurt;
  part->curGrowthStage = create->curGrowthStage;
  part->numCatalystsAdded = create->numCatalystsAdded;
  part->isHappy = create->watered;
  part->maturity = create->maturity;
  if (create->hasLevel != 0) {
    bif::bifWatermeterSetLevel(&part->watermeter, create->level);
  }
  plant::CopyLifespan(&part->lifespan, &create->lifespan);
  ResetCreatedSway(part, create);
  net::netSyncBifExecute(avatar, &create->bif, scene, 0);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  part->treatSurfaceAsExcluded = create->planted;
  part->prevSurface = static_cast<uint8_t>(support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(scene, &pos, kSurfaceQuery));
  _entityAvatarPinataBifPlantInstSetMode(avatar, static_cast<uint32_t>(create->mode));
  plant::CopyLifespan(&part->lifespan, &create->lifespan);
  return made;
}
DETIP_NATIVE(sub_8230F678, _entityAvatarPinataBifPlantNetSyncExecuteCreate);

// entityAvatarPinataBifPlant_meSetMature(inst) (name proposed): the plant is mature: maturity 4, the pinata avatar's
// mature flag, its value bonus from the plant's value modifier, and its open meter display closed.
void entityAvatarPinataBifPlant_meSetMature(avatarInst_s* inst) {
  BifPlantOf(inst)->maturity = kStageMature;
  inst->_pinata.isMature = 1;
  pinataavatar::pinataavatarInstSetMature(inst, 1u);
  const float modifier = entityAvatarPinataBifPlant_meCalculatePlantValueModifier(inst);
  pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(inst), 0u, modifier);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  if (juice->display.showMeter == 0) {
    return;
  }
  app::appScene_s* scene = inst->scene;
  juice->display.showMeter = 0;
  if (scene != nullptr) {
    ui::uiGameAvatarCloseDisplay(nullptr, inst, 0u);
  }
}
DETIP_NATIVE(sub_8230F0C8, entityAvatarPinataBifPlant_meSetMature);

// entityAvatarPinataBifPlant_meDropSeed(inst, seedTag) (name proposed): the host drops a seed of seedTag where the
// plant stands (in the active scene), outside the garden's budget, growing in six seconds.
void entityAvatarPinataBifPlant_meDropSeed(avatarInst_s* inst, int32_t seedTag) {
  if (IsClient()) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  garden::gardenBudgetSetException(seedTag, 28);
  app::appScene_s* scene = appSceneGetSceneInState(1);
  static const ml::mlRot_s kRotZero{};  // zeroRot (0x8211A2EC)
  avatarInst_s* seed = spawn::spawn_supportPinataCreateGeneral(scene, &pos, &kRotZero, 1.0f, seedTag, 1.0f, 0u);
  garden::gardenBudgetSetException(1, 46);
  *entityAvatarPinataSeedGetMode(seed) = kSeedMode;
  *entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(seed) = 0;  // stage 1 clears +5276, not the seed hole
  entityAvatarPinataSeed_meRandomiseSize(seed, kSeedTime);
}
DETIP_NATIVE(sub_8230F150, entityAvatarPinataBifPlant_meDropSeed);

// _entityAvatarPinataBifPlantNetSyncGetSizeInBitsCreate(inst): the bits of the plant's create message: two flag bits
// for a plant that is not sent (its net sync new), else the pinata avatar's, the plant's, its bif parts' and the water
// level's.
uint32_t _entityAvatarPinataBifPlantNetSyncGetSizeInBitsCreate(const obj::objInst_s* inst) {
  if ((inst->_netsync.properties & obj::kNetSyncNew) != 0) {
    return 2;
  }
  const uint32_t own = plant::PackBits(entityAvatarPinataBifPlantGetCreatePack());
  const uint32_t bif = net::netSyncBifGetSizeInBits(avatar_support::AsAvatar(inst)) + own + 2u;
  return plant::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersionLive)) + plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersionLive)) + bif;
}
DETIP_NATIVE(sub_8230F908, _entityAvatarPinataBifPlantNetSyncGetSizeInBitsCreate);

// _entityAvatarPinataBifPlantNetSyncGetParamsSizeCreate(params): the create params' size, with the bif part's when the
// message has one.
uint32_t _entityAvatarPinataBifPlantNetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const plantNetSyncCreateParams_s*>(params);
  constexpr uint32_t kBytesBefore = static_cast<uint32_t>(offsetof(plantNetSyncCreateParams_s, bif));
  if (ReadParamsWord(create, kParamsHasBif) == 0) {
    return kBytesBefore;
  }
  return plant::CreateParamsSize(&create->bif, kBytesBefore);
}
DETIP_NATIVE(sub_8230F988, _entityAvatarPinataBifPlantNetSyncGetParamsSizeCreate);

// entityAvatarPinataBifPlantNetSyncHandleProjectileImpact(inst, msg, offset): a projectile impact sent to a part of
// the plant: the part's uid read and the part told.
void entityAvatarPinataBifPlantNetSyncHandleProjectileImpact(avatarInst_s* inst, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint32_t uid = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackUid), buffer, &uid, 0u, kGameIdBits);
  ReleaseDataBuffer(buffer);
  bif::bifPartInst_s* part = support::supportPinataMsg_Send_GetBifPartByUid(inst, uid);
  if (part == nullptr) {
    return;
  }
  support::supportPinataMsgProjectileHit_s partMsg{};
  obj::objMsgInit(&partMsg.head, kMsgBifPartImpact);
  SendMsg(&part->inst, &partMsg.head);
}
DETIP_NATIVE(sub_8230FF30, entityAvatarPinataBifPlantNetSyncHandleProjectileImpact);

// entityAvatarPinataBifPlantNetSyncHandleImpact(plant, msg, offset): an impact on the plant on another box (its kind
// and strength) sent to it here as an impact message, when it is in a scene.
void entityAvatarPinataBifPlantNetSyncHandleImpact(avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint32_t strength = 0;
  uint32_t kind = 0;
  if (plant->scene.get() == nullptr) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  netPackInst_s* kindPack = platform::online::netPackPinataGetPack(kPackImpactKind);
  platform::online::netPackInstCompressFrom(kindPack, buffer, &kind, 0u, kGameIdBits);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackImpactStrength), buffer, &strength, 0u, FirstEntryBits(kindPack) + kGameIdBits);
  support::supportPinataMsg_Send_Impact(plant, nullptr, nullptr, 0u, kind, strength, 0xFFFFFFFFu, 0u);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8230FCC0, entityAvatarPinataBifPlantNetSyncHandleImpact);

// entityAvatarPinataBifPlantNetSyncSendProjectileImpact(plant, uid): the plant's game id and the uid of the bif part
// a projectile hit, sent to the session's members.
void entityAvatarPinataBifPlantNetSyncSendProjectileImpact(avatarInst_s* avatar, uint32_t uid) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  const uint32_t local = uid;
  netPackInst_s* uidPack = platform::online::netPackPinataGetPack(kPackUid);
  platform::online::netPackInstCompressTo(uidPack, buffer, &local, 0u, kGameIdBits);
  SendToSessionMembers(kMsgProjectileImpact, buffer, FirstEntryBits(uidPack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8230FDB8, entityAvatarPinataBifPlantNetSyncSendProjectileImpact);

// entityAvatarPinataBifPlantNetSyncSendVenusFlytrapEat(plant, target) (name proposed: the flytrap's tick sends it):
// the plant's and its target's game ids, sent to the session's members.
void entityAvatarPinataBifPlantNetSyncSendVenusFlytrapEat(avatarInst_s* plant, avatarInst_s* target) {
  SendIds(plant, target, kMsgFlytrapEat);
}
DETIP_NATIVE(sub_82310010, entityAvatarPinataBifPlantNetSyncSendVenusFlytrapEat);

// entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack(plant, target, kind): the plant's and its target's game ids
// and the attack's kind, sent to the session's members.
void entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack(avatarInst_s* plant, avatarInst_s* target, uint32_t kind) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, plant);
  net::netPackCommonAvatarTo(buffer, &target->objectInstance._id.complete, kGameIdBits, 1u);
  const uint32_t local = kind;
  netPackInst_s* attackPack = platform::online::netPackPinataGetPack(kPackAttack);
  platform::online::netPackInstCompressTo(attackPack, buffer, &local, 0u, kGameIdBits * 2);
  SendToSessionMembers(kMsgFlytrapAttack, buffer, plant::PackBits(attackPack) + kGameIdBits * 2);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82310170, entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack);

// entityAvatarPinataBifPlantNetSyncHandleVenusFlytrapAttack(plant, msg, offset): the flytrap's attack on another box:
// when its target is here, the flytrap takes it as its target and eats it (kind 2), bites (32) or starts its attack
// (64).
void entityAvatarPinataBifPlantNetSyncHandleVenusFlytrapAttack(avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint32_t kind = 0;
  obj::gameIdComplete_s id{};
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &id, kGameIdBits, 1u);
  avatarInst_s* target = game::gameIdFindOwner(&id, 1u, 1u);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackAttack), buffer, &kind, 0u, kGameIdBits * 2);
  if (target != nullptr) {
    const StatsPlant* stats = Stats(plant);
    entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
    if (target != part->attackTarget.get()) {
      part->attackTarget = target;
      entityAvatarPinataBifPlantWeedSetTarget(plant);
    }
    switch (static_cast<int32_t>(kind)) {
      case kAttackEat:
        entityAvatarPinataBifPlantWeed_meEat(plant, stats, target);
        break;
      case kAttackBite:
        entityAvatarPinataBifPlantWeed_meBite(plant, 1u, kFullBite);
        break;
      case kAttackStart:
        entityAvatarPinataBifPlantWeed_meStartAttack(plant, 1u);
        break;
      default:
        break;
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82310300, entityAvatarPinataBifPlantNetSyncHandleVenusFlytrapAttack);

// entityAvatarPinataBifPlantNetSyncSendVenusFlytrapClearTarget(plant): the plant's game id, sent to the session's
// members: the flytrap lost its target.
void entityAvatarPinataBifPlantNetSyncSendVenusFlytrapClearTarget(avatarInst_s* plant) {
  SendIds(plant, nullptr, kMsgFlytrapClearTarget);
}
DETIP_NATIVE(sub_82310458, entityAvatarPinataBifPlantNetSyncSendVenusFlytrapClearTarget);

// entityAvatarPinataBifPlantNetSyncSendMatureVegetable(plant): the plant's game id, sent to the session's members: its
// vegetable is mature.
void entityAvatarPinataBifPlantNetSyncSendMatureVegetable(avatarInst_s* plant) {
  SendIds(plant, nullptr, kMsgMatureVegetable);
}
DETIP_NATIVE(sub_823105A0, entityAvatarPinataBifPlantNetSyncSendMatureVegetable);

// Live 167 (native only, part of the message handler): another box's kill: the time to die unpacked from the kill pack
// and the plant told to die in it, when it is in a scene. Returns the die message's answer, or 1 (the original leaves
// the plant in r3) outside a scene.
uint32_t entityAvatarPinataBifPlantNetSyncHandleDie(avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (plant->scene.get() == nullptr) {
    return 1;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  float time = 0.0f;
  platform::online::netPackInstCompressFrom(entityAvatarPinataBifPlantGetKillPack(), buffer, &time, 0u, kGameIdBits);
  const uint32_t result = support::supportPinataMsg_Send_Die(plant, 1u, time);
  ReleaseDataBuffer(buffer);
  return result;
}

// Live 170 (native only): the flytrap on another box went for a target: the target's game id unpacked and, when the
// avatar is here, the flytrap takes it as its target. Returns 1 when it was found, else 0.
uint32_t entityAvatarPinataBifPlantNetSyncHandleFlytrapEat(avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  obj::gameIdComplete_s id{};
  net::netPackCommonAvatarFrom(buffer, &id, kGameIdBits, 1u);
  avatarInst_s* target = game::gameIdFindOwner(&id, 1u, 1u);
  if (target != nullptr) {
    BifPlantOf(plant)->attackTarget = target;
    entityAvatarPinataBifPlantWeedSetTarget(plant);
  }
  ReleaseDataBuffer(buffer);
  return target != nullptr ? 1u : 0u;
}

// Live 172 (native only): the flytrap on another box let its target go. Returns the unpack's answer.
uint32_t entityAvatarPinataBifPlantNetSyncHandleFlytrapClearTarget(avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t result = platform::online::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  ReleaseAttackTarget(plant);
  ReleaseDataBuffer(buffer);
  return result;
}

namespace plant {

uint32_t CreateParamsSize(const plantBifParams_s* bif, uint32_t bytesBefore) {
  auto* const params = const_cast<plantBifParams_s*>(bif);
  const uint8_t* const start = reinterpret_cast<const uint8_t*>(bif);
  const uint8_t* part = net::netSyncBifParamsFirstPart(params);
  for (uint32_t count = net::netSyncBifParamsCount(params); count != 0; --count) {
    part += reinterpret_cast<const obj::objNetSyncCreateParams_s*>(part)->size;
  }
  return static_cast<uint32_t>(part - start) + bytesBefore;
}

}  // namespace plant

}  // namespace detip::native::entity
