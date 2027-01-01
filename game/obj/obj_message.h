#pragma once

// obj_message, native: what nearly every module asks of an object, once for all of them: a message sent to it, and
// whether it is this box's own.

#include <cstdint>

#include "game/obj/obj_id.h"
#include "game/obj/obj_types.h"

namespace detip::native::obj {

// The message handed to the object's own class (objInstSendMsg, which the original inlines); the handler's answer.
inline uint32_t SendMsg(objInst_s* inst, objMsg_s* msg) {
  return inst->func->message(inst, msg);
}

// Whether this box owns the object. The original tests the low byte of the answer.
inline bool IsLocal(const objInst_s* inst) {
  const gameIdComplete_s& id = inst->_id.complete;
  return static_cast<int8_t>(objIdIsLocal(id.key, id.save)) == -1;
}

}  // namespace detip::native::obj
