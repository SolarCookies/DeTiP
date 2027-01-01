// player_netsync_startup, native: the player's startup net sync (stage 1 game/player/player_netsync/
// player_netsync_startup.cpp): how its award ids are split into packets, the message that starts it, and the packets of
// award ids that follow.

#include "core/native.h"
#include "game/garden/garden_support.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::player {

namespace {

constexpr float kPacketShare = 0.75f;  // 0x8212BF74
constexpr uint32_t kPacketBudget = 10058;
constexpr uint32_t kMsgStartupCreate = 316;

// The award id packets: message 91 on channel 4 to the current session's machine at an address.
constexpr uint32_t kMsgAwardIds = 91;
constexpr uint32_t kMsgAwardChannel = 4;
constexpr uint32_t kSessionKeyCurrent = 101;

// The header of an award id packet (13 bytes, the original's frame): the player's key, the ids it holds, the packet's
// index and its first id's index, each word big endian and unaligned as stw leaves it.
struct playerAwardPacketHeader_s {
  uint8_t key;
  uint8_t count[4];
  uint8_t packet[4];
  uint8_t first[4];
};
static_assert(sizeof(playerAwardPacketHeader_s) == 13);

// divwu: 0 for a division by zero, as the generated code does.
uint32_t DivideUnsigned(uint32_t dividend, uint32_t divisor) {
  return divisor != 0 ? dividend / divisor : 0;
}

// twllei divisor, 0: the original's trap after a division by zero.
void TrapZero(uint32_t divisor) {
  if (divisor == 0) {
    __builtin_trap();
  }
}

// An award id's 64 bit id (its stats aid), as the guest's ld reads the 8 bytes: big endian.
uint64_t AwardKey(const award::awardId_s* award) {
  uint64_t value = 0;
  for (const uint8_t byte : award->aid) {
    value = (value << 8) | byte;
  }
  return value;
}

void SetAwardKey(award::awardId_s* award, uint64_t value) {
  for (uint32_t index = 0; index < sizeof(award->aid); ++index) {
    award->aid[index] = static_cast<uint8_t>(value >> (56 - index * 8));
  }
}

}  // namespace

// playerNetSyncStartupGetPackets(player, perPacket, total, packets) (name proposed): the player's award ids, how many go
// in a packet (three quarters of the budget per id) and the packets that takes. Traps on a zero divisor as the
// original.
void playerNetSyncStartupGetPackets(playerInst_s* player, uint32_t* perPacket, uint32_t* total, uint32_t* packets) {
  const uint32_t values = player->awardsGained.listSize;
  *total = values;
  const uint32_t rate = net::netPackInstGetBits(net::netPackGetAwardIdPack());
  const uint32_t budget = DivideUnsigned(kPacketBudget, rate);
  TrapZero(rate);
  const float share = static_cast<float>(budget) * kPacketShare;
  const uint32_t count = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(share)));
  const uint32_t whole = DivideUnsigned(values, count);
  *perPacket = count;
  TrapZero(count);
  TrapZero(count);
  const uint32_t needed = DivideUnsigned(values, count);
  *packets = needed;
  if (values - whole * count != 0) {
    *packets = needed + 1;
  }
}
DETIP_NATIVE(sub_825305B0, playerNetSyncStartupGetPackets);

// playerNetSyncStartupCreate(key, amount): the startup message (316, the amount big endian) sent on the game channel to
// the key's machine (to everyone but it for a key below 0) of the session of group 0.
void playerNetSyncStartupCreate(uint32_t key, uint32_t amount) {
  uint8_t header[4];
  StoreWordBigEndian(header, amount);
  const uint32_t mode = static_cast<int8_t>(key) < 0 ? 2u : 1u;
  live::liveSessionGroupSendMessage(live::liveSessionsGetGroupZero(), mode, key, 1u, kMsgStartupCreate, kMsgChannel, header, nullptr, 0u, 0u);
}
DETIP_NATIVE(sub_82530630, playerNetSyncStartupCreate);

// meHandleAwardMsg(msg, msgOffset) (name proposed): an award another machine gave its player, received as the award
// id's parts (its 64 bit id, its 68 byte name and its 44 byte category), and remembered for that player and taken off
// its queue.
void meHandleAwardMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t header[4] = {};
  award::awardId_s award{};
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  const uint8_t* const bytes = static_cast<const uint8_t*>(buffer);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, 0u, msgOffset);
  playerInst_s* player = playerInstGetFromKey(header[0]);
  if (player != nullptr) {
    uint64_t key = 0;
    net::netPackInstCompressFrom(net::netPackGetAwardIdPack(), buffer, &key, 0u, 0u);
    SetAwardKey(&award, key);
    uint32_t offset = net::netPackInstGetBits(net::netPackGetAwardIdPack());
    net::netPackCommonStringFrom(award.string, award::kAwardNameSize, bytes, &offset);
    net::netPackCommonStringFrom(award.catId.string, award::kCategoryIdSize, bytes, &offset);
    playerAwardsRememberAndDequeue(player, &award);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82530698, meHandleAwardMsg);

// playerNetSyncStartupSendAwards(key, address, packet) (name proposed): one packet of the key's player's award ids (the
// packet's share of them, by the startup split) sent as message 91 to the machine at address. Returns the send's
// result. The original's first argument is not read.
uint32_t playerNetSyncStartupSendAwards(uint32_t key, void* address, uint32_t packet) {
  uint32_t perPacket = 0;
  uint32_t total = 0;
  uint32_t packets = 0;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  playerInst_s* player = playerInstGetFromKey(key);
  playerNetSyncStartupGetPackets(player, &perPacket, &total, &packets);
  const uint8_t playerKey = player->key;
  const uint8_t* award = player->awardsGained.base;
  const uint8_t* const end = player->awardsGained.top;
  playerAwardPacketHeader_s header{};
  StoreWordBigEndian(header.count, 0u);
  StoreWordBigEndian(header.packet, packet);
  header.key = playerKey;
  const uint32_t inPacket = perPacket;
  const uint32_t firstIndex = static_cast<uint32_t>(static_cast<int32_t>(inPacket) * static_cast<int32_t>(packet));
  StoreWordBigEndian(header.first, firstIndex);
  uint32_t bits = 0;
  if (inPacket != 0) {
    uint32_t sent = 0;
    uint32_t index = 0;
    while (award < end) {
      if (!(index < firstIndex)) {
        const uint64_t id = AwardKey(reinterpret_cast<const award::awardId_s*>(award));
        net::netPackInstCompressTo(net::netPackGetAwardIdPack(), buffer, &id, 0u, bits);
        ++sent;
        bits += net::netPackInstGetBits(net::netPackGetAwardIdPack());
      }
      award += sizeof(award::awardId_s);
      ++index;
      if (!(sent < inPacket)) {
        break;
      }
    }
    StoreWordBigEndian(header.count, sent);
  }
  const uint32_t result = live::liveMsgsOutboxSendEx(0u, kSessionKeyCurrent, 1u, kMsgAwardIds, kMsgAwardChannel, &header, buffer, bits, address, 0u, 1u, 0u, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_82530460, playerNetSyncStartupSendAwards);

}  // namespace detip::native::player
