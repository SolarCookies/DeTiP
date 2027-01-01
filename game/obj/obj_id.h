#pragma once

// obj_id, native: whether an object's box is local, and the session group functions the linker placed in stage 1
// game/obj/obj_id.cpp (obj.h declares the rest of the obj module, objIdCopyComplete among them).

#include <cstdint>

namespace detip::native::live {

struct liveSessionInst_s;

}  // namespace detip::native::live

namespace detip::native::obj {

uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

// The session group functions are in the live namespace, where their callers look for them (stage 1 keeps them in obj).
namespace detip::native::live {

void liveSessionInstRefreshFlags(liveSessionInst_s* inst);
uint32_t liveSessionInstLeaveAll(liveSessionInst_s* inst);
void liveSessionInstRemoveBox(liveSessionInst_s* inst, uint32_t key);
uint32_t liveSessionInstMigrateHost(liveSessionInst_s* inst);
uint32_t liveSessionInstBegin(liveSessionInst_s* inst, uint32_t isHost, uint32_t flags, uint32_t unused, uint32_t publicSlots, uint32_t privateSlots, void* startArg);
int32_t liveSessionMembersAllowLevel(const liveSessionInst_s* inst, uint32_t level);
void liveSessionInstResetInboxHandler(liveSessionInst_s* inst);

}  // namespace detip::native::live
