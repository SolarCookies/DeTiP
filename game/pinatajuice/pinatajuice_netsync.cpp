// pinatajuice_netsync, native: the juice's part of a pinata's create message (the packs' setup, the size, packing and
// unpacking with the cursor carrying the pinata, the extra values, and the name sent as a flag and a wide string), and
// the juice's live messages: its owner, interaction, opponent, name, properties, extra values, mark and garden
// batches, sent and handled.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/game/game.h"
#include "game/net/net_pack.h"
#include "game/pinataactor/pinataactor_netsync.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/pinatajuice/pinatajuice_netsync_pending.h"
#include "game/pinatajuice/pinatajuice_netsync_support.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinatajuice {

namespace {

using netsync::Advance;
using netsync::EntryBits;

pinatajuiceNetSyncPacks_s g_packs;

// The pack entries, read from the retail data: the juice's fifteen (0x82BBBE88), the properties (0x82BA6FBC), a value
// bonus (0x82BBBBE4), the basic value (0x82BBBE54) and a multiplier in hundredths (0x82BBC194).
constexpr net::netPackEntry_s kJuiceEntries[] = {
    net::FloatEntry(9, 0.0f, 10.0f), net::U32Entry(0u, 5u), net::U32Entry(0u, 1u),  net::IntEntry(0, 17),   net::U32Entry(0u, 15u),
    net::U32Entry(0u, 1u),           net::BinaryEntry(21),  net::U32Entry(0u, 1u),  net::BinaryEntry(21),   net::U32Entry(0u, 1u),
    net::BinaryEntry(21),            net::U32Entry(0u, 1u), net::U32Entry(0u, 1u),  net::U32Entry(0u, 1u),  net::TagEntry(),
};
constexpr net::netPackEntry_s kPropertiesEntries[] = {net::U32Entry(0u, 268435455u)};
constexpr net::netPackEntry_s kBonusEntries[] = {net::U32Entry(0u, 65535u)};
constexpr net::netPackEntry_s kBasicValueEntries[] = {net::IntEntry(-63, 65472)};
constexpr net::netPackEntry_s kMultiplierEntries[] = {net::IntEntry(-524280, 524280)};

// The juice pack's entries.
constexpr uint32_t kEntryGameScale = 0;
constexpr uint32_t kEntryAgeCode = 1;
constexpr uint32_t kEntryHasPicker = 2;
constexpr uint32_t kEntryOwner = 3;
constexpr uint32_t kEntryModelVersion = 4;
constexpr uint32_t kEntryInteractionPossible = 9;
constexpr uint32_t kEntryOpponent = 10;  // the opponent's game id goes at this entry's bits
constexpr uint32_t kEntryShowMeter = 11;
constexpr uint32_t kEntryNotNew = 12;
constexpr uint32_t kEntrySpeechUnknown = 13;
constexpr uint32_t kEntryTagBeforeTransmute = 14;

// The other packs of the pinata pack workspace these use (byte offsets into it): the cursor marker's mode, the owner,
// a garden batch's count (the owner change's and the second kind's) and the scale code.
constexpr uint32_t kMarkerModePack = 0x090;
constexpr uint32_t kOwnerPack = 0x060;
constexpr uint32_t kBatchOwnerPack = 0x1B0;
constexpr uint32_t kBatchScenePack = 0x1C0;
constexpr uint32_t kScalePack = 0x2D0;

// The multipliers travel as hundredths, clamped to 20 bits.
constexpr int32_t kMultiplierMin = -524280;
constexpr int32_t kMultiplierMax = 524280;

// The live message ids the juice sends.
constexpr uint32_t kMsgProperty = 181;
constexpr uint32_t kMsgRenameProposal = 182;
constexpr uint32_t kMsgRenamed = 183;
constexpr uint32_t kMsgAvatarOwner = 184;
constexpr uint32_t kMsgSetOpponent = 206;
constexpr uint32_t kMsgInteraction = 216;
constexpr uint32_t kMsgExtraValues = 238;
constexpr uint32_t kMsgMarked = 244;
constexpr uint32_t kMsgBatchOwnerChangeToGarden = 250;
constexpr uint32_t kMsgBatchGardenB = 251;

// The object messages the handlers send: the owner set (260), the avatar unmarked with its scene (320) and 371.
constexpr uint32_t kObjMsgSetOwner = 260;
constexpr uint32_t kObjMsgAvatarUnmarked = 320;
constexpr uint32_t kObjMsg371 = 371;

// A rename proposal counts only from a player with permissions 2.
constexpr uint32_t kPermissionsRename = 2;

// What an owner message's owner is before it is read.
constexpr int32_t kOwnerUnread = 10;

constexpr float kInteractionPulseSpeed = std::bit_cast<float>(0xC0133333u);  // -2.3, 0x821611C4
constexpr float kMatureScale = 0.5f;                                         // 0x820CC70C

// The float at avatar +2736 the age message writes: a pinata actor's juice's age (its juice is at +2720, and the animal
// lifecycle keeps the age there too), but in a pinata avatar (its juice at +2420) the juice's float icon fade 23.
constexpr uint32_t kAgeCopyAlpha = 23;

float& AgeCopy(avatar::avatarInst_s* avatar) {
  pinatajuiceInst_s* juice = static_cast<pinatajuiceInst_s*>(static_cast<void*>(avatar->_teamData));
  pinatajuiceInst_s* pinataAvatarJuice = &entity::avatar_support::PinataAvatarOf(avatar)->juice;
  return juice == pinataAvatarJuice ? pinataAvatarJuice->floaticons.unitsAlpha[kAgeCopyAlpha] : juice->age;
}

// The avatar unmarked message (320): the avatar and its scene.
struct AvatarUnmarkedMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<app::appScene_s> scene;
};

