// imap_updatepolicy, native: the update policy class, the base of the ways a map's items and influences are refreshed.

#include <chrono>
#include <cstdint>
#include <thread>

#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::imap {

namespace {

constexpr std::chrono::milliseconds kReleaseSleep{1};

// The update policy's function table (0x83EB2440) and whether imapUpdatePolicyClassFuncInit has filled it (the byte at
// 0x83EB24F0).
ClassFuncTable<imapUpdatePolicyFunc_s>& UpdatePolicyFuncs() {
  static ClassFuncTable<imapUpdatePolicyFunc_s> table{New<imapUpdatePolicyFunc_s>(), false};
  return table;
}

// The update policy's constructor and destructor in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return imapUpdatePolicy_meInstConstruct(reinterpret_cast<imapUpdatePolicyInst_s*>(inst), reinterpret_cast<const imapUpdatePolicyParams_s*>(params));
}

void Destruct(obj::objInst_s* inst) {
  imapUpdatePolicy_meInstDestruct(reinterpret_cast<imapUpdatePolicyInst_s*>(inst));
}

// The base policy updates neither items nor influences: the guest's table has nullsub_1 (0x8249E9D0) in both slots.
void NoMapItemsUpdate([[maybe_unused]] imapUpdatePolicyInst_s* policy, [[maybe_unused]] const imapData_s* source, [[maybe_unused]] imapData_s* target, [[maybe_unused]] app::appScene_s* scene) {}

void NoMapInfluencesUpdate([[maybe_unused]] imapUpdatePolicyInst_s* policy, [[maybe_unused]] imapData_s* data) {}

}  // namespace

// imapUpdatePolicy_meGetSize(sizeInfo): an update policy is 120 bytes, its parameters 200.
void imapUpdatePolicy_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(imapUpdatePolicyInst_s);
  sizeInfo->parameters = sizeof(imapUpdatePolicyParams_s);
}
DETIP_NATIVE(sub_824F8F58, imapUpdatePolicy_meGetSize);

// imapUpdatePolicyClassFuncGet(): the update policy's function table, filled on the first call.
obj::objFunc_s* imapUpdatePolicyClassFuncGet() {
  ClassFuncTable<imapUpdatePolicyFunc_s>& table = UpdatePolicyFuncs();
  if (!table.ready) {
    imapUpdatePolicyClassFuncInit(table.funcs);
    table.ready = true;
  }
  return &table.funcs->__objFunc;
}
DETIP_NATIVE(sub_824F8F70, imapUpdatePolicyClassFuncGet);

// imapUpdatePolicyClassFuncInit(funcs): the base policy's size, constructor, destructor and copy; it updates neither
// items nor influences and has no message handler or net sync.
void imapUpdatePolicyClassFuncInit(imapUpdatePolicyFunc_s* funcs) {
  ClearNetSync(&funcs->__objFunc);
  funcs->__objFunc.getSize = imapUpdatePolicy_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = Destruct;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->copyConstruct = imapUpdatePolicyInstCopyConstruct;
  funcs->updateMapItems = NoMapItemsUpdate;
  funcs->updateMapInfluences = NoMapInfluencesUpdate;
}
DETIP_NATIVE(sub_824F8FD0, imapUpdatePolicyClassFuncInit);

// imapUpdatePolicy_meInstConstruct(inst, params): the cutoff, subject and visibility test of params, not processing.
int32_t imapUpdatePolicy_meInstConstruct(imapUpdatePolicyInst_s* inst, const imapUpdatePolicyParams_s* params) {
  inst->propagationCutoffValue = params->propagationCutoffValue;
  inst->subject = params->subject;
  inst->visibilityFn = params->visibilityFn;
  inst->processingState = kPolicyIdle;
  return 1;
}
DETIP_NATIVE(sub_824F9070, imapUpdatePolicy_meInstConstruct);

// imapUpdatePolicy_meInstDestruct(inst): waits for the imap thread to let go of the policy (taking the state with a
// swap to busy, sleeping a millisecond after each try), then marks it released.
void imapUpdatePolicy_meInstDestruct(imapUpdatePolicyInst_s* inst) {
  if (SharedLoad(inst->processingState) != kPolicyIdle) {
    uint32_t previous;
    do {
      previous = AtomicSwap(inst->processingState, kPolicyBusy);
      std::this_thread::sleep_for(kReleaseSleep);
    } while (previous != kPolicyIdle);
  }
  AtomicSwap(inst->processingState, kPolicyReleased);
}
DETIP_NATIVE(sub_824F90A0, imapUpdatePolicy_meInstDestruct);

// imapUpdatePolicyInstCopyConstruct(source): a new base policy with source's cutoff, subject and visibility test.
imapUpdatePolicyInst_s* imapUpdatePolicyInstCopyConstruct(const imapUpdatePolicyInst_s* source) {
  imapUpdatePolicyParams_s params;
  imapUpdatePolicyParamsInit(&params);
  imapUpdatePolicyInst_s* const inst = NewInstance<imapUpdatePolicyInst_s>(&params.__objParameters);
  inst->propagationCutoffValue = source->propagationCutoffValue;
  inst->subject = source->subject;
  inst->visibilityFn = source->visibilityFn;
  return inst;
}
DETIP_NATIVE(sub_824F9138, imapUpdatePolicyInstCopyConstruct);

}  // namespace detip::native::imap
