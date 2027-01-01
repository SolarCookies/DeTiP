// obj_netsync, native: keeping objects in step across boxes: when an object may and should be sent, its timers, the
// calls down a class chain to each class's pack and unpack, and the shared message buffers.

#include <bit>

#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_pending.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::obj {

namespace {

// HRESULTs of the net sync code (facility 0x14: the original builds every one with lis 0x8014).
constexpr uint32_t kNotLocal = 0x80140904;
constexpr uint32_t kAlwaysSync = 0x80140903;
constexpr uint32_t kNoSession = 0x80140905;
constexpr uint32_t kSessionNotReady = 0x80140906;
constexpr uint32_t kNoSessionKey = 0x8014090B;
constexpr uint32_t kOutOfMemory = 0x80141102;
constexpr uint32_t kInvalidArg = 0x80141101;
constexpr uint32_t kUnmapped = 0x80149901;
constexpr uint32_t kPending = 0x8000000A;          // E_PENDING
constexpr uint32_t kMoreData = 0x8000065B;
constexpr uint32_t kErrorOutOfMemory = 0x8007000E;  // E_OUTOFMEMORY, and E_INVALIDARG 73 above it

constexpr uint32_t kDefaultSave = 101;
constexpr uint32_t kNoSave = 100;

constexpr float kLifeLocal = 15.0f;                                   // 0x82109684
constexpr float kLifeRemote = 60.0f;                                  // 0x821611C0
constexpr float kTimeSinceMax = std::bit_cast<float>(0x497423FEu);  // 0x8210AA00: 999999.875
constexpr float kTimerDone = std::bit_cast<float>(0x3A83126Fu);     // 0x8204A4A0: 0.001

// The request kinds liveSessionObjSyncRequestSync takes.
constexpr uint32_t kRequestUpdate = 3;
constexpr uint32_t kRequestKeepAlive = 4;
constexpr uint32_t kRequestRemove = 5;

int32_t CanSync(uint32_t hr) {
  return static_cast<int32_t>(objNetSyncCanSync(hr));
}

// A timer counting up by the frame, held at kTimeSinceMax.
void CountUp(float& timer, float secs) {
  const float time = timer;
  if (!(time < kTimeSinceMax)) {
    return;
  }
  const float grown = time + secs;
  timer = grown;
  if (!(grown < kTimeSinceMax)) {
    timer = kTimeSinceMax;
  }
}

// A timer counting down by the frame, held at 0.
void CountDown(float& timer, float secs) {
  const float time = timer;
  if (!(time > 0.0f)) {
    return;
  }
  const float left = time - secs;
  timer = left;
  if (!(left > 0.0f)) {
    timer = 0.0f;
  }
}

}  // namespace

// objNetSyncCanSync(hr): hr as the net sync code sees it: S_OK, S_FALSE, E_PENDING and the live and XNet facilities
// pass through, out of memory and bad arguments become the net sync code's own, the rest is mapped by the live and
// xenontv modules (0x80149901 when neither knows it).
uint32_t objNetSyncCanSync(uint32_t hr) {
  const uint32_t facility = hr & 0x0FFF0000;
  if (facility == 0x140000 || facility == 0x150000) {
    return hr;
  }
  const int32_t value = static_cast<int32_t>(hr);
  if (value > 0) {
    if (value == 1) {
      return 1;
    }
    if (value == 1627) {
      return kMoreData;
    }
  } else if (value == 0) {
    return 0;
  } else if (hr == kPending) {
    return kPending;
  } else {
    const uint32_t offset = hr - kErrorOutOfMemory;
    if (offset == 0) {
      return kOutOfMemory;
    }
    if (offset == 73) {
      return kInvalidArg;
    }
  }
  const uint32_t live = live::liveHresultConvertToLocal(hr);
  if (live != kUnmapped) {
    return live;
  }
  const uint32_t xenontv = xenontv::xenontvTaskHandleTick(hr);
  if (xenontv != kUnmapped) {
    return xenontv;
  }
  return kUnmapped;
}
DETIP_NATIVE(sub_82221878, objNetSyncCanSync);

