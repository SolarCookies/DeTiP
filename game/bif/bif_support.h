#pragma once

// bif, native: what the plant part files share: the constants they load, the asset id copy and tests every bif
// function inlines, the stream of an anim on its owner's mixer, the timers they count down, the thread's random number,
// the casts between the part classes and their obj headers, the messages a part sends, and the function tables the
// classes keep.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "game/anim/anim_types.h"
#include "game/asset/asset_aid.h"
#include "game/bif/bif_pending.h"
#include "game/bif/bif_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "ml/ml_fpu.h"
#include "core/native_alloc.h"

namespace detip::native::bif {

namespace fpu = ml::fpu;

namespace constant {

inline constexpr float kHundredth = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4, 0.01

}  // namespace constant

// The zero asset id (0x8210A230).
inline constexpr uint8_t kEmptyAid[kAidSize] = {};

using asset::AidIsSet;

// Whether two asset ids are the same 8 bytes.
inline bool AidEqual(const uint8_t* a, const uint8_t* b) {
  return std::memcmp(a, b, kAidSize) == 0;
}

using asset::CopyAid;

// Whether a float is nonzero as a word, as the timers are tested (a negative zero counts).
inline bool WordIsSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// A timer counted down by a tick time and kept at zero or more (fsel), as every bif timer is.
inline float CountDown(float timer, float tickTime) {
  const float left = timer - tickTime;
  return std::max(left, 0.0f);
}

// The seconds the owning avatar's last tick took.
inline float TickTime(const avatar::avatarInst_s* owner) {
  return avatar::avatarInstGetTimerSecs(owner);
}

using ml::NextRandomSeed;
using ml::RandomUnit;

// The stream an anim plays on a mixer: the controller of the mixer's stream unit, null when it plays nothing.
inline anim::animCtrl_s* MixerStream(const anim::animMixer_s* mixer, uint32_t streamId) {
  return mixer->streamUnits[streamId].anCtrl;
}

inline anim::animCtrl_s* AnimStream(const bifAnim_s* anim) {
  return MixerStream(anim->mixer, anim->animStreamId);
}

// The mixer told its streams changed (its dirty and blend threshold dirty flags).
inline void MixerSetDirty(anim::animMixer_s* mixer) {
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

// A stream's pause count raised by one (a byte, as the original adds to it), when there is a stream.
inline void RaisePauseCount(anim::animCtrl_s* stream) {
  if (stream != nullptr) {
    stream->paused = static_cast<uint8_t>(stream->paused + 1);
  }
}

// A stream's pause count taken down by one (the original adds 0xFF to the byte), when there is a stream.
inline void LowerPauseCount(anim::animCtrl_s* stream) {
  if (stream != nullptr) {
    stream->paused = static_cast<uint8_t>(stream->paused + 0xFF);
  }
}

// The stream's pause count of an anim raised by one (when it plays), and the mixer told.
inline void PauseAnimStream(bifAnim_s* anim) {
  anim::animMixer_s* mixer = anim->mixer;
  RaisePauseCount(AnimStream(anim));
  MixerSetDirty(mixer);
}

// The name copied whole (strncpy_s with its own length, which the original measures twice).
inline void CopyName(char* dst, const char* src) {
  const uint32_t length = static_cast<uint32_t>(std::strlen(src));
  libcmt::strncpy_s(dst, static_cast<uint32_t>(std::strlen(src)) + 1, src, length);
}

// An avatar as the object it is: its instance starts with its objInst_s.
inline obj::objInst_s* AsObjInst(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<obj::objInst_s*>(avatar);
}

inline const obj::objInst_s* AsObjInst(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const obj::objInst_s*>(avatar);
}

using obj::IsLocal;

inline bool IsLocal(const avatar::avatarInst_s* avatar) {
  return IsLocal(AsObjInst(avatar));
}

using live::IsClient;

// A part class as the obj instance it starts with, and back.
template <typename Part>
inline Part* AsPart(obj::objInst_s* inst) {
  return reinterpret_cast<Part*>(inst);
}

template <typename Part>
inline const Part* AsPart(const obj::objInst_s* inst) {
  return reinterpret_cast<const Part*>(inst);
}

template <typename Part>
inline Part* AsPart(bifPartInst_s* part) {
  return reinterpret_cast<Part*>(part);
}

inline bifPartInst_s* AsBifPart(obj::objInst_s* inst) {
  return reinterpret_cast<bifPartInst_s*>(inst);
}

// A message sent to an object through its class's handler (objFunc_s.message), as the original inlines it.
template <typename Msg>
inline void SendObjMessage(obj::objInst_s* inst, Msg* msg) {
  obj::objInstSendMsg(inst, reinterpret_cast<obj::objMsg_s*>(msg));
}

template <typename Msg>
inline void SendObjMessage(avatar::avatarInst_s* avatar, Msg* msg) {
  SendObjMessage(AsObjInst(avatar), msg);
}

template <typename Msg>
inline void SendObjMessage(bifPartInst_s* part, Msg* msg) {
  SendObjMessage(&part->inst, msg);
}

// A message of a type: its header set up by objMsgInit (which clears it to the message table's size).
template <typename Msg>
inline void MsgInit(Msg* msg, uint32_t id) {
  obj::objMsgInit(reinterpret_cast<obj::objMsg_s*>(msg), id);
}

// A message's id.
inline uint32_t MsgId(const obj::objMsg_s* msg) {
  return msg->id;
}

// A message's own words as a bif message.
inline bifMsg_s* AsBifMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<bifMsg_s*>(msg);
}

template <typename Msg>
inline Msg* AsMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<Msg*>(msg);
}

