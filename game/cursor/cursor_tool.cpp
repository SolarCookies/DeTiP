// cursor_tool, native: what every cursor tool shares: a tool made for the cursor from the per type tables (its size,
// function table, class and instance parameters and the avatar it shows), its tick (the callout it owes its avatar and
// the explodo once) and its kill, the target change a tool mimics from the cursor, its default appearance and the
// appearance asset its live colour picks, and the tool switches: the spade and trick stick swap, the watering can and
// bag cycle and the packet and bag sub type cycle (stage 1 game/cursor/cursor_tool.cpp).

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_colours.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor.h"
#include "game/cursor/cursor_tool/cursor_tool_fertiliser.h"
#include "game/cursor/cursor_tool/cursor_tool_packet.h"
#include "game/cursor/cursor_tool/cursor_tool_packet_types.h"
#include "game/cursor/cursor_tool/cursor_tool_spade.h"
#include "game/cursor/cursor_tool/cursor_tool_spade_types.h"
#include "game/cursor/cursor_tool/cursor_tool_trickstick.h"
#include "game/cursor/cursor_tool/cursor_tool_wateringcan.h"
#include "game/cursor/cursor_tool_pending.h"
#include "game/cursor/cursor_tool_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

// The callouts a tool runs on avatars: the explodo (84) on the marker's active token, and the one a new tool avatar is
// owed (105) once it is in a scene.
constexpr int32_t kCalloutExplodo = 84;
constexpr int32_t kCalloutToolReady = 105;

// The cursor's dirty flag for its tool (objNetSyncInst_s.actualDirtyFlags): the tool's avatar changed, or a new sub type
// was picked.
constexpr uint32_t kCursorDirtyTool = 0x00200000;

// The avatar's net sync property for an avatar of another box (objNetSyncInst_s.properties bit 2).
constexpr uint32_t kPropertyOwnedRemotely = 0x4;

// The pinata tag classes of the tool avatars (supportPinataTagClass_e), and the one standing for none.
constexpr int32_t kTagClassFertiliser = 14;
constexpr int32_t kTagClassPacket = 23;
constexpr int32_t kTagClassSpade = 32;
constexpr int32_t kTagClassWateringCan = 37;
constexpr int32_t kTagClassBag = 38;
constexpr int32_t kTagClassTrickStick = 44;
constexpr int32_t kTagClassNone = support::kTagClassNone;

// The sub types (cursorTool_s.level) the cycles move between: none, the two bags the watering can cycles through, the
// first watering can level (the player's level is added), and the levels the sub type cycle walks (wrapping round to
// 22).
constexpr int32_t kNoLevel = 60;
constexpr int32_t kBagFirst = 39;
constexpr int32_t kBagSecond = 40;
constexpr int32_t kBagThird = 41;  // the bait bag, and native only the bags More Bags adds
constexpr uint32_t kWateringCanLevelBase = 10;
constexpr int32_t kSubTypeEnd = 26;
constexpr int32_t kSubTypeWrap = 22;

// The player stat holding a bit for each packet and bag owned.
constexpr uint32_t kStatOwnedItems = 9026;

// The scene type the new target message carries (none).
constexpr uint32_t kSceneTypeAny = 29;

// The spawn flags of a tool's avatar, and where it is made: below the ground until its tool places it.
constexpr uint32_t kToolAvatarSpawnFlags = 8;
constexpr float kToolAvatarDepth = -50.0f;  // 0x82161194

// The bytes of a tool's instance parameters name (the guest's file static buffer, 0x83E9ECB0), and of an appearance
// asset name.
constexpr uint32_t kInstParamsNameSize = 2048;
constexpr uint32_t kAppearanceNameSize = 128;

// The item of each sub type (constant data at 0x820E8888, 60 words): the bit of a packet or bag in its stat, the number
// the tool's instance parameters are named by and what is added to the first tag of its avatar's class.
constexpr uint32_t kSubTypeItems[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 1, 0, 0, 1, 2, 3, 4, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 0, 1, 2, 3, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 0, 1, 0};

