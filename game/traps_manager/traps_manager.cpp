// traps_manager, native: the traps the player sets in the garden and its sub gardens (stage 1 game/traps_manager.cpp):
// the trap list, the lookups by avatar and by position, how many traps the player may have, the baiting, an animal
// walking in, the trap closing on it and its crate sent home, the automatic traps of the sub gardens expiring with a
// catch, the traps left behind when a sub garden ends and made again when it opens, and the serialisers. It also sends
// a catch and a bait removal to the host, handles a catch, a bait removal and the baited traps there, and dispatches
// the traps messages.

#include <algorithm>
#include <bit>
#include <cstring>
#include <optional>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/app/app_trap_areas.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/cursor/cursor_surfacemonitor_types.h"
#include "game/cursor/cursor_types.h"
#include "game/cutscene/cutscene_cursormain.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/game/game.h"
#include "game/garden/garden.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/modding/worlds/world_visitors.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_net.h"
#include "game/ui/ui_system.h"

namespace detip::native::traps {

namespace {

constexpr int32_t kSceneMainGarden = 34;
constexpr int32_t kSceneNone = 29;
constexpr int32_t kBaitPlayerBait = 1658;
constexpr uint32_t kStatHasTraps = 9190;
constexpr uint32_t kStatPlayerBait = 9201;
constexpr int32_t kLevelHost = 9999;  // the guest in the host's garden allows what the highest level does
constexpr uint32_t kModeTicking = 1;
constexpr uint32_t kTrapAlloc = 5;

constexpr float kTrapNear = 5.0f;                               // 0x820E6E90
constexpr float kTrapHalfSize = 17.0f;                          // 0x821611AC
constexpr float kTrapHere = std::bit_cast<float>(0x3FCCCCCDu);  // 1.6, 0x821613F8
constexpr float kTolerance = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1, 0x8215C720
constexpr float kPartsSpeed = std::bit_cast<float>(0x3F333333u);   // 0.7, 0x8204E438
constexpr float kPartsGravity = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x820C92DC
constexpr float kPartsSpin = std::bit_cast<float>(0x3E99999Au);     // 0.3, 0x8210AA10

// The params asset's label, and the node type of a trap.
constexpr const char* kParamsLabel = "trapsmanagerparams";  // 0x82149DD4
constexpr uint32_t kTrapNodeType = 0xFFFFB40F;             // -19441

// What the original reads as a scene's tag is its word at +132 (appScene_s.mode): 1 in the main garden, 9 in a garden
// that takes no crates.
constexpr int32_t kSceneTagMainGarden = 1;
constexpr int32_t kSceneIdGarden = 1;           // the scene id of the main garden on the scene stack
constexpr int32_t kSceneSubGardenFirst = 36;    // the scene id of the first sub garden, by service slot
constexpr int32_t kTagNone = 1;
constexpr int32_t kTagTutorial = 140;           // the tag the trap stat tutorial counts
constexpr int32_t kTrapKindB = 2190;
constexpr int32_t kTrapKindC = 2191;
constexpr uint32_t kCrateKindA = 175;
constexpr uint32_t kCrateKindB = 176;
constexpr uint32_t kCrateKindC = 177;
constexpr int32_t kGardenNoCrates = 9;          // a garden scene tag that takes no crate
constexpr uint32_t kCrateSendLocal = 54;
constexpr uint32_t kCrateSendSession = 55;
constexpr int32_t kClassTrap = 43;
constexpr uint32_t kStatTutorialCaught = 9191;
constexpr uint32_t kStatTutorialClosed = 9192;
constexpr uint32_t kAutoStatTrapped = 31;
constexpr uint32_t kMsgTrapOpened = 712;
constexpr uint32_t kMsgTrapReady = 713;
constexpr uint32_t kMsgTrapClosed = 490;
constexpr uint32_t kPropertyCrateTrapped = 64;  // a crate property bit the trap's crate takes
constexpr uint32_t kNetSyncPropertyLocal = 1;
constexpr uint32_t kObjDefDiggableBackground = 23;

// The explosion a crate or a bait goes up in.
constexpr int32_t kPartsCallout = 21;

// The messages the traps send their avatars: the trap opened on an animal (a position), the crate is ready, and the
// trap closed (a position, the trap avatar, a flag and a scale).
struct trapMsgPos_s {
  obj::objMsg_s header;
  ml::mlVec pos;
};

struct trapMsgClosed_s {
  obj::objMsg_s header;
  ml::mlVec pos;
  Ptr<avatar::avatarInst_s> trap;
  uint32_t flag;
  float scale;
};

trapsManagerWorkspace_s g_workspace;

trapData_s* TrapsBegin() {
  return reinterpret_cast<trapData_s*>(g_workspace.trapList.base.get());
}

trapData_s* TrapsEnd() {
  return reinterpret_cast<trapData_s*>(g_workspace.trapList.top.get());
}

// A trap's avatar released (when it has one) and the trap taken off the list.
void RemoveTrap(trapData_s* trap) {
  if (trap->avatar != nullptr) {
    meMarkDiggableUnderTrap(trap);
  }
  ds::dsList2RemoveBlock(&g_workspace.trapList, trap);
}

// The trap of an avatar, or null.
trapData_s* FindTrapOf(const avatar::avatarInst_s* avatar) {
  for (trapData_s* trap = TrapsBegin(); trap < TrapsEnd(); ++trap) {
    if (trap->avatar == avatar) {
      return trap;
    }
  }
  return nullptr;
}

// The scene id of a scene on the app scene stack, 29 for none.
int32_t SceneIdOf(const app::appScene_s* scene) {
  if (scene != nullptr) {
    for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
      if (unit.scene == scene) {
        return unit.id;
      }
    }
  }
  return kSceneNone;
}

// The diggable surface of a garden scene: its garden's scene's first background when that is a diggable ground
// (object type 23), else null.
diggablesurface::diggablesurfaceInst_s* DiggableSurfaceOf(const app::appScene_s* scene) {
  garden::gardenMain_s* const garden = app::appSceneGetGarden(scene);
  avatar::avatarInst_s* const background = support::supportBackgroundGetFirstBackgroundInst(garden->scene);
  if (background == nullptr || background->objectInstance.defId != kObjDefDiggableBackground) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// Whether the trap stat tutorial runs for the garden player and the tag (read after the query) is the one it counts.
bool IsTutorialTag(const int32_t* tag) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHasTraps, player::playerInstGetCurrentPlayer()) != 0 && *tag == kTagTutorial;
}

// A pest (an animal whose shortest name holds "pest") never walks into or out of a trap by chance.
bool IsPest(int32_t tag) {
  if (support::supportPinataTagClassify(tag) != 0) {
    return false;
  }
  return tags::IsSour(tag);
}

// A roll of 1 to 100 from the global random numbers.
int32_t RollPercent() {
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const float random = ml::mlRndInstStepOneToTwo(seed);
  return static_cast<int32_t>((random - 1.0f) * 100.0f + 1.0f);
}

// The parts of an avatar's model blown apart, when its model has exploding parts.
void ExplodeAvatar(avatar::avatarInst_s* avatar) {
  const db::dbModel_s* const model = avatar->_model.model;
  if (model == nullptr || model->runtime->scenegraph == nullptr || model->runtime->scenegraph->numExtendedJoints == 0) {
    return;
  }
  entity::entityAvatarFxExplodePartsParams_s params;
  entity::entityAvatarFxExplodePartsParamsInit(&params, avatar);
  params.calloutId = kPartsCallout;
  params.speed = kPartsSpeed;
  params.spread = 1.0f;
  params.count = 0;
  params.gravity = kPartsGravity;
  params.spin = kPartsSpin;
  params.avatar.modelScale = avatar->_model.scale.z;
  obj::objFactoryNewInstX(&params.avatar.objParams);
}

