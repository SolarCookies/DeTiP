// entity_avatar_pinata_biftree_netsync, native: the tree's net sync: its pack instances, its create and update
// messages (the water level), growing at once, and the messages a tree sends and answers (kills, modes, impacts, buds
// sprouting and dying).

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_create.h"
#include "game/net/net_pack_init.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

using platform::online::netPackEntry_s;
using platform::online::netPackBifTreeEntries;

// The tree's pack instances (0x83A587A4 version 1, +32 version 2, +64 the live create).
struct BifTreePacks {
  netPackInst_s dov1;
  netPackInst_s dov2;
  netPackInst_s create;
};

BifTreePacks& Packs() {
  static BifTreePacks packs{};
  return packs;
}

// The tree's pack entries' counts: the live create's 12, version 1's 14, version 2's 15.
constexpr uint32_t kCreateEntries = 12;
constexpr uint32_t kDOV1Entries = 14;
constexpr uint32_t kDOV2Entries = 15;

// The pinata pack workspace's packs the messages use: an impact's kind (+224) and strength (+256), a bif part's uid
// (+384) and a mode (+464).
constexpr uint32_t kPackImpactKind = 224;
constexpr uint32_t kPackImpactStrength = 256;
constexpr uint32_t kPackUid = 384;
constexpr uint32_t kPackMode = 464;

constexpr uint32_t kVersionLive = 0;

// The live messages the tree sends.
constexpr uint32_t kMsgKill = 164;
constexpr uint32_t kMsgIdOnly = 165;
constexpr uint32_t kMsgImpact = 166;
constexpr uint32_t kMsgBudSprouted = 174;
constexpr uint32_t kMsgMode = 175;
constexpr uint32_t kMsgBudDied = 176;

constexpr int32_t kImpactProjectile = 7;
constexpr int32_t kBudStunted = 3;  // bifPartGroupBudInstSetMode's mode for a bud that died
constexpr uint32_t kAbilityClimb = 3;
constexpr uint32_t kAbilityClimb9 = 9;
constexpr int32_t kCalloutCreated = 144;
constexpr float kAnimStep = 0.01f;  // 0x820E62A4

// The tree's bif part manager, as the object and as the avatar the support messages take.
obj::objInst_s* Manager(entityAvatarPinataBifTreeInst_s* tree) {
  return tree->collaboration.get() != nullptr ? &tree->collaboration->inst : nullptr;
}

// The scene state the live create names (the pinata avatar's params +28).
int32_t SceneState(const entityAvatarPinataBifTreeCreateParams_s* params) {
  return tree::PinataAvatarParamsWord(params->pinataavatar, kBifTreeParamsSceneState);
}

// Whether the live create carries the tree's part (the pinata avatar's params +180).
bool HasBif(const entityAvatarPinataBifTreeCreateParams_s* params) {
  return tree::PinataAvatarParamsWord(params->pinataavatar, kBifTreeParamsHasBif) != 0;
}

// The bool pack's flag `value` packed at bit `at`; returns the bits it takes.
uint32_t PackBool(uint8_t* buffer, uint32_t value, uint32_t at) {
  netPackInst_s* boolPack = platform::online::netPackGetFlagPack();
  const uint32_t flag = value != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(boolPack, buffer, &flag, 0u, at);
  return FirstEntryBits(boolPack);
}

// Whether the host may use one of the tree's abilities, packed at *offset as a bool.
void PackAbility(avatarInst_s* avatar, uint32_t ability, uint8_t* buffer, uint32_t* offset) {
  const uint32_t at = *offset;
  player::playerInst_s* host = player::playerMainGetHost();
  const int32_t can = support::supportPinataMsg_Send_AbilityQuery(avatar, ability, 0u, host);
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, static_cast<uint32_t>(can), at);
  *offset += bits;
}

// A bool unpacked at *offset into `out`.
void UnpackBool(const uint8_t* buffer, uint32_t* out, uint32_t* offset) {
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, out, *offset);
  *offset += bits;
}