// The sizes of the tools with no getSize of their own. The guest's table gives the plain cursor tool a size function
// it shares with the fight's net sync (96 bytes, four more than the tool), and the spade and the packet the store's
// (120 bytes, both tools' size).
uint32_t CursorToolGetSize() {
  return static_cast<uint32_t>(sizeof(cursorTool_s));
}

uint32_t SpadeToolGetSize() {
  return static_cast<uint32_t>(sizeof(cursorToolSpade_s));
}

uint32_t PacketToolGetSize() {
  return static_cast<uint32_t>(sizeof(cursorToolPacket_s));
}

// What cursorToolInit takes from the guest's tables of each tool type: the size (0x820E87E8), the function table
// (0x820E8808), the instance parameters name format (0x820E8828), the class parameters name (0x820E8848) and the tag
// class of the tool's avatar (0x820E8868, none for the tools without one).
struct cursorToolType_s {
  uint32_t (*getSize)();
  void (*setFunctionTable)(cursorTool_s* tool);
  const char* instParamsFormat;
  const char* classParamsName;
  int32_t avatarTagClass;
};

constexpr cursorToolType_s kToolTypes[kCursorToolTypes] = {
    {CursorToolGetSize, _cursorToolCursorSetFunctionTable, "ToolInstParams_Cursor_%u", "ToolClassParams_Cursor", kTagClassNone},
    {_cursorToolWateringCanGetSize, _cursorToolWateringCanSetFunctionTable, "ToolInstParams_WateringCan_%u", "ToolClassParams_WateringCan", kTagClassWateringCan},
    {SpadeToolGetSize, _cursorToolSpadeSetFunctionTable, "ToolInstParams_Spade_%u", "ToolClassParams_Spade", kTagClassSpade},
    {PacketToolGetSize, _cursorToolPacketSetFunctionTable, "ToolInstParams_Packet_%u", "ToolClassParams_Packet", kTagClassPacket},
    {_cursorToolFertiliserGetSize, _cursorToolFertiliserSetFunctionTable, "ToolInstParams_Fertiliser_%u", "ToolClassParams_Fertiliser", kTagClassFertiliser},
    {_cursorToolBagGetSize, _cursorToolBagSetFunctionTable, "ToolInstParams_Bag_%u", "ToolClassParams_Bag", kTagClassBag},
    {_cursorToolTrickStickGetSize, _cursorToolTrickStickSetFunctionTable, "ToolInstParams_TrickStick_%u", "ToolClassParams_TrickStick", kTagClassTrickStick},
    {_cursorToolCameraGetSize, _cursorToolCameraSetFunctionTable, "ToolInstParams_Camera_%u", "ToolClassParams_Camera", kTagClassNone},
};

// The appearance asset names a tool's live colour picks from.
constexpr const char* kAppearanceShopCursor = "aid_misc_pinata_cursor_marker_appearance_shopcursor";    // 0x8212B8DC
constexpr const char* kAppearanceStores = "aid_misc_pinata_cursor_marker_appearance_stores";            // 0x8212B8AC
constexpr const char* kAppearancePostOffice = "aid_misc_pinata_cursor_marker_appearance_postoffice";    // 0x8212B910
constexpr const char* kAppearanceDoctor = "aid_misc_pinata_cursor_marker_appearance_doctor";            // 0x8212B944
constexpr const char* kAppearanceFormat = "aid_misc_pinata_cursor_marker_appearance_%s";                // 0x8212B974
constexpr const char* kAppearanceCursor = "aid_misc_pinata_cursor_marker_appearance_cursor";            // 0x8212B9A0
constexpr const char* kAppearanceCursorPerimeter = "aid_misc_pinata_cursor_marker_appearance_cursorperimeter";  // 0x8212B438
constexpr const char* kUnknownClassName = "Unknown";                                                    // 0x8213F5FC