// A part class's own function table (the guest's in its data section) and whether its ClassFuncInit has filled it
// (the byte after it). An arena object made on first use, as every instance points at it.
template <typename Funcs>
struct ClassFuncTable {
  Funcs* funcs;
  bool ready;
};

// A class table as the bif part table it starts with.
inline const bifPartFunc_s* PartFuncs(const bifPartInst_s* part) {
  return reinterpret_cast<const bifPartFunc_s*>(part->inst.func.get());
}

inline const bifPartGroupFunc_s* GroupFuncs(const bifPartInst_s* part) {
  return reinterpret_cast<const bifPartGroupFunc_s*>(part->inst.func.get());
}

// The net sync slots bifPartClassFuncInit clears: the update and destroy sets and the two calls. The create sets (0, 4
// and 5) each part class fills with the net module's (net_sync_bif_classes.h).
inline void ClearNetSync(obj::objFunc_s* funcs) {
  for (uint32_t set = obj::kSetUpdate; set <= obj::kSetDestroy; ++set) {
    obj::objNetSyncFunctionSet_s& functions = funcs->netsync[set];
    functions.netSyncPackGeneric = nullptr;
    functions.netSyncUnpackGeneric = nullptr;
    functions.netSyncGetGenericSize = nullptr;
    functions.netSyncGetGenericParamsSize = nullptr;
    functions.netSyncGenericExecute = nullptr;
  }
  funcs->netSyncShouldSync = nullptr;
  funcs->netSyncRemove = nullptr;
}

// The create net sync sets (0, 4 and 5: the live, version 1 slave and version 2 creates) cleared, as the base part
// classes leave them; each part class fills them with the net module's (net_sync_bif_classes.h).
inline void ClearCreateNetSync(obj::objFunc_s* funcs) {
  for (const uint32_t set : {obj::kSetCreate, obj::kSetDOV1CreateSlave, obj::kSetDOV2Create}) {
    obj::objNetSyncFunctionSet_s& functions = funcs->netsync[set];
    functions.netSyncPackGeneric = nullptr;
    functions.netSyncUnpackGeneric = nullptr;
    functions.netSyncGetGenericSize = nullptr;
    functions.netSyncGetGenericParamsSize = nullptr;
    functions.netSyncGenericExecute = nullptr;
  }
}