// The xuid and gamertag of the user who signed in first, for a crate sent home; with no such user a zero xuid and an
// empty name.
struct Sender {
  uint64_t xuid;
  const char16_t* name;
};

Sender SignedInUser() {
  static const char16_t kNoName[1] = {0};
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) != 0) {
    return {live::liveUserGroupGetUserXuid(user), live::liveUserGroupGetUserName(user)};
  }
  return {0, kNoName};
}

// The crate kind of an automatic trap's kind (175 to 177).
uint32_t CrateKindOf(int32_t trapTag) {
  if (trapTag == kTrapKindB) {
    return kCrateKindB;
  }
  if (trapTag == kTrapKindC) {
    return kCrateKindC;
  }
  return kCrateKindA;
}

// A crate sent from the main garden at once (supportPinataCrateSendInstantly with no accessory, no transmutation and
// no note), by the user given. A crate is saved with its area, so one from a mod's says the area that is like.
void SendCrateInstantly(app::appScene_s* garden, int32_t sceneId, uint32_t kind, int32_t animalTag, uint32_t full, const Sender& sender) {
  support::supportPinataCrateSendInstantly(garden, 0, 0, static_cast<uint32_t>(app::TrapAreaLike(sceneId)), kind, animalTag, full, 1, 0, 1, nullptr, sender.xuid, sender.name, 1, 0, 0, 0);
}

// Whether a trap is in an area a mod added.
bool IsOfMod(const trapData_s& trap) {
  return app::IsModTrapArea(trap.sceneId);
}

// The list without the traps of mods' areas, for as long as this lives. They are moved to its end and it is told to stop before
// them, so the others are saved from where they are: the save numbers a trap by its address, which a copy would not have.
class OwnTrapsOnly {
 public:
  explicit OwnTrapsOnly(ds::dsList2_s& list) : list_(list), top_(list.top), size_(list.listSize) {
    auto* const first = reinterpret_cast<trapData_s*>(list.base.get());
    auto* const end = std::stable_partition(first, first + list.listSize, [](const trapData_s& trap) { return !IsOfMod(trap); });
    list.top = reinterpret_cast<uint8_t*>(end);
    list.listSize = static_cast<uint16_t>(end - first);
  }
  ~OwnTrapsOnly() {
    list_.top = top_;
    list_.listSize = size_;
  }
  OwnTrapsOnly(const OwnTrapsOnly&) = delete;
  OwnTrapsOnly& operator=(const OwnTrapsOnly&) = delete;

 private:
  ds::dsList2_s& list_;
  uint8_t* const top_;
  const uint16_t size_;
};

}  // namespace

trapsManagerWorkspace_s* trapsManagerGetWorkspace() {
  return &g_workspace;
}

// The traps list (trapData_s, the workspace's +96: 0x83D1E010 on the guest), which the game reads inline. Native only.
ds::dsList2_s* trapsManagerGetTraps() {
  return &g_workspace.trapList;
}

// trapsManagerFindTrapAt(pos, sceneId) (name proposed): the first trap of the scene within 5 of pos in x and z (the
// edge included, a NaN only on the far side of z), else null.
trapData_s* trapsManagerFindTrapAt(const ml::mlVec* pos, int32_t sceneId) {
  for (trapData_s* trap = TrapsBegin(); trap < TrapsEnd(); ++trap) {
    if (trap->sceneId != sceneId) {
      continue;
    }
    if (pos->x < trap->pos.x - kTrapNear || pos->x > trap->pos.x + kTrapNear) {
      continue;
    }
    if (pos->z < trap->pos.z - kTrapNear) {
      continue;
    }
    if (!(pos->z > trap->pos.z + kTrapNear)) {
      return trap;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_825AB4B8, trapsManagerFindTrapAt);

// trapsManagerCanTrapBeBaited(avatar): whether the avatar's trap has no bait, no animal walking in and has not been
// triggered. The original reads the trap at address 0 for an avatar without one; natively that is no.
uint32_t trapsManagerCanTrapBeBaited(avatar::avatarInst_s* avatar) {
  const trapData_s* const found = FindTrapOf(avatar);
  if (found == nullptr || found->bait != nullptr || found->animal != nullptr) {
    return 0;
  }
  return found->trapTriggered == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825AB618, trapsManagerCanTrapBeBaited);

// trapsManagerSceneEnded(scene): the traps' mode cleared; when a sub garden scene ends, its traps are left behind (by
// its scene id, or as no scene when it is not on the stack).
void trapsManagerSceneEnded(app::appScene_s* scene) {
  if (g_workspace.mode != 0) {
    g_workspace.mode = 0;
  }
  if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
    return;
  }
  if (scene != nullptr) {
    for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
      if (scene == unit.scene) {
        trapsManager_meLeavingSubGarden(unit.id);
        return;
      }
    }
  }
  trapsManager_meLeavingSubGarden(kSceneNone);
}
DETIP_NATIVE(sub_825ABD58, trapsManagerSceneEnded);

// trapsManager_meLeavingSubGarden(sceneId): every trap of the scene cleared (no avatar, bait or animal walking in, and
// turned into an automatic trap); a triggered trap whose animal escapes (or whose automatic crate is sent now) has its
// bait removed and is taken off the list. The walk keeps the end it started with, less a trap for each one removed.
void trapsManager_meLeavingSubGarden(int32_t sceneId) {
  trapData_s* end = TrapsEnd();
  for (trapData_s* trap = TrapsBegin(); trap < end; ++trap) {
    if (trap->sceneId != sceneId) {
      continue;
    }
    const uint32_t triggered = trap->trapTriggered;
    trap->bait = nullptr;
    trap->avatar = nullptr;
    trap->animal = nullptr;
    trap->autoTick = 1;
    if (triggered == 0) {
      continue;
    }
    if (trap->animalEscape == 0 && meSendBackAutoTrapCrate(trap) == 0) {
      continue;
    }
    trapsManagerBaitRemovedFromScene(trap);
    RemoveTrap(trap);
    --trap;
    --end;
  }
}
DETIP_NATIVE(sub_825ABDF8, trapsManager_meLeavingSubGarden);

// trapsManagerGetMaxTraps() (name proposed): the traps the garden's player may set by its level, from the allowance
// table; the guest in the host's garden counts as the highest level. 0 without a player.
uint32_t trapsManagerGetMaxTraps() {
  const player::playerInstWorkspace_s* const players = player::playerGetWorkspace();
  player::playerInst_s* const guest = players->tutorialPlayer;
  const uint32_t justForFun = players->justForFunFlag;
  player::playerInst_s* player;
  if ((players->tutorialFlag != 0 || justForFun != 0) && guest != nullptr) {
    player = guest;
  } else {
    player = players->localPlayer;
  }
  if (player == nullptr) {
    return 0;
  }
  int32_t level;
  if (justForFun != 0 && player == guest) {
    level = kLevelHost;
  } else {
    level = static_cast<int32_t>(player->level);
  }
  uint32_t allowed = 0;
  const auto* const end = reinterpret_cast<const trapsManagerAllowance_s*>(g_workspace.allowance.top.get());
  for (const auto* entry = reinterpret_cast<const trapsManagerAllowance_s*>(g_workspace.allowance.base.get()); entry < end; ++entry) {
    if (!(level < entry->level)) {
      allowed = entry->traps;
    }
  }
  return allowed;
}
DETIP_NATIVE(sub_825ABEB8, trapsManagerGetMaxTraps);