// The tool levels that show a shop's appearance: the shop cursor, the stores, the post office, the doctor and the
// tinker's crate.
constexpr int32_t kLevelShopCursor = 3;
constexpr int32_t kLevelStores = 4;
constexpr int32_t kLevelPostOffice = 5;
constexpr int32_t kLevelDoctor = 6;
constexpr int32_t kLevelCrate = 7;

// The cursor modes (cursorInst_s.wantedMode) whose cursor shows its perimeter when it cannot open tools.
constexpr int32_t kPerimeterModeFirst = kCursorModeBoundary;
constexpr int32_t kPerimeterModeLast = kCursorModeBirdsEyeZoomed;

// The player of a cursor (its player key, read as the guest's unsigned byte).
player::playerInst_s* PlayerOf(const cursorInst_s* cursor) {
  return player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
}

// The cursor's next tool set to type and level, unless that tool is already out: the tool in hand killed (with the
// explodo) and the cursor taken through mode 0, then into mode 2, which opens the next tool (inlined by the original).
void SwitchTool(cursorInst_s* cursor, int32_t type, int32_t level) {
  cursorTool_s* current = cursor->tool;
  const int32_t currentType = current != nullptr ? current->type : kCursorNoTool;
  if (type == currentType && level == (current != nullptr ? current->level : 0)) {
    return;
  }
  cursor->nextSub = level;
  cursor->nextKind = type;
  if (current != nullptr) {
    cursorToolKill(&cursor->tool, 1);
    cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
  }
  cursor_meSetCursorMode(cursor, kCursorModeOpeningTool, 0);
}

// Whether a sub type can be picked: its item owned, or the cursor is the couch cursor, or the game is just for fun.
bool SubTypeAvailable(const cursorTool_s* tool, int32_t level, uint32_t owned) {
  return ((1u << kSubTypeItems[level]) & owned) != 0 || tool->cursor->couch != 0 || player::playerInstGetJustForFunFlag() != 0;
}

}  // namespace

// cursorToolMimicTargetChange(tool, info, current, suck): the old target told it is no longer the cursor's target and
// the new one that it is, the current target's avatar taking the new one, nothing sucked. Returns 0.
uint32_t cursorToolMimicTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck) {
  if (current->avatar != nullptr) {
    cursorInst_s* cursor = tool->cursor;
    support::supportPinataMsg_Send_CursorTarget(cursor->base.scene, &current->avatar->objectInstance, cursor, 0, static_cast<uint8_t>(cursor->sessionKey));
  }
  if (info->avatar != nullptr) {
    cursorInst_s* cursor = tool->cursor;
    support::supportPinataMsg_Send_CursorTarget(cursor->base.scene, &info->avatar->objectInstance, cursor, 1, static_cast<uint8_t>(cursor->sessionKey));
  }
  *suck = 0;
  current->avatar = info->avatar;
  return 0;
}
DETIP_NATIVE(sub_822EE878, cursorToolMimicTargetChange);

// cursorToolGetDefaultAppearance(tool, avatar, appearance): the appearance asset the tool's live colour picks copied
// out.
void cursorToolGetDefaultAppearance(cursorTool_s* tool, avatarInst_s* avatar, cursorAppearance_s* appearance) {
  char name[kAppearanceNameSize];
  meCursorToolSelectLiveBasedActiveColour(tool, avatar, name);
  const auto* data = static_cast<const cursorAppearanceAsset_s*>(asset::assetManOpen(name));
  CopyAppearance(*data, appearance);
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
}
DETIP_NATIVE(sub_822EE8F8, cursorToolGetDefaultAppearance);

