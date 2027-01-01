// player_netsync, native: the player's net sync (stage 1 game/player/player_netsync.cpp): its script stats packed as bit
// fields, its permissions, history events, auto stats, tools, eggs and the party map sent to the session, and the
// handler of the player messages the other machines send.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_support.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_fpu.h"
#include "ml/ml_net.h"

namespace detip::native::player {

namespace {

using garden::support::kBoolPack;
using garden::support::kTagPack;
using garden::support::Pack;
using garden::support::SendToConnectedMembers;

// The pinata net packs this file sends and reads (offsets into g_netPackPinataWorkspace): the script stat, the auto
// stat, the history header, the 32 bit value, the 8 bit tool and the permissions.
constexpr uint32_t kStatPack = 160;
constexpr uint32_t kAutoStatPack = 176;
constexpr uint32_t kHistoryPack = 304;
constexpr uint32_t kValuePack = 432;
constexpr uint32_t kToolPack = 464;
constexpr uint32_t kPermissionsPack = 592;

// The messages this file sends.
constexpr uint32_t kMsgPermissions = 63;
constexpr uint32_t kMsgPartyMapState = 95;
constexpr uint32_t kMsgToolConfiscated = 322;
constexpr uint32_t kMsgAddPlayerHistoryEvent = 323;
constexpr uint32_t kMsgPinataScriptStat = 324;
constexpr uint32_t kMsgIncDecPinataAutoScript = 325;
constexpr uint32_t kMsgOpenPartyMap = 327;
constexpr uint32_t kMsgEggStats = 328;
constexpr uint32_t kSessionKeyCurrent = 101;

// The player messages the handler takes, from the credits balance (315) to an egg's stats (328).
constexpr uint32_t kMsgCreditsBalance = 315;
constexpr uint32_t kMsgCreditsChange = 316;
constexpr uint32_t kMsgPoints = 317;
constexpr uint32_t kMsgLevel = 318;
constexpr uint32_t kMsgTime = 319;
constexpr uint32_t kMsgAward = 320;
constexpr uint32_t kMsgLabel = 321;
constexpr uint32_t kMsgUnlockSingleItem = 326;

// The garden stats (4 to 170), and the shops whose cached word (their last, -1 for none) a change of one clears, in the
// order the original clears them.
constexpr int32_t kFirstGardenStat = 4;
constexpr int32_t kGardenStatEnd = 171;
constexpr uint32_t kGardenStatShops[] = {4, 3, 6, 2};

// The auto player stats an egg counts (by tag), and the player stats they set.
constexpr uint32_t kAutoStatEggA = 34;
constexpr uint32_t kAutoStatEggB = 33;
constexpr uint32_t kStatFirstEggA = 9214;
constexpr uint32_t kStatEggA = 9241;
constexpr uint32_t kStatFirstEggB = 9213;
constexpr uint32_t kStatEggB = 9240;
constexpr uint32_t kStatEggBoth = 9242;

// The party map's defaults: no country, no challenge, no tutorial step; the challenges' tutorial modes.
constexpr uint32_t kNoCountry = 23;
constexpr int32_t kChallengesTutorialA = 4;
constexpr int32_t kChallengesTutorialB = 5;

// The bits a pack's first entry takes.
uint32_t FirstEntryBits(live::netPackInst_s* pack) {
  return net::netPackInstGetFirstEntryBits(pack);
}

// A player's session key as the key pack takes it: the byte, sign extended.
uint32_t KeyWord(const playerInst_s* player) {
  return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(player->key)));
}

// The largest value of a stat's width, and the bits that value takes (32 less cntlzw).
uint32_t StatMaximum(uint32_t stat) {
  int32_t width = static_cast<int32_t>(pinatascript::pinatascriptPlayerStatGetWidth(stat));
  uint32_t maximum = 1;
  while (width > 0) {
    maximum <<= 1;
    --width;
  }
  return maximum - 1;
}

