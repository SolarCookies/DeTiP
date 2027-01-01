// scene_script2_misc, native: the level script's miscellaneous opcodes, and the small opcode results.
//
// The opcodes here: 0x4D respawns the avatar of a marker turned about its yaw, 0x60 removes the avatar of a marker,
// 0x62 looks through the scene's type 11 markers, 0x6E clears flag 8 on the scene's regions of an id, 0x74 sends
// message 1 to every scene controller and the UI, and 0x9E sets one of the named script flags. 0x4E, 0x67, 0x73 and
// 0xA7 do nothing in retail.

#include <cstddef>

#include "game/marker/marker.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/scene/scene_types.h"
#include "game/script/script_flags.h"
#include "game/script/script_types.h"
#include "ml/ml_constants.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The ops this handler takes and does nothing with (the others are script_types.h's).
enum Opcode : uint32_t {
  kNothing4E = 0x4E,
  kNothing67 = 0x67,
  kNothing73 = 0x73,
  kNothingA7 = 0xA7,
};

// The opcodes sceneScript2MiscGetOpcodeResult answers for.
constexpr uint32_t kResultOpcodeA = 73;
constexpr uint32_t kResultOpcodeB = 74;

constexpr uint32_t kMarkerType = 11;
constexpr uint32_t kRegionFlagCleared = 8;
constexpr uint32_t kMsgTellAll = 1;

// The opcode results of the script runner: 2 handled, 3 not one of this module's.
constexpr uint32_t kHandled = 2;
constexpr uint32_t kNotMine = 3;

// A type 11 marker as the search reads it: the common fields, then the value it holds (+0x2C).
struct MarkerWithValue_s {
  marker::marker_Common_Structure_s common;
  int32_t value;
};
static_assert(offsetof(MarkerWithValue_s, value) == 0x2C);

// The script flags recorded with their previous state (the guest's 0x82C4EB08).
sceneScript2RecordedFlags_s g_recordedFlags;

uint32_t MarkerIdOf(int32_t uniqueId) {
  return static_cast<uint32_t>(uniqueId) & 0xFFFFu;
}

// 0x4D: the avatar made again from new parameters at its position, its yaw turned by the opcode's degrees and its
// scale kept (the z of its scale), and the old one removed.
void RespawnMarkerAvatar(const script::scriptOpSwapObject_s* op, app::appScene_s* scene) {
  avatar::avatarInst_s* avatar = sceneSearchFindAvatarFromMarkerId(scene, MarkerIdOf(op->markerId));
  if (avatar == nullptr) {
    return;
  }
  ml::mlRot_s pyr;
  ml::mlVec pos;
  avatar::avatarRotGetPYR(avatar, &pyr);
  avatar::avatarPosGet(avatar, &pos);
  const float scale = avatar::avatarInstGetScale(avatar)->z;
  pyr.y += op->yawAdd * ml::kDegreesToRadians;
  sceneAvatarInsert(scene, op->paramsAid, &pos, &pyr, scale);
  sceneAvatarRemoveInstX(avatar);
}

// 0x62: the scene's type 11 markers walked from the first until one holds the opcode's value or the walk comes back
// round. Nothing comes of it in retail. (Retail asks for the next marker with the whole word the last call returned;
// the native marker calls give the 16 bit id itself.)
void SearchMarkers(const script::scriptOpMoveCameraToPoint_s* op, app::appScene_s* scene) {
  sceneMarkerWorkspace_s* markers = &scene->marker;
  uint32_t id = sceneMarkerGetFirst(markers, kMarkerType);
  const uint32_t first = id & 0xFFFFu;
  if (first == 0) {
    return;
  }
  marker::markerList_s* list = markers->list;
  const int32_t value = op->id;
  for (;;) {
    const MarkerWithValue_s* marker = reinterpret_cast<const MarkerWithValue_s*>(marker::markerListGet(list, id));
    if (marker->value == value) {
      return;
    }
    id = sceneMarkerGetNextMarkerOfType(markers, id, kMarkerType, 0);
    const uint32_t next = id & 0xFFFFu;
    if (next == first || next == 0) {
      return;
    }
  }
}