// trapsManagerGetNumberOfTrapsThatCanBeCreated(sceneId): how many more traps may be set (never below 0): in the main
// garden with the trap stat, one trap there at most; else the allowance less the traps in use.
uint32_t trapsManagerGetNumberOfTrapsThatCanBeCreated(uint32_t sceneId) {
  int32_t left;
  if (static_cast<int32_t>(sceneId) == kSceneMainGarden && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHasTraps, player::playerInstGetCurrentPlayer()) != 0) {
    int32_t count = 0;
    for (const trapData_s* trap = TrapsBegin(); trap < TrapsEnd(); ++trap) {
      if (trap->sceneId == kSceneMainGarden) {
        ++count;
      }
    }
    left = 1 - count;
  } else {
    left = static_cast<int32_t>(trapsManagerGetMaxTraps() - static_cast<uint32_t>(g_workspace.trapList.listSize));
  }
  return left < 0 ? 0u : static_cast<uint32_t>(left);
}
DETIP_NATIVE(sub_825ABF58, trapsManagerGetNumberOfTrapsThatCanBeCreated);

// trapsManagerIsTrapHere(sceneId, pos) (name proposed): 1.6 when a trap of the scene lies strictly within 17 of pos in
// x and z, else 0.
float trapsManagerIsTrapHere(int32_t sceneId, const ml::mlVec* pos) {
  for (const trapData_s* trap = TrapsBegin(); trap < TrapsEnd(); ++trap) {
    if (trap->sceneId != sceneId) {
      continue;
    }
    if (!(pos->x > trap->pos.x - kTrapHalfSize) || !(pos->x < trap->pos.x + kTrapHalfSize)) {
      continue;
    }
    if (!(pos->z > trap->pos.z - kTrapHalfSize)) {
      continue;
    }
    if (pos->z < trap->pos.z + kTrapHalfSize) {
      return kTrapHere;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_825AC020, trapsManagerIsTrapHere);

// meRemoveTrapData(trap): the trap's bait removed, its avatar released and the trap taken off the list.
void meRemoveTrapData(trapData_s* trap) {
  trapsManagerBaitRemovedFromScene(trap);
  RemoveTrap(trap);
}
DETIP_NATIVE(sub_825AC648, meRemoveTrapData);

// trapsManagerBaitRemovedFromScene(trap): a trap holding the player's bait (1658, with the trap stat) gives it back to
// the player's bag; the trap's bait tag goes back to none and its bait to null.
void trapsManagerBaitRemovedFromScene(trapData_s* trap) {
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHasTraps, player::playerInstGetCurrentPlayer()) != 0 && trap->baitTag == kBaitPlayerBait) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatPlayerBait, 0);
    support::supportPinataMsg_Send_CursorRefreshBagDisplay();
  }
  trap->baitTag = kTagNone;
  trap->bait = nullptr;
}
DETIP_NATIVE(sub_825AC6A0, trapsManagerBaitRemovedFromScene);

// trapsManagerIsTrapOverlapping(trap, pos, radius) (name proposed): whether a circle of radius at pos overlaps the
// trap's square (17 either side of it in x and z); a NaN never overlaps.
int32_t trapsManagerIsTrapOverlapping(const trapData_s* trap, const ml::mlVec* pos, float radius) {
  if (!(pos->x + radius > trap->pos.x - kTrapHalfSize) || !(pos->x - radius < trap->pos.x + kTrapHalfSize)) {
    return 0;
  }
  if (!(pos->z + radius > trap->pos.z - kTrapHalfSize)) {
    return 0;
  }
  return pos->z - radius < trap->pos.z + kTrapHalfSize ? 1 : 0;
}
DETIP_NATIVE(sub_825ACF28, trapsManagerIsTrapOverlapping);

// trapsManagerInit(): the workspace set up from the trapsmanagerparams asset: the trap allowance table (five entries),
// the tutorial scarab time out (given in minutes), the trap chance, the expiry range, catch chance and bait bonus of
// the automatic traps, the escape and auto trap tables, and an empty trap list.
void trapsManagerInit() {
  uint8_t aid[8];
  g_workspace.initialised = 1;
  game::gameAssetRefGetAid(kParamsLabel, aid);
  const auto* const params = static_cast<const trapsManagerParams_s*>(asset::assetManOpen_821D1CD0(aid));
  ds::dsList2ConstructX(&g_workspace.allowance, static_cast<int32_t>(sizeof(trapsManagerAllowance_s)), kTrapsAllowanceCount, 0);
  for (uint32_t index = 0; index < kTrapsAllowanceCount; ++index) {
    auto* const entry = static_cast<trapsManagerAllowance_s*>(ds::dsList2Insert(&g_workspace.allowance));
    *entry = params->allowance[index];
  }
  g_workspace.tutorialScarabTimeOut = params->scarabTimeOut * 60.0f;
  g_workspace.tutorialScarabTimer = 0.0f;
  g_workspace.trapChance = params->trapChance;
  g_workspace.expiryTimeMin = params->expiryTimeMin;
  g_workspace.expiryTimeMax = params->expiryTimeMax;
  g_workspace.expiryCatchChance = params->expiryCatchChance;
  g_workspace.baitBonus = params->baitBonus;
  trapsManagerEscapeTableInit(params->escapeTableAid.c_str(), &g_workspace.escapeTable);
  trapsManagerAutoTrapTableInit(params->autoTrapTableAid.c_str(), &g_workspace.autoTrapTable);
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
  ds::dsList2ConstructX(&g_workspace.trapList, static_cast<int32_t>(sizeof(trapData_s)), kTrapAlloc, 0);
}
DETIP_NATIVE(sub_825AB070, trapsManagerInit);

// trapsManagerTick(): every trap ticked while the traps tick (mode 1) and the top garden scene is the main garden
// (its tag 1), then the tutorial scarab timer counted down to 0 by the frame's seconds.
void trapsManagerTick() {
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (g_workspace.initialised == 0 || scene == nullptr) {
    return;
  }
  if (g_workspace.mode == static_cast<int32_t>(kModeTicking) && scene->mode == kSceneTagMainGarden) {
    for (uint8_t* trap = g_workspace.trapList.base; trap < g_workspace.trapList.top.get(); trap += g_workspace.trapList.blockSize) {
      meTrapTick(reinterpret_cast<trapData_s*>(trap), 0);
    }
  }
  const float timer = g_workspace.tutorialScarabTimer;
  if (timer > 0.0f) {
    const float left = timer - app::appGetDeltaTick();
    g_workspace.tutorialScarabTimer = left;
    if (!(left > 0.0f)) {
      g_workspace.tutorialScarabTimer = 0.0f;
    }
  }
}
DETIP_NATIVE(sub_825AB1E8, trapsManagerTick);

