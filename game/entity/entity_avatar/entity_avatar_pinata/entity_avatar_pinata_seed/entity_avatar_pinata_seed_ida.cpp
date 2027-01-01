// entity_avatar_pinata_seed_ida, native: a seed planted: the plant of its stats grown where it lies (when the garden's
// budget lets it), told its value and the seed's cheat flags, and the player rewarded. Retail 0x8235DE98, never
// decompiled in stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed.cpp, so converted
// straight from the IDB.

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_ida.h"

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/garden/garden_main_ida.h"
#include "game/garden/garden_types.h"
#include "game/live/live.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_system.h"
#include "ml/ml_constants.h"

namespace detip::native::spawn {

namespace {

using avatar::avatarInst_s;

constexpr int32_t kTagNull = 1;                                   // supportPinataTag_Null

// The background class whose diggable surface the plant is put on.
constexpr uint32_t kClassBackground = 23;

// The messages the plant is told: its value (404) and the seed's cheat flags (438).
constexpr uint32_t kMsgValue = 404;
constexpr uint32_t kMsgCheatFlags = 438;

// The catalyst the plant is given when the seed was planted in a seed hole, the auto player stat counted, and the
// rewards for planting (13, 14 in a seed hole).
constexpr uint32_t kCatalystStage = 2;
constexpr uint32_t kStatPlanted = 23;
constexpr uint32_t kRewardPlant = 13;
constexpr uint32_t kRewardPlantInHole = 14;

// The seed's mode when big brother says no.
constexpr int32_t kSeedModeRest = 4;

struct ValueMsg {
  obj::objMsg_s head;
  uint32_t value;
};

struct CheatFlagsMsg {
  obj::objMsg_s head;
  uint32_t flags[7];
};

// The cheat flag each top bit of the seed's flags holds (bit 31 first), as the seed keeps them.
constexpr uint32_t kFieldForBit[] = {0, 1, 2, 3, 5, 6, 4};

// The cue lists' linear congruential random numbers, as a float in [1, 2).
float RandomOneToTwo() {
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * 1664525u + 1013904223u;
  *seed = next;
  return std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u);
}

// A message sent to an object through its class's handler.
void Send(avatarInst_s* avatar, obj::objMsg_s* msg) {
  avatar->objectInstance.func->message(&avatar->objectInstance, msg);
}

// The diggable surface of the seed's garden's first background, null when it is not a background.
diggablesurface::diggablesurfaceInst_s* GardenSurface(const avatarInst_s* seed) {
  const pinatajuice::pinatajuiceInst_s& juice = entity::avatar_support::PinataAvatarOf(seed)->juice;
  const avatarInst_s* background = app::appSceneGetFirstBackground(juice.garden->scene);
  if (background == nullptr || background->objectInstance.defId != kClassBackground) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace

// spawn_plant(seed): nothing (1) for a seed whose stats grow no plant. Else the seed marked as planted on buying, and
// when the garden's budget refuses the plant, the seed put at rest (the host telling the other boxes) and 0. Else the
// plant of the seed's stats made where the seed lies (raised onto the garden's diggable surface), turned to a random
// yaw, owned as the seed is, told its value and the seed's cheat flags; its journal entry unlocked, the seed's bundles
// freed, the plant given a catalyst when the seed was in a seed hole, the planting counted, the player who last
// directed the seed (a couch cursor's) rewarded, and the seed marked as last directed by this box's user. 1.
int32_t spawn_plant(avatarInst_s* seed) {
  const stats::statsAvatarSeed_s* stats = entity::SeedStats(seed);
  const int32_t plantTag = stats->produceDb;
  if (plantTag == kTagNull) {
    return 1;
  }
  entity::entityAvatarPinataSeedInst_s* part = entity::SeedOf(seed);
  part->plantOnBuy = 1;
  if (entity::entityAvatarPinataSeedBigBrotherSaysYes(seed, plantTag, 1) == 0) {
    entity::_entityAvatarPinataSeedSetMode(seed, kSeedModeRest);
    if (live::liveSessionInstIsHosting(0) != 0) {
      entity::entityAvatarPinataSeedNetSyncSendPlant(seed);
    }
    return 0;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(seed, &pos);
  diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(seed);
  avatar::avatarPosGet(seed, &pos);
  pos.y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &pos);
  ml::mlRot_s rot;
  rot.p = 0.0f;
  rot.r = 0.0f;
  rot.y = (RandomOneToTwo() - 1.0f) * ml::kTwoPi - ml::kPi;
  app::appScene_s* scene = seed->scene;
  const auto owner = static_cast<uint32_t>(entity::avatar_support::PinataAvatarOf(seed)->juice.owner);
  avatarInst_s* plant = spawn_supportPinataCreateGeneralEx(scene, &pos, &rot, plantTag, static_cast<avatarInst_s*>(nullptr), owner, 1.0f, 0.0f);
  ValueMsg value{};
  obj::objMsgInit(&value.head, kMsgValue);
  value.value = stats->preferredSurfaces;
  Send(plant, &value.head);
  CheatFlagsMsg cheats{};
  obj::objMsgInit(&cheats.head, kMsgCheatFlags);
  for (uint32_t bit = 0; bit < 7; ++bit) {
    cheats.flags[kFieldForBit[bit]] = (part->cheatFlags >> (31 - bit)) & 1u;
  }
  Send(plant, &cheats.head);
  support::supportPinataMsg_Send_JournalEntryUnlock(plantTag);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
  if (part->wasPlantedInASeedHole != 0) {
    support::supportPinataMsg_Send_Catalyst(plant, 0, kCatalystStage, scene, -1);
  }
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatPlanted, seed->_pinata.tag, 1);
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(seed->_teamData.get());
  const auto directedBy = static_cast<int8_t>(juice->lastDirectedBy);
  if (directedBy < 0) {
    return 1;
  }
  app::appScene_s* gardenScene = garden::gardenMainGetGardenScene();
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursor::util::SceneCursors(gardenScene), static_cast<uint8_t>(directedBy));
  if (cursor != nullptr && cursor->couch != 0) {
    support::supportPinataRewardPlayerForAction(part->wasPlantedInASeedHole != 0 ? kRewardPlantInHole : kRewardPlant, static_cast<uint8_t>(cursor->sessionKey), cursor, seed, 0);
  }
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  const uint8_t key = live::liveUserGroupIsUserSet(user) != 0 ? static_cast<uint8_t>(live::liveUserGroupGetSessionKey(user, 0)) : 0xFF;
  static_cast<pinatajuice::pinatajuiceInst_s*>(seed->_teamData.get())->lastDirectedBy = key;
  return 1;
}
DETIP_NATIVE(sub_8235DE98, spawn_plant);

}  // namespace detip::native::spawn
