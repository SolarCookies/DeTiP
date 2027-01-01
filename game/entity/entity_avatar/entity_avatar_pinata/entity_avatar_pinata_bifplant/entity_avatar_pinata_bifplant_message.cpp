// entity_avatar_pinata_bifplant_message, native: what a plant does with its messages: hits and impacts, catalysts, its
// owner, growing up, and its growth stage groups, and the message handler that hands every message to them.
//
// The messages are the guest's layouts with host values: the bif parts' numeric messages are bif::bifMsg_s, the rest
// are laid out below by what they carry. The live messages of other boxes the handler takes are unpacked by the net
// sync file's helpers (entity_avatar_pinata_bifplant_netsync.cpp), which may use the net packs.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_actor_fields.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

// The message layouts the plant reads (guest offsets in the comments).
struct AvatarMsg {  // an avatar at +4 (19 deflected, 160 removed, 317 packed, 319 unpacked, 320 unmarked, 431 poison)
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;  // +0x24 (19)
};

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

struct LookAtMsg {  // 172: the look at removed
  obj::objMsg_s head;
  Ptr<scene::sceneLookAt_s> lookAt;
};

struct TextMsg {  // 261: a buffer and its size
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

template <typename T>
struct ReplyMsg {  // an address answered at +4 (269, 395, 462, 463), a parent given at +8 (423)
  obj::objMsg_s head;
  Ptr<T> reply;
  Ptr<T> given;
};

struct AidMsg {  // 397: the bif spec aid answered at +8
  obj::objMsg_s head;
  uint32_t value;
  uint8_t aid[avatar::kAidSize];
};

struct WaterMsg {  // 264: where the water falls, its reach, its kind, the player watering and the cursor
  obj::objMsg_s head;
  ml::mlVec pos;
  float range;
  uint32_t kind;
  Ptr<player::playerInst_s> player;
  Ptr<cursor::cursorInst_s> cursor;
};

struct WaterFromRemoteMsg {  // 439: a level, for good, rain, the key and the cursor
  obj::objMsg_s head;
  float level;
  uint32_t forGood;
  uint32_t rain;
  uint8_t key;
  uint8_t unknown_11[3];
  Ptr<cursor::cursorInst_s> cursor;
};

struct ImpactMsg {  // 455
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> maker;   // +0x04
  Ptr<const ml::mlVec> pos;          // +0x08
  Ptr<avatar::avatarInst_s> part;    // +0x0C
  uint32_t kind;                     // +0x10
  uint32_t taken;                    // +0x14
  uint32_t flags;                    // +0x18 bit 0: hit whatever
  uint8_t key;                       // +0x1C
  uint8_t unknown_1D[3];
  Ptr<cursor::cursorInst_s> cursor;  // +0x20
};

struct CatalystMsg {  // 398: the catalyst kind and its flags, the stage it waits for, the cursor
  obj::objMsg_s head;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  uint32_t kind;                     // +0x10
  uint32_t flags;                    // +0x14 bit 0 a catalyst, bit 1 a speed up
  Ptr<app::appScene_s> scene;        // +0x18
  int32_t stage;                     // +0x1C
  uint32_t mask;                     // +0x20
  Ptr<cursor::cursorInst_s> cursor;  // +0x24
};

struct ProjectileHitMsg {  // 468 (the projectile's entityAvatarPinataProjectileMsgHit_s): the avatar hit, handled, the projectile, the hit point and normal
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t handled;
  Ptr<avatar::avatarInst_s> projectile;
  Ptr<const ml::mlVec> point;
  Ptr<const ml::mlVec> normal;
};

struct CanBePlacedMsg {  // 479
  obj::objMsg_s head;
  uint32_t blocked;                  // +0x04
  uint32_t placed;                   // +0x08
  uint32_t placedA;                  // +0x0C
  uint32_t placedB;                  // +0x10
  Ptr<app::appScene_s> scene;        // +0x14
  uint32_t notify;                   // +0x18
  Ptr<ds::dsList2_s> blockers;       // +0x1C
  Ptr<const ds::dsList2_s> ignore;   // +0x20
};

// An anim event record the plant reacts to (a raw asset record, the installed anim events fill it): the common head,
// the event's time (+16) and its cue token (+20).
struct PlantAnimEvent_s {
  anim::animEvent_Common_Structure_s common;
  uint8_t unknown_0C[4];
  float time;
  uint32_t cue;
};

constexpr uint32_t kMsgChildTold = 513;
constexpr uint32_t kMsgPartsCount = 377;
constexpr uint32_t kMsgImpact = 455;
constexpr uint32_t kMsgBifPartImpact = 467;
constexpr uint32_t kModeHit = 15;
constexpr uint32_t kModeDead = 10;

obj::objInst_s* Manager(entityAvatarPinataBifPlantInst_s* plant) {
  return plant->collaboration.get() != nullptr ? &plant->collaboration->inst : nullptr;
}

// The message passed on to the plant's bif part manager; its answer.
uint32_t ForwardToManager(avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  return SendMsg(Manager(BifPlantOf(inst)), msg);
}

// The manager's parts count: message 377 (+4 -1, +8 1, +12 -1, the rest 0), its answer at +16.
int32_t ManagerPartsCount(avatar::avatarInst_s* inst) {
  bif::bifMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgPartsCount);
  msg.arg[2].u = 0;
  msg.value.i = -1;
  msg.pass = 1;
  msg.growthStage.i = -1;
  msg.arg[0].u = 0;
  msg.arg[1].u = 0;
  ForwardToManager(inst, &msg.header);
  return msg.arg[0].i;
}

// The growth stage group of a stage, and the parts of its list: from the group's list node to the head (back along
// the previous links), then the nodes after it.
int32_t CountGroupParts(entityAvatarPinataBifPlantGrowthStage_s* group) {
  ds::dsLinkedListNode_s* head = ListHead(&group->members);
  int32_t count = 0;
  for (ds::dsLinkedListNode_s* node = head->nextPtr; node != nullptr; node = node->nextPtr) {
    ++count;
  }
  return count;
}

}  // namespace

// entityAvatarPinataBifPlant_meUpdatePlantAndGrowthStageGroup(inst, stage): the bif part count still growing counted
// down; a part of stage grew (up to the parts its group has), and once the current stage's group has grown every part
// the plant moves on to its next catalyst stage.
void entityAvatarPinataBifPlant_meUpdatePlantAndGrowthStageGroup(avatar::avatarInst_s* inst, int32_t stage) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  if (plant->growingBifPartCount != 0) {
    --plant->growingBifPartCount;
  }
  if (stage < 0) {
    return;
  }
  entityAvatarPinataBifPlantGrowthStage_s* group = &plant->partGrowthStages.get()[stage];
  int32_t parts = CountGroupParts(group);
  if (group->finishedGrowing < parts) {
    ++group->finishedGrowing;
  }
  if (stage != plant->curGrowthStage) {
    return;
  }
  group = &plant->partGrowthStages.get()[stage];
  parts = CountGroupParts(group);
  if (group->finishedGrowing != parts) {
    return;
  }
  entityAvatarPinataBifPlant_meAdvanceCatalystStage(inst);
}
DETIP_NATIVE(sub_8230D540, entityAvatarPinataBifPlant_meUpdatePlantAndGrowthStageGroup);

// entityAvatarPinataBifPlant_meGenerateResponseToMolePest(inst): a mole pest ate the plant: it dies, and the garden's
// soil and grass under it are brushed over.
void entityAvatarPinataBifPlant_meGenerateResponseToMolePest(avatar::avatarInst_s* inst) {
  diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(JuiceOf(inst)->garden);
  float radius = 0.0f;
  ml::mlVec pos;
  avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(inst, &radius, &pos);
  entityAvatarPinataBifplantInstKill(inst);
  const float r = radius;
  const float x = pos.x;
  const float z = pos.z;
  diggablesurface::meApplyGrassBrush(surface, x, z, r, 3u, 11u, 1u, 0u);
  diggablesurface::meApplyGrassRemoteBrush(x, z, r, 3u, 11u, 0u);
  surface->tagCountCacheInvalid = 1;
}
DETIP_NATIVE(sub_8230DE18, entityAvatarPinataBifPlant_meGenerateResponseToMolePest);

// entityAvatarPinataBifPlant_meHandleSetOwnerMsg(plant, msg): the plant's new owner state (+4): a plant of juice owner
// 12 or 15 given to no one is told whether it is fully grown (its cheat flags 29 and 30) once it has grown (flag 27),
// else goes back to mode 1; states 1, 11, 12 and 15 put it in mode 10. The message then goes on to its bif part
// manager, whose answer it returns.
uint32_t entityAvatarPinataBifPlant_meHandleSetOwnerMsg(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  constexpr uint32_t kFullyGrown = kBifPlantCheatThreeCatalysts | kBifPlantCheatRandomCatalysts;
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  switch (reinterpret_cast<bif::bifMsg_s*>(msg)->value.u) {
    case 0: {
      const int32_t owner = JuiceOf(plant)->owner;
      if (owner != 12 && owner != 15) {
        break;
      }
      const uint32_t growth = part->cheatFlags;
      if ((growth & kBifPlantCheatGrown) == 0) {
        _entityAvatarPinataBifPlantInstSetMode(plant, 1u);
        break;
      }
      support::supportPinataMsg_Send_SetFullyGrown(plant, (growth & kFullyGrown) != 0 ? 1u : 0u);
      break;
    }
    case 1:
    case 11:
    case 12:
    case 15:
      _entityAvatarPinataBifPlantInstSetMode(plant, kModeDead);
      break;
    default:
      break;
  }
  return SendMsg(Manager(part), msg);
}
DETIP_NATIVE(sub_8230D8F0, entityAvatarPinataBifPlant_meHandleSetOwnerMsg);