uint32_t BitsOf(uint32_t maximum) {
  return 32 - static_cast<uint32_t>(std::countl_zero(maximum));
}

// A message to everyone in the session of group 0, on the game channel.
void SendToAll(uint32_t msgId, const void* buffer, uint32_t bits) {
  live::liveSessionGroupSendMessage(live::liveSessionsGetGroupZero(), kSendToAll, 0xFFFFFFFFu, 1u, msgId, kMsgChannel, nullptr, buffer, bits, 0u);
}

}  // namespace

// playerNetSyncCompressStat(player, stat, buffer, offset) (name proposed): the stat (clamped to its width) packed in
// the bits its width's maximum needs at *offset, which moves past them. The value goes through a big endian word, the
// top bits first, as the original's stack word does.
void playerNetSyncCompressStat(const playerInst_s* player, uint32_t stat, uint8_t* buffer, uint32_t* offset) {
  uint32_t value = pinatascript::pinatascriptPlayerStatInstGetStat(player->profile->stats, stat);
  const uint32_t maximum = StatMaximum(stat);
  const uint32_t bitOffset = *offset;
  const uint32_t bits = BitsOf(maximum);
  value = std::min(value, maximum);
  const uint32_t shift = 32 - bits;
  uint8_t staged[4];
  StoreWordBigEndian(staged, shift >= 32 ? 0u : value << shift);
  ml::mlNetCompressBlob(staged, 0u, buffer, bitOffset, bits);
  *offset += bits;
}
DETIP_NATIVE(sub_82530C08, playerNetSyncCompressStat);

// playerNetSyncDecompressStat(player, stat, buffer, offset) (name proposed): a stat unpacked from the bits its width's
// maximum needs at *offset (clamped to that maximum), *offset moved past them, and the stat set for the player when
// there is one. A garden stat (4 to 170) also clears four of the garden's shops' cached words. Retail quirk: without a
// garden the original writes those words near guest address 0; natively they are skipped.
void playerNetSyncDecompressStat(playerInst_s* player, int32_t stat, const uint8_t* buffer, uint32_t* offset) {
  const uint32_t maximum = StatMaximum(static_cast<uint32_t>(stat));
  uint8_t staged[4] = {};
  const uint32_t bits = BitsOf(maximum);
  ml::mlNetCompressBlob(buffer, *offset, staged, 0u, bits);
  const uint32_t shift = 32 - bits;
  uint32_t value = shift >= 32 ? 0u : LoadWordBigEndian(staged) >> shift;
  value = std::min(value, maximum);
  *offset += bits;
  if (player == nullptr) {
    return;
  }
  pinatascript::pinatascriptPlayerStatInstSetStat(player->profile->stats, static_cast<uint32_t>(stat), value, 0u, player);
  if (stat < kFirstGardenStat || stat >= kGardenStatEnd) {
    return;
  }
  for (const uint32_t shop : kGardenStatShops) {
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    if (garden != nullptr) {
      garden->shops[shop].unknown_24 = -1;
    }
  }
}
DETIP_NATIVE(sub_82530CA8, playerNetSyncDecompressStat);

// meHandlePinataScriptMsg(msg, msgOffset): a player's script stat received: the sender's key, the stat, then the stat's
// value unpacked for the player.
void meHandlePinataScriptMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t key = 0;
  uint32_t stat = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  const uint8_t* const bytes = static_cast<const uint8_t*>(buffer);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  const uint32_t bits = net::netPackCommonCompressSessionKeyFrom(bytes, &key, 0u);
  playerInst_s* player = playerInstGetFromKey(key);
  net::netPackInstCompressFrom(Pack(kStatPack), buffer, &stat, 0u, bits);
  uint32_t offset = FirstEntryBits(Pack(kStatPack)) + bits;
  if (player != nullptr) {
    playerNetSyncDecompressStat(player, static_cast<int32_t>(stat), bytes, &offset);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82530D98, meHandlePinataScriptMsg);