// trapsManagerAddTrap(avatar): a trap made for a trap avatar the player set, unless it has one: its tag, its scene id,
// the avatar's position and rotation, no bait or animal, and a random expiry time; its square is marked on the
// diggable surface. The count of traps that can still be made is asked and not used, as the original does.
void trapsManagerAddTrap(avatar::avatarInst_s* avatar) {
  const int32_t sceneId = SceneIdOf(avatar->scene);
  if (FindTrapOf(avatar) != nullptr) {
    return;
  }
  trapsManagerGetNumberOfTrapsThatCanBeCreated(static_cast<uint32_t>(sceneId));
  auto* const trap = static_cast<trapData_s*>(ds::dsList2Insert(&g_workspace.trapList));
  trap->trapTag = avatar->_pinata.tag;
  trap->avatar = avatar;
  trap->trapTriggered = 0;
  trap->crate = nullptr;
  trap->sceneId = SceneIdOf(avatar->scene);
  avatar::avatarPosGet(avatar, &trap->pos);
  avatar::avatarRotGetPYR(avatar, &trap->rot);
  trap->bait = nullptr;
  trap->animal = nullptr;
  trap->baitTag = kTagNone;
  trap->animalTag = kTagNone;
  trap->animalTrapped = 0;
  trap->baitLife = 0.0f;
  trap->animalEscape = 0;
  trap->expiryTimer = meIsTrapAvatarInList();
  trap->autoTick = 0;
  trap->expiryProcessed = 0;
  meMarkDiggableUnderTrap(trap);
}
DETIP_NATIVE(sub_825AB2B0, trapsManagerAddTrap);

// trapsManagerCreateTrapData(trapTag, baitTag, pos, rot, sceneId) (name proposed; IDA: trapsManagerRemoveTrap): a trap
// with no avatar made from its parts, as a trap sent by another machine is. The count of traps that can still be made
// is asked and not used, as the original does.
trapData_s* trapsManagerCreateTrapData(int32_t trapTag, int32_t baitTag, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t sceneId) {
  trapsManagerGetNumberOfTrapsThatCanBeCreated(static_cast<uint32_t>(sceneId));
  auto* const trap = static_cast<trapData_s*>(ds::dsList2Insert(&g_workspace.trapList));
  trap->trapTag = trapTag;
  trap->avatar = nullptr;
  trap->trapTriggered = 0;
  trap->crate = nullptr;
  trap->sceneId = sceneId;
  trap->pos = *pos;
  trap->rot = *rot;
  trap->baitTag = baitTag;
  trap->baitLife = 0.0f;
  trap->bait = nullptr;
  trap->animalTag = kTagNone;
  trap->animal = nullptr;
  trap->animalTrapped = 0;
  trap->animalEscape = 0;
  trap->expiryTimer = meIsTrapAvatarInList();
  trap->autoTick = 0;
  trap->expiryProcessed = 0;
  return trap;
}
DETIP_NATIVE(sub_825AB3F0, trapsManagerCreateTrapData);

// trapsManagerBaitTrap(avatar, bait): the bait put in the avatar's trap with a life of 5; the player's own bait (1658,
// with the trap stat) is taken from the bag. The original writes the trap at address 0 for an avatar without one;
// natively nothing happens then.
void trapsManagerBaitTrap(avatar::avatarInst_s* avatar, avatar::avatarInst_s* bait) {
  trapData_s* const trap = FindTrapOf(avatar);
  if (trap == nullptr) {
    return;
  }
  trap->bait = bait;
  trap->baitTag = bait->_pinata.tag;
  trap->baitLife = kTrapNear;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHasTraps, player::playerInstGetCurrentPlayer()) != 0 && trap->baitTag == kBaitPlayerBait) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatPlayerBait, 1);
    support::supportPinataMsg_Send_CursorRefreshBagDisplay();
  }
}
DETIP_NATIVE(sub_825AB540, trapsManagerBaitTrap);

// trapsManagerAnimalWalksIn(avatar, animal) (name proposed): the avatar's trap is triggered by the animal (or by
// nothing): an animal available for interaction may be trapped, and a trapped one may escape. An animal walking in
// that is not trapped is scared off. Whether it is trapped.
uint32_t trapsManagerAnimalWalksIn(avatar::avatarInst_s* avatar, avatar::avatarInst_s* animal) {
  trapData_s* const trap = FindTrapOf(avatar);
  trap->trapTriggered = 1;
  if (animal == nullptr) {
    trap->animalEscape = 0;
    trap->animalTrapped = 0;
  } else {
    uint32_t trapped = 0;
    if (animal->_pinata.tagClass == 0 && support::supportPinataMsg_Send_IsAvailableForInteraction(animal) != 0) {
      trapped = static_cast<uint32_t>(trapsManagerWillAnimalBeTrapped(animal));
    }
    trap->animalTrapped = trapped;
    trap->animalEscape = trapped != 0 && trapsManagerCanAnimalEscape(avatar, animal) != 0 ? 1u : 0u;
  }
  if (trap->animalTrapped == 0 && trap->animal != nullptr) {
    support::supportPinataMsg_Send_SetScared(trap->animal, &trap->pos, trap->avatar, 1, 1.0f);
  }
  return trap->animalTrapped;
}
DETIP_NATIVE(sub_825AB680, trapsManagerAnimalWalksIn);

// trapsManagerTrapClosing(avatar): the avatar's trap closes. A trapped animal is told (message 712, with the trap's
// position) and counted in the auto stats; an animal walking in that is not trapped keeps the trap open while it still
// overlaps the trap (0). The bait is blown apart and removed, and the scene is told the trap closed (message 490).
int32_t trapsManagerTrapClosing(avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  trapData_s* const trap = FindTrapOf(avatar);
  if (trap->animalTrapped == 0) {
    if (trap->animal != nullptr) {
      avatar::avatarPosGet(trap->animal, &pos);
      const actor::actorBodyInst_s* const body = actor::ActorOf(trap->animal.get())->body;
      const float radius = body->actor->scale.z * body->radius;
      if (trapsManagerIsTrapOverlapping(trap, &pos, radius) != 0) {
        return 0;
      }
    }
  } else {
    avatar::avatarInst_s* const animal = trap->animal;
    trapMsgPos_s msg;
    obj::objMsgInit(&msg.header, kMsgTrapOpened);
    msg.pos = trap->pos;
    obj::objInstSendMsg(&animal->objectInstance, &msg.header);
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatTrapped, trap->animalTag, 1);
    if (IsTutorialTag(&trap->animalTag)) {
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatTutorialClosed, 1);
    }
  }
  if (trap->bait != nullptr) {
    avatar::avatarPosGet(trap->bait, &pos);
    ExplodeAvatar(trap->bait);
    scene::sceneAvatarRemoveInstX(trap->bait);
    trapsManagerBaitRemovedFromScene(trap);
    if (live::liveSessionInstIsClient(0) != 0) {
      trapsManagerNetSendBaitRemoved(trap->avatar, nullptr);
    }
  }
  avatar::avatarInst_s* const trapAvatar = trap->avatar;
  trapMsgClosed_s closed;
  app::appScene_s* const scene = trapAvatar->scene;
  obj::objMsgInit(&closed.header, kMsgTrapClosed);
  closed.pos = trap->pos;
  closed.trap = trapAvatar;
  closed.flag = 1;
  closed.scale = 1.0f;
  scene::sceneObjMsgSendToAllInScene(scene, &closed.header);
  return 1;
}
DETIP_NATIVE(sub_825AB788, trapsManagerTrapClosing);