// The game id of an avatar.
const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &AsObjInst(avatar)->_id.complete;
}

// A fresh send buffer with the avatar's game id packed first.
uint8_t* NewSendBuffer(const avatar::avatarInst_s* avatar) {
  uint8_t* buffer = netsync::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 1u);
  return buffer;
}

// A name read as a flag and a wide string at *next, which moves past both. The name is left as it was when none was
// sent.
void ReadName(const uint8_t* buffer, char16_t* name, uint32_t* next) {
  uint32_t hasName = 0;
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &hasName, *next);
  *next += bits;
  if (hasName != 0) {
    net::netPackCommonStringUnicodeFrom(name, kNetSyncNameLength, buffer, next);
  }
}

}  // namespace

pinatajuiceNetSyncPacks_s* pinatajuiceNetSyncGetPacks() {
  return &g_packs;
}

// pinatajuiceNetSyncInit(): the juice packs set up on their entries.
void pinatajuiceNetSyncInit() {
  net::netPackInstInit(&g_packs.juice, kJuiceEntries);
  net::netPackInstInit(&g_packs.properties, kPropertiesEntries);
  net::netPackInstInit(&g_packs.bonus, kBonusEntries);
  net::netPackInstInit(&g_packs.basicValue, kBasicValueEntries);
  net::netPackInstInit(&g_packs.multiplier, kMultiplierEntries);
}
DETIP_NATIVE(sub_82520118, pinatajuiceNetSyncInit);

// pinatajuiceNetSyncGetCreateSize(juice, withName): the bits of the juice's create data: the two packs, the name when
// asked for, the original label, the extra values, the carried flag and, when a cursor carries the pinata, the
// carrier's session key, its marker's mode and the owner flag.
uint32_t pinatajuiceNetSyncGetCreateSize(pinatajuiceInst_s* juice, uint32_t withName) {
  uint32_t size = g_packs.properties.sizeInBits + g_packs.juice.sizeInBits;
  if (withName != 0) {
    size += 1;
    const char16_t* name = juice->userDefinedName;
    if (name != nullptr) {
      size += net::netPackCommonStringUnicodeGetSize(name, kNetSyncNameLength);
    }
  }
  const uint32_t label = support::supportPinataLabelNetSyncGetSizeJuicesOriginalLabel(juice);
  const uint32_t total = g_packs.multiplier.sizeInBits * kValueMultiplierCount + g_packs.bonus.sizeInBits * kValueBonusCount + g_packs.basicValue.sizeInBits + label + size + 1;
  if (cursor::cursorMainGetCursorCarryingAvatar(juice->avatar) == nullptr) {
    return total;
  }
  return EntryBits(&net::netPackCommonGetWorkspace()->sessionKey) + net::netPackPinataGetPack(kMarkerModePack)->sizeInBits + total + 1;
}
DETIP_NATIVE(sub_82520248, pinatajuiceNetSyncGetCreateSize);

