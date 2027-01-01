#pragma once

// pinatajuice net sync, native: the juice's part of every create message a pinata sends (stage 1
// game/pinatajuice/pinatajuice_netsync.cpp, pinatajuice_donetsync.cpp and pinatajuice_dov2netsync.cpp): the juice's pack
// instances, the create data each version unpacks into, and the functions that size, pack and unpack them, and send
// and handle the juice's live messages.
//
// The juice keeps three sets of packs (each with an accessor): the live create's (0x83DBEC08 on the guest, set up by
// pinatajuiceNetSyncInit), the version 1 dynamic object create's (0x83DBEB60, which nothing in retail sets up) and the
// version 2 one's (0x83DBEBB0, pinatajuiceDOV2NetSyncInit).
//
// The create data layouts here are the whole of what the unpackers write; pinatajuice_types.h has the parts the
// ExtraValueExecute functions read (pinatajuiceCreateData_s and the version 1 and 2 ones), at the same offsets.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native_ptr.h"
#include "game/net/net_pack.h"
#include "game/net/net_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message: the message bytes the handler unpacks from

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

// The characters a name is sent with.
inline constexpr uint32_t kNetSyncNameLength = kUserDefinedNameChars;

// The live create's packs (0x83DBEC08): the juice (15 entries), its properties, a value bonus, the basic value and a
// multiplier.
struct pinatajuiceNetSyncPacks_s {
  net::netPackInst_s juice;
  net::netPackInst_s properties;
  net::netPackInst_s bonus;
  net::netPackInst_s basicValue;
  net::netPackInst_s multiplier;
};

// The version 1 create's packs (0x83DBEB60): the juice (12 entries or more), its properties, a value bonus, a
// multiplier's two flags (whether it is plus or minus one, whether it is negative) and a multiplier's size.
struct pinatajuiceDOV1NetSyncPacks_s {
  net::netPackInst_s juice;
  net::netPackInst_s properties;
  net::netPackInst_s bonus;
  net::netPackInst_s flags;
  net::netPackInst_s multiplier;
};

// The version 2 create's packs (0x83DBEBB0): the juice (6 entries), its properties, the basic value, a value bonus and
// a multiplier, then whether the properties of a tag of no class get kPropertyUnclassified (cleared by the init).
struct pinatajuiceDOV2NetSyncPacks_s {
  net::netPackInst_s juice;
  net::netPackInst_s properties;
  net::netPackInst_s basicValue;
  net::netPackInst_s bonus;
  net::netPackInst_s multiplier;
  uint32_t markUnclassified;
};

pinatajuiceNetSyncPacks_s* pinatajuiceNetSyncGetPacks();
pinatajuiceDOV1NetSyncPacks_s* pinatajuiceDOV1NetSyncGetPacks();
pinatajuiceDOV2NetSyncPacks_s* pinatajuiceDOV2NetSyncGetPacks();

// pinatajuiceNetSyncCreateData_s: the live create's juice data (220 bytes), named by the juice fields the packer reads
// and the create executes write. The pinata avatar's create params hold it at +60.
struct pinatajuiceNetSyncCreateData_s {
  float gameScale;                             // +0x00 juice entry 0
  int32_t owner;                               // +0x04 entry 3
  int32_t modelVersionId;                      // +0x08 entry 4
  uint8_t unknown_0C[24];
  uint32_t interactionPossible;                // +0x24 entry 9
  char16_t name[kNetSyncNameLength];           // +0x28 when sent with the name
  uint32_t props;                              // +0x58
  obj::gameIdComplete_s opponentId;            // +0x5C at entry 10's bits
  uint8_t unknown_62[2];
  support::supportPinataLabelReceived_s label;  // +0x64 the original owner's label
  uint32_t showMeter;                          // +0x74 entry 11
  uint32_t notNew;                             // +0x78 entry 12: the avatar's net sync is not new (properties 0x20)
  uint32_t speechUnknown;                      // +0x7C entry 13: the juice's speechevents.unknown_1C[0]
  int8_t carrierKey;                           // +0x80 the carrying cursor's session key, -2 for none
  uint8_t unknown_81[3];
  uint32_t carrierToken;                       // +0x84 the carrying cursor's marker token
  uint32_t carrierIsOwner;                     // +0x88 the cursor is on the juice's own box
  int32_t tagBeforeTransmute;                  // +0x8C entry 14
  float age;                                   // +0x90 rebuilt from the code
  uint32_t ageCode;                            // +0x94 entry 1
  uint32_t hasPicker;                          // +0x98 entry 2
  int32_t basicValue;                          // +0x9C
  pinatajuiceValueExtra_s extraValues;         // +0xA0 the six bonuses, then the nine multipliers
};

