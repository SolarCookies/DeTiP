// player_tool, native: which of a player's tools are confiscated or downgraded (and for how long), which tools, packets
// and bags the player may use, and the wildcard cards' names remembered with their time (stage 1
// game/player/player_tool.cpp).

#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/garden/garden_main_ida.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr uint32_t kStatPackets = 9026;
constexpr uint32_t kStatRememberedNames = 9329;
constexpr uint32_t kStatBags = 9171;
constexpr uint32_t kStatBagsUnlocked = 4632;
constexpr int32_t kBagAlwaysUnlocked = 41;
constexpr int32_t kBagAskUi = 40;
constexpr uint32_t kMsgUiQuery = 664;
constexpr uint32_t kUiQueryBag = 1850;
constexpr uint32_t kNameCharacters = 64;
constexpr float kFloatMax = 3.40282347e+38f;  // 0x82161304
constexpr float kNoTime = 0.0f;               // 0x8215C724

// The garden scene's thread, whose cursor gets the tool messages.
constexpr int32_t kGardenThread = 1;

// The character events of a returned tool (from table 383): 196 for tool 1, 167 for tool 2.
constexpr uint32_t kEventTable = 383;
constexpr uint32_t kEventToolOneBack = 196;
constexpr uint32_t kEventToolTwoBack = 167;

// The bit of each packet and bag in its stat (constant data at 0x820E8888, 60 words; other modules read it too).
constexpr uint32_t kItemBits[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 1, 0, 0, 1, 2, 3, 4, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 0, 1, 2, 3, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 0, 1, 0};

// The ui's answer to whether a bag may be used (message 664 with the query 1850).
struct uiQueryMsg_s {
  obj::objMsg_s header;
  uint32_t query;
  uint32_t answer;
};

playerToolConfiscated_s* Tool(playerInst_s* player, uint32_t tool) {
  return &player->toolConfiscated[tool];
}

// slw: a shift of 32 or more gives 0.
uint32_t Bit(uint32_t shift) {
  return (shift & 63u) >= 32u ? 0u : 1u << (shift & 31u);
}

// The player's stat, with the host's as well when there is a host.
uint32_t StatWithHost(playerInst_s* player, uint32_t stat) {
  uint32_t value = pinatascript::pinatascriptPlayerStatInstGetStat(player->profile->stats, stat);
  playerInst_s* host = playerMainGetHost();
  if (host != nullptr) {
    value |= support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, host);
  }
  return value;
}

// The profile's answer for tools 1 to 7, 0 for others.
uint32_t ProfileToolUseable(playerInst_s* player, uint32_t any, int32_t tool) {
  const uint32_t index = static_cast<uint32_t>(tool - 1);
  if (index > 6) {
    return 0;
  }
  return playerProfileGetToolIsUseable(player->profile, player, any, index);
}

}  // namespace

// playerToolReset(player): no tool confiscated or downgraded.
void playerToolReset(playerInst_s* player) {
  for (uint32_t tool = 0; tool < kPlayerTools; ++tool) {
    playerToolConfiscated_s* state = Tool(player, tool);
    state->confiscated = 0;
    state->downGraded = 0;
    state->timeUntilReturned = 0.0f;
  }
}
DETIP_NATIVE(sub_82533330, playerToolReset);

// playerToolSetConfiscated(player, tool, time): the tool confiscated for time seconds (a negative time returns it),
// told to the garden scene's cursor. (The original also leaves the time in f1 for the message, which does not read it.)
void playerToolSetConfiscated(playerInst_s* player, uint32_t tool, float time) {
  const uint32_t confiscated = time < 0.0f ? 0u : 1u;
  Tool(player, tool)->confiscated = confiscated;
  Tool(player, tool)->timeUntilReturned = time;
  support::supportPinataMsg_Send_CursorSetToolConfiscated(garden::gardenMainGetGardenScene(), player->key, tool, confiscated);
}
DETIP_NATIVE(sub_82533400, playerToolSetConfiscated);

// playerToolSetFlag(player, tool, time) (name proposed): as playerToolSetConfiscated for the tool's downgraded state.
void playerToolSetFlag(playerInst_s* player, uint32_t tool, float time) {
  const uint32_t downGraded = time < 0.0f ? 0u : 1u;
  Tool(player, tool)->downGraded = downGraded;
  Tool(player, tool)->timeUntilReturned = time;
  support::supportPinataMsg_Send_CursorSetToolDownGraded(garden::gardenMainGetGardenScene(), player->key, tool, downGraded);
}
DETIP_NATIVE(sub_82533478, playerToolSetFlag);

