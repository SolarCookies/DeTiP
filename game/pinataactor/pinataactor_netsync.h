#pragma once

// pinataactor net sync, native: the pinata actor's net sync functions other modules call (stage 1
// game/pinataactor/pinataactor_netsync.cpp, pinataactor_donetsync.cpp and pinataactor_dov2netsync.cpp), and the pack
// instances the pinata actor keeps. Light on purpose: the juice's net sync includes it beside game/live, which the
// pinata actor's own pending headers clash with.
//
// The create and update packers take the object net sync table's types (obj_types.h), so the class table can hold them
// as they are.

#include <cstdint>

#include "game/net/net_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveMsg_s;  // a received live message: the message bytes the handler unpacks from

}  // namespace detip::native::live

namespace detip::native::obj {

struct objInst_s;
struct objNetSyncCreateParams_s;

}  // namespace detip::native::obj

namespace detip::native::pinataactor {

// The pinata actor's pack table (0x83DBEB20, pinataactorNetSyncInitDataTable): the create message's actor fields (38
// entries), the update's fields (8), the body's health and its variant colour.
struct pinataactorNetSyncPacks_s {
  net::netPackInst_s create;
  net::netPackInst_s update;
  net::netPackInst_s health;
  net::netPackInst_s colour;
};

// The version 1 create message's packs, which nothing in retail sets up (read as zero memory, pinatajuice_netsync.h's
// netsync steps): the actor's fields (0x83DBEAE0, 40 entries), the body's health (0x83DBEAF0), and an active feeling's
// index (0x83DBDB48) and value (0x83DBDB58).
struct pinataactorDOV1NetSyncPacks_s {
  net::netPackInst_s actor;
  net::netPackInst_s body;
  net::netPackInst_s feelingIndex;
  net::netPackInst_s feelingValue;
};

pinataactorNetSyncPacks_s* pinataactorNetSyncGetPacks();
pinataactorDOV1NetSyncPacks_s* pinataactorDOV1NetSyncGetPacks();

// The name another box gave a pinata actor handed to the live service to check (the step stage 1's juice rename
// handlers inline; the check's state is the pinata actor's stringVerify, laid out with the pinata actor's types):
// nothing while a check is under way, else the name added, the flags 10 set, and the check run now when the live
// verify mode is 2 or flagged 4 to run later.
void pinataactorNetSyncVerifyName(avatar::avatarInst_s* target, const char16_t* name);

// pinataactor_netsync.cpp: the create's and the update's sizes, packers and unpackers (the class table's create and
// update sets).
uint32_t _pinataactorNetSyncGetCreateSize(const obj::objInst_s* inst);
void _pinataactorNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataactorNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _pinataactorNetSyncGetUpdateSize(const obj::objInst_s* inst);
void _pinataactorNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataactorNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);

// pinataactor_donetsync.cpp
uint32_t _pinataactorDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _pinataactorDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataactorDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);

// pinataactor_dov2netsync.cpp
uint32_t _pinataactorDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
void _pinataactorDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataactorDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::pinataactor