// SendToSessionMembers, returning what the original leaves in r3 after it: the last send's answer (0 for a member
// without an address), or `last` when nothing is sent.
uint32_t SendToMembers(uint32_t messageId, const uint8_t* buffer, uint32_t bits, uint32_t last) {
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session == nullptr) {
    return last;
  }
  const int32_t state = platform::online::liveSessionInstGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return last;
  }
  const int32_t count = platform::online::liveSessionInstGetMemberCount(session);
  platform::online::liveSessionMember_s* members = platform::online::liveSessionInstGetMembers(session);
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t member = platform::online::liveSessionInstGetMemberListEntry(session, i);
    platform::online::liveSessionUser_s* user = platform::online::liveSessionMemberGetUser(members, static_cast<int8_t>(member));
    if (user == nullptr || (*platform::online::liveSessionUserGetFlags(user) & 1u) == 0) {
      continue;
    }
    platform::online::liveMsgAddress_s* address = platform::online::liveSessionGroupGetAddress(members, member);
    if (address == nullptr) {
      last = 0;
      continue;
    }
    last = platform::online::liveMsgsOutboxSendEx(0u, 101u, 1u, messageId, 6u, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
  }
  return last;
}

// A live message of an instance's game id alone, sent to every member of the running session.
void SendGameId(avatarInst_s* inst, uint32_t messageId) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, inst);
  SendToSessionMembers(messageId, buffer, kGameIdBits);
  ReleaseDataBuffer(buffer);
}

// The model's blend shapes: every channel of every blend shape group of its scene graph set to 0.
void ClearModelChannels(model::modelInst_s* model) {
  if (model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* set = db::dbModelGetScenegraph(gl::glModelGetDbModel(model));
  const int32_t groups = set->blendShapeListSize;
  if (groups <= 0) {
    return;
  }
  float* weights = model::modelInstGetBlendShapeWeights(model);
  uint32_t channel = 0;
  for (int32_t group = 0; group < groups; ++group) {
    // The group table is read again after every store, as the original does.
    for (int32_t i = 0; i < set->blendShapeList.get()[group].numTargets; ++i) {
      weights[channel] = 0.0f;
      ++channel;
    }
  }
}

}  // namespace

// The tree's pack instances (native only).
netPackInst_s* entityAvatarPinataBifTreeGetCreatePack() {
  return &Packs().create;
}

netPackInst_s* entityAvatarPinataBifTreeGetDOV1Pack() {
  return &Packs().dov1;
}

netPackInst_s* entityAvatarPinataBifTreeGetDOV2Pack() {
  return &Packs().dov2;
}

// What entityAvatarPinataBifTreeInstInitDataTable does (native only): the live create's, version 1's and version 2's
// instances over their entries.
void entityAvatarPinataBifTreeNetSyncInitPacks() {
  BifTreePacks& packs = Packs();
  net::InitPack(&packs.create, platform::online::netPackGetBifTreeEntries(netPackBifTreeEntries::kCreate), kCreateEntries);
  net::InitPack(&packs.dov1, platform::online::netPackGetBifTreeEntries(netPackBifTreeEntries::kDOV1Create), kDOV1Entries);
  net::InitPack(&packs.dov2, platform::online::netPackGetBifTreeEntries(netPackBifTreeEntries::kDOV2Create), kDOV2Entries);
}

// entityAvatarPinataBifTree_meGrowInstantly(tree, msg) (name proposed; message 429 of the tree's handler): the message
// passed on to the bif part, the grown cheat flag set (a tree grown this way counts for no player stats), three
// catalysts counted as added when the message's +16 is set, the juice's meter display closed, the model's blend shapes
// cleared, the anim, matrices and extent rebuilt at once, the cylinder to be set again, a journal entry in just for fun
// mode, then mode 3 (mature). (The original also looks up the active app scene and does nothing with it.)
void entityAvatarPinataBifTree_meGrowInstantly(avatarInst_s* tree, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  model::modelInst_s* model = tree->_model.draw;
  SendMsg(Manager(part), msg);
  part->cheatFlags |= kBifTreeCheatGrown;
  part->numCatalystsAdded = reinterpret_cast<bif::bifMsg_s*>(msg)->arg[0].u != 0 ? 3 : 0;
  JuiceOf(tree)->display.showMeter = 0;
  ui::uiGameAvatarCloseDisplay(nullptr, tree, 0u);
  ClearModelChannels(tree->_model.draw);
  avatar::meUpdateAnim(tree, kAnimStep);
  avatar::avatarAnimBuildAnimation(tree);
  avatar::avatarMtxBuild(tree);
  avatar::avatarExtentUpdateProximitySphereScale(tree);
  gl::glModelSetDoubleBufferedPoseDirty(model);
  part->volume = 0;
  if (player::playerInstGetJustForFunFlag() != 0) {
    support::supportPinataMsg_Send_JournalEntryUnlock(tree->_pinata.tag);
  }
  _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeMature);
}
DETIP_NATIVE(sub_823193D0, entityAvatarPinataBifTree_meGrowInstantly);

