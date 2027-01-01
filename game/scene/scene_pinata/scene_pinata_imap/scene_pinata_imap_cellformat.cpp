// scene_pinata_imap_cellformat, native: the pinata garden's influence map cell format class: its function table, its
// construct (which creates the influences) and its copy, made as a new instance of the same class.

#include <cstdint>

#include "game/imap/imap.h"
#include "game/imap/imap_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_astar_pending.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The class's id (objDefId_e) and tag (objTag_Pinata_Scene_CellFormat).
constexpr int32_t kDefCellFormat = 181;
constexpr uint32_t kTagCellFormat = 117;

// The format a parameters block's class name is printed with (0x82121C2C).
constexpr char kClassIdFormat[] = "objDefId_%s";

// The pinata garden's map carries eight blank influences (type 0, no functions, no source list, falloff 0).
constexpr int kInfluenceCount = 8;
constexpr float kNoFalloff = 0.0f;  // 0x8215C724

// The class's function table (0x83EB2B98) and whether it is filled (the byte at 0x83EB2C40): an arena object made on
// first use, as every instance points at it.
struct FuncTable {
  imap::imapCellFormatFunc_s* funcs;
  bool ready;
};

FuncTable& CellFormatFuncs() {
  static FuncTable table{New<imap::imapCellFormatFunc_s>(), false};
  return table;
}

// The constructor in the obj slot's type.
int32_t Construct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return scenePinataIMapCellFormat_meInstConstruct(reinterpret_cast<imap::imapCellFormatInst_s*>(inst));
}

}  // namespace

// scenePinataIMapCellFormatClassFuncGet(): the class's function table, filled the first time from the cell format's
// base with the base's size, its own construct, no destructor or message handler of its own, and its own copy
// construct.
obj::objFunc_s* scenePinataIMapCellFormatClassFuncGet() {
  FuncTable& table = CellFormatFuncs();
  if (table.ready) {
    return &table.funcs->__objFunc;
  }
  imap::imapCellFormatFunc_s* const funcs = table.funcs;
  imap::imapCellFormatClassFuncInit(funcs);
  funcs->__objFunc.getSize = imap::imapCombineCellFormat_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->copyConstruct = scenePinataIMapCellFormat_meCopyConstruct;
  table.ready = true;
  return &funcs->__objFunc;
}
DETIP_NATIVE(sub_82540F00, scenePinataIMapCellFormatClassFuncGet);

// scenePinataIMapCellFormat_meCreateInfluences(inst): eight blank influences created, then added to the cell format in
// the same order.
void scenePinataIMapCellFormat_meCreateInfluences(imap::imapCellFormatInst_s* inst) {
  imap::imapInfluenceCommon_s* influences[kInfluenceCount];
  for (imap::imapInfluenceCommon_s*& influence : influences) {
    influence = imap::imapInfluenceCreate(0, nullptr, nullptr, nullptr, 0, kNoFalloff);
  }
  for (const imap::imapInfluenceCommon_s* influence : influences) {
    imap::imapCellFormatInstAddInfluence(inst, influence);
  }
}
DETIP_NATIVE(sub_82541060, scenePinataIMapCellFormat_meCreateInfluences);

// scenePinataIMapCellFormat_meInstConstruct(inst): the instance's influences created; 1.
int32_t scenePinataIMapCellFormat_meInstConstruct(imap::imapCellFormatInst_s* inst) {
  scenePinataIMapCellFormat_meCreateInfluences(inst);
  return 1;
}
DETIP_NATIVE(sub_82540F88, scenePinataIMapCellFormat_meInstConstruct);

// scenePinataIMapCellFormat_meCopyConstruct(src): a new instance of the class (its parameters named after the class and
// its tag, without id parameters) with src's influences copied in; the instance.
imap::imapCellFormatInst_s* scenePinataIMapCellFormat_meCopyConstruct(const imap::imapCellFormatInst_s* src) {
  imap::imapCellFormatParams_s params;
  imap::imapCellFormatParamsInit(&params);
  params.__objParameters.size = sizeof(imap::imapCellFormatParams_s);
  libcmt::sprintf_s(params.__objParameters.classId, obj::kObjParamsTextSize, kClassIdFormat, obj::objDefGetClassName(kDefCellFormat));
  libcmt::strncpy_s(params.__objParameters.tag, obj::kObjParamsTextSize, obj::objTagGetName(kTagCellFormat), obj::kObjParamsTextSize - 1);
  obj::objParamsDisableIdParams(&params.__objParameters);
  imap::imapCellFormatInst_s* const inst = reinterpret_cast<imap::imapCellFormatInst_s*>(obj::objFactoryNewInstX(&params.__objParameters));
  imap::imapCellFormatInstCopy(inst, src);
  return inst;
}
DETIP_NATIVE(sub_82540FB0, scenePinataIMapCellFormat_meCopyConstruct);

// The class's getter on the obj class table; has to run once before the first pinata cell format is made, as the
// guest's table has it from the start (native only).
void scenePinataIMapClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefCellFormat, scenePinataIMapCellFormatClassFuncGet);
}

}  // namespace detip::native::scene