// trapsManagerTrapReadyToBeSent(avatar, waiting, force): with nothing waiting and the animal not escaping (or forced),
// the trap is sent home (its crate, or the automatic crate of a trap its garden left), the host is told, the trap avatar
// removed and the tutorial counts a trapped Pinarctic; 1. Otherwise a crate is made at the trap, the animal is told it
// is ready (message 713) and the host is told; 0.
int32_t trapsManagerTrapReadyToBeSent(avatar::avatarInst_s* avatar, uint32_t waiting, uint32_t force) {
  trapData_s* const trap = FindTrapOf(avatar);
  if (waiting == 0 && (trap->animalEscape == 0 || force != 0)) {
    const uint32_t autoTick = trap->autoTick;
    trap->animalEscape = 0;
    if (autoTick == 0) {
      meSendBackACrate(trap);
    } else {
      meSendBackAutoTrapCrate(trap);
    }
    if (live::liveSessionInstIsClient(0) != 0) {
      trapsManagerNetSendTrapCatch(trap->trapTag, trap->animalTag, trap->sceneId, &trap->pos, 0);
    }
    scene::sceneAvatarRemoveInstX(trap->avatar);
    if (IsTutorialTag(&trap->animalTag) && trap->animalTrapped != 0) {
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatTutorialCaught, 1);
    }
    return 1;
  }
  avatar::avatarInst_s* const crate = support::supportPinataCrateCreateRegular(garden::gardenMainGetTopMostGardenScene(), trap->trapTag);
  trap->crate = crate;
  avatar::avatarPosSet(crate, &trap->pos);
  avatar::avatarInst_s* const animal = trap->animal;
  if (animal != nullptr) {
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, kMsgTrapReady);
    obj::objInstSendMsg(&animal->objectInstance, &msg);
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    trapsManagerNetSendTrapCatch(trap->trapTag, kTagNone, trap->sceneId, &trap->pos, 1);
  }
  return 0;
}
DETIP_NATIVE(sub_825ABA18, trapsManagerTrapReadyToBeSent);

// trapsManagerReCreateTrapsInScene(scene): the traps of the scene made again as it opens: the trap avatar (when the
// garden budget allows a trap of its tag) set on the diggable surface, then its bait (when there is one the budget
// allows).
void trapsManagerReCreateTrapsInScene(app::appScene_s* scene) {
  const int32_t sceneId = SceneIdOf(scene);
  trapData_s* const first = TrapsBegin();
  trapData_s* const end = TrapsEnd();
  if (!(first < end)) {
    return;
  }
  for (trapData_s* trap = first; trap < end; ++trap) {
    if (trap->sceneId != sceneId) {
      continue;
    }
    if (garden::gardenBudgetGetIsTagAvailable(trap->trapTag, kClassTrap) != 0) {
      trap->pos.y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(DiggableSurfaceOf(scene), &trap->pos);
      trap->avatar = spawn::spawn_supportPinataCreateGeneral(scene, &trap->pos, &trap->rot, 1.0f, trap->trapTag, 0.0f, nullptr);
      trap->autoTick = 0;
    }
    const int32_t baitTag = trap->baitTag;
    if (baitTag == kTagNone) {
      continue;
    }
    if (garden::gardenBudgetGetIsTagAvailable(baitTag, support::supportPinataTagClassify(baitTag)) == 0) {
      continue;
    }
    avatar::avatarInst_s* const bait = spawn::spawn_supportPinataCreateGeneral(scene, &trap->pos, nullptr, 1.0f, trap->baitTag, 0.0f, nullptr);
    trap->bait = bait;
    support::supportPinataAvatarPlaceApplyDefaults(bait, scene);
  }
}
DETIP_NATIVE(sub_825ABBC0, trapsManagerReCreateTrapsInScene);

// trapsManager_Serialise(stream, workspace): the workspace's flags, the tutorial scarab timers and the trap list; a
// read leaves the traps of the main garden (34) and its neighbour (33) behind, as their scenes are not open yet.
// Natively the traps of a mod's area are left out of a save, whose mods' part has them (modding/worlds/world_traps.h).
int32_t trapsManager_Serialise(serialise::serialiseStream_s* stream, trapsManagerWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(trapsManagerWorkspace_s)));
  serialise::RWBool(stream, &workspace->initialised, "initialised");
  serialise::RWInt(stream, &workspace->mode, "mode");
  serialise::RWFloat(stream, &workspace->tutorialScarabTimeOut, "tutorialScarabTimeOut");
  serialise::RWFloat(stream, &workspace->tutorialScarabTimer, "tutorialScarabTimer");
  ds::dsList2_s* const list = &workspace->trapList;
  std::optional<OwnTrapsOnly> ownOnly;
  if (stream->streamType != serialise::kStreamRead) {
    ownOnly.emplace(*list);
  }
  for (uint8_t* trap = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(trapData_s)), "trapList"); trap != nullptr; trap = ds::dsList2SerialiseLoopX(stream, list, trap)) {
    serialise::RWStructure(stream, reinterpret_cast<trapData_s*>(trap), "trapList", kTrapNodeType, 1, trapData_Serialise);
  }
  ownOnly.reset();
  if (stream->streamType == serialise::kStreamRead) {
    trapsManager_meLeavingSubGarden(kSceneMainGarden);
    trapsManager_meLeavingSubGarden(net::kSceneIdNeighbour);
  }
  return 1;
}
DETIP_NATIVE(sub_825AC0B8, trapsManager_Serialise);

// meTrapTick(trap, a): on a client, only the traps of its own scene tick. An automatic trap counts its expiry timer
// down by the frame's seconds and is processed once it runs out. A set trap's bait loses life as the trap avatar steps
// (never below 0); once its crate is in a scene the crate is blown apart and the trap and crate avatars removed.
void meTrapTick(trapData_s* trap, uint32_t unused) {
  if (live::liveSessionInstIsClient(0) != 0) {
    const int32_t slot = static_cast<int32_t>(support::supportPinataService_meGetLocalSlot());
    int32_t sceneId;
    if (slot >= 0 && slot < 9) {
      sceneId = slot + kSceneSubGardenFirst;
    } else if (slot < 12) {
      sceneId = (slot != 10 ? 1 : 0) + net::kSceneIdNeighbour;
    } else {
      sceneId = 0;
    }
    if (trap->sceneId != sceneId) {
      return;
    }
  }
  if (trap->autoTick != 0) {
    if (trap->expiryTimer > 0.0f) {
      trap->expiryTimer -= app::appGetDeltaTick();
    }
    if (!(trap->expiryTimer > 0.0f)) {
      meProcessExpiredTrap(trap);
    }
    return;
  }
  avatar::avatarInst_s* const avatar = trap->avatar;
  if (avatar != nullptr && trap->bait != nullptr && static_cast<const pinatajuice::pinatajuiceInst_s*>(trap->bait->_teamData.get())->owner == 0 && std::bit_cast<uint32_t>(trap->baitLife) != 0) {
    const float life = trap->baitLife - avatar->_timer.secs;
    trap->baitLife = -life >= 0.0f ? 0.0f : life;
  }
  avatar::avatarInst_s* const crate = trap->crate;
  if (crate == nullptr || crate->scene == nullptr) {
    return;
  }
  ExplodeAvatar(crate);
  scene::sceneAvatarRemoveInstX(trap->avatar);
  scene::sceneAvatarRemoveInstX(trap->crate);
}
DETIP_NATIVE(sub_825AC2F8, meTrapTick);