// pinatajuiceNetSyncPackCreate(juice, avatar, buffer, offset, withName): the juice's game scale, its age's code,
// whether the avatar is mature, owner, model version, interaction, opponent, whether it shows its meter, whether the
// avatar's net sync is no longer new, the avatar's juice's speech word and the tag before its transmute; its
// properties, the name when asked for, its label and extra values, and the cursor carrying it (its session key, its
// marker's mode and whether it is on the juice's own box).
void pinatajuiceNetSyncPackCreate(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset, uint32_t withName) {
  const net::netPackInst_s* pack = &g_packs.juice;
  const float scale = juice->gameScale;
  net::netPackInstCompressTo(pack, buffer, &scale, kEntryGameScale, *offset);
  uint32_t value = pinatajuiceScaleToCode(juice->age);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryAgeCode, *offset);
  value = avatar->_pinata.isMature != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &value, kEntryHasPicker, *offset);
  value = static_cast<uint32_t>(juice->owner);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryOwner, *offset);
  value = static_cast<uint32_t>(juice->modelVersionId);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryModelVersion, *offset);
  value = juice->interactionPossible;
  net::netPackInstCompressTo(pack, buffer, &value, kEntryInteractionPossible, *offset);
  net::netPackCommonAvatarTo(buffer, reinterpret_cast<const obj::gameIdComplete_s*>(&juice->opponentId), pack->firstEntry[kEntryOpponent].indexInBits + *offset, 1u);
  value = juice->display.showMeter != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &value, kEntryShowMeter, *offset);
  value = (~AsObjInst(avatar)->_netsync.properties >> 5) & 1u;
  net::netPackInstCompressTo(pack, buffer, &value, kEntryNotNew, *offset);
  value = static_cast<const pinatajuiceInst_s*>(static_cast<void*>(avatar->_teamData))->speechevents.unknown_1C[0];
  net::netPackInstCompressTo(pack, buffer, &value, kEntrySpeechUnknown, *offset);
  value = static_cast<uint32_t>(juice->tagBeforeTransmute);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryTagBeforeTransmute, *offset);
  Advance(offset, pack);
  net::netPackInstCompressTo(&g_packs.properties, buffer, &juice->props, 0u, *offset);
  Advance(offset, &g_packs.properties);
  if (withName != 0) {
    *offset = pinatajuiceNetSync_meCompressString(juice->userDefinedName, buffer, *offset);
  }
  support::supportPinataLabelNetSyncPackJuicesOriginalLabel(juice, buffer, offset);
  pinatajuiceNetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, offset);
  const cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorCarryingAvatar(juice->avatar);
  const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  value = cursor != nullptr ? 1u : 0u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0u, *offset);
  *offset += EntryBits(boolPack);
  if (cursor == nullptr) {
    return;
  }
  const uint32_t keyBits = net::netPackCommonCompressSessionKeyTo(buffer, static_cast<uint8_t>(cursor->sessionKey), *offset);
  *offset += keyBits;
  const net::netPackInst_s* modePack = net::netPackPinataGetPack(kMarkerModePack);
  value = static_cast<uint32_t>(cursor->marker->mode);
  net::netPackInstCompressTo(modePack, buffer, &value, 0u, *offset);
  *offset += EntryBits(modePack);
  const bool ownBox = static_cast<int8_t>(juice->sessionKey) == cursor->sessionKey;
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, ownBox ? 1u : 0u, *offset);
  *offset += bits;
}
DETIP_NATIVE(sub_82520310, pinatajuiceNetSyncPackCreate);