// _entityAvatarPinataBifTreeNetSyncPackCreate(inst, buffer, offset): the tree's part of the live create message: two
// flags (permanently happy, boost fertiliser received) in two bits ahead of everything, then for a tree that is sent
// (its net sync not new) its bif parts after room for the tree's pack, its fields (the bits the bif parts took, the
// water level flag, whether it is happy and whether its first growth stage has grown among them), water level and
// lifespan, and whether the host may climb it (abilities 3 and 9).
void _entityAvatarPinataBifTreeNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  netPackInst_s* pack = entityAvatarPinataBifTreeGetCreatePack();
  uint32_t hasLevel = 1;
  uint32_t scratch = 0;
  const bool sent = (avatar->objectInstance._netsync.properties & obj::kNetSyncNew) == 0;
  const uint32_t start = *offset;
  *offset = start + 2u;
  if (sent) {
    const uint32_t bifStart = start + 2u + plant::PackBits(pack);
    *offset = bifStart;
    net::netSyncBifPack(avatar, buffer, offset);
    scratch = *offset - bifStart;
  }
  uint32_t at = start;
  at += PackBool(buffer, tree->isPermanentlyHappy, at);
  at += PackBool(buffer, tree->receivedBoostFertiliser, at);
  if (!sent) {
    return;
  }
  const uint32_t firstStageGrown = (tree->isPastGrowthSpurt != 0 && tree->curGrowthStage == 0) ? 1u : 0u;
  auto to = [&](const void* data, uint32_t index) { platform::online::netPackInstCompressTo(pack, buffer, data, index, at); };
  to(&tree->mode, 0);
  to(&tree->wantedMode, 1);
  to(&tree->prevMode, 2);
  to(&tree->isPastGrowthSpurt, 3);
  to(&tree->curGrowthStage, 4);
  to(&tree->numCatalystsAdded, 5);
  to(&hasLevel, 6);
  to(&scratch, 7);
  scratch = tree->isHappy != 0 ? 1u : 0u;
  to(&scratch, 8);
  to(&tree->maturity, 9);
  to(&tree->value, 10);
  to(&firstStageGrown, 11);
  if (hasLevel != 0) {
    netPackInst_s* levelPack = platform::online::netPackPinataGetLevelPack(kVersionLive);
    const float level = tree->watermeter.level;
    platform::online::netPackInstCompressTo(levelPack, buffer, &level, 0u, *offset);
    *offset += plant::PackBits(levelPack);
  }
  bif::bifLifespanNetSyncCompressTo(&tree->lifespan, buffer, offset);
  PackAbility(avatar, kAbilityClimb, buffer, offset);
  PackAbility(avatar, kAbilityClimb9, buffer, offset);
}
DETIP_NATIVE(sub_82319558, _entityAvatarPinataBifTreeNetSyncPackCreate);