// meProcessExpiredTrap(trap): an automatic trap whose time ran out, while its scene is not open: by the catch chance it
// catches a pinata of the auto trap table (and its crate is sent home and the trap removed), else it waits a new random
// expiry time.
void meProcessExpiredTrap(trapData_s* trap) {
  if (trap->expiryProcessed != 0) {
    return;
  }
  if (app::appSceneGetSceneById(trap->sceneId) != nullptr) {
    return;
  }
  if (RollPercent() > cheats::cheatsExpiredTrapChance(g_workspace.expiryCatchChance)) {  // native only: the cheat Always Trap Pinatas (game/cheats)
    trap->expiryTimer = meIsTrapAvatarInList();
    return;
  }
  const std::optional<int32_t> visitor = modding::worlds::VisitorForTrap(trap->sceneId, trap->baitTag);  // native only: a mod's world says who comes
  const int32_t caught = visitor ? *visitor : trapsManagerAutoTrapTableCatchMeAnAnimal(&g_workspace.autoTrapTable, app::TrapAreaLike(trap->sceneId), trap->trapTag, trap->baitTag);
  trap->animalTag = caught;
  trap->trapTriggered = 1;
  trap->animalTrapped = 1;
  trap->animalEscape = 0;
  trapsManagerBaitRemovedFromScene(trap);
  const uint32_t autoTick = trap->autoTick;
  trap->baitTag = kTagNone;
  trap->bait = nullptr;
  if (autoTick == 0) {
    meSendBackACrate(trap);
  } else {
    meSendBackAutoTrapCrate(trap);
  }
  meRemoveTrapData(trap);
}
DETIP_NATIVE(sub_825AC4F0, meProcessExpiredTrap);

// trapsManagerWillAnimalBeTrapped(animal) (name proposed): whether an animal walking in is trapped: always for the
// tutorial's Pinarctic and for pests, else by the trap chance.
int32_t trapsManagerWillAnimalBeTrapped(avatar::avatarInst_s* animal) {
  if (cheats::cheatsAlwaysTrap()) {  // native only: the cheat Always Trap Pinatas (game/cheats)
    return 1;
  }
  if (IsTutorialTag(&animal->_pinata.tag) || IsPest(animal->_pinata.tag)) {
    return 1;
  }
  return RollPercent() <= g_workspace.trapChance ? 1 : 0;
}
DETIP_NATIVE(sub_825AC738, trapsManagerWillAnimalBeTrapped);

// trapsManagerCanAnimalEscape(trapAvatar, animal): whether a trapped animal gets away: never the tutorial's Pinarctic
// or a pest, else by the escape table.
int32_t trapsManagerCanAnimalEscape(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* animal) {
  if (cheats::cheatsAlwaysTrap()) {  // native only: the cheat Always Trap Pinatas (game/cheats)
    return 0;
  }
  if (IsTutorialTag(&animal->_pinata.tag) || IsPest(animal->_pinata.tag)) {
    return 0;
  }
  return trapsManagerEscapeTableCanThisAnimalEscapeFromTrap(&g_workspace.escapeTable, animal, trapAvatar);
}
DETIP_NATIVE(sub_825AC880, trapsManagerCanAnimalEscape);

// meSendBackACrate(trap): the crate of a trap made in the top garden scene at the trap and sent home, holding the
// trapped animal (on the host), by the user who signed in first; a client removes the animal and the bait. 1.
int32_t meSendBackACrate(trapData_s* trap) {
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  avatar::avatarInst_s* const crate = support::supportPinataCrateCreateRegular(scene, trap->trapTag);
  obj::objNetSyncInst_s& netsync = crate->objectInstance._netsync;
  netsync.properties |= kNetSyncPropertyLocal;
  netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&crate->objectInstance);
  entity::entityAvatarPinataCrateInst_s* const crateInst = entity::CrateOf(crate);
  crateInst->properties |= kPropertyCrateTrapped;
  avatar::avatarPosSet(crate, &trap->pos);
  crateInst->sceneId = app::TrapAreaLike(SceneIdOf(scene));
  if (live::liveSessionInstIsClient(0) == 0 && trap->animalTrapped != 0) {
    modding::variants::VariantCaught(trap->animal);  // native only
    entity::entityAvatarPinataCrateStorageAdd(crate, trap->animal, nullptr, 0);
  }
  uint32_t kind = kCrateSendSession;
  live::liveSessionInst_s* const session = live::liveSessionsGetCurrent();
  if (session != nullptr && live::liveSessionInstGetMode(session) != 0 && live::liveSessionInstGetHosting(session) == 0) {
    kind = kCrateSendLocal;
  }
  const Sender sender = SignedInUser();
  entity::entityAvatarPinataCrateInstSend(crate, sender.xuid, sender.name, kind);
  if (live::liveSessionInstIsClient(0) != 0) {
    if (trap->animal != nullptr) {
      scene::sceneAvatarRemoveInstX(trap->animal);
      trap->animal = nullptr;
    }
    if (trap->bait != nullptr) {
      scene::sceneAvatarRemoveInstX(trap->bait);
      trap->bait = nullptr;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_825AC958, meSendBackACrate);

// meSendBackAutoTrapCrate(trap) (name proposed): the crate of an automatic trap (its kind by the trap's: 175 to 177)
// sent home at once from the main garden, full when it caught a pinata, by the user who signed in first; a client
// tells the host instead. 0 when the main garden takes no crates (its tag 9), else 1.
int32_t meSendBackAutoTrapCrate(trapData_s* trap) {
  app::appScene_s* const garden = app::appSceneGetSceneById(kSceneIdGarden);
  const int32_t trapTag = trap->trapTag;
  const uint32_t kind = CrateKindOf(trapTag);
  const bool gone = !modding::worlds::VisitorComes(trap->sceneId, trap->animalTag).value_or(true);  // native only: the garden has had all it may have of a visitor of a mod's world
  const int32_t animalTag = gone ? kTagNone : trap->animalTag;
  if (garden->mode == kGardenNoCrates) {
    return 0;
  }
  const uint32_t full = animalTag == kTagNone ? 0u : 1u;
  const modding::variants::VariantForCrate variant(modding::worlds::VisitorVariant(trap->sceneId, animalTag));  // native only: what a visitor of a mod's world is
  if (live::liveSessionInstIsClient(0) != 0) {
    trapsManagerNetSendTrapCatch(trapTag, animalTag, trap->sceneId, &trap->pos, 0);
    return 1;
  }
  SendCrateInstantly(garden, trap->sceneId, kind, animalTag, full, SignedInUser());
  return 1;
}
DETIP_NATIVE(sub_825ACB00, meSendBackAutoTrapCrate);

// meIsTrapAvatarInList() (the IDA name does not fit what it does): a random expiry time for an automatic trap, a whole
// number of seconds from the workspace's range (its minimum to its maximum, both taken toward zero).
float meIsTrapAvatarInList() {
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const int32_t low = static_cast<int32_t>(g_workspace.expiryTimeMin);
  const int32_t high = static_cast<int32_t>(g_workspace.expiryTimeMax + 1.0f);
  const float random = ml::mlRndInstStepOneToTwo(seed);
  const float span = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(high) - static_cast<uint32_t>(low)));
  const int32_t picked = static_cast<int32_t>(span * (random - 1.0f) + static_cast<float>(low));
  return static_cast<float>(picked);
}
DETIP_NATIVE(sub_825ACCE0, meIsTrapAvatarInList);

