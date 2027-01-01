#pragma once

// entity body pinata animal feelings, native: an animal's sixteen feelings, the body flags, halo and icon each one
// shows, and how an animal takes an impact (stage 1 entity_body_pinata_animal_feelings.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// The body flag byte a feeling row names when it names none, and the icon it shows when it shows none.
inline constexpr uint32_t kFeelingNoFlag = 256;
inline constexpr uint32_t kFeelingNoIcon = 40;

// What a feeling does when it ends (the row's +156; no retail row has one).
using entityBodyPinataAnimalFeelingExpireFunc = void (*)(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelingsUnit_s* unit, uint32_t arg);

// entityBodyPinataAnimalFeeling_s (name proposed): a row of the feeling table (the executable's 0x82BD4B08, 160 bytes a
// row on the guest): the body flag bytes the feeling sets (from the pinata body's flags at +1040), the icon it shows,
// its halo effect (named, and the asset id the animal body's constructor looks the name up as once), whether it runs
// for a time, whether its icon shows only when the caller asks, and its end.
struct entityBodyPinataAnimalFeeling_s {
  uint32_t flag;        // +0x00
  uint32_t firstFlag;   // +0x04 set too when flag was clear
  uint32_t otherFlag;   // +0x08
  uint32_t icon;        // +0x0C
  const char* haloName; // +0x10 "feeling_none" for no halo
  char haloAid[kAidTextSize];  // +0x14 filled from haloName
  uint32_t timed;       // +0x94
  uint32_t iconOnlyWhenAsked;  // +0x98
  entityBodyPinataAnimalFeelingExpireFunc expire;  // +0x9C
};

// The feeling table's row of a feeling (0 to 15).
entityBodyPinataAnimalFeeling_s* entityBodyPinataAnimalFeelingRow(uint32_t feeling);

void entityBodyPinataAnimalFeelings_meUnitPreAnimUpdate(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor, entityBodyPinataAnimalFeelingsUnit_s* unit, uint32_t feeling, uint32_t showIcon);
void entityBodyPinataAnimalFeelingsSet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float time, app::appScene_s* scene);
void entityBodyPinataAnimalFeelingsClear(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, uint32_t endHalo);
void meUnitExpire(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelingsUnit_s* unit, uint32_t feeling, uint32_t arg);
void entityBodyPinataAnimalFeelingsClearAll(entityBodyPinataAnimalInst_s* body);
uint32_t entityBodyPinataAnimalFeelingsGet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float* time);
int32_t entityBodyPinataAnimalFeelingsUnit_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalFeelingsUnit_s* feelingsUnit);
int32_t entityBodyPinataAnimalFeelings_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalFeelings_s* feelings);
void entityBodyPinataAnimalImpactHandleImpact(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalImpact_s* impact, uint32_t kind, avatar::avatarInst_s* other, uint32_t player, cursor::cursorInst_s* cursor);

}  // namespace detip::native::entity
