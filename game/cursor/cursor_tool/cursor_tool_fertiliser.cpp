// cursor_tool_fertiliser, native: the fertiliser tool: bought from a shop or used from a pile in one shot, scaled and
// faded with the cursor's tool opening, and the cursor's tool reset once its one shot is done (stage 1
// game/cursor/cursor_tool/cursor_tool_fertiliser.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_fertiliser.h"
#include "game/cursor/cursor_tool/cursor_tool_fertiliser_types.h"
#include "game/cursor/cursor_tool/cursor_tool_spade_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_trickstick.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr uint32_t kColourSolidWhite = 0xFFFFFFFFu;  // ColourSolidWhite (0x820E8FF8), the tint before its alpha

// The fertiliser avatar's mode a one shot tool sets in the tool's skin word, and the interface a one shot target takes.
constexpr int32_t kOneShotSkin = 3;
constexpr int32_t kOneShotInterface = 3;

// The plain cursor's level: the tool the cursor asks for once the one shot is done is the plain cursor (type 0,
// level 1).
constexpr int32_t kPlainCursorSub = 1;

}  // namespace

// _cursorToolFertiliserSetFunctionTable(tool): the fertiliser's tool functions (the trick stick's message handler).
void _cursorToolFertiliserSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolFertiliserInit;
  funcs.kill = cursorToolFertiliserKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolNullTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolFertiliserSetPosRot;
  funcs.setOpenClose = cursorToolFertiliserSetOpenCloseState;
  funcs.message = cursorToolTrickStickMessage;
  funcs.targetChange = cursorToolFertiliserTargetChange;
  funcs.setAppearance = cursorToolFertiliserSetAppearance;
  funcs.getIsBusy = cursorToolFertiliserGetIsBusy;
  funcs.setEnabled = cursorToolNullSetEnabled;
}
DETIP_NATIVE(sub_822EB878, _cursorToolFertiliserSetFunctionTable);

// _cursorToolFertiliserGetSize(): the fertiliser's size.
uint32_t _cursorToolFertiliserGetSize() {
  return static_cast<uint32_t>(sizeof(cursorToolFertiliser_s));
}
DETIP_NATIVE(sub_822EB920, _cursorToolFertiliserGetSize);

// cursorToolFertiliserInit(tool, classParams, instParams, data): the scale from the instance parameters, the one shot
// flag from the data when given. A one shot use from a pile hands the fertiliser avatar the one shot callback; else
// the squibs are bought from the shop (with the data's shop, player and price when the marker's cursor is this box's).
// The original reads the data's words for a local cursor without testing it.
void cursorToolFertiliserInit(cursorTool_s* tool, [[maybe_unused]] const void* classParams, const void* instParams, const void* data) {
  cursorToolFertiliser_s* fertiliser = FertiliserToolOf(tool);
  const auto* params = static_cast<const cursorToolFertiliserInstParamsRecord_s*>(instParams);
  const auto* opened = static_cast<const cursorToolFertiliserData_s*>(data);
  avatarInst_s* avatar = tool->avatar;
  const float scale = params->scale;
  fertiliser->scale = scale;
  entity::FertiliserOf(avatar)->pourTime = scale;
  cursorMarker_s* marker = tool->cursor->marker;
  if (opened != nullptr) {
    fertiliser->oneShot = static_cast<int32_t>(opened->oneShot);
  }
  if (fertiliser->oneShot != 0) {
    entity::entityAvatarPinataFertiliserInst_s* part = entity::FertiliserOf(tool->avatar);
    part->callback = cursorToolFertiliser_meFertiliserOneShotCallback;
    part->callbackData = tool;
    tool->avatarSkin = kOneShotSkin;
    return;
  }
  if (util::IsLocal(cursorMarkerGetCursor(marker))) {
    cursorMarkerBuySquibsOfFertiliserFromShop(marker, opened->owner, opened->player, opened->price);
  } else {
    cursorMarkerBuySquibsOfFertiliserFromShop(marker, nullptr, nullptr, 0);
  }
}
DETIP_NATIVE(sub_822EB928, cursorToolFertiliserInit);

// cursorToolFertiliserKill(tool, explode): the cursor's target tool list cleared.
void cursorToolFertiliserKill(cursorTool_s* tool, [[maybe_unused]] uint32_t explode) {
  cursorTargetToolListClear(tool->cursor->target);
}
DETIP_NATIVE(sub_822EB9F0, cursorToolFertiliserKill);