// cursorToolRunExplodo(tool): with a placed avatar and a marker, the explodo callout run on the marker's active token.
void cursorToolRunExplodo(cursorTool_s* tool) {
  if (tool->avatar == nullptr || tool->avatarPlaced == 0) {
    return;
  }
  cursorMarker_s* marker = tool->cursor->marker;
  if (marker == nullptr) {
    return;
  }
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  avatar::avatarCalloutExec(&token->_callout, kCalloutExplodo, nullptr, nullptr, token, token);
}
DETIP_NATIVE(sub_822EE978, cursorToolRunExplodo);

// cursorToolSwapSpadeType(tool): the spade swapped for the trick stick or back, at the player's level of it, when the
// player may use it. Returns 0 when not, else 1 (also when that tool is already out).
uint32_t cursorToolSwapSpadeType(cursorTool_s* tool) {
  const int32_t type = tool->type != kCursorToolSpade ? kCursorToolSpade : kCursorToolTrickStick;
  cursorInst_s* owner = tool->cursor;
  player::playerInst_s* player = PlayerOf(owner);
  const uint32_t any = static_cast<uint32_t>(owner->couch);
  if (player::playerGetToolIsUseable(player, type, any) == 0) {
    return 0;
  }
  const int32_t level = static_cast<int32_t>(player::playerGetToolLevel(player, type, any));
  SwitchTool(tool->cursor, type, level);
  return 1;
}
DETIP_NATIVE(sub_822EE380, cursorToolSwapSpadeType);

// cursorToolTick(tool): unless the tool is held: the cursor flagged dirty while the tool's avatar has dirty flags it
// syncs, the callout owed to the avatar run once it is in a scene, and the explodo run once (not while the tool opens).
void cursorToolTick(cursorTool_s* tool) {
  if (tool->held != 0) {
    return;
  }
  avatarInst_s* avatar = tool->avatar;
  if (avatar != nullptr && (avatar->objectInstance._netsync.actualDirtyFlags & avatar->objectInstance._netsync.updateOnDirtyFlags) != 0) {
    obj::objNetSyncInst_s& netsync = tool->cursor->base.objInstance._netsync;
    netsync.actualDirtyFlags |= kCursorDirtyTool;
  }
  if (tool->calloutOwed != 0) {
    avatarInst_s* owed = tool->avatar;
    if (owed != nullptr && owed->scene != nullptr) {
      avatar::avatarCalloutExec(&owed->_callout, kCalloutToolReady, nullptr, nullptr, owed, owed);
      tool->calloutOwed = 0;
    }
  }
  if (tool->explodoDone == 0) {
    if (tool->cursor->mode != kCursorModeOpeningTool) {
      cursorToolRunExplodo(tool);
    }
    tool->explodoDone = 1;
  }
}
DETIP_NATIVE(sub_822EE2A8, cursorToolTick);

// cursorToolKill(holder, explode): the tool the holder points at killed: its own kill, its placed avatar given the
// explodo when asked, taken out of the scene and reported gone to the button menu, the cursor's deflection cleared, and
// the tool freed.
void cursorToolKill(Ptr<cursorTool_s>* holder, uint32_t explode) {
  cursorTool_s* tool = *holder;
  tool->funcs.kill(tool, explode);
  if ((*holder)->avatar != nullptr && (*holder)->avatarPlaced != 0) {
    if (explode != 0) {
      cursorToolRunExplodo(*holder);
    }
    scene::sceneAvatarRemoveInstX((*holder)->avatar);
    scene::sceneObjMsgAvatarRemoved_s msg;
    obj::objMsgInit(&msg.head, scene::kObjMsgSceneAvatarRemoved);
    msg.scene = nullptr;
    msg.avatar = (*holder)->avatar;
    ui::uiXuiHandleManager_s* manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
    const uint32_t handle = ui::uiXuiHandleManagerGetFirstButtonMenuId(manager);
    if (handle != 0xFFFFFFFFu) {
      // Retail quirk: the button menu is not checked for null before its message handler is called.
      ui::uiButtonMenu_s* menu = ui::uiButtonMenuGetObjectFromHandle(ui::uiXuiHandleManagerGetObj(manager, handle));
      ui::uiButtonMenuMessage(menu, &msg.head);
    }
    (*holder)->avatar = nullptr;
  }
  (*holder)->cursor->deflectionFlag = 0;
  gl::glMemFree(holder->get());
  *holder = nullptr;
}
DETIP_NATIVE(sub_822EE198, cursorToolKill);