// _entityAvatarPinataBifTreeNetSyncUnpackCreate(obj, params, buffer, offset): the two flags read into params; the rest
// only when the pinata avatar's part says the tree was sent.
void _entityAvatarPinataBifTreeNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataBifTreeCreateParams_s*>(params);
  entityAvatarPinataBifTreeCreatePart_s* part = &create->part;
  netPackInst_s* pack = entityAvatarPinataBifTreeGetCreatePack();
  UnpackBool(buffer, &part->isPermanentlyHappy, offset);
  UnpackBool(buffer, &part->receivedBoostFertiliser, offset);
  if (!HasBif(create)) {
    return;
  }
  auto from = [&](void* data, uint32_t index) { platform::online::netPackInstCompressFrom(pack, buffer, data, index, *offset); };
  from(&part->mode, 0);
  from(&part->wantedMode, 1);
  from(&part->prevMode, 2);
  from(&part->isPastGrowthSpurt, 3);
  from(&part->curGrowthStage, 4);
  from(&part->numCatalystsAdded, 5);
  from(&part->hasLevel, 6);
  from(&part->bifBits, 7);
  from(&part->isHappy, 8);
  from(&part->maturity, 9);
  from(&part->value, 10);
  from(&create->firstStageGrown, 11);
  *offset += plant::PackBits(pack);
  net::netSyncBifUnpack(inst, &create->bif, buffer, offset);
  if (part->hasLevel != 0) {
    netPackInst_s* levelPack = platform::online::netPackPinataGetLevelPack(kVersionLive);
    platform::online::netPackInstCompressFrom(levelPack, buffer, &part->level, 0u, *offset);
    *offset += plant::PackBits(levelPack);
  }
  part->lifespanValid = 1;
  bif::bifLifespanNetSyncCompressFrom(&part->lifespan, buffer, offset);
  UnpackBool(buffer, &create->climb, offset);
  UnpackBool(buffer, &create->climbAbility9, offset);
}
DETIP_NATIVE(sub_82319860, _entityAvatarPinataBifTreeNetSyncUnpackCreate);

// _entityAvatarPinataBifTreeNetSyncExecuteCreate(obj, params): the pinata avatar made, then (in the scene the params
// name) the tree's surfaces and permanently happy flag set; for a tree that was sent also its fields, water level
// (retail quirk: set even when none was sent), lifespan, colour display (its blend over), bif parts, its first growth
// stage's hidden anim speed taken as its anim speed, the growing callout for a tree not past its growth spurt, and its
// climb abilities. Its model's pose is marked dirty. Returns the tree, or null.
obj::objInst_s* _entityAvatarPinataBifTreeNetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<entityAvatarPinataBifTreeCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  app::appScene_s* scene = appSceneGetSceneInState(SceneState(create));
  if (scene == nullptr || made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  const entityAvatarPinataBifTreeCreatePart_s* part = &create->part;
  entityAvatarPinataBifTreeInstSetPreferredSurfaces(avatar);
  tree->isPermanentlyHappy = part->isPermanentlyHappy;
  if (HasBif(create)) {
    tree->mode = part->mode;
    tree->wantedMode = part->wantedMode;
    tree->prevMode = part->prevMode;
    tree->isPastGrowthSpurt = part->isPastGrowthSpurt;
    tree->curGrowthStage = part->curGrowthStage;
    tree->numCatalystsAdded = part->numCatalystsAdded;
    tree->isHappy = part->isHappy;
    tree->maturity = part->maturity;
    tree->value = part->value;
    pinatajuice::pinatajuiceSetBasicValue(JuiceOf(avatar), part->value);
    tree::ExecuteLevelAndLifespan(avatar, part);
    bif::bifColourDisp_s* disp = tree::EnterColourState(tree);
    if (disp != nullptr) {
      disp->blendTimer = 0.0f;
    }
    net::netSyncBifExecute(avatar, &create->bif, scene, tree::BifExecuteFlag(create->pinataavatar));
    if (create->firstStageGrown != 0) {
      auto* trunk = reinterpret_cast<bif::bifPartGroupBranchInst_s*>(tree->collaboration.get());
      const float speed = trunk->hiddenSpeed;
      if (speed > 0.0f) {
        trunk->anim.animCycleDurationScale = speed;
      }
    }
    if (part->isPastGrowthSpurt == 0) {
      // The growing callout runs in the scene of the create, which the avatar holds only while it runs.
      avatar->scene = scene;
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutCreated, nullptr, nullptr, avatar, avatar);
      avatar->scene = nullptr;
    }
    entityAvatarPinataBifTree_meSetClimbAbilities(avatar, create->climb, create->climbAbility9);
  }
  gl::glModelSetDoubleBufferedPoseDirty(avatar->_model.draw);
  return made;
}
DETIP_NATIVE(sub_82319A98, _entityAvatarPinataBifTreeNetSyncExecuteCreate);

