// pinatajuice_dov2netsync, native: the juice's part of a version 2 dynamic object's create message: the packs' setup,
// the size, packing and unpacking, the basic value, value bonuses and multipliers sent with it (and applied to the
// juice), and a name read back as a flag and a wide string.

#include <cstdint>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/pinatajuice/pinatajuice_curdig.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/support/support_pinata_label.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinatajuice {

namespace {

using netsync::Advance;

pinatajuiceDOV2NetSyncPacks_s g_dov2Packs;

// The pack entries, read from the retail data: the juice's six (0x82BBC400), the properties (0x82BBC31C), the basic
// value (0x82BBC538), a value bonus (0x82BBC56C) and a multiplier in hundredths (0x82BBC5A0).
constexpr net::netPackEntry_s kJuiceEntries[] = {
    net::FloatEntry(9, 0.0f, 10.0f), net::U32Entry(0u, 5u), net::U32Entry(0u, 1u), net::IntEntry(0, 17), net::U32Entry(0u, 15u), net::TagEntry(),
};
constexpr net::netPackEntry_s kPropertiesEntries[] = {net::U32Entry(0u, 268435455u)};
constexpr net::netPackEntry_s kBasicValueEntries[] = {net::IntEntry(-63, 65472)};
constexpr net::netPackEntry_s kBonusEntries[] = {net::U32Entry(0u, 4294967294u)};
constexpr net::netPackEntry_s kMultiplierEntries[] = {net::IntEntry(-524280, 524280)};

// The juice pack's entries.
constexpr uint32_t kEntryGameScale = 0;
constexpr uint32_t kEntryAgeCode = 1;
constexpr uint32_t kEntryHasPicker = 2;
constexpr uint32_t kEntryOwner = 3;
constexpr uint32_t kEntryModelVersion = 4;
constexpr uint32_t kEntryTagBeforeTransmute = 5;

constexpr uint32_t kPropertyUnclassified = 0x04000000u;
constexpr uint32_t kMsgHasPicker = 641;

// The multipliers travel as hundredths, clamped to 20 bits.
constexpr int32_t kMultiplierMin = -524280;
constexpr int32_t kMultiplierMax = 524280;

}  // namespace

pinatajuiceDOV2NetSyncPacks_s* pinatajuiceDOV2NetSyncGetPacks() {
  return &g_dov2Packs;
}

// pinatajuiceDOV2NetSyncInit(): the version 2 juice packs set up on their entries, unclassified tags left unmarked.
void pinatajuiceDOV2NetSyncInit() {
  net::netPackInstInit(&g_dov2Packs.juice, kJuiceEntries);
  net::netPackInstInit(&g_dov2Packs.properties, kPropertiesEntries);
  net::netPackInstInit(&g_dov2Packs.basicValue, kBasicValueEntries);
  net::netPackInstInit(&g_dov2Packs.bonus, kBonusEntries);
  net::netPackInstInit(&g_dov2Packs.multiplier, kMultiplierEntries);
  g_dov2Packs.markUnclassified = 0;
}
DETIP_NATIVE(sub_825178F0, pinatajuiceDOV2NetSyncInit);

// pinatajuiceDOV2NetSyncGetCreateSize(juice, withName): the bits of the juice's create data: the two packs, the name
// (a flag and the string) when asked for, the original label, the basic value, the six bonuses and the nine
// multipliers.
uint32_t pinatajuiceDOV2NetSyncGetCreateSize(pinatajuiceInst_s* juice, uint32_t withName) {
  uint32_t size = g_dov2Packs.properties.sizeInBits + g_dov2Packs.juice.sizeInBits;
  if (withName != 0) {
    size += 1;
    const char16_t* name = juice->userDefinedName;
    if (name != nullptr) {
      size += net::netPackCommonStringUnicodeGetSize(name, kNetSyncNameLength);
    }
  }
  const uint32_t label = support::supportPinataLabelNetSyncGetSizeJuicesOriginalLabel(juice);
  return g_dov2Packs.multiplier.sizeInBits * kValueMultiplierCount + g_dov2Packs.bonus.sizeInBits * kValueBonusCount + g_dov2Packs.basicValue.sizeInBits + label + size;
}
DETIP_NATIVE(sub_82517A20, pinatajuiceDOV2NetSyncGetCreateSize);