// meHandleIncDecPinataAutoScriptMsg(msg, msgOffset): an auto player stat change received (the stat, the tag and whether
// it rises) and applied here.
void meHandleIncDecPinataAutoScriptMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t raise = 0;
  uint32_t tag = 0;
  uint32_t stat = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  net::netPackInstCompressFrom(Pack(kAutoStatPack), buffer, &stat, 0u, 0u);
  const uint32_t statBits = FirstEntryBits(Pack(kAutoStatPack));
  net::netPackInstCompressFrom(Pack(kTagPack), buffer, &tag, 0u, statBits);
  net::netPackPinataCompressBoolFrom(static_cast<const uint8_t*>(buffer), &raise, FirstEntryBits(Pack(kTagPack)) + statBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(stat, static_cast<int32_t>(tag), static_cast<int32_t>(raise));
}
DETIP_NATIVE(sub_82530FA8, meHandleIncDecPinataAutoScriptMsg);

// playerNetSyncSendPermissions(player): the player's key and permissions sent to everyone in the session. (The
// original's callers pass a second word it does not read.)
void playerNetSyncSendPermissions(const playerInst_s* player) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = KeyWord(player);
  net::netPackInstCompressTo(net::netPackGetCursorMemberPack(), buffer, &value, 0u, 0u);
  value = player->permissions;
  const uint32_t keyBits = FirstEntryBits(net::netPackGetCursorMemberPack());
  net::netPackInstCompressTo(Pack(kPermissionsPack), buffer, &value, 0u, keyBits);
  SendToAll(kMsgPermissions, buffer, net::netPackInstGetBits(Pack(kPermissionsPack)) + keyBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531090, playerNetSyncSendPermissions);

// meHandlePermissions(msg, msgOffset): a player's permissions received and set for that player.
void meHandlePermissions(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t key = 0;
  uint32_t permissions = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  const uint32_t bits = net::netPackCommonCompressSessionKeyFrom(static_cast<const uint8_t*>(buffer), &key, 0u);
  playerInst_s* player = playerInstGetFromKey(key);
  net::netPackInstCompressFrom(Pack(kPermissionsPack), buffer, &permissions, 0u, bits);
  if (player != nullptr) {
    playerInstSetPermissions(player, permissions);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531190, meHandlePermissions);

// playerNetSyncSendAddPlayerHistoryEvent(event): a player history event sent to everyone in the session (an empty
// history header, then the event in the tag pack). The original's first two arguments are not read.
void playerNetSyncSendAddPlayerHistoryEvent(uint32_t event) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = 0;
  net::netPackInstCompressTo(Pack(kHistoryPack), buffer, &value, 0u, 0u);
  value = event;
  const uint32_t headerBits = FirstEntryBits(Pack(kHistoryPack));
  net::netPackInstCompressTo(Pack(kTagPack), buffer, &value, 0u, headerBits);
  SendToAll(kMsgAddPlayerHistoryEvent, buffer, FirstEntryBits(Pack(kTagPack)) + headerBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531628, playerNetSyncSendAddPlayerHistoryEvent);

// playerNetSyncSendPinataScriptStat(player, stat): the player's key, the stat and the stat's value sent to everyone in
// the session. The original's second argument is not read.
void playerNetSyncSendPinataScriptStat(const playerInst_s* player, uint32_t stat) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = KeyWord(player);
  net::netPackInstCompressTo(net::netPackGetCursorMemberPack(), buffer, &value, 0u, 0u);
  value = stat;
  const uint32_t keyBits = FirstEntryBits(net::netPackGetCursorMemberPack());
  net::netPackInstCompressTo(Pack(kStatPack), buffer, &value, 0u, keyBits);
  value = FirstEntryBits(Pack(kStatPack)) + keyBits;
  playerNetSyncCompressStat(player, stat, static_cast<uint8_t*>(buffer), &value);
  SendToAll(kMsgPinataScriptStat, buffer, value);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82530AE8, playerNetSyncSendPinataScriptStat);