// cursorToolInit(holder, type, level, cursor, data): a tool of type and level made for the cursor into holder: its
// function table, its target mode and skin from its class and instance parameters, its avatar (for the types that have
// one) spawned below the cursor and put on the cursor's and the scene's target lists, its own init, the avatar told its
// cursor and its rumble pad, and a first position at the cursor's.
void cursorToolInit(Ptr<cursorTool_s>* holder, uint32_t type, uint32_t level, cursorInst_s* cursor, const void* data) {
  const cursorToolType_s& entry = kToolTypes[type];
  const uint32_t size = entry.getSize();
  auto* tool = static_cast<cursorTool_s*>(gl::glMemAlloc(size));
  *holder = tool;
  std::memset(tool, 0, size);
  (*holder)->type = static_cast<int32_t>(type);
  (*holder)->level = static_cast<int32_t>(level);
  (*holder)->cursor = cursor;
  (*holder)->explodoDone = util::IsLocal(cursor) ? 1 : 0;
  (*holder)->calloutOwed = 0;
  (*holder)->held = 0;
  entry.setFunctionTable(*holder);

  alignas(8) uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(entry.classParamsName, aid);
  const auto* classParams = static_cast<const cursorToolClassParamsRecord_s*>(asset::assetManOpen_821D1CD0(aid));
  (*holder)->targetMode = classParams->targetMode;
  cursorTarget_s* target = cursor->target;
  if (target != nullptr) {
    cursorTargetSetMode(target, static_cast<uint32_t>((*holder)->targetMode));
  }
  char name[kInstParamsNameSize];
  std::snprintf(name, sizeof(name), entry.instParamsFormat, kSubTypeItems[level]);
  game::gameAssetRefGetAid(name, aid);
  const auto* instParams = static_cast<const cursorToolInstParamsRecord_s*>(asset::assetManOpen_821D1CD0(aid));
  (*holder)->avatarSkin = instParams->skin;

  const int32_t tagClass = entry.avatarTagClass;
  if (tagClass == kTagClassNone) {
    (*holder)->avatarPlaced = 0;
  } else {
    const int32_t tag = support::supportPinataTagClassFirstTag(tagClass) + static_cast<int32_t>(kSubTypeItems[level]);
    const ml::mlVec pos{0.0f, kToolAvatarDepth, 0.0f};
    if (static_cast<int32_t>(type) == kCursorToolBag) {
      ui::uiSystemInstSetBagCursor(cursor);
      entity::entityAvatarPinataBagSetOpening(data != nullptr ? *static_cast<const int32_t*>(data) : 0);  // native only: an added bag
    }
    (*holder)->avatar = spawn::spawn_supportPinataCreateGeneralEx(cursor->base.scene, &pos, nullptr, tag, 0u, kToolAvatarSpawnFlags, 1.0f, 0.0f);
    entity::entityAvatarPinataBagSetOpening(0);
    if (target != nullptr) {
      cursorTargetToolListAddAvatar(target, (*holder)->avatar);
    }
    cursorTargetListAddAvatarToHead(util::SceneCursors(cursor->base.scene)->ignoreLists[0], (*holder)->avatar, cursor);
    (*holder)->avatarPlaced = 1;
    (*holder)->calloutOwed = 1;
  }

  cursorTool_s* own = *holder;
  own->funcs.init(own, classParams, instParams, data);
  avatarInst_s* avatar = (*holder)->avatar;
  if (avatar != nullptr) {
    uint32_t& properties = avatar->objectInstance._netsync.properties;
    properties = util::IsLocal(cursor) ? (properties & ~kPropertyOwnedRemotely) : (properties | kPropertyOwnedRemotely);
    avatarInst_s* toolAvatar = (*holder)->avatar;
    cursorToolMsgSetCursor_s msg;
    obj::objMsgInit(&msg.head, kCursorToolMsgSetCursor);
    msg.cursor = cursor;
    obj::objInstSendMsg(&toolAvatar->objectInstance, &msg.head);
    if (util::IsLocal(cursor)) {
      (*holder)->avatar->_callout.padPort = pad::padInfoGetPadIndex(cursor->controls->pad);
    }
    cursorTool_s* now = *holder;
    support::supportPinataMsg_Send_CursorHasNewTargetEx(now->cursor, now->avatar.get(), nullptr, static_cast<uint32_t>(now->avatarSkin), kSceneTypeAny);
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(classParams));
  asset::assetManCloseUnitX(asset::meFindUnitByData(instParams));

  const ml::mlVec position = cursor->position;
  const ml::mlRot_s rotation = cursor->rotation;
  const ml::mlVec offset = cursor->offset;
  const ml::mlRot_s offsetRot = cursor->offsetRot;
  cursorTool_s* placed = *holder;
  placed->funcs.setPosRot(placed, &position, &rotation, &offset, &offsetRot);
  if (target != nullptr) {
    cursorToolBagTickTargets(target);
  }
}
DETIP_NATIVE(sub_822EDD88, cursorToolInit);

