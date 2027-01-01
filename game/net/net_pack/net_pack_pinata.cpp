// net_pack_pinata, native: the pinata pack table (Me_243 in the beta: action commands, flags, interactions, tags, XUIDs,
// move vectors and the rest) and the compress functions over it.

#include <algorithm>

#include "core/native.h"
#include "game/net/net_pack.h"

namespace detip::native::net {

namespace {

netPackPinataWorkspace_s g_netPackPinata;

// The entries of each pinata pack, by pack (0x82BC0038, 0x82BBF5DC, 0x82BBFB24, 0x82BBFD94, then from 0x82BC00A0).
constexpr netPackEntry_s kPack00[] = {U32Entry(0u, 717u), U32Entry(0u, 4u)};
constexpr netPackEntry_s kPack10[] = {U32Entry(0u, 220u)};
constexpr netPackEntry_s kPack20[] = {U32Entry(0u, 23u)};
constexpr netPackEntry_s kPack30[] = {U32Entry(0u, 16u)};
constexpr netPackEntry_s kPack40[] = {IntEntry(-1, 8)};
constexpr netPackEntry_s kPack50[] = {U32Entry(0u, 1u)};
constexpr netPackEntry_s kPack60[] = {U32Entry(0u, 17u)};
constexpr netPackEntry_s kPack70[] = {U32Entry(0u, 12u)};
constexpr netPackEntry_s kPack80[] = {IntEntry(-2, 4)};
constexpr netPackEntry_s kPack90[] = {U32Entry(0u, 22u)};
constexpr netPackEntry_s kPackA0[] = {U32Entry(0u, 9388u)};
constexpr netPackEntry_s kPackB0[] = {U32Entry(0u, 49u)};
constexpr netPackEntry_s kPackC0[] = {U32Entry(0u, 60u)};
constexpr netPackEntry_s kPackD0[] = {FloatEntry(4, 0.0f, 10.0f)};
constexpr netPackEntry_s kPackE0[] = {U32Entry(0u, 10u)};
constexpr netPackEntry_s kPackF0[] = {U32Entry(0u, 2u)};
constexpr netPackEntry_s kPack100[] = {U32Entry(0u, 15u)};
constexpr netPackEntry_s kPack110[] = {TagEntry()};
constexpr netPackEntry_s kPack120[] = {U32Entry(0u, 45u)};
constexpr netPackEntry_s kPack130[] = {U32Entry(0u, 13u)};
constexpr netPackEntry_s kPack140[] = {U32Entry(0u, 127u)};
constexpr netPackEntry_s kPack150[] = {U32Entry(0u, 270u)};
constexpr netPackEntry_s kPack160[] = {U32Entry(0u, 18u)};
constexpr netPackEntry_s kPack170[] = {U32Entry(0u, 60u)};
constexpr netPackEntry_s kPack180[] = {U32Entry(0u, 4294967295u)};
constexpr netPackEntry_s kPack190[] = {FloatEntry(9, 0.0f, 1000.0f)};
constexpr netPackEntry_s kPack1A0[] = {U32Entry(0u, 14u)};
constexpr netPackEntry_s kPack1B0[] = {U32Entry(0u, 4294967295u)};
constexpr netPackEntry_s kPack1C0[] = {U32Entry(0u, 65535u)};
constexpr netPackEntry_s kPack1D0[] = {U32Entry(0u, 255u)};
constexpr netPackEntry_s kPack1E0[] = {U32Entry(0u, 15u)};
constexpr netPackEntry_s kPack1F0[] = {U32Entry(0u, 31u)};
constexpr netPackEntry_s kPack200[] = {FloatEntry(13, -511.0f, 511.0f), FloatEntry(13, -900.0f, 800.0f), FloatEntry(13, -800.0f, 511.0f)};
constexpr netPackEntry_s kPack210[] = {U32Entry(0u, 63u)};
constexpr netPackEntry_s kPack220[] = {U32Entry(0u, 65535u)};
constexpr netPackEntry_s kPack230[] = {IntEntry(-1, 30)};
constexpr netPackEntry_s kPack240[] = {BinaryEntry(64)};
constexpr netPackEntry_s kPack250[] = {U32Entry(0u, 2u)};
constexpr netPackEntry_s kPack260[] = {U32Entry(0u, 14u)};
constexpr netPackEntry_s kPack270[] = {U32Entry(0u, 172u)};
constexpr netPackEntry_s kPack280[] = {U32Entry(0u, 10u)};
constexpr netPackEntry_s kPack290[] = {IntEntry(-1, 4094)};
constexpr netPackEntry_s kPack2A0[] = {U32Entry(0u, 2047u)};
constexpr netPackEntry_s kPack2B0[] = {U32Entry(0u, 24u)};
constexpr netPackEntry_s kPack2C0[] = {U32Entry(0u, 65000u), U32Entry(0u, 20u), U32Entry(1u, 10u), U32Entry(0u, 4u), U32Entry(0u, 2097130u), U32Entry(0u, 31u), U32Entry(0u, 5u)};
constexpr netPackEntry_s kPack2D0[] = {U32Entry(0u, 5u)};

// One pack's entries.
struct PackEntries {
  const netPackEntry_s* entries;
  uint32_t count;
};

template <std::size_t N>
constexpr PackEntries Entries(const netPackEntry_s (&entries)[N]) {
  return {entries, static_cast<uint32_t>(N)};
}

constexpr PackEntries kPinataPackTable[kNetPackPinataCount] = {
    Entries(kPack00), Entries(kPack10), Entries(kPack20), Entries(kPack30), Entries(kPack40), Entries(kPack50), Entries(kPack60), Entries(kPack70),
    Entries(kPack80), Entries(kPack90), Entries(kPackA0), Entries(kPackB0), Entries(kPackC0), Entries(kPackD0), Entries(kPackE0), Entries(kPackF0),
    Entries(kPack100), Entries(kPack110), Entries(kPack120), Entries(kPack130), Entries(kPack140), Entries(kPack150), Entries(kPack160), Entries(kPack170),
    Entries(kPack180), Entries(kPack190), Entries(kPack1A0), Entries(kPack1B0), Entries(kPack1C0), Entries(kPack1D0), Entries(kPack1E0), Entries(kPack1F0),
    Entries(kPack200), Entries(kPack210), Entries(kPack220), Entries(kPack230), Entries(kPack240), Entries(kPack250), Entries(kPack260), Entries(kPack270),
    Entries(kPack280), Entries(kPack290), Entries(kPack2A0), Entries(kPack2B0), Entries(kPack2C0), Entries(kPack2D0),
};

constexpr uint32_t kPackStride = 16;  // a pack instance's guest size: offsets into the workspace count in it

constexpr uint32_t kXuidHalfBits = 32;

// The limits netPackPinataCompressMemoryTo clamps three of the memory fields to.
constexpr uint32_t kMemoryField08Max = 65000;
constexpr uint32_t kMemoryField14Max = 0x1FFFEA;
constexpr uint32_t kMemoryField18Max = 31;

const netPackInst_s* Pack(uint32_t offset) {
  return &g_netPackPinata.packs[offset / kPackStride];
}

}  // namespace

netPackPinataWorkspace_s* netPackPinataGetWorkspace() {
  return &g_netPackPinata;
}

netPackInst_s* netPackPinataGetPack(uint32_t offset) {
  return &g_netPackPinata.packs[offset / kPackStride];
}

// netPackPinataInitDataTable(): the pinata packs (name proposed; gameLiveMainInit calls it).
void netPackPinataInitDataTable() {
  for (uint32_t i = 0; i < kNetPackPinataCount; ++i) {
    netPackInstInit(&g_netPackPinata.packs[i], kPinataPackTable[i].entries, kPinataPackTable[i].count);
  }
}
DETIP_NATIVE(sub_824F9438, netPackPinataInitDataTable);

// netPackPinataCompressActionCommandAndAbilityTo(buffer, cmd, enabled, offset): the command, then whether it is
// enabled. Returns the bits written.
uint32_t netPackPinataCompressActionCommandAndAbilityTo(uint8_t* buffer, uint32_t cmd, int32_t enabled, uint32_t offset) {
  const netPackInst_s* commandPack = Pack(kPinataPackActionCommand);
  const netPackInst_s* boolPack = Pack(kPinataPackBool);
  netPackInstCompressTo(commandPack, buffer, &cmd, 0u, offset);
  const uint32_t flag = enabled != 0 ? 1u : 0u;
  const uint32_t commandBits = commandPack->sizeInBits;
  netPackInstCompressTo(boolPack, buffer, &flag, 0u, commandBits + offset);
  return boolPack->firstEntry[0].sizeInBits + commandBits;
}
DETIP_NATIVE(sub_824F9D30, netPackPinataCompressActionCommandAndAbilityTo);

// netPackPinataCompressActionCommandAndAbilityFrom(buffer, command, enabled, offset): the command and whether it is
// enabled read. Returns the bits read. (The original reads the command into a local it leaves uninitialised; it is
// cleared here.)
uint32_t netPackPinataCompressActionCommandAndAbilityFrom(const uint8_t* buffer, uint32_t* command, uint32_t* enabled, uint32_t offset) {
  const netPackInst_s* commandPack = Pack(kPinataPackActionCommand);
  uint32_t value = 0u;
  netPackInstCompressFrom(commandPack, buffer, &value, 0u, offset);
  const uint32_t commandBits = commandPack->sizeInBits;
  const uint32_t flagBits = netPackPinataCompressBoolFrom(buffer, enabled, commandBits + offset);
  *command = value;
  return flagBits + commandBits;
}
DETIP_NATIVE(sub_824F9DB0, netPackPinataCompressActionCommandAndAbilityFrom);

// netPackPinataCompressBoolTo(buffer, flag, extraOffset): a flag as one bit. Returns its bits.
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset) {
  const netPackInst_s* pack = Pack(kPinataPackBool);
  const uint32_t value = flag != 0 ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &value, 0u, extraOffset);
  return pack->firstEntry[0].sizeInBits;
}
DETIP_NATIVE(sub_824F9E18, netPackPinataCompressBoolTo);