// pinatajuiceNetSyncUnpackCreate(data, buffer, offset, withName): the create data read back in the order it was
// packed, the age rebuilt from its code; the carrier's key stays -2 when no cursor carries the pinata. (The original
// reads the carried flag into a frame word it does not clear first; it is cleared here.)
void pinatajuiceNetSyncUnpackCreate(pinatajuiceNetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset, uint32_t withName) {
  const net::netPackInst_s* pack = &g_packs.juice;
  net::netPackInstCompressFrom(pack, buffer, &data->gameScale, kEntryGameScale, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->ageCode, kEntryAgeCode, *offset);
  data->age = pinatajuiceScaleFromCode(data->ageCode);
  net::netPackInstCompressFrom(pack, buffer, &data->hasPicker, kEntryHasPicker, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->owner, kEntryOwner, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->modelVersionId, kEntryModelVersion, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->interactionPossible, kEntryInteractionPossible, *offset);
  net::netPackCommonAvatarFrom(buffer, &data->opponentId, pack->firstEntry[kEntryOpponent].indexInBits + *offset, 1u);
  net::netPackInstCompressFrom(pack, buffer, &data->showMeter, kEntryShowMeter, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->notNew, kEntryNotNew, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->speechUnknown, kEntrySpeechUnknown, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->tagBeforeTransmute, kEntryTagBeforeTransmute, *offset);
  Advance(offset, pack);
  net::netPackInstCompressFrom(&g_packs.properties, buffer, &data->props, 0u, *offset);
  Advance(offset, &g_packs.properties);
  if (withName != 0) {
    data->name[0] = 0;
    *offset = pinatajuiceNetSync_meDecompressString(buffer, data->name, *offset);
  }
  support::supportPinataLabelNetSyncUnpack(&data->label, buffer, offset);
  pinatajuiceNetSync_mePinatajuiceNetSyncExtraValueUnpack(&data->basicValue, &data->extraValues, buffer, offset);
  data->carrierKey = -2;
  uint32_t carried = 0;
  const uint32_t carriedBits = net::netPackPinataCompressBoolFrom(buffer, &carried, *offset);
  *offset += carriedBits;
  if (carried == 0) {
    return;
  }
  const uint32_t keyBits = net::netPackCommonCompressSessionKeyFrom(buffer, reinterpret_cast<uint8_t*>(&data->carrierKey), *offset);
  *offset += keyBits;
  const net::netPackInst_s* modePack = net::netPackPinataGetPack(kMarkerModePack);
  net::netPackInstCompressFrom(modePack, buffer, &data->carrierToken, 0u, *offset);
  *offset += EntryBits(modePack);
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &data->carrierIsOwner, *offset);
  *offset += bits;
}
DETIP_NATIVE(sub_82520608, pinatajuiceNetSyncUnpackCreate);

// pinatajuiceNetSyncExtraValueExecute(juice, data): the create data's basic value, six bonuses and nine multipliers
// copied to the juice, and the change announced.
void pinatajuiceNetSyncExtraValueExecute(pinatajuiceInst_s* juice, const pinatajuiceCreateData_s* data) {
  juice->basicValue = data->basicValue;
  for (uint32_t bonus = 0; bonus < kValueBonusCount; ++bonus) {
    juice->extraValueBreakdown.add[bonus] = data->bonuses[bonus];
  }
  for (uint32_t index = 0; index < kValueMultiplierCount; ++index) {
    juice->extraValueBreakdown.multiply[index] = data->multipliers[index];
  }
  support::supportPinataMsg_Send_ValueChanged(juice->avatar);
}
DETIP_NATIVE(sub_82520858, pinatajuiceNetSyncExtraValueExecute);

// pinatajuiceNetSync_meCompressString(string, buffer, offset): whether there is a string, and the wide string when
// there is. Returns the offset past both.
uint32_t pinatajuiceNetSync_meCompressString(const char16_t* string, uint8_t* buffer, uint32_t offset) {
  const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  const uint32_t value = string != nullptr ? 1u : 0u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0u, offset);
  uint32_t next = EntryBits(boolPack) + offset;
  if (string == nullptr) {
    return next;
  }
  net::netPackCommonStringUnicodeTo(string, kNetSyncNameLength, buffer, &next);
  return next;
}
DETIP_NATIVE(sub_825214A8, pinatajuiceNetSync_meCompressString);

// pinatajuiceNetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, offset): the basic value, the six bonuses and
// the nine multipliers in hundredths (toward zero, clamped to plus or minus 524280).
void pinatajuiceNetSync_mePinatajuiceNetSyncExtraValuePack(pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset) {
  uint32_t value = static_cast<uint32_t>(juice->basicValue);
  net::netPackInstCompressTo(&g_packs.basicValue, buffer, &value, 0u, *offset);
  Advance(offset, &g_packs.basicValue);
  for (uint32_t bonus = 0; bonus < kValueBonusCount; ++bonus) {
    value = static_cast<uint32_t>(juice->extraValueBreakdown.add[bonus]);
    net::netPackInstCompressTo(&g_packs.bonus, buffer, &value, 0u, *offset);
    Advance(offset, &g_packs.bonus);
  }
  for (uint32_t index = 0; index < kValueMultiplierCount; ++index) {
    const float hundredths = juice->extraValueBreakdown.multiply[index] * 100.0f;
    int32_t packed = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(hundredths));
    if (packed < kMultiplierMin) {
      packed = kMultiplierMin;
    } else if (packed > kMultiplierMax) {
      packed = kMultiplierMax;
    }
    value = static_cast<uint32_t>(packed);
    net::netPackInstCompressTo(&g_packs.multiplier, buffer, &value, 0u, *offset);
    Advance(offset, &g_packs.multiplier);
  }
}
DETIP_NATIVE(sub_82521D90, pinatajuiceNetSync_mePinatajuiceNetSyncExtraValuePack);