// entityAvatarPinataBifPlant_meHandleSetFullyGrownMsg(plant, stats, msg): the message goes on to the bif part manager;
// the plant is grown (cheat flag 27), its catalysts 3 when the message's +16 is set, and its next mode from the stats'
// flags (6 a weed, 8 a vegetable, 3 with flowers, 3 for a water flower after telling the manager, else 0); its anim,
// matrix, extents and model are brought up to date, the journal unlocks its tag (in tutorial or just for fun play),
// and its cylinder is set from its volume mask before it takes the mode.
void entityAvatarPinataBifPlant_meHandleSetFullyGrownMsg(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg) {
  constexpr float kNoStep = 0.0f;  // 0x8215C724
  constexpr uint32_t kCylinderMask = 1031;
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  obj::objInst_s* manager = Manager(part);
  model::modelInst_s* model = plant->_model.draw;
  SendMsg(manager, msg);
  part->cheatFlags |= kBifPlantCheatGrown;
  part->numCatalystsAdded = reinterpret_cast<bif::bifMsg_s*>(msg)->arg[0].u != 0 ? 3 : 0;
  const uint32_t flags = stats->plantMask;
  uint32_t mode = 0;
  if ((flags & kBifPlantStatsWeed) != 0) {
    mode = 6;
  } else if ((flags & kBifPlantStatsVegetable) != 0) {
    mode = 8;
  } else if ((flags & kBifPlantStatsFlowers) != 0) {
    mode = 3;
  } else if ((flags & kBifPlantStatsWaterFlower) != 0) {
    support::supportPinataMsg_Send_ReversingGrowth(manager);
    mode = 3;
  }
  avatar::meUpdateAnim(plant, kNoStep);
  avatar::avatarAnimBuildAnimation(plant);
  avatar::avatarMtxBuild(plant);
  avatar::avatarExtentUpdateProximitySphereScale(plant);
  gl::glModelSetDoubleBufferedPoseDirty(model);
  if (player::playerInstGetJustForFunFlag() != 0) {
    support::supportPinataMsg_Send_JournalEntryUnlock(plant->_pinata.tag);
  }
  part->volume = 0;
  avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(plant, kCylinderMask);
  part->volume = 1;
  _entityAvatarPinataBifPlantInstSetMode(plant, mode);
}
DETIP_NATIVE(sub_8230DB88, entityAvatarPinataBifPlant_meHandleSetFullyGrownMsg);

// entityAvatarPinataBifPlant_meSetPlayerCatalystStat(plant, cursor): the catalyst count the plant took shown with its
// callout (98 for 1, 10 for 2, 11 for 3), the cursor's tutorial told (action 12), and the player's stat counted (14,
// 15 or 16; 14 without one); a third catalyst also goes in the current player's history (event 4).
void entityAvatarPinataBifPlant_meSetPlayerCatalystStat(avatar::avatarInst_s* plant, cursor::cursorInst_s* cursor) {
  const int32_t catalyst = BifPlantOf(plant)->numCatalystsAdded;
  uint32_t stat = 14;
  uint32_t callout = 0;
  switch (catalyst) {
    case 1:
      callout = 98;
      break;
    case 2:
      callout = 10;
      stat = 15;
      break;
    case 3:
      callout = 11;
      stat = 16;
      break;
    default:
      break;
  }
  if (callout != 0) {
    avatar::avatarCalloutExec(&plant->_callout, static_cast<int32_t>(callout), nullptr, nullptr, plant, plant);
    if (cursor != nullptr && cursor::cursorInstGetTutorialFlag(cursor) != 0) {
      support::supportPinataRewardPlayerForAction(12u, cursor::cursorInstGetKey(cursor), cursor, plant, 0u);
    }
    if (catalyst == 3) {
      player::playerHistory_s* history = player::playerInstGetCurrentHistory();
      if (history != nullptr) {
        player::playerHistoryAddEventEx(history, 4u, support::supportPinataAnimalGetBaseTag(1), 1u);
      }
    }
  }
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(stat, plant->_pinata.tag, 1u);
}
DETIP_NATIVE(sub_8230DCC8, entityAvatarPinataBifPlant_meSetPlayerCatalystStat);

// entityAvatarPinataBifPlant_meAdvanceCatalystStage(plant) (name proposed): the plant's catalyst stage moves on while it
// is under its stage count; when it has catalysts waiting, each one due at the new stage (or at any, -1) is unlinked,
// sent to the plant (and by the host to the other boxes), and freed.
void entityAvatarPinataBifPlant_meAdvanceCatalystStage(avatar::avatarInst_s* plant) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  const int32_t next = part->curGrowthStage + 1;
  if (!(next < part->numGrowthStages)) {
    return;
  }
  uint32_t count = 0;
  for (entityAvatarPinataBifPlantCatalyst_s* node = FirstCatalyst(part); node != nullptr; node = NextCatalyst(node)) {
    ++count;
  }
  part->curGrowthStage = next;
  if (count == 0) {
    return;
  }
  for (entityAvatarPinataBifPlantCatalyst_s* node = FirstCatalyst(part); node != nullptr;) {
    const int32_t due = node->growthStage;
    if (due != part->curGrowthStage && due != -1) {
      node = NextCatalyst(node);
      continue;
    }
    entityAvatarPinataBifPlantCatalyst_s* after = NextCatalyst(node);
    Unlink(&node->node);
    support::supportPinataMsg_Send_Catalyst(plant, node->catalyst, 1u, plant->scene, -1);
    if (IsHosting()) {
      net::netSyncBifSendCatalystMsg(plant, node->catalyst, part->curGrowthStage);
    }
    gl::glMemFree(node);
    node = after;
  }
}
DETIP_NATIVE(sub_8230DEF8, entityAvatarPinataBifPlant_meAdvanceCatalystStage);

// entityAvatarPinataBifPlant_meHandleCatalystMsg(plant, stats, msg): a catalyst (flags bit 0): one due at a later
// growth stage waits on the plant's list; otherwise a growing plant (mode 1 or 2) under three catalysts takes it when
// its catalyst mask allows the kind, its bif part manager told and the player's stat set from the cursor when it took;
// any other is refused with callout 97 (sent on by the host). A speed up (bit 1) sets the manager's anim duration from
// the stats once.
void entityAvatarPinataBifPlant_meHandleCatalystMsg(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg) {
  constexpr int32_t kRefusedCallout = 97;
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* catalyst = reinterpret_cast<CatalystMsg*>(msg);
  const uint32_t flags = catalyst->flags;
  if ((flags & 1u) == 0) {
    if ((flags & 2u) != 0 && part->receivedBoostFertiliser == 0) {
      support::supportPinataMsg_Send_SetAnimDuration(avatar_support::AsAvatar(Manager(part)), stats->bifcommon.seedHoleGrowthScale, 1u);
      part->receivedBoostFertiliser = 1;
    }
    return;
  }
  const int32_t due = catalyst->stage;
  if (due >= 0 && part->curGrowthStage < due) {
    AppendCatalyst(part, catalyst->kind, catalyst->stage);
    return;
  }
  const int32_t growing = part->mode;
  const int32_t before = part->numCatalystsAdded;
  if (growing > 0 && growing <= 2 && before < 3) {
    const uint32_t kind = catalyst->kind;
    if ((part->catalystMask & kind) != 0) {
      // The catalyst's last argument is the stage the original still holds in r7.
      const uint32_t sent = support::supportPinataMsg_Send_Catalyst(avatar_support::AsAvatar(Manager(part)), kind, 1u, plant->scene, due);
      const int32_t after = (sent != 0 ? 1 : 0) + part->numCatalystsAdded;
      part->numCatalystsAdded = after;
      if (before != after) {
        entityAvatarPinataBifPlant_meSetPlayerCatalystStat(plant, catalyst->cursor);
        return;
      }
    }
  }
  if (!IsClient()) {
    avatar::avatarCalloutExec(&plant->_callout, kRefusedCallout, nullptr, nullptr, plant, plant);
    support::supportPinataAvatarNetSyncCalloutExec(plant, static_cast<uint32_t>(kRefusedCallout));
  }
}
DETIP_NATIVE(sub_8230DA08, entityAvatarPinataBifPlant_meHandleCatalystMsg);