// netPackPinataCompressBoolFrom(buffer, flag, extraOffset): a flag read, 1 or 0. Returns its bits. (The original reads
// into a local it leaves uninitialised; it is cleared here.)
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* flag, uint32_t extraOffset) {
  const netPackInst_s* pack = Pack(kPinataPackBool);
  uint32_t value = 0u;
  netPackInstCompressFrom(pack, buffer, &value, 0u, extraOffset);
  *flag = value != 0 ? 1u : 0u;
  return pack->firstEntry[0].sizeInBits;
}
DETIP_NATIVE(sub_824F9E78, netPackPinataCompressBoolFrom);

// netPackPinataCompressInteractionTypeFrom(buffer, interaction, offset): an actor interaction type read. Returns its
// bits.
uint32_t netPackPinataCompressInteractionTypeFrom(const uint8_t* buffer, uint32_t* interaction, uint32_t offset) {
  const netPackInst_s* pack = Pack(kPinataPackInteraction);
  uint32_t value = 0u;
  netPackInstCompressFrom(pack, buffer, &value, 0u, offset);
  const uint32_t bits = pack->firstEntry[0].sizeInBits;
  *interaction = value;
  return bits;
}
DETIP_NATIVE(sub_824F9EE8, netPackPinataCompressInteractionTypeFrom);

