#pragma once

// net_pack, native: the pack instances and the common and pinata pack tables (stage 1 game/net/net_pack.cpp and
// net_pack/): a pack entry's value written to or read from a bit stream, the per entry ranges and bit offsets, the
// common packs (session keys, scene ids, game ids, objects, input, strings) and the pinata packs.
//
// What data points at, by the entry's type: an int or a u32 entry reads and writes a uint32_t, a float entry a float,
// and a binary entry a run of uint32_t words, the top bits of each word first, as the guest's big endian words sent
// them (a binary entry over 32 bits takes its words in order, so a 64 bit value goes as its high word, then its low).
//
// Bit streams are the byte buffers of ml/ml_net.h, with its three bytes of slack after the last byte.
//
// The packs belong to the module that sets them up, which keeps them and hands them out: the common packs (Me_107,
// Me_108, the input, obj and single field packs, 0x83D3CB08 on the guest), the pinata packs (Me_243, 0x83DBE370) and
// the version 1 pinata packs (0x83DBE2E0) are the net module's own.

#include <cstddef>
#include <cstdint>

#include "game/net/net_types.h"
#include "ml/ml_types.h"

namespace detip::native::obj {

struct gameIdComplete_s;
struct objInst_s;

}  // namespace detip::native::obj

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::net {

// ---------------------------------------------------------------------------------------------------------------------
// Pack instances (net_pack.cpp, net_pack_common.cpp)
// ---------------------------------------------------------------------------------------------------------------------

void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);
void meNetPackSetValues(netPackEntry_s* currentEntry);
void meNetPackRecalculateBitOffsets(netPackInst_s* pack);

// netPackInstInit, inlined in every InitDataTable (the beta's function): the pack over its own copy of the constant
// entries (made the first time, kept afterwards), each entry worked out, then the pack's bit offsets.
void netPackInstInit(netPackInst_s* pack, const netPackEntry_s* entries, uint32_t count);

template <std::size_t N>
void netPackInstInit(netPackInst_s* pack, const netPackEntry_s (&entries)[N]) {
  netPackInstInit(pack, entries, static_cast<uint32_t>(N));
}

// Native only: a tag entry's value (TagEntry) written at a bit of a packed message, kept inside the ids there are as the
// original keeps it inside 0 to 2260; and read back.
void netPackTagTo(uint8_t* buffer, int32_t tag, uint32_t bit);
int32_t netPackTagFrom(const uint8_t* buffer, uint32_t bit);

// The size in bits of a pack, and of one of its entries. The first is not inline: callers that declare it themselves
// without this header link to the one definition in net_pack.cpp.
uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack);

inline uint32_t netPackInstGetEntryBits(const netPackInst_s* pack, uint32_t index) {
  return pack->firstEntry[index].sizeInBits;
}

// ---------------------------------------------------------------------------------------------------------------------
// The common packs (net_pack_common.cpp and net_pack_common/)
// ---------------------------------------------------------------------------------------------------------------------

// The common workspace (0x83D3CB08 on the guest): the avatar packs (Me_107: with pos, with pos and rot, with pos xz,
// with pos xz and rot), the do packs (Me_108: complete with size, with size and no id, with size and definition id
// and no id, the master's and the slave's with size, definition id and parameters asset), the input packs (the stick,
// a button), the obj packs (complete with size, with size and no id, with size and definition id and no id, with size,
// definition id and parameters asset, and one more) and the single field packs (Me_111: the scene controller's game
// id, the session key, the scene id, an actor body's state id and two more).
struct netPackCommonWorkspace_s {
  netPackInst_s avatarWithPos;
  netPackInst_s avatarWithPosAndRot;
  netPackInst_s avatarWithPosXZ;
  netPackInst_s avatarWithPosXZAndRot;
  netPackInst_s doCompleteWithSize;
  netPackInst_s doWithSizeNoId;
  netPackInst_s doWithSizeAndObjDefIdNoId;
  netPackInst_s doWithSizeAndObjDefIdAndParamsAidMaster;
  netPackInst_s doWithSizeAndObjDefIdAndParamsAidSlave;
  netPackInst_s inputStick;
  netPackInst_s inputButton;
  netPackInst_s objCompleteWithSize;
  netPackInst_s objWithSizeNoId;
  netPackInst_s objWithSizeAndObjDefIdNoId;
  netPackInst_s objWithSizeAndObjDefIdAndParamsAid;
  netPackInst_s objExtra;
  netPackInst_s sceneController;
  netPackInst_s sessionKey;
  netPackInst_s sceneId;
  netPackInst_s stateId;  // an actor body's state id (the actor's update sends it)
  netPackInst_s single4;
  netPackInst_s single5;
};