// entityAvatarPinataBifPlant_meCalculatePlantValueModifier(inst): what the plant's maturity makes of its value: a
// vegetable its stats' growing, mature or old value at maturities 2, 4 and 8, otherwise -1; any other plant its growing
// value at 2, at 4 its seed count's value (by its catalysts for a weed, else by its parts less one), at 8 its parts
// less one times its old value, and 1 at the rest.
float entityAvatarPinataBifPlant_meCalculatePlantValueModifier(avatar::avatarInst_s* inst) {
  constexpr float kOtherStage = 1.0f;             // 0x8215C734
  constexpr float kVegetableOtherStage = -1.0f;   // 0x820F5ABC
  const StatsPlant* stats = Stats(inst);
  const uint32_t flags = stats->plantMask;
  switch (BifPlantOf(inst)->maturity) {
    case 2:
      return stats->bifcommon.value.young;
    case 4: {
      if ((flags & kBifPlantStatsVegetable) != 0) {
        return stats->bifcommon.value.mature;
      }
      if ((flags & kBifPlantStatsWeed) != 0) {
        return stats::statsAvatarBifCommonGetCatalystScaleValue(AsBifStats(stats), static_cast<uint32_t>(BifPlantOf(inst)->numCatalystsAdded));
      }
      int32_t parts = ManagerPartsCount(inst);
      if (parts > 0) {
        --parts;
      }
      return stats::statsAvatarBifCommonGetCatalystScaleValue(AsBifStats(stats), static_cast<uint32_t>(parts));
    }
    case 8: {
      const float value = stats->bifcommon.value.old;
      if ((flags & kBifPlantStatsVegetable) != 0) {
        return value;
      }
      const int32_t parts = ManagerPartsCount(inst);
      if (parts == 0) {
        return value;
      }
      const float seeds = stats::statsAvatarBifCommonGetCatalystScaleValue(AsBifStats(stats), static_cast<uint32_t>(parts - 1));
      return seeds * value;
    }
    default:
      return (flags & kBifPlantStatsVegetable) != 0 ? kVegetableOtherStage : kOtherStage;
  }
}
DETIP_NATIVE(sub_8230CB60, entityAvatarPinataBifPlant_meCalculatePlantValueModifier);

// entityAvatarPinataBifPlant_meHandleImpactMsg(plant, msg): the host first tells every avatar on the plant (message
// 513; an empty slot is dropped from the list, as the original only does when the list's base is null). An impact
// (455): a tap (kind 9) not passed on to an avatar on it reacts (passed to the manager in modes 3 and 11) and the host
// sends it; then the tap callout. A hit (kinds 1 to 8 but 7) takes its damage on the host; when it kills the plant,
// nothing on it was told, or the impact's flags ask for it, the plant is hit (reacting when that says so) and the
// spade sound plays, else it just reacts; then the hit callout, and the host sends the impact. A bif part's impact
// (467) on this plant outside its cooldown: on the host a mole pest (a pinata of mind 1150) eats the plant and a
// pinata of kind 2 with mind 1198 kills it; otherwise modes 3, 8, 9 and 11 pass it on to the manager, and the cooldown
// starts. Returns what the original leaves in r3: the last call's result.
uint32_t entityAvatarPinataBifPlant_meHandleImpactMsg(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  constexpr char kSpadeCue[] = "XACT_CUE_SPADE_PLANT";  // 0x8212C858
  constexpr uint32_t kCueBytes = 128;
  constexpr int32_t kCalloutTap = 135;
  constexpr int32_t kCalloutHit = 131;
  constexpr uint32_t kKindTap = 9;
  constexpr uint32_t kKindNone = 7;
  constexpr float kNoCooldown = 0.0f;  // 0x8215C724
  constexpr float kCooldown = 2.0f;    // 0x820E6F80
  constexpr float kFullVolume = 1.0f;  // 0x8215C734
  constexpr int32_t kStrategyIdMolePest = 1150;
  constexpr int32_t kStrategyIdKiller = 1198;
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* impact = reinterpret_cast<ImpactMsg*>(msg);

  bool toldChild = false;
  uint32_t result = IsClient() ? 1u : 0u;
  if (result == 0) {
    ds::dsList_s* list = plant->_deflect.ignoreList;
    if (list != nullptr) {
      uint8_t* first = list->base;
      uint8_t* top = list->top;
      obj::objMsg_s childMsg{};
      obj::objMsgInit(&childMsg, kMsgChildTold);
      for (uint8_t* slot = first; slot < top; slot += sizeof(Ptr<avatar::avatarInst_s>)) {
        avatar::avatarInst_s* child = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot);
        if (child != nullptr) {
          result = SendMsg(child, &childMsg);
          toldChild = true;
        } else if (first == nullptr) {
          // Retail quirk: the slot is only dropped when the list's base is null, and the end is not read again.
          ds::dsListRemoveBlockQuick(list, slot);
          slot -= sizeof(Ptr<avatar::avatarInst_s>);
        }
      }
    }
  }

  const uint32_t id = msg->id;
  if (id == kMsgBifPartImpact) {
    if (part->projectileHitDelayTimer > kNoCooldown) {
      return result;
    }
    const auto* hit = reinterpret_cast<const support::supportPinataMsgProjectileHit_s*>(msg);
    if (hit->target != plant) {
      return result;
    }
    if (IsClient()) {
      return 1;
    }
    avatar::avatarInst_s* projectile = hit->projectile;
    avatar::avatarInst_s* owner = projectile != nullptr ? JuiceOf(projectile)->creator.get() : nullptr;
    if (owner != nullptr) {
      const uint32_t kind = owner->_pinata.tagClass;
      if (kind == 0) {
        if (entityActorGetStrategyId(owner) == kStrategyIdMolePest) {
          entityAvatarPinataBifPlant_meGenerateResponseToMolePest(plant);
          return result;
        }
      } else if (kind == 2 && entityActorGetStrategyId(owner) == kStrategyIdKiller) {
        entityAvatarPinataBifplantInstKill(plant);
        return result;
      }
    }
    switch (part->mode) {
      case 3:
      case 8:
      case 9:
      case 11:
        result = ForwardToManager(plant, msg);
        break;
      default:
        break;
    }
    part->projectileHitDelayTimer = kCooldown;
    return result;
  }
  if (id != kMsgImpact) {
    return result;
  }

  const uint32_t kind = impact->kind;
  if (kind - 1u > 8u || kind == kKindNone) {
    return result;
  }
  if (kind == kKindTap) {
    if (!toldChild) {
      const int32_t mode = part->mode;
      if (mode == 3 || mode == 11) {
        ForwardToManager(plant, msg);
      }
      entityAvatarPinataBifPlant_mePlayImpactReactAnim(plant, 0u);
      if (IsHosting()) {
        entityAvatarPinataBifTreeNetSyncSendImpact(plant, kKindTap, impact->flags);
      }
    }
    avatar::avatarInst_s* maker = impact->maker.get() != nullptr ? impact->maker.get() : plant;
    return static_cast<uint32_t>(avatar::avatarCalloutExec(&plant->_callout, kCalloutTap, nullptr, nullptr, plant, maker));
  }

  int32_t health = 1;
  if (!IsClient()) {
    const uint32_t strength = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(pinataavatar::pinataavatarImpactGetHitStrength(plant, kind))));
    health = static_cast<int8_t>(pinataavatar::pinataavatarImpactInflictDamage(plant, strength, 1u));
  }
  uint32_t hit = 0;
  if ((!toldChild && !(health > 0)) || (impact->flags & 1u) != 0) {
    hit = 1;
    char cue[kCueBytes] = {};
    std::memcpy(cue, kSpadeCue, sizeof(kSpadeCue));
    if (entityAvatarPinataBifPlant_meHandleHit(plant, static_cast<uint32_t>(part->mode), msg) != 0) {
      entityAvatarPinataBifPlant_mePlayImpactReactAnim(plant, 1u);
    }
    app::appScene_s* scene = plant->scene;
    const uint32_t token = audio::audioCueIdGetToken(cue);
    scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kFullVolume);
  } else {
    entityAvatarPinataBifPlant_mePlayImpactReactAnim(plant, 0u);
  }
  avatar::avatarInst_s* maker = impact->maker.get() != nullptr ? impact->maker.get() : plant;
  avatar::avatarCalloutExec(&plant->_callout, kCalloutHit, nullptr, nullptr, plant, maker);
  if (!IsHosting()) {
    return 0;
  }
  return entityAvatarPinataBifTreeNetSyncSendImpact(plant, 8u, hit);
}
DETIP_NATIVE(sub_8230CD50, entityAvatarPinataBifPlant_meHandleImpactMsg);