// netPackPinataCompressSupportPinataTagTo(buffer, tag, offset): a support pinata tag written. Returns its bits. (IDA
// leaves this unnamed and gives the name to 8224E7C8, which sends the local session key.)
uint32_t netPackPinataCompressSupportPinataTagTo(uint8_t* buffer, uint32_t tag, uint32_t offset) {
  const netPackInst_s* pack = Pack(kPinataPackSupportPinataTag);
  netPackInstCompressTo(pack, buffer, &tag, 0u, offset);
  return pack->firstEntry[0].sizeInBits;
}
DETIP_NATIVE(sub_824F9F48, netPackPinataCompressSupportPinataTagTo);

// netPackPinataCompressXUIDTo(buffer, xuid, extraOffset): a 64 bit XUID as its high and low halves. Returns the bits
// written. (IDA calls this netPackPinataCompressServiceOccupancyCompleteTo.)
uint32_t netPackPinataCompressXUIDTo(uint8_t* buffer, uint64_t xuid, uint32_t extraOffset) {
  const netPackInst_s* pack = Pack(kPinataPackXuidHalf);
  const uint32_t high = static_cast<uint32_t>(xuid >> 32);
  const uint32_t low = static_cast<uint32_t>(xuid);
  netPackInstCompressTo(pack, buffer, &high, 0u, extraOffset);
  netPackInstCompressTo(pack, buffer, &low, 0u, extraOffset + kXuidHalfBits);
  return pack->sizeInBits << 1;
}
DETIP_NATIVE(sub_824F9F98, netPackPinataCompressXUIDTo);

// netPackPinataCompressXUIDFrom(buffer, xuid, extraOffset): a 64 bit XUID read. Returns the bits read. (IDA calls this
// netPackPinataCompressServiceOccupancyCompleteFrom.)
uint32_t netPackPinataCompressXUIDFrom(const uint8_t* buffer, uint64_t* xuid, uint32_t extraOffset) {
  const netPackInst_s* pack = Pack(kPinataPackXuidHalf);
  uint32_t high = 0u;
  uint32_t low = 0u;
  netPackInstCompressFrom(pack, buffer, &high, 0u, extraOffset);
  netPackInstCompressFrom(pack, buffer, &low, 0u, extraOffset + kXuidHalfBits);
  *xuid = (static_cast<uint64_t>(high) << 32) + low;
  return pack->sizeInBits << 1;
}
DETIP_NATIVE(sub_824FA008, netPackPinataCompressXUIDFrom);