// meMarkDiggableUnderTrap(trap) (name proposed): the surface monitor of each player's cursor whose area the trap's square
// (17 either side of it) overlaps on the diggable surface grid is marked changed.
void meMarkDiggableUnderTrap(const trapData_s* trap) {
  app::appScene_s* const scene = trap->avatar->scene;
  const float minX = trap->pos.x - kTrapHalfSize;
  const float minZ = trap->pos.z - kTrapHalfSize;
  const float maxX = trap->pos.x + kTrapHalfSize;
  const float maxZ = trap->pos.z + kTrapHalfSize;
  const diggablesurface::diggablesurfaceInst_s* const surface = DiggableSurfaceOf(scene);
  int32_t lowX = 0;
  int32_t lowZ = 0;
  int32_t highX = 0;
  int32_t highZ = 0;
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, static_cast<int32_t>(minX), static_cast<int32_t>(minZ), &lowX, &lowZ);
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, static_cast<int32_t>(maxX), static_cast<int32_t>(maxZ), &highX, &highZ);
  for (uint32_t player = 0; player <= 1; ++player) {
    cursor::cursorMain_s* const cursors = cursor::cursorMainGetWorkspace(scene);
    cursor::cursorInst_s* const cursor = player == 0 ? cursors->main.get() : cursors->couch.get();
    if (cursor == nullptr) {
      continue;
    }
    cursor::cursorSurfaceMonitor_s* const area = cursor->surfaceMonitor;
    if (lowX < area->highX && lowZ < area->highZ && highX > area->lowX && highZ > area->lowZ) {
      area->changed = 1;
    }
  }
}
DETIP_NATIVE(sub_825ACDC8, meMarkDiggableUnderTrap);

// trapData_Serialise(stream, trap): a trap's fields. The results of the tags and the scene id are not kept as the
// stream's success, as the other fields' are (as the original does).
int32_t trapData_Serialise(serialise::serialiseStream_s* stream, trapData_s* trap) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(trapData_s)));
  serialise::RWTagLeaveSuccess(stream, &trap->trapTag, "trapTag");
  serialise::RWBool(stream, &trap->trapTriggered, "trapTriggered");
  serialise::RWIntLeaveSuccess(stream, &trap->sceneId, "sceneId");
  serialise::RWStructure(stream, &trap->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &trap->rot, "rot", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  serialise::RWTagLeaveSuccess(stream, &trap->baitTag, "baitTag");
  serialise::RWTagLeaveSuccess(stream, &trap->animalTag, "animalTag");
  serialise::RWBool(stream, &trap->animalTrapped, "animalTrapped");
  serialise::RWBool(stream, &trap->animalEscape, "animalEscape");
  serialise::RWFloat(stream, &trap->expiryTimer, "expiryTimer");
  serialise::RWBool(stream, &trap->autoTick, "autoTick");
  serialise::RWBool(stream, &trap->expiryProcessed, "expiryProcessed");
  return 1;
}
DETIP_NATIVE(sub_825ACF90, trapData_Serialise);

// trapsManagerNetSendTrapCatch(trapTag, animalTag, sceneId, pos, ready) (name proposed): a catch of a trap sent to the
// host (message 381): the tags, whether its scene id is 33, the x and z of pos and whether it is ready to send.
void trapsManagerNetSendTrapCatch(int32_t trapTag, int32_t animalTag, int32_t sceneId, const ml::mlVec* pos, uint32_t ready) {
  uint32_t value = 0;
  uint8_t* const buffer = net::OutgoingBuffer();
  value = static_cast<uint32_t>(trapTag);
  net::CompressTo(net::Pack(net::kPackTag), buffer, &value, 0, 0);
  value = static_cast<uint32_t>(animalTag);
  uint32_t bits = net::PackBits(net::kPackTag);
  net::CompressTo(net::Pack(net::kPackTag), buffer, &value, 0, bits);
  value = sceneId == net::kSceneIdNeighbour ? 1u : 0u;
  bits += net::PackBits(net::kPackTag);
  net::CompressTo(net::Pack(net::kPackFlag), buffer, &value, 0, bits);
  bits += net::PackBits(net::kPackFlag);
  net::CompressTo(net::PositionPack(), buffer, &pos->x, 0, bits);
  net::CompressTo(net::PositionPack(), buffer, &pos->z, 1, bits);
  bits += net::kPositionBits;
  value = ready != 0 ? 1u : 0u;
  net::CompressTo(net::Pack(net::kPackFlag), buffer, &value, 0, bits);
  net::SendToHost(buffer, net::PackBits(net::kPackFlag) + bits, net::kMsgTrapCatch);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825AA710, trapsManagerNetSendTrapCatch);

// trapsManagerNetSendBaitRemoved(trapAvatar, bait) (name proposed): the bait of a trap taken, sent to the host
// (message 380): the trap's tag, the bait's (1 for none), whether its scene id is 33, and the trap's x and z. It returns
// what the original leaves in r3 (the send's result), which the cursor marker's message handlers pass on.
uint32_t trapsManagerNetSendBaitRemoved(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait) {
  uint32_t value = 0;
  ml::mlVec pos;
  const int32_t sceneId = SceneIdOf(trapAvatar->scene);
  avatar::avatarPosGet(trapAvatar, &pos);
  uint8_t* const buffer = net::OutgoingBuffer();
  value = static_cast<uint32_t>(trapAvatar->_pinata.tag);
  net::CompressTo(net::Pack(net::kPackTag), buffer, &value, 0, 0);
  uint32_t bits = net::PackBits(net::kPackTag);
  value = bait != nullptr ? static_cast<uint32_t>(bait->_pinata.tag) : static_cast<uint32_t>(kTagNone);
  net::CompressTo(net::Pack(net::kPackTag), buffer, &value, 0, bits);
  value = sceneId == net::kSceneIdNeighbour ? 1u : 0u;
  bits += net::PackBits(net::kPackTag);
  net::CompressTo(net::Pack(net::kPackFlag), buffer, &value, 0, bits);
  bits += net::PackBits(net::kPackFlag);
  net::CompressTo(net::PositionPack(), buffer, &pos.x, 0, bits);
  net::CompressTo(net::PositionPack(), buffer, &pos.z, 1, bits);
  const uint32_t sent = net::SendToHost(buffer, bits + net::kPositionBits, net::kMsgBaitRemoved);
  net::ReleaseDataBuffer(buffer);
  return sent;
}
DETIP_NATIVE(sub_825AABA0, trapsManagerNetSendBaitRemoved);

// trapsManagerNetHandleBaitRemoved(msg, size) (name proposed): a bait removal from a client (message 380) on the host:
// the trap at the message's x and z in its scene (33, or 34 when the flag is clear) loses its bait. The trap's tag and
// the bait's are unpacked into the same word, so the bait's is the one kept (as the original does).
void trapsManagerNetHandleBaitRemoved(const uint8_t* msg, uint32_t size) {
  uint32_t flag = 0;
  uint32_t tag = 0;
  ml::mlVec pos = {};
  uint8_t* const buffer = net::IncomingBuffer(msg, size);
  net::CompressFrom(net::Pack(net::kPackTag), buffer, &tag, 0, 0);
  uint32_t bits = net::PackBits(net::kPackTag);
  net::CompressFrom(net::Pack(net::kPackTag), buffer, &tag, 0, bits);
  bits += net::PackBits(net::kPackTag);
  bits += native::net::netPackPinataCompressBoolFrom(buffer, &flag, bits);
  pos.y = 0.0f;
  net::CompressFrom(net::PositionPack(), buffer, &pos.x, 0, bits);
  net::CompressFrom(net::PositionPack(), buffer, &pos.z, 1, bits);
  net::ReleaseDataBuffer(buffer);
  const int32_t sceneId = (flag == 0 ? 1 : 0) + net::kSceneIdNeighbour;
  trapData_s* const trap = trapsManagerFindTrapAt(&pos, sceneId);
  if (trap != nullptr) {
    trap->bait = nullptr;
    trap->baitTag = static_cast<int32_t>(tag);
  }
}
DETIP_NATIVE(sub_825AAD90, trapsManagerNetHandleBaitRemoved);