// cursorToolFertiliserSetPosRot(tool, pos, rot, offset, offsetRot): the fertiliser avatar moved to the offset (turned
// half a circle back), and its pour position kept when the cursor moved far enough.
void cursorToolFertiliserSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot) {
  ml::mlRot_s turned{};
  turned = {offsetRot->p, offsetRot->y - ml::kPi, offsetRot->r};
  // The native message still takes the rotation's address as a word (consolidation retypes it).
  support::supportPinataMsg_Send_SetXZ(tool->avatar, offset, &turned);
  avatarInst_s* avatar = tool->avatar;
  ml::mlVec* last = &entity::FertiliserOf(avatar)->pour;
  if (ml::mlNetVecIsNear(pos, last, avatar->scene) != 0) {
    return;
  }
  *last = *pos;
}
DETIP_NATIVE(sub_822EBA00, cursorToolFertiliserSetPosRot);

// cursorToolFertiliserTargetChange(tool, info, current, suck, removing): a one shot sets the target's interface to 3;
// then the cursor's own target change. Returns 1 when that took the target or the old one is being removed.
uint32_t cursorToolFertiliserTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing) {
  if (FertiliserToolOf(tool)->oneShot != 0) {
    info->interfaceId = kOneShotInterface;
  }
  const uint32_t taken = cursorToolMimicTargetChange(tool, info, current, suck);
  if (taken != 0 || removing != 0) {
    return 1;
  }
  return taken;
}
DETIP_NATIVE(sub_822EBAA0, cursorToolFertiliserTargetChange);

// cursorToolFertiliserSetAppearance(tool, target, appearance): the default appearance with the fertiliser's scale as
// the seed hole's radius and the pond hole's reach. Returns 1.
uint32_t cursorToolFertiliserSetAppearance(cursorTool_s* tool, avatarInst_s* target, cursorAppearance_s* appearance) {
  cursorToolGetDefaultAppearance(tool, target, appearance);
  const cursorToolFertiliser_s* fertiliser = FertiliserToolOf(tool);
  appearance->seedHoleRadius = fertiliser->scale;
  appearance->pondHoleReach = fertiliser->scale;
  return 1;
}
DETIP_NATIVE(sub_822EBAF8, cursorToolFertiliserSetAppearance);

// cursorToolFertiliserGetIsBusy(tool): 0 while the fertiliser stands, while it pours out whether it still has a
// callback to run, else 1.
int32_t cursorToolFertiliserGetIsBusy(cursorTool_s* tool) {
  const entity::entityAvatarPinataFertiliserInst_s* part = entity::FertiliserOf(tool->avatar);
  const int32_t mode = part->mode;
  if (mode == entity::kFertiliserModeStand) {
    return 0;
  }
  if (mode == entity::kFertiliserModePourOutOf) {
    return part->callback.get() != nullptr ? 1 : 0;
  }
  return 1;
}
DETIP_NATIVE(sub_822EBB48, cursorToolFertiliserGetIsBusy);

// cursorToolFertiliser_meFertiliserOneShotCallback(fertiliser, data): the one shot done (data is the tool). Unless the
// cursor's tool is the plain cursor already, the plain cursor is asked for, the tool killed (the explodo run) and the
// cursor put back to mode 0, then to mode 2 (the tool opening).
void cursorToolFertiliser_meFertiliserOneShotCallback([[maybe_unused]] avatarInst_s* fertiliser, void* data) {
  cursorInst_s* cursor = static_cast<cursorTool_s*>(data)->cursor;
  const cursorTool_s* open = cursor->tool;
  if (open != nullptr && open->type == kCursorToolCursor && open->level == kPlainCursorSub) {
    return;
  }
  cursor->nextSub = kPlainCursorSub;
  cursor->nextKind = kCursorToolCursor;
  if (open != nullptr) {
    cursorToolKill(&cursor->tool, 1);
    cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
  }
  cursor_meSetCursorMode(cursor, kCursorModeOpeningTool, 0);
}
DETIP_NATIVE(sub_822EBB88, cursorToolFertiliser_meFertiliserOneShotCallback);

// cursorToolFertiliserSetOpenCloseState(tool, progress, curve): the avatar scaled to the curve (its matrix rebuilt and
// the scale synced) when it changed, and its tint's alpha set from the progress (when it has a tint).
void cursorToolFertiliserSetOpenCloseState(cursorTool_s* tool, float progress, float curve) {
  avatarInst_s* avatar = tool->avatar;
  ml::mlVec& scale = avatar->_model.scale;
  if (!(curve == scale.x) || !(curve == scale.y) || !(curve == scale.z)) {
    scale = {curve, curve, curve};
    avatar->_mtx.isValid = 0;
    avatar->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyModelScale;
  }
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(tool->avatar->_teamData.get());
  const uint8_t alpha = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(progress * 255.0f)));
  if (juice == nullptr) {
    return;
  }
  juice->colour.rgb = (kColourSolidWhite & 0xFFFFFF00u) | alpha;
}
DETIP_NATIVE(sub_822ED700, cursorToolFertiliserSetOpenCloseState);

}  // namespace detip::native::cursor
