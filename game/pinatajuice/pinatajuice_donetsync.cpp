// pinatajuice_donetsync, native: the juice's part of a version 1 dynamic object's create message: its size, packing
// and unpacking, and the value bonuses and multipliers sent with it (and applied to the juice).
//
// Nothing in retail sets up the version 1 juice packs (0x83DBEB60, no code writes them); the functions read them as
// they are, through the steps of pinatajuice_netsync.h that treat a pack without entries as retail's zero memory.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/pinatajuice/pinatajuice_curdig.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/pinatajuice/pinatajuice_netsync_pending.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::pinatajuice {

namespace {

using netsync::Advance;
using netsync::CompressFrom;
using netsync::CompressTo;

pinatajuiceDOV1NetSyncPacks_s g_dov1Packs;

constexpr uint32_t kBonusCount = 4;
constexpr uint32_t kMultiplierCount = 5;

// The juice pack's entries.
constexpr uint32_t kEntryGameScale = 0;
constexpr uint32_t kEntryAge = 1;
constexpr uint32_t kEntryCreationPlayedTime = 2;
constexpr uint32_t kEntryOwner = 3;
constexpr uint32_t kEntryModelVersion = 4;
constexpr uint32_t kEntryInteractionPossible = 9;
constexpr uint32_t kEntryOpponent = 10;  // the opponent's game id goes at this entry's bits
constexpr uint32_t kEntryShowMeter = 11;

// The flags pack's entries.
constexpr uint32_t kFlagIsOne = 0;
constexpr uint32_t kFlagIsNegative = 1;

// The properties the version 1 message carries.
constexpr uint32_t kPropertiesMask = 0x003FFFFFu;

// The label a juice shows: its original owner's label, else the local player's when it carries the player label, else
// none.
const support::supportPinataLabelRawData_s* JuiceLabel(const pinatajuiceInst_s* juice) {
  if (juice->originalOwnersLabelData != nullptr) {
    return juice->originalOwnersLabelData;
  }
  if (juice->labelIsPlayerLabel != 0) {
    const support::supportPinataLabel_s* label = support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu);
    return label != nullptr ? &label->rawData : nullptr;
  }
  return nullptr;
}

// The label module's version 1 packs.
const net::netPackInst_s* LabelPack() {
  return reinterpret_cast<const net::netPackInst_s*>(net::netPackGetLabelDov1Pack());
}

const net::netPackInst_s* LabelElementPack() {
  return reinterpret_cast<const net::netPackInst_s*>(net::netPackGetLabelDov1ElementPack());
}

}  // namespace

pinatajuiceDOV1NetSyncPacks_s* pinatajuiceDOV1NetSyncGetPacks() {
  return &g_dov1Packs;
}

// pinatajuiceDOV1NetSyncGetCreateSize(juice, withName): the bits of the juice's create data: the two packs, the name
// (a flag and the string) when asked for, the label (its pack, and three elements when there is one) and the extra
// values.
uint32_t pinatajuiceDOV1NetSyncGetCreateSize(pinatajuiceInst_s* juice, uint32_t withName) {
  uint32_t size = g_dov1Packs.properties.sizeInBits + g_dov1Packs.juice.sizeInBits;
  if (withName != 0) {
    size += 1;
    const char16_t* name = juice->userDefinedName;
    if (name != nullptr) {
      size += net::netPackCommonStringUnicodeGetSize(name, kNetSyncNameLength);
    }
  }
  const support::supportPinataLabelRawData_s* label = juice != nullptr ? JuiceLabel(juice) : nullptr;
  uint32_t labelBits = LabelPack()->sizeInBits;
  if (label != nullptr) {
    labelBits += LabelElementPack()->sizeInBits * 3;
  }
  return pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueGetCreateSize(juice) + labelBits + size;
}
DETIP_NATIVE(sub_825170A0, pinatajuiceDOV1NetSyncGetCreateSize);

