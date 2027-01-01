#pragma once

// traps_manager, native: what the traps manager calls or reads that has no native version yet, each with the guest
// symbol or address it stands for, or the declaration it copies from the module that has it natively where that
// module's header cannot be included here.

#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

// The frame's step in ticks (DeltaTick, 0x83D30254). Read inline. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::avatar {

struct avatarInst_s;

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveMsgsStorage_s;
struct liveNetworkAddress_s;
struct liveSessionInst_s;

// The live functions the traps call, as game/live/live.h declares them (live.h clashes with the pinata actor's pending
// types the crate brings in): a message's data buffer, its unpacking, a send to one box and through the outbox, and
// whether this box is a client.
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, const liveNetworkAddress_s* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow);
uint32_t liveMsgsOutboxSendEx(Ptr<liveMsgsStorage_s>* storagePtr, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveNetworkAddress_s* address, uint32_t a, int32_t lock, int32_t terminate, uint32_t d);
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

// A session's mode (+12; 2, 3 and 4 take messages), whether it is hosting (+484) and its host's address (+116). Read
// inline.
int32_t liveSessionInstGetMode(const liveSessionInst_s* session);
int32_t liveSessionInstGetHosting(const liveSessionInst_s* session);
const liveNetworkAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);

// The current session (g_liveSessions +20). (As in app_scene_pending.h.)
liveSessionInst_s* liveSessionsGetCurrent();

// meLiveMsgsInstReleaseDataBuffer(buffer) (sub_8222F2E0; the traps inline it): a message buffer given back. (As in
// generator2_net.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// The user group's users (0x82C4AC80, 72 bytes a user): whether a slot holds a user, its name (+12, 16 wide
// characters) and its xuid (+48). Read inline. (As in the crate's pending header.)
int32_t liveUserGroupIsUserSet(uint32_t user);
const char16_t* liveUserGroupGetUserName(uint32_t user);
uint64_t liveUserGroupGetUserXuid(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::net {

struct netPackInst_s;

// The header pack of a live message (the live messages' block at 0x83D3C88C + 300), whose first field is the message
// id. Read inline. (As in entity_scenecontrol_pinata_netsync_pending.h.)
netPackInst_s* liveMsgsInstGetHeaderPack();

}  // namespace detip::native::net

namespace detip::native::support {

// supportPinataTagClassify(tag) (sub_825A0818) and supportPinataTagIsUsable(tag) (sub_825A2168), as
// support_pinata_actor_pending.h and bif_pending.h declare them.
int32_t supportPinataTagClassify(int32_t tag);
int32_t supportPinataTagIsUsable(int32_t tag);

}  // namespace detip::native::support