netPackCommonWorkspace_s* netPackCommonGetWorkspace();

void netPackCommonInitDataTable();
void netPackCommonAvatarInitDataTable();
void netPackCommonDoInitDataTable();
void netPackCommonObjInitDataTable();

uint32_t netPackCommonCompressLocalSessionKeyTo(uint8_t* buffer, uint32_t extraOffset);
uint32_t netPackCommonCompressSessionKeyTo(uint8_t* buffer, uint32_t key, uint32_t extraOffset);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t extraOffset);
uint32_t netPackCommonCompressSceneIdFrom(const uint8_t* buffer, uint8_t* id, uint32_t extraOffset);

uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

uint32_t netPackCommonDoWithSizeAndObjDefIdNoIdFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t extraOffset, int32_t convertToLocal);
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(uint8_t* buffer, const obj::objInst_s* obj, uint32_t size, uint32_t extraOffset, int32_t global);
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, int32_t convertToLocal);
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidSLAVEFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, int32_t convertToLocal);

uint32_t netPackCommonObjWithSizeTo(uint8_t* buffer, const obj::objInst_s* obj, uint32_t size, uint32_t extraOffset, int32_t global);
uint32_t netPackCommonObjWithSizeAndObjDefIdAndParamsAidFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, int32_t convertToLocal);
uint32_t netPackCommonObjWithSizeAndObjDefIdNoIdFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t extraOffset, int32_t convertToLocal);

uint32_t netPackCommonInputStickTo(const ml::mlVec2* stick, uint8_t* buffer, uint32_t extraOffset);
uint32_t netPackCommonInputStickFrom(ml::mlVec2* stick, const uint8_t* buffer, uint32_t extraOffset);
uint32_t netPackCommonInputButtonsTo(uint32_t buttonMaskForPossibleInput, uint32_t buttons, uint8_t* buffer, uint32_t extraOffset);
int32_t netPackCommonInputButtonsFrom(uint32_t buttonMaskForPossibleInput, uint32_t* buttons, const uint8_t* buffer, uint32_t extraOffset);

void netPackCommonStringTo(const char* string, uint32_t maxLength, uint8_t* buffer, uint32_t* extraOffset);
void netPackCommonStringFrom(char* string, uint32_t maxLength, const uint8_t* buffer, uint32_t* extraOffset);
void netPackCommonStringUnicodeTo(const char16_t* string, uint32_t maxLength, uint8_t* buffer, uint32_t* extraOffset);
void netPackCommonStringUnicodeFrom(char16_t* string, uint32_t maxLength, const uint8_t* buffer, uint32_t* extraOffset);
uint32_t netPackCommonStringUnicodeGetSize(const char16_t* string, uint32_t maxLength);
void meNetPackCommonStringToCharStats(const char* string, uint32_t length, uint32_t* actualLength, uint32_t* min, uint32_t* max, uint32_t* range, uint32_t* sizeInBits, uint32_t* bitMask);
void meNetPackCommonStringUnicodeToCharStats(const char16_t* string, uint32_t length, uint32_t* actualLength, uint32_t* min, uint32_t* max, uint32_t* range, uint32_t* sizeInBits, uint32_t* bitMask);

