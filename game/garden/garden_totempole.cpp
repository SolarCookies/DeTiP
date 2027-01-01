// garden_totempole, native: the garden's totem pole and the heads the player earns for it (stage 1
// game/garden/garden_totempole.cpp).

#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar.h"
#include "game/cheats/cheats_garden.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_shop_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The totem pole's tag, and the heads: 1 to 8 are tags 860 to 867, 9 to 12 tags 799 to 802.
constexpr int32_t kTotemPoleTag = 859;
constexpr uint32_t kFirstHead = 1;
constexpr uint32_t kHeadEnd = 13;
constexpr uint32_t kFirstLateHead = 9;
constexpr int32_t kEarlyHeadTagBase = 859;
constexpr int32_t kLateHeadTagBase = 790;

// The player stat that says a head is earned, by head (the table at 820E63B4; head 0 is none).
constexpr uint32_t kHeadStats[kHeadEnd] = {9136, 9137, 9138, 9139, 9140, 9141, 9142, 9143, 9144, 9145, 9146, 9147, 9148};

// The pole's ability while it has heads.
constexpr uint32_t kAbilityHasHeads = 188;

// The totem pole search: from the origin, any range (0.0 at 8215C724), nothing asked for or ignored (the three zero
// words at 820DA08C).
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};
constexpr float kAnyRange = 0.0f;
constexpr scene::scenePinataSearchFlags_s kTotemSearch = {0u, 0u, 0u};

// A head made at the pole: both scales (1.0 at 8215C734).
constexpr float kHeadScale = 1.0f;

// The character lines a new head brings: the player's (383, line 72) and the totem pole's own (400, line 189, said
// through its stats' line aid when the table has none), and the history event of a head earned.
constexpr uint32_t kPlayerCharacter = 383;
constexpr uint32_t kPlayerHeadLine = 72;
constexpr uint32_t kPoleCharacter = 400;
constexpr uint32_t kPoleHeadLine = 189;
constexpr uint32_t kHistoryHeadEarned = 8;
constexpr uint32_t kNoLine = 0xFFFFFFFFu;

// How the pole's own line is shown (gameEventCharacterParams_s, 32 bytes on the guest; laid out as
// entity_strategy_pending_id01.h has it): its first four switches on, the rest cleared.
struct CharacterLineParams {
  uint32_t unknown_00;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t unknown_10;
  Ptr<uint32_t> answer;
  uint32_t unknown_18;
  uint32_t unknown_1C;
};

// A block of the pole's head list: the head.
using HeadEntry = Ptr<avatar::avatarInst_s>;

// The head of a tag on the pole, null for none.
avatar::avatarInst_s* FindHead(avatar::avatarInst_s* pole, int32_t tag) {
  ds::dsList2_s* const heads = &entity::PropOf(pole)->avatarStack;
  uint8_t* const end = heads->top;
  for (uint8_t* entry = heads->base; entry < end; entry += sizeof(HeadEntry)) {
    avatar::avatarInst_s* const head = reinterpret_cast<HeadEntry*>(entry)->get();
    if (entity::avatar_support::PinataAvatarOf(head)->juice.tag == tag) {
      return head;
    }
  }
  return nullptr;
}

// The pole's own line about a new head, through the head's stats' line aid.
//
// Retail quirk: a head without stats has the original copy its line aid from guest address 920; natively the aid is
// cleared.
void SayPoleLineFromStats(avatar::avatarInst_s* head) {
  uint8_t aid[stats::kAidSize] = {};
  const pinatajuice::pinatajuiceInst_s* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(head->_teamData.get());
  const stats::statsManagerUnit_s* const statsUnit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  if (statsUnit != nullptr) {
    std::memcpy(aid, stats::statsCommonGetLineAid(statsUnit->common), sizeof(aid));
  }
  CharacterLineParams params;
  gl::glMemClear1(&params, 0, static_cast<uint32_t>(sizeof(params)));
  params.unknown_0C = 1;
  params.unknown_00 = 1;
  params.unknown_08 = 1;
  params.unknown_04 = 1;
  game::gameEventSendCharacter(kPoleCharacter, aid, head, reinterpret_cast<game::gameEventCharacterParams_s*>(&params), 0u, 0u, 0u, -1, 0u, -1, 0u);
}

}  // namespace

