#pragma once

// bif, native: the bif module's serialisers (stage 1 bif_anim.cpp to bif_watermeter.cpp and the parts'), on the native
// serialise stream, and the two pinata avatar net messages stage 1 keeps in bif_part.cpp.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/audio/audio.h"
#include "game/bif/bif_types.h"
#include "game/ml/ml_serialise.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::bif {

// Node types of the bif structures saved as members.
inline constexpr uint32_t kNodeBifAnim = static_cast<uint32_t>(-32535);
inline constexpr uint32_t kNodeBifExtremity = static_cast<uint32_t>(-32530);
inline constexpr uint32_t kNodeBifEmitter = static_cast<uint32_t>(-32531);
inline constexpr uint32_t kNodeBifProducer = static_cast<uint32_t>(-32524);
inline constexpr uint32_t kNodeAssetId = 1002;  // assetId_s
inline constexpr uint32_t kNodeV2 = 1012;       // mlV2

// The member serialisers in the shape RWStructure takes them: an 8 byte aid (assetId_Serialise) and a two float
// vector (mlV2_Serialise, whose native type is ml::mlV2_s).
inline int32_t AidSerialise(serialise::serialiseStream_s* stream, uint8_t (*aid)[kAidSize]) {
  return audio::assetId_Serialise(stream, *aid);
}

inline int32_t V2Serialise(serialise::serialiseStream_s* stream, ml::mlVec2* v) {
  return ml::mlV2_Serialise(stream, reinterpret_cast<ml::mlV2_s*>(v));
}

int32_t bifAnim_Serialise(serialise::serialiseStream_s* stream, bifAnim_s* anim);
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp);
int32_t bifFactory_Serialise(serialise::serialiseStream_s* stream, bifFactory_s* factory);
int32_t bifLifespan_Serialise(serialise::serialiseStream_s* stream, bifLifespan_s* lifespan);
int32_t bifVolume_Serialise(serialise::serialiseStream_s* stream, uint32_t* volume);
int32_t bifWatermeter_Serialise(serialise::serialiseStream_s* stream, bifWatermeter_s* watermeter);
int32_t bifPartInst_Serialise(serialise::serialiseStream_s* stream, bifPartInst_s* part);
int32_t bifPartGroupBranchInst_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchInst_s* branch);
int32_t bifPartGroupBranchEmitter_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchEmitter_s* emitter);
int32_t bifPartGroupBranchExtremity_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchExtremity_s* extremity);
int32_t bifPartGroupBudInst_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBudInst_s* bud);
int32_t bifPartHeadInst_Serialise(serialise::serialiseStream_s* stream, bifPartHeadInst_s* head);
int32_t bifPartProdPointInst_Serialise(serialise::serialiseStream_s* stream, bifPartProdPointInst_s* part);
int32_t bifPartVegBoostInst_Serialise(serialise::serialiseStream_s* stream, bifPartVegBoostInst_s* part);
int32_t bifPartVegetableInst_Serialise(serialise::serialiseStream_s* stream, bifPartVegetableInst_s* part);

}  // namespace detip::native::bif

namespace detip::native::pinataavatar {

// bif_part.cpp: an avatar's maturity and its packed value sent to the session (as entity_avatar_pending.h declares
// the first).
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);
void pinataavatarInstSendPackedValue(avatar::avatarInst_s* avatar, float value);

}  // namespace detip::native::pinataavatar