// ---------------------------------------------------------------------------------------------------------------------
// The pinata packs (net_pack_pinata.cpp, net_pack_dopinata.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The pinata packs (Me_243, 0x83DBE370 on the guest), 46 instances, by byte offset as the guest code names them.
inline constexpr uint32_t kNetPackPinataCount = 46;

struct netPackPinataWorkspace_s {
  netPackInst_s packs[kNetPackPinataCount];
};

// Byte offsets into the pinata packs of the ones the net module itself uses.
inline constexpr uint32_t kPinataPackActionCommand = 0x010;
inline constexpr uint32_t kPinataPackBool = 0x050;
inline constexpr uint32_t kPinataPackInteraction = 0x0F0;
inline constexpr uint32_t kPinataPackSupportPinataTag = 0x110;
inline constexpr uint32_t kPinataPackXuidHalf = 0x1B0;
inline constexpr uint32_t kPinataPackMoveVec = 0x200;
inline constexpr uint32_t kPinataPackMemoryId = 0x2B0;
inline constexpr uint32_t kPinataPackMemory = 0x2C0;

netPackPinataWorkspace_s* netPackPinataGetWorkspace();

// The pinata pack at byte offset `offset` into the workspace (16 bytes a pack on the guest).
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// The version 1 pinata packs (0x83DBE2E0 on the guest): nine instances, the flag first. Their entries are set up by
// code stage 1 has not decompiled; the net module keeps the instances.
inline constexpr uint32_t kNetPackDOV1PinataCount = 9;

struct netPackDOV1PinataWorkspace_s {
  netPackInst_s packs[kNetPackDOV1PinataCount];
};

netPackDOV1PinataWorkspace_s* netPackDOV1PinataGetWorkspace();

void netPackPinataInitDataTable();
uint32_t netPackPinataCompressActionCommandAndAbilityTo(uint8_t* buffer, uint32_t cmd, int32_t enabled, uint32_t offset);
uint32_t netPackPinataCompressActionCommandAndAbilityFrom(const uint8_t* buffer, uint32_t* command, uint32_t* enabled, uint32_t offset);
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* flag, uint32_t extraOffset);
uint32_t netPackPinataCompressInteractionTypeFrom(const uint8_t* buffer, uint32_t* interaction, uint32_t offset);
uint32_t netPackPinataCompressSupportPinataTagTo(uint8_t* buffer, uint32_t tag, uint32_t offset);
uint32_t netPackPinataCompressXUIDTo(uint8_t* buffer, uint64_t xuid, uint32_t extraOffset);
uint32_t netPackPinataCompressXUIDFrom(const uint8_t* buffer, uint64_t* xuid, uint32_t extraOffset);
uint32_t netPackPinataCompressAvatarMoveVecTo(uint8_t* buffer, const ml::mlVec* vec, uint32_t offset);
uint32_t netPackPinataCompressAvatarMoveVecFrom(const uint8_t* buffer, ml::mlVec* vec, uint32_t offset);

// The memory record netPackPinataCompressMemoryTo writes and netPackPinataCompressMemoryFrom reads (name proposed; the
// requirements memory code sends it): an id, a support pinata tag and seven fields, named by their offsets.
struct netPackPinataMemory_s {
  uint32_t id;
  uint32_t tag;
  uint32_t field08;
  uint32_t field0C;
  uint32_t field10;
  uint32_t field14;
  uint32_t field18;
  uint32_t field1C;
  uint32_t field20;
};

uint32_t netPackPinataCompressMemoryTo(uint8_t* buffer, uint32_t field00, uint32_t tag, uint32_t field08, uint32_t field0C, uint32_t field10, uint32_t field1C, uint32_t field14, uint32_t field18, uint32_t field20, uint32_t extraOffset);
uint32_t netPackPinataCompressMemoryFrom(const uint8_t* buffer, netPackPinataMemory_s* memory, uint32_t extraOffset);

uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, int32_t flag, uint32_t extraOffset);
uint32_t netPackDOV1PinataCompressBoolFrom(const uint8_t* buffer, uint32_t* flag, uint32_t extraOffset);
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::net