// meHandleOpenPartyMapMsg(msg, msgOffset) (name proposed): another machine opened the party map: the sender's player is
// flagged and the map opened here with the three values received. Retail quirk: the original does not test for an
// unknown player, whose flags it reads and writes at guest address 7820; natively that flag is skipped.
void meHandleOpenPartyMapMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t key = 0;
  uint32_t third = 0;
  uint32_t second = 0;
  uint32_t first = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  uint32_t bits = net::netPackCommonCompressSessionKeyFrom(static_cast<const uint8_t*>(buffer), &key, 0u);
  playerInst_s* player = playerInstGetFromKey(key);
  if (player != nullptr) {
    player->flags |= kPlayerFlagPartyMap;
  }
  net::netPackInstCompressFrom(Pack(kValuePack), buffer, &first, 0u, bits);
  bits += net::netPackInstGetBits(Pack(kValuePack));
  net::netPackInstCompressFrom(Pack(kValuePack), buffer, &second, 0u, bits);
  net::netPackInstCompressFrom(Pack(kValuePack), buffer, &third, 0u, net::netPackInstGetBits(Pack(kValuePack)) + bits);
  support::supportPinataChallengesOpenPartyMap(static_cast<int32_t>(first), second, third);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531510, meHandleOpenPartyMapMsg);

// playerNetSyncSendIncDecPinataAutoScriptStat(stat, tag): an auto player stat raised for the tag sent to everyone in
// the session (the stat, the tag and a set raise flag).
void playerNetSyncSendIncDecPinataAutoScriptStat(uint32_t stat, int32_t tag) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = stat;
  net::netPackInstCompressTo(Pack(kAutoStatPack), buffer, &value, 0u, 0u);
  value = static_cast<uint32_t>(tag);
  const uint32_t statBits = FirstEntryBits(Pack(kAutoStatPack));
  net::netPackInstCompressTo(Pack(kTagPack), buffer, &value, 0u, statBits);
  value = 1;
  const uint32_t tagBits = FirstEntryBits(Pack(kTagPack)) + statBits;
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, tagBits);
  SendToAll(kMsgIncDecPinataAutoScript, buffer, FirstEntryBits(Pack(kBoolPack)) + tagBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82530E88, playerNetSyncSendIncDecPinataAutoScriptStat);

// meHandlePlayerHistoryEvent(msg, msgOffset): a player history event received (the event and its tag) and added to the
// current player's history with the tag's base tag.
void meHandlePlayerHistoryEvent(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t tag = 0;
  uint32_t event = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  net::netPackInstCompressFrom(Pack(kHistoryPack), buffer, &event, 0u, 0u);
  net::netPackInstCompressFrom(Pack(kTagPack), buffer, &tag, 0u, FirstEntryBits(Pack(kHistoryPack)));
  playerInst_s* player = playerInstGetCurrentPlayer();
  if (player != nullptr) {
    playerHistory_s* history = player->history;
    if (history != nullptr) {
      const int32_t baseTag = support::supportPinataAnimalGetBaseTag(static_cast<int32_t>(tag));
      playerHistoryAddEventEx(history, event, baseTag, 1u);
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531718, meHandlePlayerHistoryEvent);

// meHandleToolConfiscatedMsg(msg, msgOffset): a tool's state received for the player of the sender's key: the tool,
// the seconds (an unsigned word) and which state; confiscated when the flag is clear, downgraded when set.
void meHandleToolConfiscatedMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t key = 0;
  uint32_t seconds = 0;
  uint32_t tool = 0;
  uint32_t which = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  uint32_t bits = net::netPackCommonCompressSessionKeyFrom(static_cast<const uint8_t*>(buffer), &key, 0u);
  playerInst_s* player = playerInstGetFromKey(key);
  net::netPackInstCompressFrom(Pack(kToolPack), buffer, &tool, 0u, bits);
  bits += net::netPackInstGetBits(Pack(kToolPack));
  net::netPackInstCompressFrom(Pack(kToolPack), buffer, &seconds, 0u, bits);
  net::netPackPinataCompressBoolFrom(static_cast<const uint8_t*>(buffer), &which, net::netPackInstGetBits(Pack(kToolPack)) + bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  if (player == nullptr) {
    return;
  }
  const float time = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(seconds))));
  if (which == 0) {
    playerToolSetConfiscated(player, tool, time);
  } else {
    playerToolSetFlag(player, tool, time);
  }
}
DETIP_NATIVE(sub_825309A0, meHandleToolConfiscatedMsg);