// pinatajuiceDOV1NetSyncPackCreate(juice, buffer, offset, withName): the juice's game scale, age, creation time, owner,
// model version, whether it can be interacted with, its opponent and whether it shows its meter; its properties, the
// name when asked for, its label and extra values.
void pinatajuiceDOV1NetSyncPackCreate(pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset, uint32_t withName) {
  const net::netPackInst_s* pack = &g_dov1Packs.juice;
  float number = juice->gameScale;
  CompressTo(pack, buffer, &number, kEntryGameScale, *offset);
  number = juice->age;
  CompressTo(pack, buffer, &number, kEntryAge, *offset);
  number = juice->creationPlayedTime;
  CompressTo(pack, buffer, &number, kEntryCreationPlayedTime, *offset);
  uint32_t value = static_cast<uint32_t>(juice->owner);
  CompressTo(pack, buffer, &value, kEntryOwner, *offset);
  value = static_cast<uint32_t>(juice->modelVersionId);
  CompressTo(pack, buffer, &value, kEntryModelVersion, *offset);
  value = juice->interactionPossible;
  CompressTo(pack, buffer, &value, kEntryInteractionPossible, *offset);
  net::netPackCommonAvatarTo(buffer, reinterpret_cast<const obj::gameIdComplete_s*>(&juice->opponentId), netsync::EntryOffset(pack, kEntryOpponent) + *offset, 1u);
  value = juice->display.showMeter != 0 ? 1u : 0u;
  CompressTo(pack, buffer, &value, kEntryShowMeter, *offset);
  Advance(offset, pack);
  value = juice->props & kPropertiesMask;
  CompressTo(&g_dov1Packs.properties, buffer, &value, 0u, *offset);
  Advance(offset, &g_dov1Packs.properties);
  if (withName != 0) {
    const uint32_t start = *offset;
    const char16_t* name = juice->userDefinedName;
    const uint32_t bits = net::netPackDOV1PinataCompressBoolTo(buffer, name != nullptr ? 1 : 0, start);
    uint32_t next = bits + start;
    if (name != nullptr) {
      net::netPackCommonStringUnicodeTo(name, kNetSyncNameLength, buffer, &next);
    }
    *offset = next;
  }
  support::supportPinataLabelDOV1NetSyncPack(JuiceLabel(juice), buffer, offset);
  pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, offset);
}
DETIP_NATIVE(sub_82517150, pinatajuiceDOV1NetSyncPackCreate);

// pinatajuiceDOV1NetSyncUnpackCreate(data, buffer, offset, withName): the create data read back, in the order it was
// packed.
void pinatajuiceDOV1NetSyncUnpackCreate(pinatajuiceDOV1NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset, uint32_t withName) {
  const net::netPackInst_s* pack = &g_dov1Packs.juice;
  CompressFrom(pack, buffer, &data->gameScale, kEntryGameScale, *offset);
  CompressFrom(pack, buffer, &data->age, kEntryAge, *offset);
  CompressFrom(pack, buffer, &data->creationPlayedTime, kEntryCreationPlayedTime, *offset);
  CompressFrom(pack, buffer, &data->owner, kEntryOwner, *offset);
  CompressFrom(pack, buffer, &data->modelVersionId, kEntryModelVersion, *offset);
  CompressFrom(pack, buffer, &data->interactionPossible, kEntryInteractionPossible, *offset);
  net::netPackCommonAvatarFrom(buffer, &data->opponentId, netsync::EntryOffset(pack, kEntryOpponent) + *offset, 1u);
  CompressFrom(pack, buffer, &data->showMeter, kEntryShowMeter, *offset);
  Advance(offset, pack);
  CompressFrom(&g_dov1Packs.properties, buffer, &data->props, 0u, *offset);
  Advance(offset, &g_dov1Packs.properties);
  if (withName != 0) {
    data->name[0] = 0;
    const uint32_t start = *offset;
    uint32_t hasName = 0;
    const uint32_t bits = net::netPackDOV1PinataCompressBoolFrom(buffer, &hasName, start);
    uint32_t next = bits + start;
    if (hasName != 0) {
      net::netPackCommonStringUnicodeFrom(data->name, kNetSyncNameLength, buffer, &next);
    }
    *offset = next;
  }
  support::supportPinataLabelDOV1NetSyncUnpack(&data->label, buffer, offset);
  pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueUnpack(data, buffer, offset);
}
DETIP_NATIVE(sub_82517360, pinatajuiceDOV1NetSyncUnpackCreate);

