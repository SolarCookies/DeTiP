// obj_netsync_guard, native only: an unknown sender's create message read safely. See obj_netsync_guard.h.

#include "game/obj/obj_netsync/obj_netsync_guard.h"

#include "game/obj/obj.h"

namespace detip::native::obj {

namespace {

thread_local objNetSyncGuard* gGuard = nullptr;

// The classes everything a crate can hold, and every part of a plant, come from (obj_def.cpp's table).
constexpr int32_t kDefIdPinataActor = 19;
constexpr int32_t kDefIdPinataAvatar = 22;
constexpr int32_t kDefIdPlantPart = 167;

// Room kept after a copy in a shared buffer: the start of the next object, which a refusal still writes to.
constexpr size_t kHeaderRoom = 64;

bool IsOfClass(uint32_t defId, int32_t wanted) {
  for (int32_t at = static_cast<int32_t>(defId); at > 0 && at < kDefCount; at = objDefGetUnit(at)->parentId) {
    if (at == wanted) {
      return true;
    }
  }
  return false;
}

// A class others are only based on has no functions.
bool ReadsCreateMessages(uint32_t defId) {
  const bool hasFuncs = defId < static_cast<uint32_t>(kDefCount) && objDefGetUnit(static_cast<int32_t>(defId))->getFuncFn != nullptr;
  const objFunc_s* const funcs = hasFuncs ? objDefGetFuncPtr(static_cast<int32_t>(defId)) : nullptr;
  return funcs != nullptr && funcs->netsync[kSetDOV2Create].netSyncGetGenericParamsSize != nullptr && funcs->netsync[kSetDOV2Create].netSyncGenericExecute != nullptr;
}

// The bytes from `dest` to the end of the shared buffer it is in; enough for anything when it is in none.
size_t RoomAt(const objNetSyncCreateParams_s* dest) {
  const auto* const at = reinterpret_cast<const uint8_t*>(dest);
  for (const objNetSyncWorkspaceBuffer_s& slot : objNetSyncGetWorkspace()->buffers) {
    if (at >= slot.buffer && at < slot.buffer + kNetSyncBufferSize) {
      return static_cast<size_t>(slot.buffer + kNetSyncBufferSize - at);
    }
  }
  return SIZE_MAX;
}

}  // namespace

objNetSyncGuard::objNetSyncGuard(uint32_t endBit, uint32_t outerClass) : outer_(gGuard), endBit_(endBit), outerClass_(outerClass) {
  gGuard = this;
}

objNetSyncGuard::~objNetSyncGuard() {
  gGuard = outer_;
}

bool objNetSyncGuard::Require(bool condition, const char* refusal) {
  if (!condition && refusal_ == nullptr) {
    refusal_ = refusal;
  }
  return refusal_ == nullptr;
}

bool objNetSyncGuardAllowsRead(const uint8_t* buffer, uint32_t pos) {
  return gGuard == nullptr || (gGuard->Require(buffer != nullptr, "it holds things in things in things") && gGuard->Require(pos < gGuard->endBit_, "it ends before what it holds does"));
}

bool objNetSyncGuardAllowsObject(uint32_t defId) {
  if (gGuard == nullptr) {
    return true;
  }
  if (!gGuard->started_) {
    gGuard->started_ = true;
    return gGuard->Require(defId == gGuard->outerClass_ && ReadsCreateMessages(defId), "it is not what it should be");
  }
  const bool held = defId != gGuard->outerClass_ && ReadsCreateMessages(defId) && (IsOfClass(defId, kDefIdPinataActor) || IsOfClass(defId, kDefIdPinataAvatar));
  return gGuard->Require(held, "it holds a thing that cannot be in it");
}

bool objNetSyncGuardAllowsPlantPart(uint32_t defId) {
  return gGuard == nullptr || gGuard->Require(ReadsCreateMessages(defId) && IsOfClass(defId, kDefIdPlantPart), "a plant in it has a part that is none");
}

bool objNetSyncGuardAllowsCopy(uint32_t pos, uint32_t size, const objNetSyncCreateParams_s* dest) {
  return gGuard == nullptr || (gGuard->Require(pos <= gGuard->endBit_, "it ends before what it holds does") && gGuard->Require(size <= kNetSyncBufferSize && size + kHeaderRoom <= RoomAt(dest), "it holds more than fits"));
}

objNetSyncCreateParams_s* objNetSyncGuardRefuse(const uint8_t* buffer, objNetSyncCreateParams_s* dest) {
  if (buffer != nullptr) {
    objNetSyncFreeBuffer(buffer);
  }
  if (dest != nullptr) {
    dest->size = 0;
  }
  return nullptr;
}

}  // namespace detip::native::obj