// 0x6E: flag 8 taken off every region of the opcode's id, and the or of all regions' flags made again.
void ClearRegionFlag(const script::scriptOpDisableTriggerWalkToDestRegion_s* op, app::appScene_s* scene) {
  sceneRegionWorkspace_s* regions = &scene->region;
  uint8_t* first = regions->regionList.base;
  uint8_t* end = regions->regionList.top;
  const uint32_t stride = regions->regionList.blockSize;
  const int32_t id = op->regionId;
  for (uint8_t* block = first; block < end; block += stride) {
    sceneRegion_s* region = reinterpret_cast<sceneRegion_s*>(block);
    if (static_cast<int32_t>(sceneRegionGetRegionId(region)) == id) {
      *sceneRegionGetFlags(region) = *sceneRegionGetFlags(region) & ~kRegionFlagCleared;
    }
  }
  regions->allUnitsFlags = 0;
  for (uint8_t* block = first; block < end; block += stride) {
    regions->allUnitsFlags |= *sceneRegionGetFlags(reinterpret_cast<sceneRegion_s*>(block));
  }
}

// 0x74: message 1 sent to every scene controller, then to the UI system.
void TellControllers(app::appScene_s* scene) {
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgTellAll);
  ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr;
  while (node != nullptr) {
    sceneControlObjInst_s* controller = reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    obj::objInstSendMsg(&controller->objInstance, &msg);
  }
  ui::uiSystemMessageHandler(&msg);
}

// 0x9E: the script flag of the opcode's name (flag 0 when the name is unknown) set or cleared, its previous state
// recorded first when the opcode asks for it. Retail quirk: the recorded flags have no bound check. The retail game
// never sets the script flags up (game/script/script_flags.h), so the op would write through a null bit array; no
// retail script uses it, and natively it does nothing while the flags are not loaded.
void SetScriptFlag(const script::scriptOpSetGameFlag_s* op) {
  if (script::scriptFlagsGetLoaded() == 0) {
    return;
  }
  const int32_t found = gl::glStringIndexOfStringSorted(script::scriptFlagsGetNameCount() - 1, script::scriptFlagsGetNameTable() + 1, op->flag);
  const uint32_t flag = found == -1 ? 0u : static_cast<uint32_t>(found + 1);
  const uint32_t mask = 1u << (flag & 7u);
  if (op->reset != 0) {
    sceneScript2RecordedFlags_s* recorded = sceneScript2GetRecordedFlags();
    const uint8_t previous = script::scriptFlagsGetBits()[flag >> 3];
    recorded->flags[recorded->count] = flag;
    recorded->states[recorded->count] = (previous & mask) != 0 ? 1u : 0u;
    ++recorded->count;
  }
  uint8_t& byte = script::scriptFlagsGetBits()[flag >> 3];
  byte = static_cast<uint8_t>(op->set != 0 ? (byte | mask) : (byte & ~mask));
}

}  // namespace

// sceneScript2MiscExecute(script, scene): the script's current opcode run when it is one of the miscellaneous ones (see
// the top of the file).
uint32_t sceneScript2MiscExecute(script::scriptListEntry_s* script, app::appScene_s* scene) {
  const script::scriptOp_s* const op = script->op;
  switch (op->opcode) {
    case script::kScriptOpSwapObject:
      RespawnMarkerAvatar(&op->swapObject, scene);
      return kHandled;
    case script::kScriptOpRemoveObject: {
      avatar::avatarInst_s* avatar = sceneSearchFindAvatarFromMarkerId(scene, MarkerIdOf(op->removeObject.uniqueId));
      if (avatar != nullptr) {
        sceneAvatarRemoveInstX(avatar);
      }
      return kHandled;
    }
    case script::kScriptOpMoveCameraToPoint:
      SearchMarkers(&op->moveCameraToPoint, scene);
      return kHandled;
    case script::kScriptOpDisableTriggerWalkToDestRegion:
      ClearRegionFlag(&op->disableTriggerWalkToDestRegion, scene);
      return kHandled;
    case script::kScriptOpTellControllers:
      TellControllers(scene);
      return kHandled;
    case script::kScriptOpSetGameFlag:
      SetScriptFlag(&op->setGameFlag);
      return kHandled;
    case kNothing4E:
    case kNothing67:
    case kNothing73:
    case kNothingA7:
      return kHandled;
    default:
      return kNotMine;
  }
}
DETIP_NATIVE(sub_8226B360, sceneScript2MiscExecute);

// sceneScript2MiscGetOpcodeResult(script) (name proposed): 2 for the script's current opcode 73 or 74, else 3.
uint32_t sceneScript2MiscGetOpcodeResult(script::scriptListEntry_s* script) {
  const uint32_t opcode = script->op->opcode;
  if (opcode == kResultOpcodeA || opcode == kResultOpcodeB) {
    return kHandled;
  }
  return kNotMine;
}
DETIP_NATIVE(sub_8226B338, sceneScript2MiscGetOpcodeResult);

// The script flags recorded with their previous state (native only, unmarked).
sceneScript2RecordedFlags_s* sceneScript2GetRecordedFlags() {
  return &g_recordedFlags;
}

}  // namespace detip::native::scene