// objNetSyncTick(inst, scene): the object's net sync timers one frame on; sends an update when one is due (a forced
// one when the forced timer ran out) and the object belongs to the default session's save slot. In scene (when given)
// and while syncing, the life timer runs: a local object is then kept alive, a remote one removed.
void objNetSyncTick(objInst_s* inst, app::appScene_s* scene) {
  objNetSyncInst_s& netsync = inst->_netsync;
  const float secs = gl::glTickerGetSecs();
  CountUp(netsync.timeSinceLastSentUpdate, secs);
  CountUp(netsync.timeSinceLastReceivedUpdate, gl::glTickerGetSecs());
  CountDown(netsync.updateDelayTimer, gl::glTickerGetSecs());
  CountDown(netsync.updateForcedTimer, gl::glTickerGetSecs());
  const int32_t hr = CanSync(netsync.canUpdate);
  bool sync = true;
  const uint32_t properties = netsync.properties;
  if (hr >= 0 && (properties & kNetSyncAlwaysSync) == 0 && !(netsync.updateDelayTimer > kTimerDone)) {
    bool send = false;
    if ((properties & kNetSyncNoForcedUpdate) == 0 && netsync.updateForcedTimer < kTimerDone) {
      netsync.requiresForcedUpdate = 1;
      send = true;
    } else if ((netsync.actualDirtyFlags & netsync.updateOnDirtyFlags) != 0) {
      send = true;
    }
    if (send) {
      const live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
      const uint32_t save = session == nullptr ? kNoSave : live::liveSessionInstGetLocalUser(session) & 0xFF;
      if (inst->_id.complete.save != save) {
        sync = false;
      } else {
        live::liveSessionObjSyncRequestSync(inst, kRequestUpdate);
        netsync.updateDelayTimer = netsync.updateDelayTimerDefault;
        if (netsync.requiresForcedUpdate != 0) {
          netsync.updateForcedTimer = netsync.updateForcedTimerDefault;
        }
        netsync.actualDirtyFlags = 0;
      }
    }
  }
  if (scene != nullptr && scene != app::appSceneGetActiveScene()) {
    return;
  }
  if (!sync) {
    return;
  }
  CountDown(netsync.lifeTimer, gl::glTickerGetSecs());
  if (!(netsync.lifeTimer < kTimerDone) || (netsync.properties & kNetSyncKeepAlive) != 0) {
    return;
  }
  const bool local = IsLocal(inst);
  netsync.lifeTimer = local ? kLifeLocal : kLifeRemote;
  if (IsLocal(inst)) {
    if (CanSync(netsync.canUpdate) < 0) {
      return;
    }
    live::liveSessionObjSyncRequestSync(inst, kRequestKeepAlive);
    return;
  }
  live::liveSessionObjSyncRequestSync(inst, kRequestRemove);
  inst->func->netSyncRemove(inst);
}
DETIP_NATIVE(sub_82251320, objNetSyncTick);

// objNetSyncShouldSync(inst): 0 when inst should be sent now, else why not: no session key, its own or its class's
// objection, or a default session that is missing, not started or not ready.
uint32_t objNetSyncShouldSync(const objInst_s* inst) {
  if (live::liveUserGroupIsDefaultUserInSession(kDefaultSave) == 0) {
    return kNoSessionKey;
  }
  uint32_t hr = inst->_netsync.canUpdate;
  if (CanSync(hr) < 0) {
    return hr;
  }
  const objNetSyncShouldSyncFunc shouldSync = inst->func->netSyncShouldSync;
  if (shouldSync != nullptr) {
    hr = shouldSync(inst);
    if (CanSync(hr) < 0) {
      return hr;
    }
  }
  const live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
  if (session == nullptr) {
    return kNoSession;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return kNoSession;
  }
  if (live::liveSessionInstGetReady(session) == 0) {
    return kSessionNotReady;
  }
  return 0;
}
DETIP_NATIVE(sub_822515E8, objNetSyncShouldSync);