// entityAvatarPinataBifPlant_meHandleHit(plant, mode, msg): a hit in the plant's mode: modes 1, 2 and 6 take the hit
// mode (15), and the cursor's tutorial hears of it for a vegetable; mode 11 also passes it on to the manager when the
// plant stands for mode 3 or 8; modes 3, 4, 8, 9 and 12 pass it on, or for a weed with seeds drop the seeds instead.
// Modes 18 and 19 are handled as the mode they stand for but return 0. Returns 1 when the plant took the hit.
uint32_t entityAvatarPinataBifPlant_meHandleHit(avatar::avatarInst_s* plant, uint32_t mode, obj::objMsg_s* msg) {
  constexpr float kSeedsAbove = 3.0f;  // 0x8212B3DC
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* impact = reinterpret_cast<ImpactMsg*>(msg);
  auto tellTutorial = [&]() {
    if ((Stats(plant)->plantMask & kBifPlantStatsVegetable) != 0) {
      support::supportPinataRewardPlayerForAction(4u, impact->key, impact->cursor, plant, 0u);
    }
  };
  auto passOnByKind = [&]() {
    const int32_t kind = part->prevMode;
    if (kind == 3 || kind == 8) {
      ForwardToManager(plant, msg);
    }
  };
  switch (mode - 1u) {
    case 0:
    case 1:
    case 5:
      _entityAvatarPinataBifPlantInstSetMode(plant, kModeHit);
      tellTutorial();
      return 1;
    case 10:
      _entityAvatarPinataBifPlantInstSetMode(plant, kModeHit);
      tellTutorial();
      passOnByKind();
      return 1;
    case 2:
    case 3:
    case 7:
    case 8:
    case 11: {
      const StatsPlant* stats = Stats(plant);
      _entityAvatarPinataBifPlantInstSetMode(plant, kModeHit);
      tellTutorial();
      if ((stats->plantMask & kBifPlantStatsWeed) == 0) {
        ForwardToManager(plant, msg);
        return 1;
      }
      const int32_t seedTag = support::supportPinataTagChangeTagClass(avatar_support::PinataAvatarOf(plant)->juice.tag);
      ml::mlVec pos;
      avatar::avatarPosGet(plant, &pos);
      pos.y += kSeedsAbove;
      const int32_t seeds = stats::statsAvatarBifPlantWeedGetNumSeed(stats, part->maturity == 8 ? 1u : 0u);
      support::supportPinataAvatarSeedGenerateSeeds(plant, seedTag, &pos, nullptr, static_cast<uint32_t>(seeds));
      return 1;
    }
    case 17:
    case 18:
      // Retail quirk: the mode it stands for is handled, but the answer is 0 whatever that returns.
      entityAvatarPinataBifPlant_meHandleHit(plant, static_cast<uint32_t>(part->prevMode), msg);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8230D130, entityAvatarPinataBifPlant_meHandleHit);

// entityAvatarPinataBifPlant_mePlayImpactReactAnim(plant, hard): the plant's impact reaction: for a weed with seeds the
// anim is squish for a hard hit, else water react (impact react for other plants); when the anim table has it, a
// stream already on that anim (the same stats aid) is restarted, else the anim is set; the reaction timer then starts.
void entityAvatarPinataBifPlant_mePlayImpactReactAnim(avatar::avatarInst_s* plant, uint32_t hard) {
  constexpr float kStreamStart = 0.0f;  // 0x8215C724
  constexpr float kReactTime = 10.0f;   // 0x8210A9EC + 8
  constexpr uint32_t kNameBytes = 50;
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  const StatsPlant* stats = Stats(plant);
  anim::animMixer_s* mixer = plant->_anim.mixer;
  const char* playing = "";
  if (mixer != nullptr) {
    const anim::animMixerStreamUnit_s* streams = mixer->streamUnits;
    if (streams->anCtrl.get() != nullptr) {
      playing = anim::animMixerGetStreamAnimationName(streams);
    }
  }
  uint32_t react = kAnimImpactReact;
  if ((stats->plantMask & kBifPlantStatsWeed) != 0) {
    react = hard != 0 ? kAnimSquish : kAnimWaterReact;
  }
  part->animID = static_cast<int32_t>(react);
  char name[kNameBytes];
  std::snprintf(name, sizeof(name), "%s", ReactAnimName(react));
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(plant, name, nullptr);
  if (entry == nullptr) {
    return;
  }
  char tag[stats::kAidTextSize];
  std::snprintf(tag, sizeof(tag), "%s", playing);
  uint8_t aid[avatar::kAidSize];
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  const anim::animTableEntry_s* again = avatar::avatarAnimTableGetAnimTableEntry(plant, name, nullptr);
  if (std::memcmp(aid, again->animName, sizeof(aid)) == 0) {
    if (plant->_anim.mixer.get() != nullptr) {
      avatar::animMixerSetStreamCycle(plant->_anim.mixer, 0u, kStreamStart);
    }
  } else {
    PlayAnim(plant, name);
  }
  part->stuntedAlertTimer = kReactTime;
}
DETIP_NATIVE(sub_8230D3A0, entityAvatarPinataBifPlant_mePlayImpactReactAnim);

// entityAvatarPinataBifPlant_meHandleSceneInsertMsg(plant, stats, msg): a plant that blocks paths put where the
// scene's A star finds no room (in a garden that is not a sub garden) is, on the host, marked as placed badly and takes
// mode 20 for later (its wanted mode), unless it is in mode 19. Then the pinata avatar's handling; a sped up plant has
// its anim duration set to 0.05; one not grown gets three delayed catalysts or a random number of them up to four.
// Unless its juice's status is locked: owner 0 sets mode 19 in mode 19, else tells a grown plant whether it is fully
// grown or sets its wanted mode, and a water flower takes its rotation; owners 1, 11, 12 and 15 set mode 10. The
// message then goes on to the bif part manager, whose answer it returns.
uint32_t entityAvatarPinataBifPlant_meHandleSceneInsertMsg(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg) {
  constexpr float kRoomScale = 0.5f;           // 0x820CC70C
  constexpr float kAnimDuration = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434: 0.05
  constexpr float kRandomOne = 1.0f;           // 0x8215C734
  constexpr float kMaxCatalysts = 4.0f;        // 0x8216118C
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* insert = reinterpret_cast<SceneMsg*>(msg);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(plant);
  if (stats->bifcommon.avatarCommon.common.hasAStarOccupancy != 0) {
    app::appScene_s* scene = insert->scene;
    ml::mlVec pos;
    avatar::avatarPosGet(plant, &pos);
    const float scaled = plant->_model.scale.z * plant->_extent.animatedCylinder.radius;
    const float radius = std::fabs(scaled * plant->scale.z) * kRoomScale;
    bool blocked = false;
    if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
      blocked = support::supportPinataAStarIsZoneOccupied(scene, &pos, radius) != 0 || scene::sceneAStarIsPositionRadiusNoneSolid(&scene->aStar, &pos, radius, nullptr) == 0;
    }
    if (blocked && part->mode != 19 && juice->dontAffectAStarUponInsert == 0 && !IsClient()) {
      juice->dontAffectAStarUponInsert = 1;
      part->wantedMode = 20;
    }
  }
  pinataavatar::_pinataavatarMessageHandler(plant, msg);
  if ((part->cheatFlags & kBifPlantCheatSpedUp) != 0) {
    support::supportPinataMsg_Send_SetAnimDuration(avatar_support::AsAvatar(Manager(part)), kAnimDuration, 0u);
  }
  const uint32_t growth = part->cheatFlags;
  if ((growth & kBifPlantCheatGrown) == 0 && (growth & (kBifPlantCheatThreeCatalysts | kBifPlantCheatRandomCatalysts)) != 0) {
    int32_t catalysts = 3;
    if ((growth & kBifPlantCheatThreeCatalysts) == 0) {
      const float roll = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
      catalysts = fpu::ConvertToInt32TowardZero((roll - kRandomOne) * kMaxCatalysts);
    }
    entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts(plant, catalysts);
  }
  if (juice->speechevents.statusLocked == 0) {
    switch (juice->owner) {
      case 0: {
        if (part->mode == 19) {
          _entityAvatarPinataBifPlantInstSetMode(plant, 19u);
        } else {
          const uint32_t now = part->cheatFlags;
          if ((now & kBifPlantCheatGrown) != 0) {
            support::supportPinataMsg_Send_SetFullyGrown(plant, (now & (kBifPlantCheatThreeCatalysts | kBifPlantCheatRandomCatalysts)) != 0 ? 1u : 0u);
          } else {
            _entityAvatarPinataBifPlantInstSetMode(plant, static_cast<uint32_t>(part->wantedMode));
          }
        }
        if ((stats->plantMask & kBifPlantStatsWaterFlower) != 0) {
          meSetRequiredRotation(plant, insert->scene);
        }
        break;
      }
      case 1:
      case 11:
      case 12:
      case 15:
        _entityAvatarPinataBifPlantInstSetMode(plant, kModeDead);
        break;
      default:
        break;
    }
  }
  return ForwardToManager(plant, msg);
}
DETIP_NATIVE(sub_8230D628, entityAvatarPinataBifPlant_meHandleSceneInsertMsg);