// pinatajuiceDOV2NetSyncPackCreate(juice, avatar, buffer, offset, withName): the juice's game scale, its age's code,
// whether something picks the avatar up (asked with message 641 when the avatar's tag has a class, else whether it is
// mature), owner, model version and the tag before its transmute; its properties (a tag of no class marked when the
// packs say so), the name when asked for, the original label and the extra values. (The original leaves the answer
// word of message 641 as the frame had it; it is cleared here.)
void pinatajuiceDOV2NetSyncPackCreate(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset, uint32_t withName) {
  const net::netPackInst_s* pack = &g_dov2Packs.juice;
  float scale = juice->gameScale;
  net::netPackInstCompressTo(pack, buffer, &scale, kEntryGameScale, *offset);
  uint32_t value = pinatajuiceScaleToCode(juice->age);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryAgeCode, *offset);
  if (avatar->_pinata.tagClass == 0) {
    value = avatar->_pinata.isMature != 0 ? 1u : 0u;
  } else {
    pinatajuiceMsg1_s msg;
    obj::objMsgInit(&msg.header, kMsgHasPicker);
    msg.arg = 0;
    obj::objInstSendMsg(AsObjInst(avatar), &msg.header);
    value = msg.arg != 0 ? 1u : 0u;
  }
  net::netPackInstCompressTo(pack, buffer, &value, kEntryHasPicker, *offset);
  value = static_cast<uint32_t>(juice->owner);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryOwner, *offset);
  value = static_cast<uint32_t>(juice->modelVersionId);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryModelVersion, *offset);
  value = static_cast<uint32_t>(juice->tagBeforeTransmute);
  net::netPackInstCompressTo(pack, buffer, &value, kEntryTagBeforeTransmute, *offset);
  Advance(offset, pack);
  if (g_dov2Packs.markUnclassified != 0 && support::supportPinataTagClassify(juice->tag) == 0) {
    juice->props |= kPropertyUnclassified;
  }
  net::netPackInstCompressTo(&g_dov2Packs.properties, buffer, &juice->props, 0u, *offset);
  Advance(offset, &g_dov2Packs.properties);
  if (withName != 0) {
    const uint32_t start = *offset;
    const char16_t* name = juice->userDefinedName;
    const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
    value = name != nullptr ? 1u : 0u;
    net::netPackInstCompressTo(boolPack, buffer, &value, 0u, start);
    uint32_t next = netsync::EntryBits(boolPack) + start;
    if (name != nullptr) {
      net::netPackCommonStringUnicodeTo(name, kNetSyncNameLength, buffer, &next);
    }
    *offset = next;
  }
  support::supportPinataLabelNetSyncPackJuicesOriginalLabel(juice, buffer, offset);
  pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, offset);
}
DETIP_NATIVE(sub_82517AA8, pinatajuiceDOV2NetSyncPackCreate);

// pinatajuiceDOV2NetSyncUnpackCreate(data, buffer, offset, withName): the create data read back, the age rebuilt from
// its code.
void pinatajuiceDOV2NetSyncUnpackCreate(pinatajuiceDOV2NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset, uint32_t withName) {
  const net::netPackInst_s* pack = &g_dov2Packs.juice;
  net::netPackInstCompressFrom(pack, buffer, &data->gameScale, kEntryGameScale, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->ageCode, kEntryAgeCode, *offset);
  data->age = pinatajuiceScaleFromCode(data->ageCode);
  net::netPackInstCompressFrom(pack, buffer, &data->hasPicker, kEntryHasPicker, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->owner, kEntryOwner, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->modelVersionId, kEntryModelVersion, *offset);
  net::netPackInstCompressFrom(pack, buffer, &data->tagBeforeTransmute, kEntryTagBeforeTransmute, *offset);
  Advance(offset, pack);
  net::netPackInstCompressFrom(&g_dov2Packs.properties, buffer, &data->props, 0u, *offset);
  Advance(offset, &g_dov2Packs.properties);
  if (withName != 0) {
    data->name[0] = 0;
    const uint32_t start = *offset;
    uint32_t hasName = 0;
    const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &hasName, start);
    uint32_t next = bits + start;
    if (hasName != 0) {
      net::netPackCommonStringUnicodeFrom(data->name, kNetSyncNameLength, buffer, &next);
    }
    *offset = next;
  }
  support::supportPinataLabelNetSyncUnpack(&data->label, buffer, offset);
  pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValueUnpack(data, buffer, offset);
}
DETIP_NATIVE(sub_82517CE0, pinatajuiceDOV2NetSyncUnpackCreate);