// cursorTool_meCycleSpadeAndTrickStickTools(tool): outside a sub garden, the next of the tools the button cycles: from
// the watering can to the first bag, from it to the second, from that back to the watering can (at the player's level
// plus 10), each only when usable; up to two steps are tried. Returns 1 when a tool was picked, else 0. Natively a bag
// the More Bags setting adds goes on to the watering can too (the original has no such bag outside a sub garden).
uint32_t cursorTool_meCycleSpadeAndTrickStickTools(cursorTool_s* tool) {
  if (support::supportSceneIsThisASubGardenScene(tool->cursor->base.scene) != 0) {
    return 0;
  }
  int32_t type = tool->type;
  int32_t level = tool->level;
  int32_t newType = kCursorNoTool;
  int32_t newLevel = kNoLevel;
  for (uint32_t step = 0; step < 2 && newType == kCursorNoTool; ++step) {
    int32_t nextType = kCursorNoTool;
    int32_t nextLevel = kNoLevel;
    if (type == kCursorToolWateringCan || (type == kCursorToolBag && level == kBagFirst)) {
      nextLevel = type == kCursorToolWateringCan ? kBagFirst : kBagSecond;
      nextType = kCursorToolBag;
      player::playerInst_s* host = player::playerMainGetHost();
      if (host != nullptr && player::playerGetBagIsUseable(host, nextLevel) != 0) {
        newType = kCursorToolBag;
        newLevel = nextLevel;
      }
    } else if (type == kCursorToolBag && (level == kBagSecond || level == kBagThird)) {
      cursorInst_s* cursor = tool->cursor;
      player::playerInst_s* player = PlayerOf(cursor);
      nextType = kCursorToolWateringCan;
      nextLevel = static_cast<int32_t>(player::playerProfileGetToolIsUseable(player->profile, player, static_cast<uint32_t>(cursor->couch), 0) + kWateringCanLevelBase);
      if (player::playerGetToolIsUseable(player, kCursorToolWateringCan, 0) != 0) {
        newType = kCursorToolWateringCan;
        newLevel = nextLevel;
      }
    }
    type = nextType;
    level = nextLevel;
  }
  if (!(newType < kCursorNoTool)) {
    return 0;
  }
  SwitchTool(tool->cursor, newType, newLevel);
  return 1;
}
DETIP_NATIVE(sub_822EE478, cursorTool_meCycleSpadeAndTrickStickTools);

