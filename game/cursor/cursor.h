#pragma once

// cursor, native (stage 2): the functions of a player's cursor (stage 1 game/cursor, the marker aside), so other
// native modules call them directly. Each file's functions are grouped under its name; the native versions are in the
// files of the same names in this folder. The other parts declare their own in headers beside them: cursor_area.h,
// cursor_camera.h, cursor_controls.h, cursor_cookiecutter.h, cursor_couchsocial.h, cursor_netsync.h,
// cursor_surfacemonitor.h, cursor_access.h (the field accessors other modules declared before the cursor was native)
// and cursor_tool/cursor_tool_<tool>.h.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::obj {

struct objFunc_s;
struct objMsg_s;
struct objSizeInfo_s;

}  // namespace detip::native::obj

namespace detip::native::scene {

struct scenePartitionInst_s;
struct sceneControlObjFunc_s;

}  // namespace detip::native::scene

namespace detip::native::cursor {

// cursor_target/cursor_target_list.cpp
void cursorTargetList_meRemoveNode(Ptr<cursorTargetListNode_s>* node);
void cursorTargetListClear(cursorTargetList_s* list);
void meInitTargetListNode(cursorTargetListNode_s** out, avatar::avatarInst_s* avatar, cursorInst_s* owner, const ml::mlVec* position, float distance, float priority, uint32_t isFixed);
uint32_t cursorTargetList_meCanAvatarBeAdded(cursorTargetList_s* list);
uint32_t cursorTargetListAddAvatarToHead(cursorTargetList_s* list, avatar::avatarInst_s* avatar, cursorInst_s* owner);
uint32_t cursorTargetListAddAvatarToTail(cursorTargetList_s* list, avatar::avatarInst_s* avatar, cursorInst_s* owner, const ml::mlVec* position);
uint32_t cursorTargetListInsertAvatar(cursorTargetList_s* list, avatar::avatarInst_s* avatar, cursorInst_s* owner, const ml::mlVec* position, float distance, float priority);
uint32_t cursorTargetListRemoveAvatarIfInList(cursorTargetList_s* list, avatar::avatarInst_s* avatar);

// cursor_main.cpp
uint32_t cursorMainRemoveAvatarFromIgnoreList(cursorMain_s* cursors, avatar::avatarInst_s* avatar);
uint32_t cursorMainIsAvatarInIgnoreList(cursorMain_s* cursors, avatar::avatarInst_s* avatar, uint32_t second);
cursorInst_s* cursorMainGetDefaultCursor(cursorMain_s* cursors);
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);
cursorInst_s* cursorMainGetCursorDirectingActor(avatar::avatarInst_s* actor);
uint32_t cursorOpenTool(cursorInst_s* cursor, uint32_t type);
void cursorMainCarryNewRemoteItem(uint8_t key, avatar::avatarInst_s* avatar, uint32_t mode, app::appScene_s* scene);

// cursor_target.cpp
void cursorTargetToolListAddAvatar(cursorTarget_s* target, avatar::avatarInst_s* avatar);
void cursorTargetToolListClear(cursorTarget_s* target);
float cursorTarget_meGetAvatarDistanceFromTarget(cursorTarget_s* target, avatar::avatarInst_s* avatar, ml::mlVec* pos);
uint32_t cursorTargetGetTargetInfo(cursorTarget_s* target, cursorTargetInfo_s* info);
uint32_t cursorTargetSetMode(cursorTarget_s* target, uint32_t mode);
uint32_t cursorTargetHandleSystemAvatarRemove(cursorTarget_s* target, avatar::avatarInst_s* avatar);
uint32_t cursorTargetHandleSystemAvatarExchange(cursorTarget_s* target, avatar::avatarInst_s* old, avatar::avatarInst_s* replacement);
void cursorTargetInit(Ptr<cursorTarget_s>* holder, cursorInst_s* cursor, const char* params);
void cursorTargetReset(cursorTarget_s* target);
void meRePointSuperTargetOTron5000(cursorTarget_s* targets);
uint32_t cursorTarget_meTickClampToNearest(cursorTarget_s* targets, uint32_t clamp);
void cursorTarget_meDoToolHitTests(cursorTarget_s* targets);
int32_t cursorTarget_mePartitionIteratorCallback(scene::scenePartitionInst_s* entry, void* context);
uint32_t cursorTargetTick(cursorTarget_s* targets);
void cursorTarget_meFindClosestAvatars(cursorTarget_s* targets);
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force);