namespace {

// The message ids _entityAvatarPinataBifPlantMessageHandler answers (the retail numbering, named after the beta's
// objMsg_e where the two line up).
constexpr uint32_t kMsgAnimationEvent = 11;
constexpr uint32_t kMsgDeflected = 19;
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgLiveMessageReceived = 124;
constexpr uint32_t kMsgSceneAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneLookAtRemoved = 172;
constexpr uint32_t kMsgScenePostLoaded = 174;
constexpr uint32_t kMsgGetAge = 255;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgGetPoliteName = 261;
constexpr uint32_t kMsgStartEating = 262;
constexpr uint32_t kMsgWater = 264;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgGetIsTooDry = 280;
constexpr uint32_t kMsgGetIsTooWet = 281;
constexpr uint32_t kMsgGetWarningWet = 283;
constexpr uint32_t kMsgAbilityModify = 293;
constexpr uint32_t kMsgAvatarPacked = 317;
constexpr uint32_t kMsgAvatarUnpacked = 319;
constexpr uint32_t kMsgAvatarUnmarked = 320;
constexpr uint32_t kMsgShouldExposePerches = 350;
constexpr uint32_t kMsgGetShouldUseAnimatedCylinder = 354;
constexpr uint32_t kMsgBifPartHasFinishedAnimating = 373;
constexpr uint32_t kMsgUpdateNetSyncMode = 374;
constexpr uint32_t kMsgFlowerHeadRemoved = 378;
constexpr uint32_t kMsgFlowerHeadOpen = 379;
constexpr uint32_t kMsgDie = 381;
constexpr uint32_t kMsgGetBifBranchFromAnim = 382;
constexpr uint32_t kMsgGetBifBranchFromVertexPathUid = 383;
constexpr uint32_t kMsgBifPartFullyGrown = 386;
constexpr uint32_t kMsgBifPartStunted = 387;
constexpr uint32_t kMsgPauseBifParts = 388;
constexpr uint32_t kMsgGetBifPartLargestProgress = 391;
constexpr uint32_t kMsgCheckIfBranchesCatchingUp = 392;
constexpr uint32_t kMsgGetWaterMeter = 395;
constexpr uint32_t kMsgGetBifSpecAid = 397;
constexpr uint32_t kMsgCatalyst = 398;
constexpr uint32_t kMsgDelayedCatalyst = 399;
constexpr uint32_t kMsgGetNumGrowthStages = 400;
constexpr uint32_t kMsgGetCurrentGrowthStage = 401;
constexpr uint32_t kMsgGetAnimBlendMode = 402;
constexpr uint32_t kMsgGetColourDispReasons = 403;
constexpr uint32_t kMsgSetPreferredSurfaces = 404;
constexpr uint32_t kMsgGetNumWantedSeeds = 409;
constexpr uint32_t kMsgGrowFlowerHeadAgain = 410;
constexpr uint32_t kMsgGetSeedDistScale = 411;
constexpr uint32_t kMsgSetAnimCycle = 414;
constexpr uint32_t kMsgSetAnimDuration = 416;
constexpr uint32_t kMsgWaterMeterInDangerLevels = 417;
constexpr uint32_t kMsgNotifyOwnerOfNewProduce = 418;
constexpr uint32_t kMsgGetNumProduceProduced = 419;
constexpr uint32_t kMsgGetParentAttachedTo = 423;
constexpr uint32_t kMsgSetProduceWillFallNext = 424;
constexpr uint32_t kMsgGetSafeApproachDistance = 425;
constexpr uint32_t kMsgGetBifPartByUid = 428;
constexpr uint32_t kMsgSetFullyGrown = 429;
constexpr uint32_t kMsgGetIsWeed = 430;
constexpr uint32_t kMsgPoisonAvatar = 431;
constexpr uint32_t kMsgGetJournalData = 432;
constexpr uint32_t kMsgVisionCardCheats = 438;
constexpr uint32_t kMsgWaterFromRemote = 439;
constexpr uint32_t kMsgDrinkWater = 440;
constexpr uint32_t kMsgIsHappy = 461;
constexpr uint32_t kMsgGetBifFactory = 462;
constexpr uint32_t kMsgGetBifTrunk = 463;
constexpr uint32_t kMsgProjectileHitTarget = 468;
constexpr uint32_t kMsgCanBePlaced = 479;
constexpr uint32_t kMsgIsAvailableForInteraction = 624;
constexpr uint32_t kMsgGetNumObjectsOnAvatar = 640;
constexpr uint32_t kMsgGetMaturity = 641;
constexpr uint32_t kMsgSetMarkedForSale = 679;

// The plant's live messages (the id of message 124).
constexpr uint32_t kLiveCatalyst = 162;
constexpr uint32_t kLiveKill = 164;
constexpr uint32_t kLiveWateredForGood = 165;
constexpr uint32_t kLiveImpact = 166;
constexpr uint32_t kLiveDie = 167;
constexpr uint32_t kLiveProjectileImpact = 168;
constexpr uint32_t kLivePoisoned = 169;
constexpr uint32_t kLiveFlytrapEat = 170;
constexpr uint32_t kLiveFlytrapAttack = 171;
constexpr uint32_t kLiveFlytrapClearTarget = 172;
constexpr uint32_t kLiveMatureVegetable = 173;

// The anim event types the plant reacts to (names proposed).
constexpr uint32_t kEventSoilMark = 50;
constexpr uint32_t kEventSoil = 51;
constexpr uint32_t kEventSpit = 61;
constexpr uint32_t kEventSound = 63;
constexpr uint32_t kEventSwitchForVegetable = 70;

// entityAvatarPinataBifPlantMode_e.
constexpr uint32_t kModeMature = 3;
constexpr uint32_t kModeOldAged = 4;
constexpr uint32_t kModeMatureVegetable = 6;
constexpr uint32_t kModeSwitchPlantForVeg = 7;
constexpr uint32_t kModeOldWeed = 9;
constexpr uint32_t kModeTolerateExcludedSurface = 11;
constexpr uint32_t kModeWaitForOldAge = 12;
constexpr uint32_t kModeDieing = 13;
constexpr uint32_t kModePlantDead = 14;
constexpr uint32_t kModeDeathFromSpadeImpact = 15;
constexpr uint32_t kModeNetSync = 16;
constexpr uint32_t kModeBeingEaten = 17;
constexpr uint32_t kModeMarkedForSale = 18;
constexpr uint32_t kModeMarkedForPacking = 19;

// The weed's special abilities: poisoning animals, and the venus flytrap.
constexpr int32_t kAbilityPoisonAnimals = 4;
constexpr int32_t kAbilityAttackAnimals = 16;

// The kinds of watering (message 264); kinds 2 and 3 go to the other boxes as fromCan and fromRain.
constexpr uint32_t kWaterDose = 0;
constexpr uint32_t kWaterToIdeal = 1;
constexpr uint32_t kWaterForGood = 2;
constexpr uint32_t kWaterRain = 3;
constexpr uint32_t kWaterSourceTopUp = 1;  // a player of these permissions (the starter stage) fills no further than the top up level

constexpr uint32_t kColourGrowing = 3;
constexpr uint32_t kColourOld = 4;
constexpr uint32_t kVolumeInteract = 1024;      // SurfaceMask_Interact
constexpr int32_t kTagSwitchByParts = 1066;     // a plant whose switch event goes to its bif parts
constexpr int32_t kAbilityModifyBlocked = 10;
constexpr uint32_t kAnimBlendMode = 33;
constexpr uint32_t kNoKey = 0xFFFFFFFEu;        // -2: no player's key
constexpr uint32_t kNeverAges = 0x80000000u;

constexpr float kDrySideScale = std::bit_cast<float>(0x3F59999Au);  // 0x82BF7BF8: 0.85
constexpr float kRemoteAnimDuration = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434: 0.05

// What every message the plant does not keep to itself ends in: the pinata avatar's handling, whose answer it returns.
uint32_t PassOn(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(plant, msg);
}

// The growth stage group of the stage at the message's +12.
entityAvatarPinataBifPlantGrowthStage_s* StageGroupOf(entityAvatarPinataBifPlantInst_s* plant, obj::objMsg_s* msg) {
  return &plant->partGrowthStages.get()[reinterpret_cast<bif::bifMsg_s*>(msg)->growthStage.u];
}

// Every avatar on the plant told with message 513 (ShakeAttachedObject); an empty slot is dropped from the list, as
// the original only does when the list's base is null.
void ShakeAttachedAvatars(avatar::avatarInst_s* plant) {
  ds::dsList_s* list = plant->_deflect.ignoreList;
  if (list == nullptr) {
    return;
  }
  uint8_t* first = list->base;
  uint8_t* top = list->top;
  obj::objMsg_s shake{};
  obj::objMsgInit(&shake, kMsgChildTold);
  for (uint8_t* slot = first; slot < top; slot += sizeof(Ptr<avatar::avatarInst_s>)) {
    avatar::avatarInst_s* avatar = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot);
    if (avatar != nullptr) {
      SendMsg(avatar, &shake);
    } else if (first == nullptr) {
      // Retail quirk: the slot is only dropped when the list's base is null, and the end is not read again.
      ds::dsListRemoveBlockQuick(list, slot);
      slot -= sizeof(Ptr<avatar::avatarInst_s>);
    }
  }
}