// gardenTotemPoleConstruct(garden): the totem pole of the main garden scene found (when this garden is that scene's)
// and readied, then the heads the player has earned put on it when the scene showing has a generator. No totem pole in
// the just for fun mode.
//
// Retail quirk: with no scene showing, or one without a game workspace, the original reads guest memory near address
// 0; natively no heads are added then.
void gardenTotemPoleConstruct(gardenMain_s* garden) {
  if (player::playerGetWorkspace()->justForFunFlag != 0) {
    garden->totemPole = nullptr;
    return;
  }
  const app::appSceneUnit_s* const mainUnit = AppSceneOfId(app::kAppSceneIdGarden);
  app::appScene_s* const scene = mainUnit != nullptr ? mainUnit->scene.get() : nullptr;
  if (scene == garden->scene.get()) {
    avatar::avatarInst_s* const pole = scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &kOrigin, kTotemPoleTag, 0u, nullptr, &kTotemSearch, 0u, kAnyRange);
    garden->totemPole = pole;
    if (pole != nullptr) {
      entity::entityAvatarPinataPropInst_s* const part = entity::PropOf(pole);
      if (part->baseAvatar != nullptr) {
        part->baseAvatarChanged = 1;
        part->baseAvatar = nullptr;
      }
    }
  }
  const app::appSceneUnit_s* const holder = app::appSceneGetWorkspace()->reallyActiveScene;
  const app::appScene_s* const top = holder != nullptr ? holder->scene.get() : nullptr;
  if (top == nullptr || top->game == nullptr) {
    return;
  }
  if (top->game->generator != nullptr) {
    gardenTotemPoleTryAddHeads(garden);
  }
}
DETIP_NATIVE(sub_824E8B60, gardenTotemPoleConstruct);

// gardenTotemPoleTryAddHeads(garden): for a garden of some width, outside the just for fun mode, each head whose
// player stat the active player has is put on the pole (its player stat set, no line said) and loses its new flag.
void gardenTotemPoleTryAddHeads(gardenMain_s* garden) {
  if (!(static_cast<float>(garden->gardenWidth) > kAnyRange)) {
    return;
  }
  if (player::playerGetWorkspace()->justForFunFlag != 0) {
    return;
  }
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  for (uint32_t head = kFirstHead; head < kHeadEnd; ++head) {
    if (::detip::native::support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kHeadStats[head], player) == 0) {
      continue;
    }
    const int32_t tag = static_cast<int32_t>(head) + (head < kFirstLateHead ? kEarlyHeadTagBase : kLateHeadTagBase);
    const int32_t setStat = cheats::cheatsTotemPoleAwardsHead(tag) ? 1 : 0;  // native only: the cheat All Totems (game/cheats)
    avatar::avatarInst_s* const added = gardenTotemPoleTryAddHead(garden, tag, nullptr, 0, setStat);
    if (added != nullptr) {
      added->objectInstance._netsync.properties &= ~static_cast<uint32_t>(obj::kNetSyncNew);
    }
  }
}
DETIP_NATIVE(sub_824E8C70, gardenTotemPoleTryAddHeads);

// gardenTotemPoleRemoveHead(garden, head): head taken off the pole; the pole loses its ability once it has no heads.
void gardenTotemPoleRemoveHead(gardenMain_s* garden, avatar::avatarInst_s* head) {
  avatar::avatarInst_s* const pole = garden->totemPole;
  if (pole == nullptr) {
    return;
  }
  ds::dsList2_s* const heads = &entity::PropOf(pole)->avatarStack;
  uint8_t* const end = heads->top;
  for (uint8_t* entry = heads->base; entry < end; entry += sizeof(HeadEntry)) {
    if (reinterpret_cast<HeadEntry*>(entry)->get() == head) {
      ds::dsList2RemoveBlock(heads, entry);
      break;
    }
  }
  avatar::avatarInst_s* const current = garden->totemPole;
  if (entity::PropOf(current)->avatarStack.listSize == 0) {
    ::detip::native::support::supportPinataMsg_Send_AbilityModify(current, kAbilityHasHeads, 0u);
  }
}
DETIP_NATIVE(sub_824E9008, gardenTotemPoleRemoveHead);