// A class's function table filled on the first call of its ClassFuncGet, through its ClassFuncInit.
template <typename Funcs, typename Init>
inline obj::objFunc_s* ClassFuncGet(ClassFuncTable<Funcs>& table, Init init) {
  if (!table.ready) {
    init();
    table.ready = true;
  }
  return reinterpret_cast<obj::objFunc_s*>(table.funcs);
}

// The class name ("objDefId_" and the class's name) and the tag name a ParamsInit writes into params.
inline constexpr char kClassIdFormat[] = "objDefId_%s";  // 0x82121C2C

inline void SetParamsNames(obj::objParams_s* params, int32_t defId, uint32_t tag) {
  libcmt::sprintf_s(params->classId, obj::kObjParamsTextSize, kClassIdFormat, obj::objDefGetClassName(defId));
  libcmt::strncpy_s(params->tag, obj::kObjParamsTextSize, obj::objTagGetName(tag), obj::kObjParamsTextSize - 1);
}

// The bif classes (objDefId_e) and their tags (objTag_e).
inline constexpr int32_t kDefIdBifPart = 167;
inline constexpr int32_t kDefIdBifPartGroup = 168;
inline constexpr int32_t kDefIdBifPartGroupBranch = 169;
inline constexpr int32_t kDefIdBifPartGroupBud = 170;
inline constexpr int32_t kDefIdBifPartPerchPath = 171;
inline constexpr int32_t kDefIdBifPartProdPoint = 172;
inline constexpr int32_t kDefIdBifPartHead = 173;
inline constexpr int32_t kDefIdBifPartVegBoost = 174;
inline constexpr int32_t kDefIdBifPartVegetable = 175;

inline constexpr uint32_t kTagBifPart = 90;
inline constexpr uint32_t kTagBifPartGroup = 91;
inline constexpr uint32_t kTagBifPartGroupBranch = 92;
inline constexpr uint32_t kTagBifPartGroupBud = 93;
inline constexpr uint32_t kTagBifPartHead = 94;
inline constexpr uint32_t kTagBifPartProdPoint = 96;
inline constexpr uint32_t kTagBifPartVegBoost = 97;
inline constexpr uint32_t kTagBifPartVegetable = 98;

// A part's own messages, which every part's handler ends with (bifPartInstMessage, inlined): whether it is fully grown
// or stunted, and the part found by its uid.
inline void PartMessage(bifPartInst_s* part, obj::objMsg_s* msg) {
  const int32_t id = static_cast<int32_t>(msg->id);
  if (id == static_cast<int32_t>(kMsgPartIsFullyGrown)) {
    AsBifMsg(msg)->value.u = part->isFullyGrown;
  } else if (id == static_cast<int32_t>(kMsgPartIsStunted)) {
    AsBifMsg(msg)->value.u = part->isStunted;
  } else if (id == static_cast<int32_t>(kMsgPartFindByUid) && AsMsg<bifMsgFindByUid_s>(msg)->uid == part->uid) {
    AsMsg<bifMsgFindByUid_s>(msg)->part = part;
  }
}

// The state block a part's StateDump allocates: size bytes, cleared (glMemAlloc), its size first set to 8 and its uid
// cleared as the original starts it.
template <typename State>
inline State* NewStateBlock(uint32_t size) {
  State* state = static_cast<State*>(gl::glMemAlloc(size));
  bifPartState_s* common = reinterpret_cast<bifPartState_s*>(state);
  common->size = 8;
  common->uid = 0;
  return state;
}

// The part's growth copied into a state block, and the block's size and tag, as every StateDump ends.
inline void DumpCommonState(const bifPartInst_s* part, bifPartState_s* state, uint32_t size) {
  state->uid = part->uid;
  state->isFullyGrown = part->isFullyGrown;
  state->isStunted = part->isStunted;
  state->progress = part->progress;
  state->size = size;
  state->tag = part->inst.tag;
}

// The part's growth taken from a state block, as every StateRestore ends.
inline void RestoreCommonState(bifPartInst_s* part, const bifPartState_s* state) {
  part->isFullyGrown = state->isFullyGrown;
  part->isStunted = state->isStunted;
  part->progress = state->progress;
}

}  // namespace detip::native::bif