// cursor_inst.cpp (the first part; cursor_inst_move.cpp, cursor_inst_tick.cpp and cursor_inst_message.cpp hold the
// rest of stage 1's cursor_inst.cpp)
void cursorInstall();  // native only: the cursor class's getter put on the object factory (def id 113)
void cursor_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* cursorClassFuncGet();
void cursorClassFuncInit(scene::sceneControlObjFunc_s* funcs);
void cursorInstInitParts(cursorInst_s* cursor, app::appScene_s* scene);
uint32_t meIsDefaultCursorOpen(cursorInst_s* cursor);
void meSetBoundaryMode(cursorInst_s* cursor, uint32_t mode);
uint32_t cursorInstCanOpenTools(cursorInst_s* cursor);
void cursorInstSetControlType(cursorInst_s* cursor, uint32_t type);
uint32_t cursorInstDonHeadCam(cursorInst_s* cursor);
void cursorInstStopTalkingToTarget(cursorInst_s* cursor);
void cursorInstAttachToAvatar(cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void cursorInstCloseTool(cursorInst_s* cursor);
void cursorInstSetHelp(cursorInst_s* cursor, uint32_t help);
void cursorInstSetToolAbility(cursorInst_s* cursor, uint32_t value);
void meSetAvatarInterfaceAction(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t group, uint32_t action, uint32_t slot);
void meRestoreAvatarInterfaceAction(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t group);
void cursorInstRunCallout(cursorInst_s* cursor, avatar::avatarInst_s* actor, uint32_t callout, avatar::avatarInst_s* other);
void cursorInstAvatarRemoved(cursorMain_s* workspace, cursorInst_s* cursor);
uint32_t cursorInstIsIdle(cursorInst_s* cursor);
uint32_t cursorInstToggleBirdsEyeMode(cursorInst_s* cursor, uint32_t a);
void cursorInstSetBaitAction(cursorInst_s* cursor, uint32_t enable);
void cursorInstSetBaitCarryActions(cursorInst_s* cursor, uint32_t overTrap);
void cursor_meClipVec(cursorInst_s* cursor, ml::mlVec* vec, float limit, uint32_t track, float* outX, float* outZ);
float cursorInstGetGardenLimit(cursorInst_s* cursor, uint32_t a);
void cursorInstClampToGarden(cursorInst_s* cursor, uint32_t a);
uint32_t cursor_meClampToGardenAttached(cursorInst_s* cursor);
void meCorrectPos(cursorInst_s* cursor, ml::mlVec* pos, uint32_t useBackground);
void meTickOffset(cursorInst_s* cursor);
uint32_t cursorInstIsBusy(cursorInst_s* cursor);
uint32_t cursor_meTargetChangeFunc(cursorInst_s* cursor, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t force, uint32_t removing);
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size);
void cursorInstSetOwner(cursorInst_s* cursor, app::appScene_s* scene, uint32_t key);
uint32_t cursorInstCalculateMovementFromStick(cursorInst_s* cursor, float x, float y, ml::mlVec2* move);
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);
void meLoadLevelBasedToolBundle(cursorInst_s* cursor, uint32_t kind);
void meLookAtTick(cursorInst_s* cursor);
void meAlterPickedUpAvatarActionsOnTarget(cursorInst_s* cursor, uint32_t on);
void cursorInstSetController(cursorInst_s* cursor, uint32_t controller);
uint32_t cursor_meHotSwapTool(cursorInst_s* cursor, uint32_t kind, uint32_t sub);
void cursor_meTickToolOpeningClosing(cursorInst_s* cursor);
void cursor_meSetAppearanceForTarget(cursorInst_s* cursor, avatar::avatarInst_s* target);
void cursor_meInstDraw(cursorInst_s* cursor, uint32_t pass);
uint32_t cursor_meInstConstruct(cursorInst_s* cursor, const cursorParams_s* params);
void cursorInstHandBack(cursorInst_s* cursor, cursorInst_s* main);
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t clamp);
void meTickMovement(cursorInst_s* cursor);
void cursorInstLoadLevelBasedToolBundles(cursorInst_s* cursor, uint32_t kind);
void cursorInstTickMenus(cursorInst_s* cursor);
void cursor_meInstDestruct(cursorInst_s* cursor);
void cursor_meMoveTowardsDestination(cursorInst_s* cursor, uint32_t moved);
void cursor_meInstMessage(cursorInst_s* cursor, obj::objMsg_s* msg);
uint32_t cursor_meUpdatePosition(cursorInst_s* cursor, ml::mlVec* out);
void cursor_meUpdateFrontendPosition(cursorInst_s* cursor);
uint32_t cursorInstEndBusy(cursorInst_s* cursor, uint32_t force);
void cursorInstUnhijackInlined(cursorInst_s* cursor);  // native only: cursorInstEndBusy's give back without the count
void cursorInstHijack(cursorInst_s* cursor, uint32_t resetTokens, uint32_t unused, uint32_t keepTarget, uint32_t quiet);
uint32_t cursorInstIsActionBlocked(cursorInst_s* cursor, cursorInst_s* source, uint32_t action, avatar::avatarInst_s* display);
void cursor_meInstTick(cursorInst_s* cursor);
void cursor_meSetCursorMode(cursorInst_s* cursor, uint32_t mode, uint32_t a);

// cursor_tool.cpp
uint32_t cursorToolMimicTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck);
void cursorToolGetDefaultAppearance(cursorTool_s* tool, avatar::avatarInst_s* avatar, cursorAppearance_s* appearance);
void cursorToolRunExplodo(cursorTool_s* tool);
uint32_t cursorToolSwapSpadeType(cursorTool_s* tool);
void cursorToolTick(cursorTool_s* tool);
void cursorToolKill(Ptr<cursorTool_s>* holder, uint32_t explode);
void cursorToolInit(Ptr<cursorTool_s>* holder, uint32_t type, uint32_t level, cursorInst_s* cursor, const void* data);
uint32_t cursorTool_meCycleSpadeAndTrickStickTools(cursorTool_s* tool);
uint32_t cursorToolCycleSubType(cursorTool_s* tool);
void meCursorToolSelectLiveBasedActiveColour(cursorTool_s* tool, avatar::avatarInst_s* avatar, char* name);

// cursor_cookiecutter.cpp
uint32_t cursorInstLocksIsLockSet(cursorInst_s* cursor, uint32_t mask);

}  // namespace detip::native::cursor