// pinatajuiceDOV1NetSyncCreateData_s: the version 1 create's juice data (176 bytes). The pinata avatar's version 1
// create params hold it at +56.
struct pinatajuiceDOV1NetSyncCreateData_s {
  float gameScale;                             // +0x00 entry 0
  float creationPlayedTime;                    // +0x04 entry 2
  int32_t owner;                               // +0x08 entry 3
  int32_t modelVersionId;                      // +0x0C entry 4
  uint8_t unknown_10[24];
  uint32_t interactionPossible;                // +0x28 entry 9
  char16_t name[kNetSyncNameLength];           // +0x2C when sent with the name
  uint32_t props;                              // +0x5C
  obj::gameIdComplete_s opponentId;            // +0x60 at entry 10's bits
  uint8_t unknown_66[2];
  support::supportPinataLabelReceived_s label;  // +0x68
  uint32_t showMeter;                          // +0x78 entry 11
  float age;                                   // +0x7C entry 1
  uint8_t unknown_80[4];
  int32_t bonuses[4];                          // +0x84
  uint8_t unknown_94[8];
  float multipliers[5];                        // +0x9C
};

// pinatajuiceDOV2NetSyncCreateData_s: the version 2 create's juice data (160 bytes). The pinata avatar's version 2
// create params hold it at +40.
struct pinatajuiceDOV2NetSyncCreateData_s {
  float gameScale;                             // +0x00 entry 0
  int32_t owner;                               // +0x04 entry 3
  int32_t modelVersionId;                      // +0x08 entry 4
  char16_t name[kNetSyncNameLength];           // +0x0C when sent with the name
  uint32_t props;                              // +0x3C
  support::supportPinataLabelReceived_s label;  // +0x40
  int32_t tagBeforeTransmute;                  // +0x50 entry 5
  float age;                                   // +0x54 rebuilt from the code
  uint32_t ageCode;                            // +0x58 entry 1
  uint32_t hasPicker;                          // +0x5C entry 2
  int32_t basicValue;                          // +0x60
  int32_t bonuses[kValueBonusCount];           // +0x64
  float multipliers[kValueMultiplierCount];    // +0x7C
};

static_assert(sizeof(pinatajuiceNetSyncCreateData_s) == 220 && offsetof(pinatajuiceNetSyncCreateData_s, label) == 100 && offsetof(pinatajuiceNetSyncCreateData_s, carrierKey) == 128);
static_assert(offsetof(pinatajuiceNetSyncCreateData_s, basicValue) == offsetof(pinatajuiceCreateData_s, basicValue) && offsetof(pinatajuiceNetSyncCreateData_s, extraValues) == offsetof(pinatajuiceCreateData_s, bonuses));
static_assert(sizeof(pinatajuiceDOV1NetSyncCreateData_s) == 176 && offsetof(pinatajuiceDOV1NetSyncCreateData_s, label) == 104 && offsetof(pinatajuiceDOV1NetSyncCreateData_s, age) == 124);
static_assert(offsetof(pinatajuiceDOV1NetSyncCreateData_s, bonuses) == offsetof(pinatajuiceDOV1CreateData_s, bonuses) && offsetof(pinatajuiceDOV1NetSyncCreateData_s, multipliers) == offsetof(pinatajuiceDOV1CreateData_s, multipliers));
static_assert(sizeof(pinatajuiceDOV2NetSyncCreateData_s) == 160 && offsetof(pinatajuiceDOV2NetSyncCreateData_s, label) == 64 && offsetof(pinatajuiceDOV2NetSyncCreateData_s, hasPicker) == 92);
static_assert(offsetof(pinatajuiceDOV2NetSyncCreateData_s, basicValue) == offsetof(pinatajuiceDOV2CreateData_s, basicValue) && offsetof(pinatajuiceDOV2NetSyncCreateData_s, multipliers) == offsetof(pinatajuiceDOV2CreateData_s, multipliers));

// The create data as the ExtraValueExecute functions take it.
inline const pinatajuiceCreateData_s* AsExtraValues(const pinatajuiceNetSyncCreateData_s* data) {
  return reinterpret_cast<const pinatajuiceCreateData_s*>(data);
}

inline const pinatajuiceDOV1CreateData_s* AsExtraValues(const pinatajuiceDOV1NetSyncCreateData_s* data) {
  return reinterpret_cast<const pinatajuiceDOV1CreateData_s*>(data);
}

inline const pinatajuiceDOV2CreateData_s* AsExtraValues(const pinatajuiceDOV2NetSyncCreateData_s* data) {
  return reinterpret_cast<const pinatajuiceDOV2CreateData_s*>(data);
}

