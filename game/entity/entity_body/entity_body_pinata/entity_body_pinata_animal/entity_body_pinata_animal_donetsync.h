#pragma once

// entity body pinata animal donetsync, native: the animal body's net pack instances (stage 1
// entity_body_pinata_animal.cpp, entityBodyPinataAnimalInitDataTable) and its part of the pinata's version 1 net sync
// create, its fourteen initial movement speeds (stage 1 entity_body_pinata_animal_donetsync.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::platform::online {

struct netPackInst_s;  // a net pack instance (game/avatar/avatar_pending.h lays it out)

}  // namespace detip::native::platform::online

namespace detip::native::pinataactor {

struct pinataactorDOV1CreateParams_s;

}  // namespace detip::native::pinataactor

namespace detip::native::entity {

void entityBodyPinataAnimalDOV1NetSyncPackInitialSpeeds(entityBodyPinataAnimalInst_s* body, uint8_t* buffer, uint32_t* bitOffset);
void entityBodyPinataAnimalDOV1NetSyncUnpackInitialSpeeds(pinataactor::pinataactorDOV1CreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);

// What entityBodyPinataAnimalInitDataTable does (native only, unmarked): the three pack instances set up over their
// entries.
void entityBodyPinataAnimalNetSyncInitPacks();

// The animal body's pack instances (native only, unmarked; the guest's are statics at 0x83DBDB28 on): the fourteen
// initial speeds of the version 1 create, and the body's two key words of the live create (0x83DBDBA8) and of the
// version 2 create (0x83DBDB38), which the pinata actor's create messages pack.
platform::online::netPackInst_s* entityBodyPinataAnimalGetInitialSpeedsPack();
platform::online::netPackInst_s* entityBodyPinataAnimalGetCreateKeysPack();
platform::online::netPackInst_s* entityBodyPinataAnimalGetDOV2CreateKeysPack();

}  // namespace detip::native::entity