// objNetSyncUpdateLifeTimer(inst, randomise): a local object's life timer is 15 seconds, or a random 0 to 15 to spread
// the keep alives; a remote one's 60.
void objNetSyncUpdateLifeTimer(objInst_s* inst, int32_t randomise) {
  if (!IsLocal(inst)) {
    inst->_netsync.lifeTimer = kLifeRemote;
    return;
  }
  if (randomise == 0) {
    inst->_netsync.lifeTimer = kLifeLocal;
    return;
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const float oneToTwo = ml::mlRndInstStepOneToTwo(seed);
  inst->_netsync.lifeTimer = (oneToTwo - 1.0f) * kLifeLocal;
}
DETIP_NATIVE(sub_822516F8, objNetSyncUpdateLifeTimer);

// objNetSyncCallGenericUnpack(set, inst, defId, params, buffer, pos): unpacks a message of kind set into inst, each
// class from the root down to defId unpacking its own part (a class sharing its parent's unpack is skipped).
void objNetSyncCallGenericUnpack(uint32_t set, objInst_s* inst, uint32_t defId, objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos) {
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
  const objNetSyncUnpackFunc unpack = funcs->netsync[set].netSyncUnpackGeneric;
  const int32_t parent = objDefGetUnit(static_cast<int32_t>(defId))->parentId;
  objNetSyncUnpackFunc parentUnpack = nullptr;
  if (parent != 0) {
    objNetSyncCallGenericUnpack(set, inst, static_cast<uint32_t>(parent), params, buffer, pos);
    parentUnpack = objDefGetFuncPtr(parent)->netsync[set].netSyncUnpackGeneric;
  }
  if (unpack != nullptr && parentUnpack != unpack) {
    unpack(inst, params, buffer, pos);
  }
}
DETIP_NATIVE(sub_822517D0, objNetSyncCallGenericUnpack);

// objNetSyncCallGenericPack(set, inst, defId, buffer, pos): packs inst for a message of kind set, each class from the
// root down to defId adding its own part.
void objNetSyncCallGenericPack(uint32_t set, objInst_s* inst, uint32_t defId, uint8_t* buffer, uint32_t* pos) {
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
  const objNetSyncPackFunc pack = funcs->netsync[set].netSyncPackGeneric;
  const int32_t parent = objDefGetUnit(static_cast<int32_t>(defId))->parentId;
  objNetSyncPackFunc parentPack = nullptr;
  if (parent != 0) {
    objNetSyncCallGenericPack(set, inst, static_cast<uint32_t>(parent), buffer, pos);
    parentPack = objDefGetFuncPtr(parent)->netsync[set].netSyncPackGeneric;
  }
  if (pack != nullptr && parentPack != pack) {
    pack(inst, buffer, pos);
  }
}
DETIP_NATIVE(sub_822518E0, objNetSyncCallGenericPack);

// The shared message buffers (objNetSyncWorkspace_s at 0x83D3CC68).
objNetSyncWorkspace_s* objNetSyncGetWorkspace() {
  static objNetSyncWorkspace_s* const workspace = New<objNetSyncWorkspace_s>();
  return workspace;
}

// objNetSyncGetBuffer(): a free message buffer, now in use. With all four in use the original returns 4 (the guest
// address past a null slot), which is no buffer; natively that is null.
uint8_t* objNetSyncGetBuffer() {
  objNetSyncWorkspace_s* workspace = objNetSyncGetWorkspace();
  for (objNetSyncWorkspaceBuffer_s& slot : workspace->buffers) {
    if (slot.inUse == 0) {
      slot.inUse = 1;
      return slot.buffer;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82251AE8, objNetSyncGetBuffer);

// objNetSyncFreeBuffer(buffer): the message buffer is free again.
void objNetSyncFreeBuffer(const uint8_t* buffer) {
  objNetSyncWorkspace_s* workspace = objNetSyncGetWorkspace();
  for (objNetSyncWorkspaceBuffer_s& slot : workspace->buffers) {
    if (slot.buffer == buffer) {
      slot.inUse = 0;
    }
  }
}
DETIP_NATIVE(sub_82251B40, objNetSyncFreeBuffer);

// meObjNetSyncCanSyncAtAll(inst): 0 when inst may sync at all: not while it always syncs, nor when another box owns it.
uint32_t meObjNetSyncCanSyncAtAll(const objInst_s* inst) {
  if ((inst->_netsync.properties & kNetSyncAlwaysSync) != 0) {
    return kAlwaysSync;
  }
  if (!IsLocal(inst)) {
    return kNotLocal;
  }
  return 0;
}
DETIP_NATIVE(sub_82252090, meObjNetSyncCanSyncAtAll);

// objNetSyncInst_Serialise(stream, netsync): an object's net sync timers and flags. Returns 1.
int32_t objNetSyncInst_Serialise(serialise::serialiseStream_s* stream, objNetSyncInst_s* netsync) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(objNetSyncInst_s));
  RWFloat(stream, &netsync->lifeTimer, "lifeTimer");
  RWFloat(stream, &netsync->updateDelayTimer, "updateDelayTimer");
  RWFloat(stream, &netsync->updateForcedTimer, "updateForcedTimer");
  RWFloat(stream, &netsync->timeSinceLastSentUpdate, "timeSinceLastSentUpdate");
  RWFloat(stream, &netsync->timeSinceLastSentUpdatePrev, "timeSinceLastSentUpdatePrev");
  RWFloat(stream, &netsync->timeSinceLastReceivedUpdate, "timeSinceLastReceivedUpdate");
  RWFloat(stream, &netsync->timeSinceLastReceivedUpdatePrev, "timeSinceLastReceivedUpdatePrev");
  RWFloat(stream, &netsync->updateDelayTimerDefault, "updateDelayTimerDefault");
  RWFloat(stream, &netsync->updateForcedTimerDefault, "updateForcedTimerDefault");
  RWInt(stream, &netsync->canUpdate, "canUpdate");
  RWBool(stream, &netsync->requiresForcedUpdate, "requiresForcedUpdate");
  RWInt(stream, &netsync->properties, "properties");
  RWInt(stream, &netsync->doProperties, "doProperties");
  RWInt(stream, &netsync->updateOnDirtyFlags, "updateOnDirtyFlags");
  RWInt(stream, &netsync->actualDirtyFlags, "actualDirtyFlags");
  return 1;
}
DETIP_NATIVE(sub_82251BC0, objNetSyncInst_Serialise);

}  // namespace detip::native::obj