// _entityAvatarPinataBifTreeNetSyncGetSizeInBitsCreate(inst): the bits of the tree's create message: two flag bits
// for a tree that is not sent (its net sync new), else the pinata avatar's, the tree's, its bif parts', the water
// level's and the two climb flags.
uint32_t _entityAvatarPinataBifTreeNetSyncGetSizeInBitsCreate(const obj::objInst_s* inst) {
  if ((inst->_netsync.properties & obj::kNetSyncNew) != 0) {
    return 2;
  }
  const uint32_t own = plant::PackBits(entityAvatarPinataBifTreeGetCreatePack());
  const uint32_t bif = net::netSyncBifGetSizeInBits(avatar_support::AsAvatar(inst)) + own + 2u;
  return plant::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersionLive)) + plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersionLive)) + bif + 2u;
}
DETIP_NATIVE(sub_82319CE8, _entityAvatarPinataBifTreeNetSyncGetSizeInBitsCreate);

// _entityAvatarPinataBifTreeNetSyncGetParamsSizeCreate(params): the create params' size, with the bif part's when the
// message has one.
uint32_t _entityAvatarPinataBifTreeNetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataBifTreeCreateParams_s*>(params);
  constexpr uint32_t kBytesBefore = static_cast<uint32_t>(offsetof(entityAvatarPinataBifTreeCreateParams_s, bif));
  if (!HasBif(create)) {
    return kBytesBefore;
  }
  return plant::CreateParamsSize(&create->bif, kBytesBefore);
}
DETIP_NATIVE(sub_82319D70, _entityAvatarPinataBifTreeNetSyncGetParamsSizeCreate);

namespace {

// The update params (16 bytes, the size the class table's shared getter gives): the water level at +12.
struct BifTreeUpdateParams_s {
  uint8_t unknown_00[12];
  float level;
};

static_assert(sizeof(BifTreeUpdateParams_s) == 16);

}  // namespace

// _entityAvatarPinataBifTreeNetSyncPackUpdate(inst, buffer, offset): the water level packed at *offset.
void _entityAvatarPinataBifTreeNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  netPackInst_s* levelPack = platform::online::netPackPinataGetLevelPack(kVersionLive);
  const float level = BifTreeOf(avatar_support::AsAvatar(inst))->watermeter.level;
  platform::online::netPackInstCompressTo(levelPack, buffer, &level, 0u, *offset);
  *offset += plant::PackBits(levelPack);
}
DETIP_NATIVE(sub_82319DB8, _entityAvatarPinataBifTreeNetSyncPackUpdate);

// _entityAvatarPinataBifTreeNetSyncUnpackUpdate(obj, params, buffer, offset): the water level read into params.
void _entityAvatarPinataBifTreeNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netPackInst_s* levelPack = platform::online::netPackPinataGetLevelPack(kVersionLive);
  platform::online::netPackInstCompressFrom(levelPack, buffer, &reinterpret_cast<BifTreeUpdateParams_s*>(params)->level, 0u, *offset);
  *offset += plant::PackBits(levelPack);
}
DETIP_NATIVE(sub_82319E20, _entityAvatarPinataBifTreeNetSyncUnpackUpdate);

// _entityAvatarPinataBifTreeNetSyncExecuteUpdate(inst, params): the tree's water meter set to the sent level. Returns
// the tree.
obj::objInst_s* _entityAvatarPinataBifTreeNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  bif::bifWatermeterSetLevel(&BifTreeOf(avatar_support::AsAvatar(inst))->watermeter, reinterpret_cast<const BifTreeUpdateParams_s*>(params)->level);
  return inst;
}
DETIP_NATIVE(sub_82319E88, _entityAvatarPinataBifTreeNetSyncExecuteUpdate);

// _entityAvatarPinataBifTreeNetSyncGetSizeInBitsUpdate(inst): the bits of the update message: the water level.
uint32_t _entityAvatarPinataBifTreeNetSyncGetSizeInBitsUpdate([[maybe_unused]] const obj::objInst_s* inst) {
  return plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersionLive));
}
DETIP_NATIVE(sub_82319EC0, _entityAvatarPinataBifTreeNetSyncGetSizeInBitsUpdate);