// pinatajuiceNetSync_mePinatajuiceNetSyncExtraValueUnpack(basicValue, extra, buffer, offset): the basic value, the six
// bonuses and the nine multipliers (from hundredths) read back.
void pinatajuiceNetSync_mePinatajuiceNetSyncExtraValueUnpack(int32_t* basicValue, pinatajuiceValueExtra_s* extra, const uint8_t* buffer, uint32_t* offset) {
  net::netPackInstCompressFrom(&g_packs.basicValue, buffer, basicValue, 0u, *offset);
  Advance(offset, &g_packs.basicValue);
  for (uint32_t bonus = 0; bonus < kValueBonusCount; ++bonus) {
    net::netPackInstCompressFrom(&g_packs.bonus, buffer, &extra->add[bonus], 0u, *offset);
    Advance(offset, &g_packs.bonus);
  }
  for (uint32_t index = 0; index < kValueMultiplierCount; ++index) {
    uint32_t packed = 0;
    net::netPackInstCompressFrom(&g_packs.multiplier, buffer, &packed, 0u, *offset);
    Advance(offset, &g_packs.multiplier);
    const float hundredths = static_cast<float>(static_cast<int32_t>(packed));
    extra->multiply[index] = hundredths * 0.01f;
  }
}
DETIP_NATIVE(sub_82521EB8, pinatajuiceNetSync_mePinatajuiceNetSyncExtraValueUnpack);