// cursorToolCycleSubType(tool): the next sub type after the tool's whose item the current player or the host owns,
// wrapping round from the last (25) to 22; the couch cursor and a just for fun game take any. The cursor is flagged
// dirty and the tool switched to it. Returns 1 when one was found, else 0.
uint32_t cursorToolCycleSubType(cursorTool_s* tool) {
  player::playerInst_s* host = player::playerMainGetHost();
  uint32_t owned = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatOwnedItems, player::playerInstGetCurrentPlayer());
  if (host != nullptr) {
    owned |= support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatOwnedItems, host);
  }
  const int32_t current = tool->level;
  int32_t found = -1;
  for (int32_t level = current + 1; level < kSubTypeEnd; ++level) {
    if (SubTypeAvailable(tool, level, owned)) {
      found = level;
      break;
    }
  }
  if (found < 0 && current > kSubTypeWrap) {
    for (int32_t level = kSubTypeWrap; level < current; ++level) {
      if (SubTypeAvailable(tool, level, owned)) {
        found = level;
        break;
      }
    }
  }
  if (found < 0) {
    return 0;
  }
  obj::objNetSyncInst_s& netsync = tool->cursor->base.objInstance._netsync;
  netsync.actualDirtyFlags |= kCursorDirtyTool;
  SwitchTool(tool->cursor, tool->type, found);
  return 1;
}
DETIP_NATIVE(sub_822EE610, cursorToolCycleSubType);

// meCursorToolSelectLiveBasedActiveColour(tool, avatar, name): the name of the appearance asset the tool shows: a shop's
// for tool levels 3 to 6, the tinker's ticket of the marker's crate for 7, else the target avatar's by its class (for the
// tool classes), else the cursor's perimeter (a cursor that cannot open tools in modes 6 and 7) or the cursor's.
void meCursorToolSelectLiveBasedActiveColour(cursorTool_s* tool, avatarInst_s* avatar, char* name) {
  const char* source = nullptr;
  switch (tool->level) {
    case kLevelShopCursor:
      source = kAppearanceShopCursor;
      break;
    case kLevelStores:
      source = kAppearanceStores;
      break;
    case kLevelPostOffice:
      source = kAppearancePostOffice;
      break;
    case kLevelDoctor:
      source = kAppearanceDoctor;
      break;
    case kLevelCrate:
      source = ui::uiGameShopTinkerGetTicketAppearance(cursorMarkerGetGiftExtra(tool->cursor->marker));
      break;
    default: {
      if (avatar != nullptr) {
        const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
        switch (tagClass) {
          case kTagClassPacket:
          case kTagClassSpade:
          case kTagClassWateringCan:
          case kTagClassBag:
          case kTagClassTrickStick:
            // Retail quirk: the class of none is tested here, where it never is. The names are the inline class names,
            // which start up lowers.
            if (tagClass == kTagClassNone) {
              asset::assetIdPrintf(name, kAppearanceFormat, kUnknownClassName);
            } else {
              asset::assetIdPrintf(name, kAppearanceFormat, support::supportPinataTagClassGetTables()->inlineNames[tagClass]);
            }
            return;
          default:
            break;
        }
      }
      cursorInst_s* cursor = tool->cursor;
      const int32_t mode = cursor->wantedMode;
      const bool perimeter = cursorInstCanOpenTools(cursor) == 0 && mode >= kPerimeterModeFirst && mode <= kPerimeterModeLast;
      source = perimeter ? kAppearanceCursorPerimeter : kAppearanceCursor;
      break;
    }
  }
  libcmt::strncpy_s(name, kAppearanceNameSize, source, kAppearanceNameSize - 1);
  cursorColoursAppearancePicked(name);  // native only: the player's cursor colours
}
DETIP_NATIVE(sub_822EE9E0, meCursorToolSelectLiveBasedActiveColour);

}  // namespace detip::native::cursor