// entityAvatarPinataBifTreeSyncHandleBudFinishedSprouting(inst, msg, offset): a bud of the tree finished sprouting on
// another box: the part (by its uid) told whether it sprouted.
void entityAvatarPinataBifTreeSyncHandleBudFinishedSprouting(avatarInst_s* inst, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint32_t uid = 0;
  uint32_t sprouted = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  netPackInst_s* uidPack = platform::online::netPackPinataGetPack(kPackUid);
  platform::online::netPackInstCompressFrom(uidPack, buffer, &uid, 0u, kGameIdBits);
  net::netPackPinataCompressBoolFrom(buffer, &sprouted, FirstEntryBits(uidPack) + kGameIdBits);
  bif::bifPartInst_s* part = support::supportPinataMsg_Send_GetBifPartByUid(inst, uid);
  support::supportPinataMsg_Send_BifPartBudFinishedSprouting(part, 1u, sprouted);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8231A548, entityAvatarPinataBifTreeSyncHandleBudFinishedSprouting);

// entityAvatarPinataBifPlantNetSyncPackSendKill(plant): a plant or tree killed, sent with its game id (message 164).
void entityAvatarPinataBifPlantNetSyncPackSendKill(avatarInst_s* plant) {
  SendGameId(plant, kMsgKill);
}
DETIP_NATIVE(sub_8230F9D0, entityAvatarPinataBifPlantNetSyncPackSendKill);

// entityAvatarPinataBifTreeNetSyncSendIdOnly(tree) (name proposed): message 165 with the plant's or tree's game id
// alone, sent to the session's members by the host from the plant's and the tree's mode changes.
void entityAvatarPinataBifTreeNetSyncSendIdOnly(avatarInst_s* avatar) {
  SendGameId(avatar, kMsgIdOnly);
}
DETIP_NATIVE(sub_8231A148, entityAvatarPinataBifTreeNetSyncSendIdOnly);

// entityAvatarPinataBifTreeNetSyncHandleMode(tree, msg, offset) (name proposed): a mode sent to the tree: its juice's
// meter display closed, the mode marked as from the net (shouldStartTimer), and set. (The original also looks up the
// active app scene and does nothing with it.)
void entityAvatarPinataBifTreeNetSyncHandleMode(avatarInst_s* tree, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint32_t mode = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackMode), buffer, &mode, 0u, kGameIdBits);
  ReleaseDataBuffer(buffer);
  JuiceOf(tree)->display.showMeter = 0;
  ui::uiGameAvatarCloseDisplay(nullptr, tree, 0u);
  BifTreeOf(tree)->shouldStartTimer = 1;
  _entityAvatarPinataBifTreeInstSetMode(tree, mode);
}
DETIP_NATIVE(sub_8231A048, entityAvatarPinataBifTreeNetSyncHandleMode);

// entityAvatarPinataBifTreeNetSyncHandleImpact(tree, msg, offset): an impact on the tree on another box, given again
// here (in a scene): its kind and strength; kind 7 is a projectile's hit.
void entityAvatarPinataBifTreeNetSyncHandleImpact(avatarInst_s* tree, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (tree->scene.get() == nullptr) {
    return;
  }
  uint32_t strength = 0;
  uint32_t kind = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  netPackInst_s* kindPack = platform::online::netPackPinataGetPack(kPackImpactKind);
  platform::online::netPackInstCompressFrom(kindPack, buffer, &kind, 0u, kGameIdBits);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackImpactStrength), buffer, &strength, 0u, FirstEntryBits(kindPack) + kGameIdBits);
  if (static_cast<int32_t>(kind) == kImpactProjectile) {
    support::supportPinataMsg_Send_ProjectileHit(tree, nullptr, 0u, nullptr, nullptr, strength);
  } else {
    support::supportPinataMsg_Send_Impact(tree, nullptr, nullptr, 0u, kind, strength, 0xFFFFFFFFu, 0u);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8231A290, entityAvatarPinataBifTreeNetSyncHandleImpact);

