#pragma once

// pinataactor net sync, native: what the pinata actor's net sync files call that has no native version yet and no
// declaration in the pinata actor's other pending headers. Declared only, with the guest symbol or address each stands
// for; the signatures repeat other pending headers word for word where they have them.

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct netPackInst_s;  // a net pack instance, as the pending headers name it (net::netPackInst_s)

}  // namespace detip::native::live

namespace detip::native::net {

// The pinata net workspace's packs the live main sets up (gameLiveMainInit): a feeling's time after the feeling's
// number (0x83DBDB98; as in entity_body_pinata_netsync_pending.h), and the version 2 create's feeling number and time
// (0x83DBDB68 and 0x83DBDB78; new). The feeling number pack (0x83DBDB88) is pinataactor_pending.h's
// netPackGetPinataFeelingsPack.
live::netPackInst_s* netPackGetPinataFeelingTimePack();
live::netPackInst_s* netPackGetPinataDOV2FeelingsPack();
live::netPackInst_s* netPackGetPinataDOV2FeelingTimePack();

// The pinata actor's version 2 create packs the live main sets up (gameLiveMainInit, new): the actor's fields
// (0x83DBEB00, 34 entries) and the body's health (0x83DBEB10).
live::netPackInst_s* netPackGetPinataActorDOV2Pack();
live::netPackInst_s* netPackGetPinataActorDOV2BodyPack();

}  // namespace detip::native::net

namespace detip::native::requirements {

// The requirement memories of an object packed for a create message (sub_82535C88), read back into a create message's
// memory records and count (sub_82535D58), and the bits they take (sub_82535DF0). Stage 1
// requirements_manager.cpp; not native (requirements.h).
void requirementsManagerPackMemories(uint8_t* buffer, avatar::avatarInst_s* obj, uint32_t* bits);
void requirementsManagerUnpackMemories(const uint8_t* buffer, uint32_t* bits, uint8_t* memories, uint32_t* count);
uint32_t requirementsManagerGetPackedMemoriesSize(avatar::avatarInst_s* obj);

}  // namespace detip::native::requirements