// gardenTotemPoleTryAddHead(garden, tag, head, sayIt, setStat): a head of tag put on the pole unless one is there
// already: a client sets the head it was given on the pole, the host makes one at the pole and turns it on; either way
// the pole gains its ability. With setStat (and an active player) the player's stat for the head is set, the history
// told and the player's line said; with sayIt the pole says its line (through the head's stats when the table has
// none). Returns the head, null without a pole or when the head is there already.
avatar::avatarInst_s* gardenTotemPoleTryAddHead(gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* head, int32_t sayIt, int32_t setStat) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  avatar::avatarInst_s* const pole = garden->totemPole;
  if (pole == nullptr) {
    return nullptr;
  }
  if (FindHead(garden->totemPole, tag) != nullptr) {
    cheats::cheatsTotemPoleHeadAlreadyUp(tag, setStat);  // native only: the cheat All Totems (game/cheats)
    return nullptr;
  }
  avatar::avatarInst_s* added = nullptr;
  if (live::liveSessionInstIsClient(0u) != 0) {
    entity::entityAvatarPinataPropSetBase(head, pole, 1);
    ::detip::native::support::supportPinataMsg_Send_AbilityModify(garden->totemPole, kAbilityHasHeads, 1u);
    added = head;
  } else {
    ml::mlVec pos;
    ml::mlRot_s rot;
    avatar::avatarPosGet(pole, &pos);
    avatar::avatarRotGetPYR(garden->totemPole, &rot);
    added = spawn::spawn_supportPinataCreateGeneral(garden->scene, &pos, &rot, kHeadScale, tag, kHeadScale, nullptr);
    entity::entityAvatarPinataPropSetBase(added, garden->totemPole, 0);
    ::detip::native::support::supportPinataMsg_Send_AbilityModify(garden->totemPole, kAbilityHasHeads, 1u);
    ::detip::native::support::supportPinataMsg_Send_TurnOn(added);
  }
  if (player != nullptr && setStat != 0) {
    const int32_t index = tag < kTotemPoleTag ? tag - kLateHeadTagBase : tag - kEarlyHeadTagBase;
    ::detip::native::support::supportPinataMsg_Send_SetClearPlayerStat(kHeadStats[index], 1u);
    const int32_t baseTag = ::detip::native::support::supportPinataAnimalGetBaseTag(1);
    player::playerHistoryAddEventEx(player::playerInstGetHistory(player), kHistoryHeadEarned, baseTag, 1u);
    game::gameEventSendCharacterFromTable(kPlayerCharacter, kPlayerHeadLine, nullptr, nullptr, nullptr, 1u);
  }
  if (sayIt == 0) {
    return added;
  }
  if (game::gameEventSendCharacterFromTable(kPoleCharacter, kPoleHeadLine, added, nullptr, nullptr, 0u) != kNoLine) {
    return added;
  }
  SayPoleLineFromStats(added);
  return added;
}
DETIP_NATIVE(sub_824E8D58, gardenTotemPoleTryAddHead);

// gardenTotemPoleGetHeadFromTag(garden, tag): the head of tag on the pole, null in the just for fun mode or when there
// is none.
//
// Retail quirk: without a pole the original reads the head list at guest address 0xED8; natively there is no head.
avatar::avatarInst_s* gardenTotemPoleGetHeadFromTag(gardenMain_s* garden, int32_t tag) {
  if (player::playerGetWorkspace()->justForFunFlag != 0) {
    return nullptr;
  }
  avatar::avatarInst_s* const pole = garden->totemPole;
  if (pole == nullptr) {
    return nullptr;
  }
  return FindHead(pole, tag);
}
DETIP_NATIVE(sub_824E90D8, gardenTotemPoleGetHeadFromTag);

// gardenTotemPoleWorkspace_Serialise(stream, totemPole): the totem pole's pointer. Returns 1.
int32_t gardenTotemPoleWorkspace_Serialise(serialiseStream_s* stream, Ptr<avatar::avatarInst_s>* totemPole) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*totemPole)));
  serialise::RWPointer(stream, totemPole, "base");
  return 1;
}
DETIP_NATIVE(sub_824E9138, gardenTotemPoleWorkspace_Serialise);

}  // namespace detip::native::garden