// pinatajuiceNetSyncSendAvatarOwner(avatar, owner): for an avatar in a scene, its owner sent to the current session.
void pinatajuiceNetSyncSendAvatarOwner(avatar::avatarInst_s* avatar, int32_t owner) {
  if (avatar->scene == nullptr) {
    return;
  }
  uint8_t* buffer = NewSendBuffer(avatar);
  const net::netPackInst_s* ownerPack = net::netPackPinataGetPack(kOwnerPack);
  const uint32_t value = static_cast<uint32_t>(owner);
  net::netPackInstCompressTo(ownerPack, buffer, &value, 0u, net::kGameIdBits);
  netsync::SendToMembersOf(netsync::CurrentSession(), kMsgAvatarOwner, buffer, EntryBits(ownerPack) + net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825208E0, pinatajuiceNetSyncSendAvatarOwner);

// The owner of an owner message, the maturity of a mature message and the properties of a property message (the juice's
// message handler reads them in place on the guest; the owner is 10 when nothing is read).
int32_t pinatajuiceNetSyncReadOwner(const live::liveMsg_s* msg, uint32_t offset) {
  int32_t owner = kOwnerUnread;
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  netsync::CompressFrom(net::netPackPinataGetPack(kOwnerPack), buffer, &owner, 0u, net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
  return owner;
}

uint32_t pinatajuiceNetSyncReadMature(const live::liveMsg_s* msg, uint32_t offset) {
  uint32_t mature = 0;
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  net::netPackPinataCompressBoolFrom(buffer, &mature, net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
  return mature;
}

uint32_t pinatajuiceNetSyncReadProperties(const live::liveMsg_s* msg, uint32_t offset) {
  uint32_t properties = 0;
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  netsync::CompressFrom(&g_packs.properties, buffer, &properties, 0u, net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
  return properties;
}

// pinatajuiceNetSyncReceiveInteractionPossible(avatar, msg, offset): whether the pinata can be interacted with and
// whether its icon pulses read; the first kept on the juice and passed on (unless this box is a client of a running
// session), a changed pulse kept with its fade restarted. (The original reads both into frame words it does not clear
// first; they are cleared here.)
void pinatajuiceNetSyncReceiveInteractionPossible(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  uint32_t possible = 0;
  uint32_t pulse = 0;
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &possible, net::kGameIdBits);
  net::netPackPinataCompressBoolFrom(buffer, &pulse, bits + net::kGameIdBits);
  pinatajuiceInst_s* juice = static_cast<pinatajuiceInst_s*>(static_cast<void*>(avatar->_teamData));
  juice->interactionPossible = possible;
  if (netsync::SessionLetsSend()) {
    pinatajuiceNetSyncSendInteractionPossible(juice->avatar, possible, juice->floaticons.pulseActive);
  }
  if (pulse != juice->floaticons.pulseActive) {
    juice->floaticons.pulseActive = pulse;
    juice->floaticons.fadesHaveCompleted = 0;
    juice->floaticons.pulseSpeed = kInteractionPulseSpeed;
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82520C28, pinatajuiceNetSyncReceiveInteractionPossible);

// pinatajuiceNetSyncSendSetOpponent(avatar, opponent): the avatar's opponent (its game id, none without one) sent to
// the current session.
void pinatajuiceNetSyncSendSetOpponent(avatar::avatarInst_s* avatar, const avatar::avatarInst_s* opponent) {
  uint8_t* buffer = NewSendBuffer(avatar);
  obj::gameIdComplete_s id{};
  id.key = game::kGameIdKeyNone;
  if (opponent != nullptr) {
    id = *GameIdOf(opponent);
  }
  const uint32_t bits = net::netPackCommonAvatarTo(buffer, &id, net::kGameIdBits, 1u) + net::kGameIdBits;
  netsync::SendToMembersOf(netsync::CurrentSession(), kMsgSetOpponent, buffer, bits);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82520D38, pinatajuiceNetSyncSendSetOpponent);

// pinatajuiceNetSyncHandleSetOpponent(avatar, msg, offset): the opponent's game id read into the avatar's juice.
void pinatajuiceNetSyncHandleSetOpponent(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  pinatajuiceInst_s* juice = static_cast<pinatajuiceInst_s*>(static_cast<void*>(avatar->_teamData));
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  obj::gameIdComplete_s id{};
  net::netPackCommonAvatarFrom(buffer, &id, net::kGameIdBits, 1u);
  CopyGameId(&juice->opponentId, reinterpret_cast<const gameIdComplete_s*>(&id));
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82520F10, pinatajuiceNetSyncHandleSetOpponent);

// pinatajuiceNetSyncSendRenameProposal(avatar, name): the proposed name and this box's session key sent to the host.
// (The key's offset counts the game id's 21 bits twice, as the original does.)
void pinatajuiceNetSyncSendRenameProposal(avatar::avatarInst_s* avatar, const char16_t* name) {
  uint8_t* buffer = NewSendBuffer(avatar);
  const uint32_t keyOffset = pinatajuiceNetSync_meCompressString(name, buffer, net::kGameIdBits) + net::kGameIdBits;
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, keyOffset) + keyOffset;
  netsync::SendToHost(kMsgRenameProposal, buffer, bits, netsync::kSendProperties);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82521000, pinatajuiceNetSyncSendRenameProposal);

// pinatajuiceNetSyncHandleRenameProposal(target, msg, offset): a proposed name read with its sender's session key;
// from a player with permissions 2 it is checked. (The key's offset counts the 21 bits twice, as the original does;
// the key the original reads into a frame byte it does not clear first is cleared here.)
void pinatajuiceNetSyncHandleRenameProposal(avatar::avatarInst_s* target, const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  uint8_t key = 0;
  char16_t name[kNetSyncNameLength] = {};
  uint32_t next = net::kGameIdBits;
  ReadName(buffer, name, &next);
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, next + net::kGameIdBits);
  const player::playerInst_s* user = player::playerInstGetFromKey(key);
  if (user != nullptr && user->permissions == kPermissionsRename) {
    pinataactor::pinataactorNetSyncVerifyName(target, name);
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825210F8, pinatajuiceNetSyncHandleRenameProposal);

// pinatajuiceNetSyncSendRenamed(avatar, name): the pinata's new name sent to the running session.
void pinatajuiceNetSyncSendRenamed(avatar::avatarInst_s* avatar, const char16_t* name) {
  uint8_t* buffer = NewSendBuffer(avatar);
  const uint32_t bits = pinatajuiceNetSync_meCompressString(name, buffer, net::kGameIdBits);
  netsync::SendToSessionMembers(kMsgRenamed, buffer, bits);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82521238, pinatajuiceNetSyncSendRenamed);

// pinatajuiceNetSyncHandleRenamed(target, msg, offset): a new name read and checked. (Without a name the original checks
// its frame's buffer as it was; natively that buffer starts empty.)
void pinatajuiceNetSyncHandleRenamed(avatar::avatarInst_s* target, const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  char16_t name[kNetSyncNameLength] = {};
  uint32_t next = net::kGameIdBits;
  ReadName(buffer, name, &next);
  pinataactor::pinataactorNetSyncVerifyName(target, name);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82521398, pinatajuiceNetSyncHandleRenamed);

// pinatajuiceNetSyncSendProperty(avatar, properties): the juice's properties sent to the current session.
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties) {
  uint8_t* buffer = NewSendBuffer(avatar);
  net::netPackInstCompressTo(&g_packs.properties, buffer, &properties, 0u, net::kGameIdBits);
  netsync::SendToMembersOf(netsync::CurrentSession(), kMsgProperty, buffer, g_packs.properties.sizeInBits + net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82521588, pinatajuiceNetSyncSendProperty);

// pinatajuiceNetSyncSendBatchOwnerChangeToGarden(buffer, bits): a batch of owner changes, packed by the caller, sent to
// the running session.
void pinatajuiceNetSyncSendBatchOwnerChangeToGarden(const uint8_t* buffer, uint32_t bits) {
  netsync::SendToSessionMembers(kMsgBatchOwnerChangeToGarden, buffer, bits);
}
DETIP_NATIVE(sub_825216F8, pinatajuiceNetSyncSendBatchOwnerChangeToGarden);

// pinatajuiceNetSyncHandleBatchOwnerChangeToGarden(msg, offset): each pinata of the batch found by its game id told its
// owner is set (message 260, owner 0), dropped to the ground and, unless the batch keeps them for sale, unmarked for
// sale. (The count and flag the original reads into frame words it does not clear first are cleared here.)
void pinatajuiceNetSyncHandleBatchOwnerChangeToGarden(const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  const net::netPackInst_s* countPack = net::netPackPinataGetPack(kBatchOwnerPack);
  uint32_t count = 0;
  uint32_t forSale = 0;
  net::netPackInstCompressFrom(countPack, buffer, &count, 0u, 0u);
  const uint32_t start = countPack->sizeInBits;
  uint32_t at = net::netPackPinataCompressBoolFrom(buffer, &forSale, start) + start;
  for (uint32_t left = count; left != 0; --left) {
    obj::gameIdComplete_s id{};
    net::netPackCommonAvatarFrom(buffer, &id, at, 1u);
    at += net::kGameIdBits;
    avatar::avatarInst_s* pinata = game::gameIdFindOwner(&id, 1u, 1u);
    if (pinata == nullptr) {
      continue;
    }
    pinatajuiceMsg1_s owner;
    obj::objMsgInit(&owner.header, kObjMsgSetOwner);
    owner.arg = 0;
    obj::objInstSendMsg(AsObjInst(pinata), &owner.header);
    pinatajuice_meDropToGround(pinata);
    if (forSale == 0) {
      support::supportPinataShopSetMarkedForSale(pinata, 0u);
    }
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825217E8, pinatajuiceNetSyncHandleBatchOwnerChangeToGarden);

// pinatajuiceNetSyncSendBatchGardenB(buffer, bits) (name proposed): the second kind of garden batch, packed by the
// caller, sent to the running session (message 251).
void pinatajuiceNetSyncSendBatchGardenB(const uint8_t* buffer, uint32_t bits) {
  netsync::SendToSessionMembers(kMsgBatchGardenB, buffer, bits);
}
DETIP_NATIVE(sub_82521938, pinatajuiceNetSyncSendBatchGardenB);

// pinatajuiceNetSyncHandleBatchGardenB(msg, offset) (name proposed): each pinata of the batch found by its game id told
// it is unmarked (message 320 with itself and its scene), then message 371. (The count the original reads into a frame
// word it does not clear first is cleared here.)
void pinatajuiceNetSyncHandleBatchGardenB(const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  const net::netPackInst_s* countPack = net::netPackPinataGetPack(kBatchScenePack);
  uint32_t count = 0;
  net::netPackInstCompressFrom(countPack, buffer, &count, 0u, 0u);
  uint32_t at = countPack->sizeInBits;
  for (uint32_t left = count; left != 0; --left) {
    obj::gameIdComplete_s id{};
    net::netPackCommonAvatarFrom(buffer, &id, at, 1u);
    avatar::avatarInst_s* pinata = game::gameIdFindOwner(&id, 1u, 1u);
    at += net::kGameIdBits;
    if (pinata == nullptr) {
      continue;
    }
    AvatarUnmarkedMsg unmarked;
    obj::objMsgInit(&unmarked.header, kObjMsgAvatarUnmarked);
    unmarked.avatar = pinata;
    unmarked.scene = pinata->scene;
    obj::objInstSendMsg(AsObjInst(pinata), &unmarked.header);
    pinatajuiceMsg1_s second;
    obj::objMsgInit(&second.header, kObjMsg371);
    second.arg = 0;
    obj::objInstSendMsg(AsObjInst(pinata), &second.header);
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82521A28, pinatajuiceNetSyncHandleBatchGardenB);

// pinatajuiceNetSyncSendExtraValues(juice) (name proposed): the juice's basic value, bonuses and multipliers sent to the
// current session.
void pinatajuiceNetSyncSendExtraValues(pinatajuiceInst_s* juice) {
  uint8_t* buffer = netsync::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(juice->avatar), 0u, 1u);
  uint32_t next = net::kGameIdBits;
  pinatajuiceNetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, &next);
  netsync::SendToMembersOf(netsync::CurrentSession(), kMsgExtraValues, buffer, next);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82521B78, pinatajuiceNetSyncSendExtraValues);

// pinatajuiceNetSyncHandleExtraValues(juice, msg, offset) (name proposed): the basic value, bonuses and multipliers read
// into the juice and the change announced. (The original returns nothing; the message handlers' declaration has a word,
// 0 here.)
uint32_t pinatajuiceNetSyncHandleExtraValues(pinatajuiceInst_s* juice, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  uint32_t next = net::kGameIdBits;
  if (juice != nullptr) {
    pinatajuiceNetSync_mePinatajuiceNetSyncExtraValueUnpack(&juice->basicValue, &juice->extraValueBreakdown, buffer, &next);
    support::supportPinataMsg_Send_ValueChanged(juice->avatar);
  }
  netsync::ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82521CE0, pinatajuiceNetSyncHandleExtraValues);

// pinatajuiceNetSyncSendInteraction(avatar) (name proposed): message 216, the avatar's game id alone, sent to the
// running session.
void pinatajuiceNetSyncSendInteraction(avatar::avatarInst_s* avatar) {
  uint8_t* buffer = NewSendBuffer(avatar);
  netsync::SendToSessionMembers(kMsgInteraction, buffer, net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82565130, pinatajuiceNetSyncSendInteraction);

// pinatajuiceNetSyncSendMarked(avatar, marked) (name proposed): whether the avatar is marked, sent to the running
// session (message 244).
void pinatajuiceNetSyncSendMarked(avatar::avatarInst_s* avatar, uint32_t marked) {
  uint8_t* buffer = NewSendBuffer(avatar);
  const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  const uint32_t value = marked != 0 ? 1u : 0u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0u, net::kGameIdBits);
  netsync::SendToSessionMembers(kMsgMarked, buffer, EntryBits(boolPack) + net::kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82565278, pinatajuiceNetSyncSendMarked);

// pinatajuiceNetSyncReceiveMarked(avatar, msg, offset) (IDA: pinatajuiceNetSyncReceiveInteractionPossible, a second
// time): for an avatar in a scene and not on its way out, the received mark applied: packed, or unmarked, then the
// store told. (The flag the original reads into a frame word it does not clear first is cleared here.)
void pinatajuiceNetSyncReceiveMarked(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  if (avatar->scene == nullptr || avatar->deleteListNode.prevPtr != nullptr) {
    return;
  }
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  uint32_t flag = 0;
  net::netPackPinataCompressBoolFrom(buffer, &flag, net::kGameIdBits);
  uint32_t marked;
  if (flag != 0) {
    support::supportPinataMsg_Send_AvatarPacked(avatar);
    marked = 1;
  } else {
    support::supportPinataMsg_Send_AvatarUnmarked(avatar);
    marked = 0;
  }
  support::supportPinataMsg_Send_StoreMark(avatar, marked);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82565400, pinatajuiceNetSyncReceiveMarked);

// pinatajuiceNetSyncHandleProperty(avatar, msg, offset): the avatar's age code read and the age applied (the float at
// +2736, the avatar's age, mature from a half up) and sent on. (The code the original reads into a frame word it does
// not clear first is cleared here.)
void pinatajuiceNetSyncHandleProperty(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = netsync::UnpackLiveMsg(msg, offset);
  uint32_t code = 0;
  net::netPackInstCompressFrom(net::netPackPinataGetPack(kScalePack), buffer, &code, 0u, net::kGameIdBits);
  const float age = pinatajuiceScaleFromCode(code);
  AgeCopy(avatar) = age;
  avatar->_pinata.age = age;
  avatar->_pinata.isMature = !(age < kMatureScale) ? 1u : 0u;
  pinataavatar::pinataavatarInstSendPackedValue(avatar, age);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825656C0, pinatajuiceNetSyncHandleProperty);

}  // namespace detip::native::pinatajuice