// playerNetSyncSendToolConfiscated(player, tool, downGraded): a tool's state sent to the session's connected members:
// the player's key, the tool, its whole seconds left and whether it is downgraded. The original's second argument is
// not read.
void playerNetSyncSendToolConfiscated(const playerInst_s* player, uint32_t tool, uint32_t downGraded) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = KeyWord(player);
  net::netPackInstCompressTo(net::netPackGetCursorMemberPack(), buffer, &value, 0u, 0u);
  value = tool;
  const uint32_t keyBits = FirstEntryBits(net::netPackGetCursorMemberPack());
  net::netPackInstCompressTo(Pack(kToolPack), buffer, &value, 0u, keyBits);
  const float seconds = player->toolConfiscated[tool].timeUntilReturned;
  value = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(seconds)));
  const uint32_t toolBits = net::netPackInstGetBits(Pack(kToolPack)) + keyBits;
  net::netPackInstCompressTo(Pack(kToolPack), buffer, &value, 0u, toolBits);
  const uint32_t secondsBits = net::netPackInstGetBits(Pack(kToolPack)) + toolBits;
  value = downGraded != 0 ? 1u : 0u;
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, secondsBits);
  SendToConnectedMembers(kMsgToolConfiscated, buffer, FirstEntryBits(Pack(kBoolPack)) + secondsBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82530788, playerNetSyncSendToolConfiscated);

// playerNetSyncSendEggStats(tag, countA, countB) (name proposed): an egg of the tag sent to the session's connected
// members with which of its two auto stats to count.
void playerNetSyncSendEggStats(int32_t tag, uint32_t countA, uint32_t countB) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = static_cast<uint32_t>(tag);
  net::netPackInstCompressTo(Pack(kTagPack), buffer, &value, 0u, 0u);
  value = countA != 0 ? 1u : 0u;
  const uint32_t tagBits = FirstEntryBits(Pack(kTagPack));
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, tagBits);
  value = countB != 0 ? 1u : 0u;
  const uint32_t firstBits = FirstEntryBits(Pack(kBoolPack)) + tagBits;
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, firstBits);
  SendToConnectedMembers(kMsgEggStats, buffer, FirstEntryBits(Pack(kBoolPack)) + firstBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531840, playerNetSyncSendEggStats);

// meHandleEggStatsMsg(msg, msgOffset) (name proposed): an egg's stats received for a current player with permissions:
// each auto stat asked for counted for the tag, the player's first egg stat set when it is new, and its egg stats set
// (both kinds set a third).
void meHandleEggStatsMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t countA = 0;
  uint32_t tag = 0;
  uint32_t countB = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  const uint8_t* const bytes = static_cast<const uint8_t*>(buffer);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  net::netPackInstCompressFrom(Pack(kTagPack), buffer, &tag, 0u, 0u);
  const uint32_t tagBits = FirstEntryBits(Pack(kTagPack));
  const uint32_t firstBits = net::netPackPinataCompressBoolFrom(bytes, &countA, tagBits) + tagBits;
  net::netPackPinataCompressBoolFrom(bytes, &countB, firstBits);
  playerInst_s* player = playerInstGetCurrentPlayer();
  if (player != nullptr && player->permissions != 0) {
    const uint32_t first = countA;
    const int32_t species = static_cast<int32_t>(tag);
    if (first != 0) {
      const uint32_t had = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatEggA, species, playerInstGetCurrentPlayer());
      support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatEggA, species, 1);
      if (had == 0) {
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstEggA);
      }
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatEggA);
    }
    if (countB != 0) {
      const uint32_t had = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatEggB, species, playerInstGetCurrentPlayer());
      support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatEggB, species, 1);
      if (had == 0) {
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstEggB);
      }
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatEggB);
      if (first != 0) {
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatEggA);
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatEggBoth);
      }
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531A10, meHandleEggStatsMsg);