// trapsManagerNetHandleBaitTraps(msg, size, from) (name proposed): the host's handling of a client's baited traps
// (message 379): for each trap listed by its bait tag and its x and z in the message's scene (33, or 34 when the flag is
// clear) the trap found there takes the tag with no bait avatar; then the client is answered. The count pack is read a
// second time into the flag's word after the flag (as the original does).
void trapsManagerNetHandleBaitTraps(const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from) {
  uint32_t flag = 0;
  uint32_t value = 0;
  ml::mlVec pos = {};
  ml::mlRot_s rot = {};
  uint8_t* const buffer = net::IncomingBuffer(msg, size);
  net::CompressFrom(net::Pack(net::kPackCount), buffer, &value, 0, 0);
  uint32_t bits = net::CountBits();
  bits += native::net::netPackPinataCompressBoolFrom(buffer, &flag, bits);
  const int32_t sceneId = (flag == 0 ? 1 : 0) + net::kSceneIdNeighbour;
  net::CompressFrom(net::Pack(net::kPackCount), buffer, &flag, 0, bits);
  bits += net::CountBits();
  for (uint32_t left = value; left != 0; --left) {
    net::CompressFrom(net::Pack(net::kPackTag), buffer, &value, 0, bits);
    pos.y = 0.0f;
    bits += net::PackBits(net::kPackTag);
    net::CompressFrom(net::PositionPack(), buffer, &pos.x, 0, bits);
    net::CompressFrom(net::PositionPack(), buffer, &pos.z, 1, bits);
    bits += net::kPositionBits;
    net::CompressFrom(net::RotationPack(), buffer, &rot.p, 0, bits);
    net::CompressFrom(net::RotationPack(), buffer, &rot.y, 1, bits);
    net::CompressFrom(net::RotationPack(), buffer, &rot.r, 2, bits);
    bits += native::net::netPackInstGetSizeInBits(net::RotationPack());
    trapData_s* const trap = trapsManagerFindTrapAt(&pos, sceneId);
    if (trap != nullptr) {
      trap->bait = nullptr;
      trap->baitTag = static_cast<int32_t>(value);
    }
  }
  net::ReleaseDataBuffer(buffer);
  trapsManagerNetSendReply(from, 1, 0);
}
DETIP_NATIVE(sub_825AA510, trapsManagerNetHandleBaitTraps);

// trapsManagerNetHandleTrapCatch(msg, size) (name proposed): a client's catch (message 381) on the host: the trap's
// tag, the caught animal's tag, the scene flag (33, or 34 when clear), its x and z and whether the crate was ready. The
// trap of that tag in that scene within 0.1 of the spot is removed; unless the crate was ready, a crate of the trap's
// kind (175 to 177) is sent from the main garden at once, full when it holds an animal, as the user who signed in first
// (without checking the slot is set, unlike meSendBackAutoTrapCrate).
void trapsManagerNetHandleTrapCatch(const uint8_t* msg, uint32_t size) {
  uint32_t flag = 0;
  uint32_t trapTag = 0;
  uint32_t ready = 0;
  uint32_t animalTag = 0;
  ml::mlVec pos = {};
  uint8_t* const buffer = net::IncomingBuffer(msg, size);
  net::CompressFrom(net::Pack(net::kPackTag), buffer, &trapTag, 0, 0);
  uint32_t bits = net::PackBits(net::kPackTag);
  net::CompressFrom(net::Pack(net::kPackTag), buffer, &animalTag, 0, bits);
  bits += net::PackBits(net::kPackTag);
  bits += native::net::netPackPinataCompressBoolFrom(buffer, &flag, bits);
  pos.y = 0.0f;
  net::CompressFrom(net::PositionPack(), buffer, &pos.x, 0, bits);
  net::CompressFrom(net::PositionPack(), buffer, &pos.z, 1, bits);
  native::net::netPackPinataCompressBoolFrom(buffer, &ready, bits + net::kPositionBits);
  net::ReleaseDataBuffer(buffer);
  const int32_t sceneId = (flag == 0 ? 1 : 0) + net::kSceneIdNeighbour;
  const int32_t tag = static_cast<int32_t>(trapTag);
  const uint32_t kind = CrateKindOf(tag);
  trapData_s* const end = TrapsEnd();
  trapData_s* trap = TrapsBegin();
  if (trap < end) {
    const float x = pos.x;
    const float z = pos.z;
    for (; trap < end; ++trap) {
      if (trap->sceneId != sceneId || tag != trap->trapTag) {
        continue;
      }
      const float trapX = trap->pos.x;
      const float trapZ = trap->pos.z;
      // The original's tests, a NaN passing each: not before x less the tolerance, not past it plus, and so on for z.
      if (!(x < trapX - kTolerance) && !(x > trapX + kTolerance) && !(z < trapZ - kTolerance) && !(z > trapZ + kTolerance)) {
        meRemoveTrapData(trap);
        break;
      }
    }
  }
  if (ready != 0) {
    return;
  }
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  const Sender sender = {live::liveUserGroupGetUserXuid(user), live::liveUserGroupGetUserName(user)};
  app::appScene_s* const garden = app::appSceneGetSceneById(kSceneIdGarden);
  const int32_t caught = static_cast<int32_t>(animalTag);
  SendCrateInstantly(garden, sceneId, kind, caught, caught != kTagNone ? 1u : 0u, sender);
}
DETIP_NATIVE(sub_825AA8D8, trapsManagerNetHandleTrapCatch);

// trapsManagerNetHandleMessage(unused, msg, size, from) (name proposed): a traps message (377 to 382, the type read
// from the message's first pack) handed to its handler; the trap list (382) is unpacked here into the local slot's
// traps. Always 0.
int32_t trapsManagerNetHandleMessage(uint32_t unused, const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from) {
  uint32_t type = 0;
  net::CompressFrom(native::net::liveMsgsInstGetHeaderPack(), msg, &type, 0, size);
  switch (type & 0xFFFF) {
    case net::kMsgPlaceTraps:
      trapsManagerNetHandlePlaceTraps(msg, size, from);
      break;
    case net::kMsgReply:
      trapsManagerNetHandleReply(msg, size);
      break;
    case net::kMsgBaitTraps:
      trapsManagerNetHandleBaitTraps(msg, size, from);
      break;
    case net::kMsgBaitRemoved:
      trapsManagerNetHandleBaitRemoved(msg, size);
      break;
    case net::kMsgTrapCatch:
      trapsManagerNetHandleTrapCatch(msg, size);
      break;
    case net::kMsgTrapList: {
      uint32_t bits = 0;
      uint8_t* const buffer = net::IncomingBuffer(msg, size);
      const int32_t slot = static_cast<int32_t>(support::supportPinataService_meGetLocalSlot());
      trapsManagerNetUnpackTraps(buffer, &bits, slot);
      net::ReleaseDataBuffer(buffer);
      break;
    }
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_825AAEE8, trapsManagerNetHandleMessage);

}  // namespace detip::native::traps