// The plant's target group marked enabled or not (its handle's group).
void SetInPlay(avatar::avatarInst_s* plant, uint32_t inPlay) {
  ds::dsHandleUnit_s* handle = pinataavatar::pinataavatarInstGetTargetGroup(plant)->get();
  if (handle == nullptr) {
    return;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
  if (group != nullptr) {
    group->isEnabled = static_cast<int32_t>(inPlay);
  }
}

// Anim event 11: a sound cue played in the plant's scene, the soil mark kept, the soil effect turned on or off, the
// venus flytrap's spit at its target (outside the dying modes; the host tells the other boxes it let go), or the switch
// to the vegetable (mode 7; a plant of tag 1066 passes it to its bif parts instead).
void HandleAnimationEvent(avatar::avatarInst_s* plant, uint32_t mode, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* animMsg = reinterpret_cast<avatar::avatarAnimEventMsg_s*>(msg);
  const auto* event = reinterpret_cast<const PlantAnimEvent_s*>(animMsg->event.get());
  switch (event->common.eventId) {
    case kEventSound: {
      const uint32_t* cue = &event->cue;
      if (cue != nullptr && *cue != 0) {
        scene::sceneSfxOneShotHash(plant->scene, cue, nullptr, nullptr, 1.0f);
      }
      break;
    }
    case kEventSoilMark: {
      const uint32_t phase = animMsg->phase;
      if (phase == 0) {
        avatar::avatarPosGet(plant, &part->vibration.rest);
        part->vibration.target = event->time;
      } else if (phase == 1) {
        part->vibration.target = 0.0f;
      }
      break;
    }
    case kEventSoil: {
      const uint32_t phase = animMsg->phase;
      if (phase == 0) {
        _entityAvatarPinataBifPlantInstSoilOn(plant, event->time, part->soilFxTag);
      } else if (phase == 1) {
        const int32_t handle = part->soilFx;
        if (handle != -1) {
          fx::fxNextGenSceneLetEmitterGo(&plant->scene->fxNextGen, handle);
          part->soilFx = -1;
        }
      }
      break;
    }
    case kEventSwitchForVegetable:
      if (plant->_pinata.tag == kTagSwitchByParts) {
        ForwardToManager(plant, msg);
      } else {
        _entityAvatarPinataBifPlantInstSetMode(plant, kModeSwitchPlantForVeg);
      }
      break;
    case kEventSpit: {
      if (mode == kModeDeathFromSpadeImpact || mode == kModeDieing || mode == kModePlantDead) {
        break;
      }
      avatar::avatarInst_s* target = part->attackTarget;
      if (target == nullptr) {
        break;
      }
      support::supportPinataFightCreateProjectile(plant, 1u, target);
      ReleaseAttackTarget(plant);
      if (IsHosting()) {
        entityAvatarPinataBifPlantNetSyncSendVenusFlytrapClearTarget(plant);
      }
      break;
    }
    default:
      break;
  }
}

// Message 124: a live message from another box, by its id; the ids the plant does not know go to the pinata avatar.
uint32_t HandleLiveMessage(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  auto* live = reinterpret_cast<LiveMsg*>(msg);
  switch (live->id) {
    case kLiveCatalyst:
      return net::netSyncBifHandleCatalystMsg(plant, live->msg, live->offset);
    case kLiveKill:
      entityAvatarPinataBifplantInstKill(plant);
      return 0;
    case kLiveWateredForGood:
      support::supportPinataMsg_Send_WaterFromRemote(plant, 0.0f, 1u, 0u, kNoKey, nullptr);
      support::supportPinataMsg_Send_SetAnimDuration(plant, kRemoteAnimDuration, 0u);
      break;
    case kLiveImpact:
      entityAvatarPinataBifPlantNetSyncHandleImpact(plant, live->msg, live->offset);
      return 0;
    case kLiveDie:
      return entityAvatarPinataBifPlantNetSyncHandleDie(plant, live->msg, live->offset);
    case kLiveProjectileImpact:
      entityAvatarPinataBifPlantNetSyncHandleProjectileImpact(plant, live->msg, live->offset);
      return 0;
    case kLivePoisoned:
      return net::netSyncBifHandlePoisoned(plant, live->msg, live->offset);
    case kLiveFlytrapEat:
      return entityAvatarPinataBifPlantNetSyncHandleFlytrapEat(plant, live->msg, live->offset);
    case kLiveFlytrapAttack:
      entityAvatarPinataBifPlantNetSyncHandleVenusFlytrapAttack(plant, live->msg, live->offset);
      return 0;
    case kLiveFlytrapClearTarget:
      return entityAvatarPinataBifPlantNetSyncHandleFlytrapClearTarget(plant, live->msg, live->offset);
    case kLiveMatureVegetable:
      BifPlantOf(plant)->shouldStartTimer = 1;
      _entityAvatarPinataBifPlantInstSetMode(plant, kModeMatureVegetable);
      return 0;
    default:
      break;
  }
  return PassOn(plant, msg);
}

// The ideal middle of the water meter: half way from its ideal low to its ideal high.
float IdealMiddle(const bif::bifWatermeter_s* meter) {
  const float low = meter->spec.levels[2];
  const float high = meter->spec.levels[3];
  return (high - low) * 0.5f + low;
}

// Message 264: a watering reaching the plant (within its interact volume's radius plus the message's range) while it
// grows (maturity 2), unless it is a vegetable. Its script tag unlocks either way. On a box that is not a client a plant
// not waiting after its last watering and not happy for good takes it (a starter stage player only below the top up level): a
// dose, the ideal middle, the ideal middle for good (rewarding the player) or rain (up to the ideal high), the host
// sending the level on; then the wait starts.
void HandleWater(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* water = reinterpret_cast<WaterMsg*>(msg);
  if (part->maturity != 2 || (stats->plantMask & kBifPlantStatsVegetable) != 0) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(plant, &pos);
  support::supportPinataScript_meUnlockForTag(plant->_pinata.tag);
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(plant, kVolumeInteract, 0u, 0xFFFFFFFFu, 0u);
  const bool reached = DistanceXZ(pos, water->pos) < avatar::avatarVolumeUnitGetRadius(volume) + water->range;
  if (IsClient() || !reached) {
    return;
  }
  if (part->waitForWaterTimer != 0.0f || part->isPermanentlyHappy != 0) {
    return;
  }
  bif::bifWatermeter_s* meter = &part->watermeter;
  const player::playerInst_s* waterer = water->player;
  if (waterer != nullptr && waterer->permissions == kWaterSourceTopUp && !(meter->level < meter->spec.levels[5])) {
    return;
  }
  cursor::cursorInst_s* cursor = water->cursor;
  const uint32_t key = cursor != nullptr ? static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(cursor::cursorInstGetKey(cursor)))) : kNoKey;
  switch (water->kind) {
    case kWaterDose:
      bif::bifWatermeterAddWater(meter);
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(plant, meter->waterAddedThisTickCount + meter->level, 0u, 0u, key);
      }
      break;
    case kWaterToIdeal:
      bif::bifWatermeterSetLevel(meter, IdealMiddle(meter));
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(plant, meter->level, 0u, 0u, key);
      }
      break;
    case kWaterForGood: {
      bif::bifWatermeterSetLevel(meter, IdealMiddle(meter));
      const uint32_t warned = part->wasWarningAboutWater;
      part->isPermanentlyHappy = 1;
      if (warned != 0) {
        plant::SetColourTarget(&part->colourDisp, kColourGrowing);
      }
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(plant, 0.0f, 1u, 0u, key);
      }
      support::supportPinataRewardPlayerForAction(1u, water->player->key, water->cursor, plant, 0u);
      break;
    }
    case kWaterRain: {
      const float ideal = meter->spec.levels[3];
      if (ideal <= meter->level) {
        break;
      }
      bif::bifWatermeterSetLevel(meter, ideal);
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(plant, meter->level, 0u, 1u, kNoKey);
      }
      break;
    }
    default:
      break;
  }
  const float wait = Stats(plant)->bifcommon.waitForWaterTime;
  part->isBeingWatered = 1;
  part->waitForWaterTimer = wait;
}

// Message 439: a watering from another box: for good (happy for good at the ideal middle, the colour turned to Growing
// when it was warning, the local player rewarded), rain (the ideal high), or a level (the local player rewarded when
// that brought a plant below the ideal high from under the dry side of the ideal middle). The plant is being watered
// after each.
void HandleWaterFromRemote(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  auto* water = reinterpret_cast<WaterFromRemoteMsg*>(msg);
  bif::bifWatermeter_s* meter = &part->watermeter;
  if (water->forGood != 0) {
    part->isPermanentlyHappy = 1;
    bif::bifWatermeterSetLevel(meter, IdealMiddle(meter));
    if (part->wasWarningAboutWater != 0) {
      plant::SetColourTarget(&part->colourDisp, kColourGrowing);
    }
    const uint32_t key = water->key;
    if (live::liveSessionInstIsUserLocal(0u, key) != 0) {
      support::supportPinataRewardPlayerForAction(1u, key, water->cursor, plant, 1u);
    }
  } else if (water->rain != 0) {
    bif::bifWatermeterSetLevel(meter, meter->spec.levels[3]);
  } else {
    bif::bifWatermeterSetLevel(meter, water->level);
    const uint32_t key = water->key;
    if (live::liveSessionInstIsUserLocal(0u, key) != 0) {
      if (meter->level < meter->spec.levels[3]) {
        const float drySide = IdealMiddle(meter) * kDrySideScale;
        if (meter->prevLevel < drySide) {
          support::supportPinataRewardPlayerForAction(0u, key, water->cursor, plant, 1u);
        }
      }
    }
  }
  part->isBeingWatered = 1;
}

// Message 378: a flower head came off. A venus flytrap (+4 set) grows it again from the stats' head (message 410 to
// the bif part manager); any other plant left without heads tries to grow old, unless it is old or dying from a spade
// already. The plant's value is worked out again.
void HandleFlowerHeadRemoved(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  if ((stats->plantMask & kBifPlantStatsVegetable) != 0 && part->specialAbility == kAbilityAttackAnimals && reinterpret_cast<bif::bifMsg_s*>(msg)->value.i != 0) {
    uint8_t aid[avatar::kAidSize];
    std::memcpy(aid, stats->weed.venusflytrap.headRegrowthAid, sizeof(aid));
    bif::bifMsgPlayAnim_s grow{};
    obj::objMsgInit(&grow.header, kMsgGrowFlowerHeadAgain);
    grow.growthStage = 0xFFFFFFFFu;
    grow.value = 0xFFFFFFFFu;
    grow.pass = 1;
    grow.aid = aid;
    SendMsg(Manager(part), &grow.header);
  } else if (ManagerPartsCount(plant) == 0) {
    const int32_t mode = part->mode;
    if (mode != static_cast<int32_t>(kModeOldAged) && mode != static_cast<int32_t>(kModeDeathFromSpadeImpact)) {
      _entityAvatarPinataBifPlantInstTrySetOldAge(plant);
    }
  }
  const float value = entityAvatarPinataBifPlant_meCalculatePlantValueModifier(plant);
  pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(plant), 0u, value);
}

// Message 317: this plant was packed: it keeps the mode to go back to (a plant tolerating an excluded surface also
// keeps the one it stood for), takes MarkedForPacking, shakes off the avatars on it and is out of play.
void HandleAvatarPacked(avatar::avatarInst_s* plant, uint32_t mode, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  if (reinterpret_cast<AvatarMsg*>(msg)->avatar.get() != plant) {
    return;
  }
  if (mode == kModeTolerateExcludedSurface) {
    part->wantedMode = part->prevMode;
  }
  part->prevMode = static_cast<int32_t>(mode);
  _entityAvatarPinataBifPlantInstSetMode(plant, kModeMarkedForPacking);
  ShakeAttachedAvatars(plant);
  SetInPlay(plant, 0u);
}