// pinatajuiceDOV2NetSyncExtraValueExecute(juice, data): the create data's basic value, six value bonuses and nine
// multipliers applied to the juice.
void pinatajuiceDOV2NetSyncExtraValueExecute(pinatajuiceInst_s* juice, const pinatajuiceDOV2CreateData_s* data) {
  juice->basicValue = data->basicValue;
  curdig::ExecuteExtraValues(juice, data->bonuses, kValueBonusCount, data->multipliers, kValueMultiplierCount);
}
DETIP_NATIVE(sub_82517E58, pinatajuiceDOV2NetSyncExtraValueExecute);

// pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, offset): the basic value, the six bonuses
// and the nine multipliers in hundredths (toward zero, clamped to plus or minus 524280).
void pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValuePack(const pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset) {
  uint32_t value = static_cast<uint32_t>(juice->basicValue);
  net::netPackInstCompressTo(&g_dov2Packs.basicValue, buffer, &value, 0u, *offset);
  Advance(offset, &g_dov2Packs.basicValue);
  for (uint32_t bonus = 0; bonus < kValueBonusCount; ++bonus) {
    value = static_cast<uint32_t>(juice->extraValueBreakdown.add[bonus]);
    net::netPackInstCompressTo(&g_dov2Packs.bonus, buffer, &value, 0u, *offset);
    Advance(offset, &g_dov2Packs.bonus);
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
    net::netPackInstCompressTo(&g_dov2Packs.multiplier, buffer, &value, 0u, *offset);
    Advance(offset, &g_dov2Packs.multiplier);
  }
}
DETIP_NATIVE(sub_82517F00, pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValuePack);

// pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValueUnpack(data, buffer, offset): the basic value, bonuses and
// multipliers read back, each multiplier from its hundredths.
void pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValueUnpack(pinatajuiceDOV2NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset) {
  net::netPackInstCompressFrom(&g_dov2Packs.basicValue, buffer, &data->basicValue, 0u, *offset);
  Advance(offset, &g_dov2Packs.basicValue);
  for (uint32_t bonus = 0; bonus < kValueBonusCount; ++bonus) {
    net::netPackInstCompressFrom(&g_dov2Packs.bonus, buffer, &data->bonuses[bonus], 0u, *offset);
    Advance(offset, &g_dov2Packs.bonus);
  }
  for (uint32_t index = 0; index < kValueMultiplierCount; ++index) {
    uint32_t packed = 0;
    net::netPackInstCompressFrom(&g_dov2Packs.multiplier, buffer, &packed, 0u, *offset);
    Advance(offset, &g_dov2Packs.multiplier);
    const float hundredths = static_cast<float>(static_cast<int32_t>(packed));
    data->multipliers[index] = hundredths * 0.01f;
  }
}
DETIP_NATIVE(sub_82518028, pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValueUnpack);

// pinatajuiceNetSync_meDecompressString(buffer, string, offset): a name flag read, and the wide string after it when
// set. Returns the offset past both.
uint32_t pinatajuiceNetSync_meDecompressString(const uint8_t* buffer, char16_t* string, uint32_t offset) {
  uint32_t hasName = 0;
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &hasName, offset);
  uint32_t next = bits + offset;
  if (hasName == 0) {
    return next;
  }
  net::netPackCommonStringUnicodeFrom(string, kNetSyncNameLength, buffer, &next);
  return next;
}
DETIP_NATIVE(sub_82521528, pinatajuiceNetSync_meDecompressString);

}  // namespace detip::native::pinatajuice