// playerGetToolLevel(player, tool, any): the tool's level: its base (10, 18, 21, 27 and 43 for tools 1, 2, 3, 4 and 6)
// plus the profile's answer.
uint32_t playerGetToolLevel(playerInst_s* player, int32_t tool, uint32_t any) {
  const uint32_t useable = ProfileToolUseable(player, any, tool);
  uint32_t base = 0;
  switch (tool) {
    case 1:
      base = 10;
      break;
    case 2:
      base = 18;
      break;
    case 3:
      base = 21;
      break;
    case 4:
      base = 27;
      break;
    case 6:
      base = 43;
      break;
    default:
      break;
  }
  return base + useable;
}
DETIP_NATIVE(sub_82533620, playerGetToolLevel);

// playerGetToolIsUseable(player, tool, any): whether the player may use the tool: a player with permissions, not tool 3
// in the starter stage, the tool not confiscated, and the profile allows it.
int32_t playerGetToolIsUseable(playerInst_s* player, int32_t tool, uint32_t any) {
  const uint32_t permissions = player->permissions;
  if (permissions == 0 || (permissions == 1 && tool == 3)) {
    return 0;
  }
  if (Tool(player, static_cast<uint32_t>(tool))->confiscated != 0) {
    return 0;
  }
  return ProfileToolUseable(player, any, tool) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825336D8, playerGetToolIsUseable);

// playerGetPacketIsUseable(player, packet): whether the player (or the host) has unlocked the packet.
int32_t playerGetPacketIsUseable(playerInst_s* player, uint32_t packet) {
  const uint32_t packets = StatWithHost(player, kStatPackets);
  return (Bit(kItemBits[packet]) & packets) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82533790, playerGetPacketIsUseable);

// playerHasSpecialPacket(player): whether the packets stat (the host's as well) is above 2.
int32_t playerHasSpecialPacket(playerInst_s* player) {
  return StatWithHost(player, kStatPackets) > 2 ? 1 : 0;
}
DETIP_NATIVE(sub_82533818, playerHasSpecialPacket);

// playerGetBagIsUseable(player, bag): whether the bag is unlocked (any bag but 41 only once bags are), the ui agrees for
// bag 40, and the tutorial is not running.
int32_t playerGetBagIsUseable(playerInst_s* player, int32_t bag) {
  pinatascript::pinatascriptPlayerStatInst_s* stats = player->profile->stats;
  const uint32_t bags = pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatBags);
  if ((bags & Bit(kItemBits[bag])) == 0) {
    return 0;
  }
  if (bag != kBagAlwaysUnlocked && pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatBagsUnlocked) == 0) {
    return 0;
  }
  if (bag == kBagAskUi) {
    uiQueryMsg_s msg;
    obj::objMsgInit(&msg.header, kMsgUiQuery);
    msg.query = kUiQueryBag;
    msg.answer = 0;
    ui::uiSystemMessageHandler(&msg);
    if (msg.answer == 0) {
      return 0;
    }
  }
  return playerGetWorkspace()->tutorialFlag == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82533880, playerGetBagIsUseable);

// playerRememberedNameAdd(player, name, seconds) (name proposed): a name (64 characters) remembered on a wildcard card
// until the player's time plus seconds, in the first of the 100 cards that has expired, else in the one that expires
// first; the distinct names are counted again on the next playerRememberedNamesCount. A slot of -1 (every card's time
// NaN or the float maximum) writes the 76 bytes before the first card, as the original does.
void playerRememberedNameAdd(playerInst_s* player, const char* name, double seconds) {
  playerWildcards_s& vision = player->vision;
  const float now = player->time.playedPinataSecs;
  int32_t slot = -1;
  for (uint32_t index = 0; index < kWildcardCards; ++index) {
    if (now > vision.cards[index].expirePinataTimeInSecs) {
      slot = static_cast<int32_t>(index);
      break;
    }
  }
  if (slot < 0) {
    float earliest = kFloatMax;
    for (uint32_t index = 0; index < kWildcardCards; ++index) {
      const float until = vision.cards[index].expirePinataTimeInSecs;
      if (until < earliest) {
        earliest = until;
        slot = static_cast<int32_t>(index);
      }
    }
  }
  playerWildcardCard_s* card = slot < 0 ? &vision.unknown_00 : &vision.cards[slot];
  card->expirePinataTimeInSecs = static_cast<float>(static_cast<double>(now) + seconds);
  libcmt::strncpy_s(card->hexString, kWildcardHexBytes, name, kNameCharacters);
  vision.dirty = 1;
}
DETIP_NATIVE(sub_82533A98, playerRememberedNameAdd);