// Message 438: a vision card's cheats: the message's +4, +8, +12, +16 and +24 into cheat flag bits 31 to 27 (stored one
// by one) and +20 into the lifespan's never ages bit; then three delayed catalysts, or a random number of them up to
// four.
void HandleVisionCardCheats(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  struct CheatBit {
    uint32_t word;  // the message's word after its id (bif::bifMsg_s: +4 value, +8 pass, +12 stage, +16 on its args)
    uint32_t bit;
  };
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  const auto* cheats = reinterpret_cast<const bif::bifMsg_s*>(msg);
  const uint32_t words[] = {cheats->value.u, cheats->pass, cheats->growthStage.u, cheats->arg[0].u, cheats->arg[1].u, cheats->arg[2].u};
  constexpr CheatBit kBits[] = {{0, 31}, {1, 30}, {2, 29}, {3, 28}, {5, 27}};
  uint32_t flags = part->cheatFlags;
  for (const CheatBit& cheat : kBits) {
    flags = (flags & ~(1u << cheat.bit)) | ((words[cheat.word] & 1u) << cheat.bit);
    part->cheatFlags = flags;
  }
  const uint32_t never = words[4];
  part->lifespan.cheatFlags = (part->lifespan.cheatFlags & ~kNeverAges) | (never << 31);
  const uint32_t now = part->cheatFlags;
  if ((now & kBifPlantCheatThreeCatalysts) != 0) {
    entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts(plant, 3);
  } else if ((now & kBifPlantCheatRandomCatalysts) != 0) {
    const float roll = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
    const int32_t count = fpu::ConvertToInt32TowardZero((roll - 1.0f) * 4.0f);
    entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts(plant, count);
  }
}

// Message 479: whether the plant can be placed here (copied to two more answers): a plant that can be planted asks the
// cursor (a venus flytrap is not checked against avatars); when it cannot, the blocked answer is set and the avatars
// it would intersect are listed.
void HandleCanBePlaced(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
  if (entityAvatarPinataBifPlantInstGetCanBePlanted(plant) != 0) {
    const uint32_t checkAvatars = BifPlantOf(plant)->specialAbility != kAbilityAttackAnimals ? 1u : 0u;
    place->placed = support::supportPinataCursorCanBePlaced(plant, place->scene, checkAvatars);
  } else {
    place->placed = 0;
  }
  const uint32_t placed = place->placed;
  place->placedA = placed;
  place->placedB = placed;
  if (placed != 0) {
    return;
  }
  place->blocked = 1;
  pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(plant, place->scene, place->notify, place->blockers, place->ignore);
}

// Message 160: an avatar left the scene: the bif part manager hears of it, the plant's look at is removed when it is
// the plant's own, and a poisoner gone ends the poison (else a flytrap's target gone is forgotten).
void HandleAvatarRemoved(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  obj::objInst_s* manager = Manager(part);
  if (manager != nullptr) {
    SendMsg(manager, msg);
  }
  scene::sceneLookAt_s* lookAt = part->lookAt;
  if (lookAt != nullptr && lookAt->avatar.get() == plant) {
    scene::sceneLookAtRemove(lookAt, plant->scene);
  }
  avatar::avatarInst_s* removed = reinterpret_cast<AvatarMsg*>(msg)->avatar;
  if (part->poisonedBy.get() == removed) {
    part->treatSurfaceAsExcluded = 0;
  } else if (part->attackTarget.get() == removed) {
    part->attackTarget = nullptr;
  }
}

}  // namespace