// entityAvatarPinataBifTreeNetSyncSendImpact(tree, kind, strength): an impact on a plant or tree sent to the session's
// members with its kind and strength. Returns what the original leaves in r3 (see SendToMembers), which the plant's and
// the tree's impact message handlers return.
uint32_t entityAvatarPinataBifTreeNetSyncSendImpact(avatarInst_s* avatar, uint32_t kind, uint32_t a) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  netPackInst_s* kindPack = platform::online::netPackPinataGetPack(kPackImpactKind);
  netPackInst_s* strengthPack = platform::online::netPackPinataGetPack(kPackImpactStrength);
  uint32_t value = kind;
  platform::online::netPackInstCompressTo(kindPack, buffer, &value, 0u, kGameIdBits);
  value = a;
  const uint32_t offset = FirstEntryBits(kindPack) + kGameIdBits;
  platform::online::netPackInstCompressTo(strengthPack, buffer, &value, 0u, offset);
  // The original's r3 after the pack holds the pack's answer, which natively has none: 0.
  const uint32_t result = SendToMembers(kMsgImpact, buffer, FirstEntryBits(strengthPack) + offset, 0u);
  ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_8230FB18, entityAvatarPinataBifTreeNetSyncSendImpact);

// entityAvatarPinataBifTreeNetSyncSendBudDied(tree, bud): a bud of the tree died, sent to the session's members with
// the part's uid.
void entityAvatarPinataBifTreeNetSyncSendBudDied(avatarInst_s* avatar, bif::bifPartInst_s* bud) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  const uint32_t uid = bud->uid;
  netPackInst_s* uidPack = platform::online::netPackPinataGetPack(kPackUid);
  platform::online::netPackInstCompressTo(uidPack, buffer, &uid, 0u, kGameIdBits);
  SendToSessionMembers(kMsgBudDied, buffer, FirstEntryBits(uidPack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8231A620, entityAvatarPinataBifTreeNetSyncSendBudDied);

// entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting(tree, uid, sprouted): a bud of the tree finished sprouting,
// sent to the session's members with the part's uid and whether it sprouted.
void entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting(avatarInst_s* avatar, uint32_t uid, uint32_t a) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  netPackInst_s* uidPack = platform::online::netPackPinataGetPack(kPackUid);
  netPackInst_s* boolPack = platform::online::netPackGetFlagPack();
  uint32_t value = uid;
  platform::online::netPackInstCompressTo(uidPack, buffer, &value, 0u, kGameIdBits);
  const uint32_t offset = FirstEntryBits(uidPack) + kGameIdBits;
  value = a != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(boolPack, buffer, &value, 0u, offset);
  SendToSessionMembers(kMsgBudSprouted, buffer, FirstEntryBits(boolPack) + offset);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8231A398, entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting);

// entityAvatarPinataBifTreeNetSyncSendMode(tree) (name proposed): the tree's mode sent to the session's members
// (message 175), as after an impact; entityAvatarPinataBifTreeNetSyncHandleMode takes it.
void entityAvatarPinataBifTreeNetSyncSendMode(avatarInst_s* tree) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, tree);
  const int32_t mode = BifTreeOf(tree)->mode;
  netPackInst_s* modePack = platform::online::netPackPinataGetPack(kPackMode);
  platform::online::netPackInstCompressTo(modePack, buffer, &mode, 0u, kGameIdBits);
  SendToSessionMembers(kMsgMode, buffer, plant::PackBits(modePack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82319ED0, entityAvatarPinataBifTreeNetSyncSendMode);

// Live 176 (native only, part of the message handler): a bud of the tree died on another box: its uid unpacked (after
// the tree's game id), and the bud found by it is stunted and tells its group.
void entityAvatarPinataBifTreeNetSyncHandleBudDied(avatarInst_s* tree, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint32_t uid = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackUid), buffer, &uid, 0u, kGameIdBits);
  bif::bifPartInst_s* bud = support::supportPinataMsg_Send_GetBifPartByUid(tree, uid);
  bif::bifPartGroupBudInstSetMode(reinterpret_cast<bif::bifPartGroupBudInst_s*>(bud), kBudStunted);
  bif::bifPartGroupSendStuntedMsg(bud);
  ReleaseDataBuffer(buffer);
}

}  // namespace detip::native::entity
