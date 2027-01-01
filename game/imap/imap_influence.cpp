// imap_influence, native: the influences a cell format lists, the types they come in and how each keeps its value in a
// cell, and how an influence is saved.

#include <cstdint>
#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

namespace fpu = ml::fpu;

constexpr float kPerStep = 0x1.0001p-16f;   // 0x82161280 (0x37800080): 1 / 65535
constexpr float kSteps = 65535.0f;          // 0x82161284 (0x477FFF00)

}  // namespace

// The influence types (guest constant data at 0x820E64E4): a float influence and a 16 bit one, both the common record
// alone (32 bytes on the guest; natively its function pointers make it larger, so the size is the record's).
constexpr uint32_t kInfluenceBytes = static_cast<uint32_t>(sizeof(imapInfluenceCommon_s));
const imapInfluenceType_s kInfluenceTypes[2] = {{kInfluenceBytes, 0}, {kInfluenceBytes, 1}};

// The storage types (guest constant data at 0x820E64F4): a float in 4 bytes, and a value from -1 to 1 in 16 bits.
const imapInfluenceStorageType_s kInfluenceStorageTypes[2] = {
    {4, imapInfluenceStorageF32Get, imapInfluenceStorageF32Set},
    {2, imapInfluenceStorageU16Get, imapInfluenceStorageU16Set},
};

// imapInfluenceStorageF32Get(storage, influence) (name proposed): the float kept in the cell.
float imapInfluenceStorageF32Get(const void* storage, const imapInfluenceCommon_s* influence) {
  float value;
  std::memcpy(&value, storage, sizeof(value));
  return value;
}
DETIP_NATIVE(sub_824F5478, imapInfluenceStorageF32Get);

// imapInfluenceStorageU16Get(storage, influence) (name proposed): the 16 bit step count kept in the cell as a value
// from -1 to 1: steps * (1 / 65535) * 2 - 1.
float imapInfluenceStorageU16Get(const void* storage, const imapInfluenceCommon_s* influence) {
  uint16_t steps;
  std::memcpy(&steps, storage, sizeof(steps));
  const float scaled = static_cast<float>(steps) * kPerStep;
  return scaled * 2.0f - 1.0f;
}
DETIP_NATIVE(sub_824F5488, imapInfluenceStorageU16Get);

// imapInfluenceStorageF32Set(storage, influence, value) (name proposed): value kept in the cell.
void imapInfluenceStorageF32Set(void* storage, const imapInfluenceCommon_s* influence, float value) {
  std::memcpy(storage, &value, sizeof(value));
}
DETIP_NATIVE(sub_824F54C8, imapInfluenceStorageF32Set);

// imapInfluenceStorageU16Set(storage, influence, value) (name proposed): value from -1 to 1 kept as its step count,
// (value + 1) * 0.5 * 65535 toward zero, its low 16 bits stored.
void imapInfluenceStorageU16Set(void* storage, const imapInfluenceCommon_s* influence, float value) {
  const float steps = ((value - -1.0f) * 0.5f) * kSteps;
  const uint16_t low = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(steps));
  std::memcpy(storage, &low, sizeof(low));
}
DETIP_NATIVE(sub_824F54D8, imapInfluenceStorageU16Set);

// imapInfluenceCreate(type, falloffFn, perceptionFn, evaluateFn, candidateSourceSceneList, falloffConstant): a new
// influence of type, sized for it, with its storage type and the bytes that takes in a cell.
imapInfluenceCommon_s* imapInfluenceCreate(uint32_t type, imapInfluenceFalloffFunc falloffFn, imapInfluencePerceptionFunc perceptionFn, imapInfluenceEvaluateFunc evaluateFn, uint32_t candidateSourceSceneList, float falloffConstant) {
  imapInfluenceCommon_s* const influence = static_cast<imapInfluenceCommon_s*>(gl::glMemAlloc(kInfluenceTypes[type].allocSize));
  const uint32_t storageType = kInfluenceTypes[type].storageType;
  influence->storageType = storageType;
  influence->falloffConstant = falloffConstant;
  influence->size = kInfluenceStorageTypes[storageType].size;
  influence->type = type;
  influence->falloffFn = falloffFn;
  influence->perceptionFn = perceptionFn;
  influence->evaluateFn = evaluateFn;
  influence->candidateSourceSceneList = candidateSourceSceneList;
  return influence;
}
DETIP_NATIVE(sub_824F53E8, imapInfluenceCreate);

namespace {

constexpr int32_t kCommonNodeType = -19506;  // the node type of imapInfluenceCommon_s

}  // namespace

// imapInfluenceCommon_Serialise(stream, influence): the size, type, storage type and falloff constant. The type's and
// storage type's results are not kept in the stream.
int32_t imapInfluenceCommon_Serialise(serialise::serialiseStream_s* stream, imapInfluenceCommon_s* influence) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapInfluenceCommon_s));
  RWInt(stream, &influence->size, "size");
  RWIntLeaveSuccess(stream, &influence->type, "type");
  RWIntLeaveSuccess(stream, &influence->storageType, "storageType");
  RWFloat(stream, &influence->falloffConstant, "falloffConstant");
  return 1;
}
DETIP_NATIVE(sub_824F5518, imapInfluenceCommon_Serialise);

// imapInfluenceF32_Serialise(stream, influence): a float influence is its common part, a registered structure at the
// same address.
int32_t imapInfluenceF32_Serialise(serialise::serialiseStream_s* stream, imapInfluenceCommon_s* influence) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapInfluenceCommon_s));
  RWStructure(stream, influence, "common", static_cast<uint32_t>(kCommonNodeType), 1, imapInfluenceCommon_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824F5688, imapInfluenceF32_Serialise);

}  // namespace detip::native::imap