// pinatajuiceDOV1NetSyncExtraValueExecute(juice, data): the create data's four value bonuses and five multipliers
// applied to the juice.
void pinatajuiceDOV1NetSyncExtraValueExecute(pinatajuiceInst_s* juice, const pinatajuiceDOV1CreateData_s* data) {
  curdig::ExecuteExtraValues(juice, data->bonuses, kBonusCount, data->multipliers, kMultiplierCount);
}
DETIP_NATIVE(sub_82517500, pinatajuiceDOV1NetSyncExtraValueExecute);

// pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueGetCreateSize(juice): the bits of the extra values: the four
// bonuses, and per multiplier its flags and, unless it is plus or minus one, its size.
uint32_t pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueGetCreateSize(const pinatajuiceInst_s* juice) {
  const uint32_t flagBits = g_dov1Packs.flags.sizeInBits;
  const uint32_t valueBits = g_dov1Packs.multiplier.sizeInBits;
  uint32_t size = g_dov1Packs.bonus.sizeInBits * kBonusCount;
  for (uint32_t index = 0; index < kMultiplierCount; ++index) {
    size += flagBits;
    if (!(std::fabs(juice->extraValueBreakdown.multiply[index]) == 1.0f)) {
      size += valueBits;
    }
  }
  return size;
}
DETIP_NATIVE(sub_825175A0, pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueGetCreateSize);

// pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValuePack(juice, buffer, offset): the four value bonuses, then per
// multiplier whether it is plus or minus one and whether it is negative, and its size when it is not one.
void pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValuePack(const pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset) {
  for (uint32_t bonus = 0; bonus < kBonusCount; ++bonus) {
    const uint32_t value = static_cast<uint32_t>(juice->extraValueBreakdown.add[bonus]);
    CompressTo(&g_dov1Packs.bonus, buffer, &value, 0u, *offset);
    Advance(offset, &g_dov1Packs.bonus);
  }
  for (uint32_t index = 0; index < kMultiplierCount; ++index) {
    const float multiplier = juice->extraValueBreakdown.multiply[index];
    const float magnitude = std::fabs(multiplier);
    const uint32_t isOne = magnitude == 1.0f ? 1u : 0u;
    const uint32_t isNegative = multiplier < 0.0f ? 1u : 0u;
    CompressTo(&g_dov1Packs.flags, buffer, &isOne, kFlagIsOne, *offset);
    CompressTo(&g_dov1Packs.flags, buffer, &isNegative, kFlagIsNegative, *offset);
    Advance(offset, &g_dov1Packs.flags);
    if (isOne == 0) {
      CompressTo(&g_dov1Packs.multiplier, buffer, &magnitude, 0u, *offset);
      Advance(offset, &g_dov1Packs.multiplier);
    }
  }
}
DETIP_NATIVE(sub_82517690, pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValuePack);

// pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueUnpack(data, buffer, offset): the extra values read back: each
// multiplier its size (or one) with its sign.
void pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueUnpack(pinatajuiceDOV1NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset) {
  for (uint32_t bonus = 0; bonus < kBonusCount; ++bonus) {
    CompressFrom(&g_dov1Packs.bonus, buffer, &data->bonuses[bonus], 0u, *offset);
    Advance(offset, &g_dov1Packs.bonus);
  }
  for (uint32_t index = 0; index < kMultiplierCount; ++index) {
    float& multiplier = data->multipliers[index];
    uint32_t isOne = 0;
    uint32_t isNegative = 0;
    CompressFrom(&g_dov1Packs.flags, buffer, &isOne, kFlagIsOne, *offset);
    CompressFrom(&g_dov1Packs.flags, buffer, &isNegative, kFlagIsNegative, *offset);
    Advance(offset, &g_dov1Packs.flags);
    if (isOne == 0) {
      CompressFrom(&g_dov1Packs.multiplier, buffer, &multiplier, 0u, *offset);
      Advance(offset, &g_dov1Packs.multiplier);
    } else {
      multiplier = 1.0f;
    }
    if (isNegative != 0) {
      multiplier = -multiplier;
    }
  }
}
DETIP_NATIVE(sub_825177D8, pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueUnpack);

}  // namespace detip::native::pinatajuice
