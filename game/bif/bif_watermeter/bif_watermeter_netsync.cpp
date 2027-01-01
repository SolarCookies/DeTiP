// bif_watermeter_netsync, native: a plant's watering sent to the other boxes of the session, and handled when it comes
// in.

#include "game/bif/bif_watermeter/bif_watermeter_netsync.h"

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif_watermeter/bif_watermeter_netsync_pending.h"
#include "game/cursor/cursor.h"
#include "game/net/net_msg_support.h"
#include "game/net/net_pack.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::bif {

namespace {

constexpr uint32_t kMsgWaterLevel = 163;
constexpr uint32_t kSendKind = 2;
constexpr uint32_t kLevelPack = 0x190;  // in the pinata packs: the level, 0 to 1000
constexpr float kMaxLevel = 1000.0f;
constexpr float kClampedLevel = 999.0f;

}  // namespace

// bifWatermeterNetSyncSendWaterLevel(avatar, level, fromCan, fromRain, key): the avatar's id, the sender's session key
// and the two flags (the level only when neither is set, kept under 1000) sent to every connected member.
void bifWatermeterNetSyncSendWaterLevel(avatar::avatarInst_s* avatar, float level, uint32_t fromCan, uint32_t fromRain, uint32_t key) {
  uint8_t* buffer = net::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, &reinterpret_cast<obj::objInst_s*>(avatar)->_id.complete, 0u, 1u);
  const net::netPackInst_s* keyPack = &net::netPackCommonGetWorkspace()->sessionKey;
  const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  const net::netPackInst_s* levelPack = net::netPackPinataGetPack(kLevelPack);
  uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  net::netPackInstCompressTo(keyPack, buffer, &value, 0u, net::kGameIdBits);
  value = fromCan != 0 ? 1u : 0u;
  const uint32_t keyEnd = keyPack->firstEntry[0].sizeInBits + net::kGameIdBits;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0u, keyEnd);
  uint32_t bits = boolPack->firstEntry[0].sizeInBits + keyEnd;
  if (fromCan == 0) {
    bits += net::netPackPinataCompressBoolTo(buffer, fromRain, bits);
    if (fromRain == 0) {
      if (!(level < kMaxLevel)) {
        level = kClampedLevel;
      }
      net::netPackInstCompressTo(levelPack, buffer, &level, 0u, bits);
      bits += levelPack->sizeInBits;
    }
  }
  net::SendToSessionMembers(kMsgWaterLevel, buffer, bits, kSendKind);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822BE610, bifWatermeterNetSyncSendWaterLevel);

// bifWatermeterNetSyncHandleWaterLevel(avatar, msg, offset): a watering from another box unpacked (the session key,
// the flags and the level as sent) and given to the avatar as water from that box's cursor, when it is in a scene. (The
// original reads the key and the can flag into locals it leaves uninitialised; they are cleared here.)
void bifWatermeterNetSyncHandleWaterLevel(avatar::avatarInst_s* avatar, const platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint32_t fromCanFlag = 0;
  uint32_t fromRainFlag = 0;
  float level = 0.0f;
  app::appScene_s* scene = avatar->scene;
  uint8_t* buffer = net::UnpackLiveMsg(msg, offset);
  uint32_t bits = net::netPackCommonCompressSessionKeyFrom(buffer, &key, net::kGameIdBits) + net::kGameIdBits;
  const uint32_t read = net::netPackPinataCompressBoolFrom(buffer, &fromCanFlag, bits);
  const uint32_t fromCan = fromCanFlag;
  bits += read;
  uint32_t fromRain = 0;
  if (fromCan == 0) {
    const uint32_t readRain = net::netPackPinataCompressBoolFrom(buffer, &fromRainFlag, bits);
    fromRain = fromRainFlag;
    if (fromRain == 0) {
      net::netPackInstCompressFrom(net::netPackPinataGetPack(kLevelPack), buffer, &level, 0u, readRain + bits);
    }
  }
  net::ReleaseDataBuffer(buffer);
  if (scene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(scene::scenePinataGetCursorMain(scene->game), key);
  support::supportPinataMsg_Send_WaterFromRemote(avatar, level, fromCan, fromRain, key, cursor);
}
DETIP_NATIVE(sub_822BE838, bifWatermeterNetSyncHandleWaterLevel);

}  // namespace detip::native::bif
