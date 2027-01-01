// bif_part_group_branch_class, native: the branch part group's class: its sizes and function table.

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::bif {

namespace {

// The branch's function table (0x83EE0B48) and whether bifPartGroupBranchClassFuncInit has filled it (the byte at
// 0x83EE0C10).
ClassFuncTable<bifPartGroupFunc_s>& BranchFuncTable() {
  static ClassFuncTable<bifPartGroupFunc_s> table{New<bifPartGroupFunc_s>(), false};
  return table;
}

// The branch's constructor, destructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _bifPartGroupBranchInstConstruct(AsPart<bifPartGroupBranchInst_s>(inst), reinterpret_cast<const bifPartGroupBranchParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  _bifPartGroupBranchInstDestruct(AsPart<bifPartGroupBranchInst_s>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  _bifPartGroupBranchMessageHandler(AsBifPart(inst), msg);
  return 0;
}

}  // namespace

// bifPartGroupBranch_meGetSize(size): the branch's instance and parameter sizes (552 and 312 bytes on the guest).
void bifPartGroupBranch_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartGroupBranchInst_s);
  size->parameters = sizeof(bifPartGroupBranchParams_s);
}
DETIP_NATIVE(sub_822B2F80, bifPartGroupBranch_meGetSize);

// bifPartGroupBranchClassFuncGet(): the branch's function table, filled on the first call.
obj::objFunc_s* bifPartGroupBranchClassFuncGet() {
  return ClassFuncGet(BranchFuncTable(), bifPartGroupBranchClassFuncInit);
}
DETIP_NATIVE(sub_822B2F98, bifPartGroupBranchClassFuncGet);

// bifPartGroupBranchClassFuncInit(): the group's table with the branch's slots over it (its create net sync sets
// the net module's, as the guest fills them).
void bifPartGroupBranchClassFuncInit() {
  bifPartGroupFunc_s* funcs = BranchFuncTable().funcs;
  bifPartGroupClassFuncInit(funcs);
  bifPartFunc_s& part = funcs->__bifPartFunc;
  part.__objFunc.getSize = bifPartGroupBranch_meGetSize;
  part.__objFunc.constructor = Construct;
  part.__objFunc.destructor = Destruct;
  part.__objFunc.message = Message;
  part.tick = _bifPartGroupBranchInstTick;
  part.stateRestore = _bifPartGroupBranchInstStateRestore;
  part.stateDump = _bifPartGroupBranchInstStateDump;
  part.calculateProgress = _bifPartGroupBranchInstCalculateProgress;
  funcs->tickChildren = _bifPartGroupBranchInstTickChildren;
  net::netSyncBifSetClassCreateNetSync(&part.__objFunc, 92, {net::_netSyncBifGroupBranchPackCreate, net::_netSyncBifGroupBranchUnpackCreate, net::_netSyncBifGroupBranchGetCreateSize, net::_netSyncBifDOV1GroupBranchCreateExecute}, {net::_netSyncBifDOV1GroupBranchPackCreate, net::_netSyncBifDOV1GroupBranchUnpackCreate, net::_netSyncBifDOV1GroupBranchGetCreateSize, net::_netSyncBifDOV2GroupBranchCreateExecute}, {net::_netSyncBifDOV2GroupBranchPackCreate, net::_netSyncBifDOV2GroupBranchUnpackCreate, net::_netSyncBifDOV2GroupBranchGetCreateSize, net::_netSyncBifDOV2GroupBranchCreateExecute});
}
DETIP_NATIVE(sub_822B2FF8, bifPartGroupBranchClassFuncInit);

}  // namespace detip::native::bif