// The pack steps every pinata net sync file repeats (the pinata actor's too).
namespace netsync {

// The offset moved past a pack's bits.
inline void Advance(uint32_t* offset, const net::netPackInst_s* pack) {
  *offset += pack->sizeInBits;
}

// The bits a pack's entry takes. Retail never sets up the version 1 packs; it reads their entries from low guest
// memory, which reads as zero. Natively a pack without entries gives 0 too.
inline uint32_t EntryBits(const net::netPackInst_s* pack, uint32_t index = 0) {
  return pack->firstEntry != nullptr ? pack->firstEntry[index].sizeInBits : 0u;
}

// The bit offset of a pack's entry, 0 for a pack without entries (as EntryBits).
inline uint32_t EntryOffset(const net::netPackInst_s* pack, uint32_t index) {
  return pack->firstEntry != nullptr ? pack->firstEntry[index].indexInBits : 0u;
}

// A value packed with a pack's entry. The entry retail reads for a pack nothing set up is an int of no bits, which
// writes nothing; natively a pack without entries writes nothing.
inline void CompressTo(const net::netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t offset) {
  if (pack->firstEntry == nullptr) {
    return;
  }
  net::netPackInstCompressTo(pack, buffer, data, index, offset);
}

// A value unpacked with a pack's entry. Retail's int of no bits reads 0; natively a pack without entries stores 0.
inline void CompressFrom(const net::netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t offset) {
  if (pack->firstEntry == nullptr) {
    const uint32_t zero = 0;
    std::memcpy(data, &zero, sizeof(zero));
    return;
  }
  net::netPackInstCompressFrom(pack, buffer, data, index, offset);
}

}  // namespace netsync

// pinatajuice_netsync.cpp
void pinatajuiceNetSyncInit();
uint32_t pinatajuiceNetSyncGetCreateSize(pinatajuiceInst_s* juice, uint32_t withName);
void pinatajuiceNetSyncPackCreate(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset, uint32_t withName);
void pinatajuiceNetSyncUnpackCreate(pinatajuiceNetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset, uint32_t withName);
uint32_t pinatajuiceNetSync_meCompressString(const char16_t* string, uint8_t* buffer, uint32_t offset);
void pinatajuiceNetSync_mePinatajuiceNetSyncExtraValuePack(pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset);
void pinatajuiceNetSync_mePinatajuiceNetSyncExtraValueUnpack(int32_t* basicValue, pinatajuiceValueExtra_s* extra, const uint8_t* buffer, uint32_t* offset);
void pinatajuiceNetSyncSendAvatarOwner(avatar::avatarInst_s* avatar, int32_t owner);
int32_t pinatajuiceNetSyncReadOwner(const live::liveMsg_s* msg, uint32_t offset);
uint32_t pinatajuiceNetSyncReadMature(const live::liveMsg_s* msg, uint32_t offset);
uint32_t pinatajuiceNetSyncReadProperties(const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncReceiveInteractionPossible(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendSetOpponent(avatar::avatarInst_s* avatar, const avatar::avatarInst_s* opponent);
void pinatajuiceNetSyncHandleSetOpponent(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendRenameProposal(avatar::avatarInst_s* avatar, const char16_t* name);
void pinatajuiceNetSyncHandleRenameProposal(avatar::avatarInst_s* target, const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendRenamed(avatar::avatarInst_s* avatar, const char16_t* name);
void pinatajuiceNetSyncHandleRenamed(avatar::avatarInst_s* target, const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);
void pinatajuiceNetSyncSendBatchOwnerChangeToGarden(const uint8_t* buffer, uint32_t bits);
void pinatajuiceNetSyncHandleBatchOwnerChangeToGarden(const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendBatchGardenB(const uint8_t* buffer, uint32_t bits);
void pinatajuiceNetSyncHandleBatchGardenB(const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendExtraValues(pinatajuiceInst_s* juice);
uint32_t pinatajuiceNetSyncHandleExtraValues(pinatajuiceInst_s* juice, live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncSendInteraction(avatar::avatarInst_s* avatar);
void pinatajuiceNetSyncSendMarked(avatar::avatarInst_s* avatar, uint32_t marked);
void pinatajuiceNetSyncReceiveMarked(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void pinatajuiceNetSyncHandleProperty(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);

// pinatajuice_donetsync.cpp
uint32_t pinatajuiceDOV1NetSyncGetCreateSize(pinatajuiceInst_s* juice, uint32_t withName);
void pinatajuiceDOV1NetSyncPackCreate(pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset, uint32_t withName);
void pinatajuiceDOV1NetSyncUnpackCreate(pinatajuiceDOV1NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset, uint32_t withName);
uint32_t pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueGetCreateSize(const pinatajuiceInst_s* juice);
void pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValuePack(const pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset);
void pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueUnpack(pinatajuiceDOV1NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset);

// pinatajuice_dov2netsync.cpp
void pinatajuiceDOV2NetSyncInit();
uint32_t pinatajuiceDOV2NetSyncGetCreateSize(pinatajuiceInst_s* juice, uint32_t withName);
void pinatajuiceDOV2NetSyncPackCreate(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset, uint32_t withName);
void pinatajuiceDOV2NetSyncUnpackCreate(pinatajuiceDOV2NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset, uint32_t withName);
void pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValuePack(const pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset);
void pinatajuiceDOV2NetSync_mePinatajuiceNetSyncExtraValueUnpack(pinatajuiceDOV2NetSyncCreateData_s* data, const uint8_t* buffer, uint32_t* offset);
uint32_t pinatajuiceNetSync_meDecompressString(const uint8_t* buffer, char16_t* string, uint32_t offset);

}  // namespace detip::native::pinatajuice