// playerNetSyncSendOpenPartyMap(player, address, joining): the party map's state (the player's key, the tutorial step,
// and the destination's country and challenge, or their defaults) sent to the machine at address, or with no address to
// the session's connected members. A joining machine gets message 95, else 327. Retail quirk: without a garden the
// original reads the challenges from guest address 19400; natively there are none.
void playerNetSyncSendOpenPartyMap(const playerInst_s* player, void* address, uint32_t joining) {
  uint32_t tutorialStep = 0;
  uint32_t country = 0;
  uint32_t challenge = 0;
  const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  const auto* challenges = garden != nullptr ? static_cast<const entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(garden->challenges.get()) : nullptr;
  if (challenges != nullptr) {
    const int32_t state = challenges->tutorial.mode;
    tutorialStep = 0xFFFFFFFFu;
    country = kNoCountry;
    challenge = 0xFFFFFFFFu;
    if (state == kChallengesTutorialA || state == kChallengesTutorialB) {
      tutorialStep = static_cast<uint32_t>(challenges->tutorial.challengeIndex);
    } else {
      const int32_t destination = challenges->world.latestCountryChallengeIndex;
      if (destination != -1) {
        country = static_cast<uint32_t>(challenges->world.currentDestination.detail);
        challenge = static_cast<uint32_t>(destination);
      }
    }
  }
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = KeyWord(player);
  net::netPackInstCompressTo(net::netPackGetCursorMemberPack(), buffer, &value, 0u, 0u);
  value = tutorialStep;
  uint32_t bits = FirstEntryBits(net::netPackGetCursorMemberPack());
  net::netPackInstCompressTo(Pack(kValuePack), buffer, &value, 0u, bits);
  value = country;
  bits += net::netPackInstGetBits(Pack(kValuePack));
  net::netPackInstCompressTo(Pack(kValuePack), buffer, &value, 0u, bits);
  value = challenge;
  bits += net::netPackInstGetBits(Pack(kValuePack));
  net::netPackInstCompressTo(Pack(kValuePack), buffer, &value, 0u, bits);
  bits += net::netPackInstGetBits(Pack(kValuePack));
  const uint32_t msgId = joining != 0 ? kMsgPartyMapState : kMsgOpenPartyMap;
  if (address != nullptr) {
    live::liveMsgsOutboxSendEx(0u, kSessionKeyCurrent, 1u, msgId, kMsgChannel, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
  } else {
    SendToConnectedMembers(msgId, buffer, bits);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82531268, playerNetSyncSendOpenPartyMap);

// mePlayerNetSyncMsgHandler(unused, msg, msgOffset): a player message (315 to 328) received: credits, points, level,
// play time and label set for the sender's player, or the message handed to its own handler. Returns 0.
uint32_t mePlayerNetSyncMsgHandler(uint32_t unused, live::liveMsg_s* msg, uint32_t msgOffset) {
  alignas(4) uint8_t record[64] = {};
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, record, 0u, msgOffset);
  uint32_t header = 0;
  std::memcpy(&header, record, sizeof(header));
  const uint32_t msgId = header & 0xFFFFu;
  if (msgId - kMsgCreditsBalance > kMsgEggStats - kMsgCreditsBalance) {
    return 0;
  }
  const auto unpack = [&] { live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, record, nullptr, 0u, msgOffset); };
  const playerMsgRecord_s* const fields = reinterpret_cast<const playerMsgRecord_s*>(record);
  switch (msgId) {
    case kMsgCreditsBalance: {
      unpack();
      playerInst_s* player = playerInstGetFromKey(fields->key);
      if (player != nullptr) {
        playerCreditsSetBalance(player, LoadWordBigEndian(fields->value));
      }
      break;
    }
    case kMsgCreditsChange: {
      unpack();
      playerInst_s* player = playerInstGetCurrentPlayer();
      if (player == nullptr) {
        break;
      }
      const int32_t amount = static_cast<int32_t>(LoadWordBigEndian(record));
      if (amount >= 0) {
        playerCreditsCredit(player, static_cast<uint32_t>(amount));
      } else {
        const uint32_t sign = static_cast<uint32_t>(amount >> 31);
        playerCreditsDebit(player, (static_cast<uint32_t>(amount) ^ sign) - sign);
      }
      break;
    }
    case kMsgPoints: {
      unpack();
      const uint8_t key = fields->key;
      if (key == 0xFF) {
        break;
      }
      playerInst_s* player = playerInstGetFromKey(key);
      if (player == nullptr || playerInstIsLocal(player) != 0) {
        break;
      }
      if (player->pointsValid != 0) {
        meSetPlayerPoints(player, LoadWordBigEndian(fields->value), 1u);
      } else {
        player->pendingPoints = LoadWordBigEndian(fields->value);
      }
      break;
    }
    case kMsgLevel: {
      unpack();
      const uint8_t key = fields->key;
      const int32_t member = static_cast<int8_t>(key);
      if (member == -1) {
        break;
      }
      // Only a connected member of the session of group 0 sets its level.
      const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
      if (session == nullptr) {
        break;
      }
      if (live::liveSessionInstIsMemberConnected(session, key) == 0) {
        break;
      }
      playerInst_s* player = playerInstGetFromKey(key);
      if (player != nullptr) {
        playerLevelSet(player, static_cast<int32_t>(LoadWordBigEndian(fields->value)));
      }
      break;
    }
    case kMsgTime: {
      unpack();
      playerInst_s* player = playerInstGetFromKey(fields->key);
      if (player == nullptr) {
        break;
      }
      playerInstSetTime(player, std::bit_cast<float>(LoadWordBigEndian(fields->value)));
      break;
    }
    case kMsgAward:
      meHandleAwardMsg(msg, msgOffset);
      break;
    case kMsgLabel: {
      void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
      uint8_t label[1 + sizeof(support::supportPinataLabelRawData_s)] = {};
      live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, label, buffer, 0u, msgOffset);
      playerInst_s* player = playerInstGetFromKey(label[0]);
      if (player != nullptr) {
        support::supportPinataLabelSet(&player->profile->label, reinterpret_cast<const support::supportPinataLabelRawData_s*>(label + 1));
      }
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      break;
    }
    case kMsgToolConfiscated:
      meHandleToolConfiscatedMsg(msg, msgOffset);
      break;
    case kMsgAddPlayerHistoryEvent:
      meHandlePlayerHistoryEvent(msg, msgOffset);
      break;
    case kMsgPinataScriptStat:
      meHandlePinataScriptMsg(msg, msgOffset);
      break;
    case kMsgIncDecPinataAutoScript:
      meHandleIncDecPinataAutoScriptMsg(msg, msgOffset);
      break;
    case kMsgUnlockSingleItem:
      ui::uiGameShopUnlockablesNetSyncHandleUnlockSingleItem(reinterpret_cast<const platform::online::liveMsg_s*>(msg), msgOffset);
      break;
    case kMsgOpenPartyMap:
      meHandleOpenPartyMapMsg(msg, msgOffset);
      break;
    case kMsgEggStats:
      meHandleEggStatsMsg(msg, msgOffset);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_82531C30, mePlayerNetSyncMsgHandler);

}  // namespace detip::native::player