// netPackPinataCompressAvatarMoveVecTo(buffer, vec, offset): a move vector written, x, y and z. Returns its bits.
uint32_t netPackPinataCompressAvatarMoveVecTo(uint8_t* buffer, const ml::mlVec* vec, uint32_t offset) {
  const netPackInst_s* pack = Pack(kPinataPackMoveVec);
  netPackInstCompressTo(pack, buffer, &vec->x, 0u, offset);
  netPackInstCompressTo(pack, buffer, &vec->y, 1u, offset);
  netPackInstCompressTo(pack, buffer, &vec->z, 2u, offset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_824FA080, netPackPinataCompressAvatarMoveVecTo);

// netPackPinataCompressAvatarMoveVecFrom(buffer, vec, offset): a move vector read. Returns its bits.
uint32_t netPackPinataCompressAvatarMoveVecFrom(const uint8_t* buffer, ml::mlVec* vec, uint32_t offset) {
  const netPackInst_s* pack = Pack(kPinataPackMoveVec);
  netPackInstCompressFrom(pack, buffer, &vec->x, 0u, offset);
  netPackInstCompressFrom(pack, buffer, &vec->y, 1u, offset);
  netPackInstCompressFrom(pack, buffer, &vec->z, 2u, offset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_824FA0F8, netPackPinataCompressAvatarMoveVecFrom);

// netPackPinataCompressMemoryTo(buffer, field00, tag, field08, field0C, field10, field1C, field14, field18, field20,
// extraOffset) (name proposed; the requirements memory code calls it): an id, a support pinata tag and a seven field
// record, three of its fields clamped (field08 to 65000, field14 to 0x1FFFEA, field18 to 31). The field names are the
// offsets netPackPinataCompressMemoryFrom stores them at. Returns the bits written.
uint32_t netPackPinataCompressMemoryTo(uint8_t* buffer, uint32_t field00, uint32_t tag, uint32_t field08, uint32_t field0C, uint32_t field10, uint32_t field1C, uint32_t field14, uint32_t field18, uint32_t field20, uint32_t extraOffset) {
  const netPackInst_s* idPack = Pack(kPinataPackMemoryId);
  const netPackInst_s* tagPack = Pack(kPinataPackSupportPinataTag);
  const netPackInst_s* memoryPack = Pack(kPinataPackMemory);
  netPackInstCompressTo(idPack, buffer, &field00, 0u, extraOffset);
  uint32_t offset = idPack->sizeInBits + extraOffset;
  netPackInstCompressTo(tagPack, buffer, &tag, 0u, offset);
  offset += tagPack->firstEntry[0].sizeInBits;
  const uint32_t clamped08 = std::min(field08, kMemoryField08Max);
  const uint32_t clamped14 = std::min(field14, kMemoryField14Max);
  const uint32_t clamped18 = std::min(field18, kMemoryField18Max);
  netPackInstCompressTo(memoryPack, buffer, &clamped08, 0u, offset);
  netPackInstCompressTo(memoryPack, buffer, &field0C, 1u, offset);
  netPackInstCompressTo(memoryPack, buffer, &field10, 2u, offset);
  netPackInstCompressTo(memoryPack, buffer, &field1C, 3u, offset);
  netPackInstCompressTo(memoryPack, buffer, &clamped14, 4u, offset);
  netPackInstCompressTo(memoryPack, buffer, &clamped18, 5u, offset);
  netPackInstCompressTo(memoryPack, buffer, &field20, 6u, offset);
  return memoryPack->sizeInBits - extraOffset + offset;
}
DETIP_NATIVE(sub_824FA170, netPackPinataCompressMemoryTo);

// netPackPinataCompressMemoryFrom(buffer, memory, extraOffset) (name proposed): the record netPackPinataCompressMemoryTo
// writes, read into memory. Returns the bits read.
uint32_t netPackPinataCompressMemoryFrom(const uint8_t* buffer, netPackPinataMemory_s* memory, uint32_t extraOffset) {
  const netPackInst_s* idPack = Pack(kPinataPackMemoryId);
  const netPackInst_s* tagPack = Pack(kPinataPackSupportPinataTag);
  const netPackInst_s* memoryPack = Pack(kPinataPackMemory);
  netPackInstCompressFrom(idPack, buffer, &memory->id, 0u, extraOffset);
  uint32_t offset = idPack->sizeInBits + extraOffset;
  netPackInstCompressFrom(tagPack, buffer, &memory->tag, 0u, offset);
  offset += tagPack->firstEntry[0].sizeInBits;
  uint32_t* const fields[] = {&memory->field08, &memory->field0C, &memory->field10, &memory->field1C, &memory->field14, &memory->field18, &memory->field20};
  for (uint32_t i = 0; i < 7; ++i) {
    netPackInstCompressFrom(memoryPack, buffer, fields[i], i, offset);
  }
  return memoryPack->sizeInBits - extraOffset + offset;
}
DETIP_NATIVE(sub_824FA2F8, netPackPinataCompressMemoryFrom);

}  // namespace detip::native::net
