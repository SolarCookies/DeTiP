// net_pack_common_avatar, native: an avatar's game id read from a bit stream, and the avatar pack tables (an avatar
// with its position, with its rotation, and with only x and z).
//
// A game id goes as its four fields through the game id module's pack: the byte at +3 (stage 1 calls it save), the id,
// the key and the byte at +4 (stage 1's user index; native obj names it save, as objIdIsLocal takes it).

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/net/net_pending.h"
#include "game/obj/obj_types.h"

namespace detip::native::net {

namespace {

// The avatar packs' entries (0x82BF1328, 0x82BF1390, 0x82BF1440 and 0x82BF14A8).
constexpr netPackEntry_s kWithPosEntries[] = {BinaryEntry(21), BinaryEntry(43)};
constexpr netPackEntry_s kWithPosAndRotEntries[] = {BinaryEntry(21), BinaryEntry(43), BinaryEntry(32)};
constexpr netPackEntry_s kWithPosXZEntries[] = {BinaryEntry(21), BinaryEntry(30)};
constexpr netPackEntry_s kWithPosXZAndRotEntries[] = {BinaryEntry(21), BinaryEntry(30), BinaryEntry(32)};

}  // namespace

// netPackCommonAvatarFrom(buffer, id, extraOffset, global): a game id read into id; a global one has its key made local
// (objIdIsLocal). Returns the bits it took, always 21. (The original reads the last field into a local it leaves
// uninitialised; it is cleared here.)
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global) {
  const netPackInst_s* pack = game::gameIdGetPack();
  uint32_t field03 = 0u;
  uint32_t gameId = 0u;
  uint32_t key = 0u;
  uint32_t field04 = 0u;
  netPackInstCompressFrom(pack, buffer, &field03, 0u, extraOffset);
  netPackInstCompressFrom(pack, buffer, &gameId, 1u, extraOffset);
  netPackInstCompressFrom(pack, buffer, &key, 2u, extraOffset);
  netPackInstCompressFrom(pack, buffer, &field04, 3u, extraOffset);
  const uint32_t keyByte = static_cast<uint8_t>(key);
  const uint32_t field04Byte = static_cast<uint8_t>(field04);
  id->unknown_03 = static_cast<uint8_t>(field03);
  id->id = static_cast<uint16_t>(gameId);
  id->key = static_cast<uint8_t>(keyByte);
  id->save = static_cast<uint8_t>(field04Byte);
  if (global != 0) {
    id->key = static_cast<uint8_t>(obj::objIdIsLocal(keyByte, field04Byte));
  }
  return kGameIdBits;
}
DETIP_NATIVE(sub_822228D0, netPackCommonAvatarFrom);

// netPackCommonAvatarInitDataTable(): the four avatar packs. (IDA names this netPackInstInit, the beta function whose
// code every InitDataTable inlines.)
void netPackCommonAvatarInitDataTable() {
  netPackCommonWorkspace_s* workspace = netPackCommonGetWorkspace();
  netPackInstInit(&workspace->avatarWithPos, kWithPosEntries);
  netPackInstInit(&workspace->avatarWithPosAndRot, kWithPosAndRotEntries);
  netPackInstInit(&workspace->avatarWithPosXZ, kWithPosXZEntries);
  netPackInstInit(&workspace->avatarWithPosXZAndRot, kWithPosXZAndRotEntries);
}
DETIP_NATIVE(sub_8224D3C0, netPackCommonAvatarInitDataTable);

}  // namespace detip::native::net