// _entityAvatarPinataBifPlantMessageHandler(plant, msg): the plant's messages. A plant being eaten (mode 17) hands
// them all to the eat handler first. The rest go by id: its growth, water, catalysts, flower heads, owner, packing and
// sale, the venus flytrap's attacks and the live messages of other boxes; most then go on to the pinata avatar's
// handler, whose answer is returned. Scene insert, impacts and most live messages return their own handler's answer;
// a few answers return 1 where the original leaves the plant in r3.
uint32_t _entityAvatarPinataBifPlantMessageHandler(avatar::avatarInst_s* plant, obj::objMsg_s* msg) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  // Retail quirk: a plant without juice reads its stats at guest address 0 plus the field, as the original does.
  const StatsPlant* stats = JuiceOf(plant) != nullptr ? Stats(plant) : nullptr;
  const uint32_t mode = static_cast<uint32_t>(part->mode);
  auto* words = reinterpret_cast<bif::bifMsg_s*>(msg);
  if (mode == kModeBeingEaten) {
    support::supportPinataAvatarEatMessageHandler(plant, &part->eatData, part->foodSource, msg);
    return PassOn(plant, msg);
  }
  switch (msg->id) {
    case kMsgAnimationEvent:
      HandleAnimationEvent(plant, mode, msg);
      break;
    case kMsgDeflected: {
      auto* deflected = reinterpret_cast<AvatarMsg*>(msg);
      if (mode != kModeDieing && mode != kModeDeathFromSpadeImpact && part->maturity > 2 && !IsClient()) {
        entityAvatarPinataBifPlantWeedTick(plant, deflected->avatar);
      }
      deflected->handled = 1;
      break;
    }
    case kMsgSceneInsert:
      return entityAvatarPinataBifPlant_meHandleSceneInsertMsg(plant, stats, msg);
    case kMsgLiveMessageReceived:
      return HandleLiveMessage(plant, msg);
    case kMsgSceneAvatarRemoved:
      HandleAvatarRemoved(plant, msg);
      break;
    case kMsgScenePostLoaded:
      if (support::supportPinataObjIsDecoy(plant) == 0) {
        avatar::avatarAnimManagerRegister(plant);
      }
      break;
    case kMsgSceneBegin:
      if (support::supportPinataObjIsDecoy(plant) == 0) {
        avatar::avatarAnimManagerRegister(plant);
      }
      ForwardToManager(plant, msg);
      break;
    case kMsgSceneEnd:
    case kMsgPartsCount:  // 377, GetNumFlowerHeads
    case kMsgGetBifBranchFromAnim:
    case kMsgGetBifBranchFromVertexPathUid:
    case kMsgSetAnimCycle:
    case kMsgSetAnimDuration:
    case kMsgWaterMeterInDangerLevels:
    case kMsgSetProduceWillFallNext:
    case kMsgGetBifPartByUid:
    case kMsgGetJournalData:
      ForwardToManager(plant, msg);
      break;
    case kMsgSceneLookAtRemoved: {
      scene::sceneLookAt_s* lookAt = reinterpret_cast<LookAtMsg*>(msg)->lookAt;
      if (part->lookAt.get() == lookAt) {
        part->lookAt = nullptr;
      }
      break;
    }
    case kMsgGetAge:
      words->value.f = part->maturity > 2 ? 1.0f : 0.5f;
      break;
    case kMsgSetOwner:
      entityAvatarPinataBifPlant_meHandleSetOwnerMsg(plant, msg);
      break;
    case kMsgGetPoliteName: {
      auto* text = reinterpret_cast<TextMsg*>(msg);
      std::snprintf(text->buffer, text->size, "%s bifplant", AsCommonStats(stats)->name);
      break;
    }
    case kMsgStartEating:
      _entityAvatarPinataBifPlantInstSetMode(plant, kModeBeingEaten);
      break;
    case kMsgWater:
      HandleWater(plant, stats, msg);
      break;
    case kMsgGetFoodSource:
      reinterpret_cast<ReplyMsg<scene::scenePinataFoodSource_s>*>(msg)->reply = part->foodSource;
      break;
    case kMsgGetIsTooDry:
      if (!(part->watermeter.level > part->watermeter.spec.levels[1])) {
        words->value.u = 1;
      }
      break;
    case kMsgGetIsTooWet:
      if (mode == kModeMature && !(part->watermeter.level < part->watermeter.spec.levels[4])) {
        words->value.u = 1;
      }
      break;
    case kMsgGetWarningWet: {
      // How far a growing plant's level is from the ideal high towards too wet, 0 to 1.
      if (part->maturity != 2) {
        break;
      }
      const bif::bifWatermeter_s* meter = &part->watermeter;
      const float high = meter->spec.levels[3];
      float level = meter->level;
      float warning = 0.0f;
      if (high < level) {
        const float wet = meter->spec.levels[4];
        level = std::min(level, wet);
        warning = (level - high) / (wet - high);
      }
      words->value.f = warning;
      break;
    }
    case kMsgAbilityModify:
      if (words->pass == static_cast<uint32_t>(kAbilityModifyBlocked)) {
        return 1;
      }
      break;
    case kMsgAvatarPacked:
      HandleAvatarPacked(plant, mode, msg);
      break;
    case kMsgAvatarUnpacked:
      if (reinterpret_cast<AvatarMsg*>(msg)->avatar.get() == plant) {
        _entityAvatarPinataBifPlantInstSetMode(plant, static_cast<uint32_t>(part->prevMode));
        if ((stats->plantMask & kBifPlantStatsWaterFlower) != 0) {
          meSetRequiredRotation(plant, plant->scene);
        }
      }
      break;
    case kMsgAvatarUnmarked:
      if (reinterpret_cast<AvatarMsg*>(msg)->avatar.get() == plant) {
        _entityAvatarPinataBifPlantInstSetMode(plant, static_cast<uint32_t>(part->prevMode));
        SetInPlay(plant, 1u);
      }
      break;
    case kMsgShouldExposePerches:
      // A flowering plant in a scene exposes no perches until it is mature (4); the answer is the plant either way, and
      // the pinata avatar never hears of it.
      if (plant->scene.get() != nullptr && (Stats(plant)->plantMask & kBifPlantStatsFlowers) != 0 && part->maturity != 4) {
        words->value.u = 0;
      }
      return 1;
    case kMsgGetShouldUseAnimatedCylinder:
      if ((stats->plantMask & kBifPlantStatsVegetable) != 0 && part->specialAbility == kAbilityAttackAnimals) {
        words->value.u = 0;
      }
      break;
    case kMsgBifPartHasFinishedAnimating: {
      entityAvatarPinataBifPlantGrowthStage_s* group = StageGroupOf(part, msg);
      if (group->hasReceivedFinishedMsg == 0) {
        support::supportPinataBifMsgRelayMessageHandler(group, plant, msg);
      }
      break;
    }
    case kMsgUpdateNetSyncMode: {
      if (mode != kModeNetSync) {
        _entityAvatarPinataBifPlantInstSetMode(plant, kModeNetSync);
        break;
      }
      obj::objMsg_s update{};
      obj::objMsgInit(&update, kMsgUpdateNetSyncMode);
      SendMsg(Manager(part), &update);
      break;
    }
    case kMsgFlowerHeadRemoved:
      HandleFlowerHeadRemoved(plant, stats, msg);
      break;
    case kMsgFlowerHeadOpen:
      if (mode == kModeWaitForOldAge) {
        _entityAvatarPinataBifPlantInstTrySetOldAge(plant);
      }
      break;
    case kMsgDie: {
      // The time to die (when above 0) is the Old colour reason's blend time and the lifespan's time until dieing.
      const float time = words->arg[1].f;
      if (!(time <= 0.0f)) {
        part->colourDisp.spec.reasons[kColourOld].blendTime = time;
        part->lifespan.timeUntilDieing = words->arg[1].f;
      }
      part->createFlowerHeads = words->arg[0].u;
      _entityAvatarPinataBifPlantInstSetMode(plant, (stats->plantMask & kBifPlantStatsVegetable) != 0 ? kModeOldWeed : kModeOldAged);
      break;
    }
    case kMsgBifPartFullyGrown:
    case kMsgBifPartStunted:
      entityAvatarPinataBifPlant_meUpdatePlantAndGrowthStageGroup(plant, words->growthStage.i);
      break;
    case kMsgPauseBifParts:
    case kMsgGetBifPartLargestProgress:
    case kMsgCheckIfBranchesCatchingUp:
      support::supportPinataBifMsgRelayMessageHandler(StageGroupOf(part, msg), plant, msg);
      break;
    case kMsgGetWaterMeter:
      reinterpret_cast<ReplyMsg<bif::bifWatermeter_s>*>(msg)->reply = &part->watermeter;
      break;
    case kMsgGetBifSpecAid:
      stats::statsAvatarBifPlantGetSpecAid(stats, reinterpret_cast<AidMsg*>(msg)->aid);
      break;
    case kMsgCatalyst:
      if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
        entityAvatarPinataBifPlant_meHandleCatalystMsg(plant, stats, msg);
        if (IsHosting() && plant->scene.get() != nullptr) {
          net::netSyncBifSendCatalystMsg(plant, reinterpret_cast<CatalystMsg*>(msg)->kind, part->curGrowthStage);
        }
      }
      break;
    case kMsgDelayedCatalyst:
      // A node (the catalyst and its stage) on the end of the waiting list.
      AppendCatalyst(part, words->arg[0].u, words->growthStage.i);
      break;
    case kMsgGetNumGrowthStages:
      words->value.i = part->numGrowthStages;
      break;
    case kMsgGetCurrentGrowthStage:
      words->growthStage.i = part->curGrowthStage;
      break;
    case kMsgGetAnimBlendMode:
      words->value.u = kAnimBlendMode;
      break;
    case kMsgGetColourDispReasons:
      words->value.u = part->colourDisp.originReason;
      words->pass = part->colourDisp.targetReason;
      break;
    case kMsgSetPreferredSurfaces: {
      const uint32_t surfaces = words->value.u;
      if (surfaces != 0) {
        part->preferredSurfaces = surfaces;
      } else {
        entityAvatarPinataBifPlantInstSetPreferredSurfaces(plant);
      }
      break;
    }
    case kMsgGetNumWantedSeeds: {
      // One seed for a plant; a vegetable its seed count (more when old, 8), but none for a living venus flytrap.
      words->pass = 1;
      if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
        words->value.u = 1;
        break;
      }
      if (part->specialAbility == kAbilityAttackAnimals) {
        const uint32_t now = static_cast<uint32_t>(part->mode);
        if (now != kModeDeathFromSpadeImpact && now != kModeDieing) {
          words->value.u = 0;
          break;
        }
      }
      words->value.i = stats::statsAvatarBifPlantWeedGetNumSeed(stats, part->maturity == 8 ? 1u : 0u);
      break;
    }
    case kMsgGetSeedDistScale:
      words->value.f = stats->weed.seedDist;
      break;
    case kMsgNotifyOwnerOfNewProduce:
      part->numSeedsProduced += words->value.i;
      break;
    case kMsgGetNumProduceProduced:
      words->value.i = part->numSeedsProduced;
      break;
    case kMsgGetParentAttachedTo: {
      // The plant itself, unless a poisonous vegetable or the message already has a parent.
      auto* parent = reinterpret_cast<ReplyMsg<avatar::avatarInst_s>*>(msg);
      if ((stats->plantMask & kBifPlantStatsVegetable) != 0 && part->specialAbility == kAbilityPoisonAnimals) {
        break;
      }
      if (parent->given.get() == nullptr) {
        parent->reply = plant;
      }
      break;
    }
    case kMsgGetSafeApproachDistance: {
      const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(plant, kVolumeInteract, 0u, 0xFFFFFFFFu, 0u);
      words->value.f = avatar::avatarVolumeUnitGetRadius(volume);
      break;
    }
    case kMsgSetFullyGrown:
      entityAvatarPinataBifPlant_meHandleSetFullyGrownMsg(plant, stats, msg);
      break;
    case kMsgGetIsWeed:
      words->value.u = stats->plantMask & kBifPlantStatsVegetable;
      break;
    case kMsgPoisonAvatar: {
      avatar::avatarInst_s* poisoner = reinterpret_cast<AvatarMsg*>(msg)->avatar;
      part->treatSurfaceAsExcluded = 1;
      part->poisonedBy = poisoner;
      if (IsHosting()) {
        net::netSyncBifSendPoisoned(plant, reinterpret_cast<AvatarMsg*>(msg)->avatar);
      }
      break;
    }
    case kMsgVisionCardCheats:
      HandleVisionCardCheats(plant, msg);
      break;
    case kMsgWaterFromRemote:
      HandleWaterFromRemote(plant, msg);
      break;
    case kMsgDrinkWater: {
      // A drink takes the level down to the ideal low.
      bif::bifWatermeter_s* meter = &part->watermeter;
      if (!(meter->level <= meter->spec.levels[2])) {
        bif::bifWatermeterSetLevel(meter, meter->spec.levels[2]);
      }
      break;
    }
    case kMsgImpact:
    case kMsgBifPartImpact:
      return entityAvatarPinataBifPlant_meHandleImpactMsg(plant, msg);
    case kMsgIsHappy:
      words->value.u = part->isHappy;
      break;
    case kMsgGetBifFactory:
      reinterpret_cast<ReplyMsg<bif::bifFactory_s>*>(msg)->reply = part->factory;
      break;
    case kMsgGetBifTrunk:
      reinterpret_cast<ReplyMsg<bif::bifPartInst_s>*>(msg)->reply = part->collaboration;
      break;
    case kMsgProjectileHitTarget: {
      auto* hit = reinterpret_cast<ProjectileHitMsg*>(msg);
      if (!IsClient()) {
        entityAvatarPinataBifPlantWeed_meAffectAvatar(plant, stats, hit->avatar);
      }
      // The original also passes the normal in r5; the effect reads only the projectile and the point.
      support::supportPinataFlightTargetStartEffect(hit->projectile, hit->point);
      hit->handled = 1;
      break;
    }
    case kMsgCanBePlaced:
      HandleCanBePlaced(plant, msg);
      break;
    case kMsgIsAvailableForInteraction:
      if ((stats->plantMask & kBifPlantStatsVegetable) != 0) {
        words->value.u = part->maturity == 4 ? 1u : 0u;
      }
      break;
    case kMsgGetNumObjectsOnAvatar:
      words->value.i = ManagerPartsCount(plant);
      break;
    case kMsgGetMaturity:
      words->value.i = part->maturity;
      break;
    case kMsgSetMarkedForSale:
      if (words->value.u != 0) {
        if (mode == kModeTolerateExcludedSurface) {
          part->wantedMode = part->prevMode;
        }
        part->prevMode = static_cast<int32_t>(mode);
        _entityAvatarPinataBifPlantInstSetMode(plant, kModeMarkedForSale);
      } else {
        _entityAvatarPinataBifPlantInstSetMode(plant, static_cast<uint32_t>(part->prevMode));
      }
      break;
    default:
      break;
  }
  return PassOn(plant, msg);
}
DETIP_NATIVE(sub_8230AEC0, _entityAvatarPinataBifPlantMessageHandler);

}  // namespace detip::native::entity