// playerRememberedNamesCount(player) (name proposed): the distinct remembered names, counted again (and set as the
// player stat 9329) when a name was added since the last count. Each name's duplicates later among the cards are
// marked counted.
uint32_t playerRememberedNamesCount(playerInst_s* player) {
  playerWildcards_s& vision = player->vision;
  if (vision.dirty == 0) {
    return vision.uniqueCount;
  }
  vision.uniqueCount = 0;
  for (playerWildcardCard_s& card : vision.cards) {
    card.counted = 0;
  }
  for (uint32_t index = 0; index < kWildcardCards; ++index) {
    const playerWildcardCard_s& card = vision.cards[index];
    if (card.hexString[0] == 0 || card.counted != 0) {
      continue;
    }
    ++vision.uniqueCount;
    for (uint32_t later = index + 1; later < kWildcardCards; ++later) {
      playerWildcardCard_s& other = vision.cards[later];
      if (std::strncmp(card.hexString, other.hexString, kNameCharacters) == 0) {
        other.counted = 1;
      }
    }
  }
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatRememberedNames, vision.uniqueCount);
  vision.dirty = 0;
  return vision.uniqueCount;
}
DETIP_NATIVE(sub_82533BA8, playerRememberedNamesCount);

// playerToolTick(player): every confiscated or downgraded tool's time runs down by the frame's seconds (while not below
// 0); for a player with permissions, once it runs out the tool comes back: both states cleared and sent to the garden
// thread's cursor, and for the local player tools 1 and 2 tell the player with a character event.
void playerToolTick(playerInst_s* player) {
  for (uint32_t tool = 0; tool < kPlayerTools; ++tool) {
    playerToolConfiscated_s* state = Tool(player, tool);
    if (state->confiscated == 0 && state->downGraded == 0) {
      continue;
    }
    if (!(state->timeUntilReturned < kNoTime)) {
      state->timeUntilReturned -= gl::glTickerGetSecs();
    }
    if (player->permissions == 0 || state->timeUntilReturned > kNoTime) {
      continue;
    }
    Tool(player, tool)->confiscated = 0;
    Tool(player, tool)->downGraded = 0;
    support::supportPinataMsg_Send_CursorSetToolConfiscated(app::appSceneGetThreadWorkspace(kGardenThread), player->key, tool, 0u);
    support::supportPinataMsg_Send_CursorSetToolDownGraded(app::appSceneGetThreadWorkspace(kGardenThread), player->key, tool, 0u);
    if (playerInstIsLocal(player) == 0) {
      continue;
    }
    if (tool == 1) {
      game::gameEventSendCharacterFromTable(kEventTable, kEventToolOneBack, nullptr, nullptr, nullptr, 1u);
    } else if (tool == 2) {
      game::gameEventSendCharacterFromTable(kEventTable, kEventToolTwoBack, nullptr, nullptr, nullptr, 1u);
    }
  }
}
DETIP_NATIVE(sub_825334F8, playerToolTick);

// playerToolConfiscated_Serialise(stream, state): whether the tool is confiscated and downgraded, and the time until it
// is returned. Returns 1.
int32_t playerToolConfiscated_Serialise(serialiseStream_s* stream, playerToolConfiscated_s* state) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerToolConfiscated_s));
  serialise::RWBool(stream, &state->confiscated, "confiscated");
  serialise::RWBool(stream, &state->downGraded, "downGraded");
  serialise::RWFloat(stream, &state->timeUntilReturned, "timeUntilReturned");
  return 1;
}
DETIP_NATIVE(sub_82533958, playerToolConfiscated_Serialise);

}  // namespace detip::native::player
