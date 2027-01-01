// entity_scenecontrol_pinata_subgarden, native: the pinata sub garden scene controller: the scene cursor's footprint
// in the A* data, the sub garden's cursors set up on entering, the main garden's couch cursor kept and restored on
// leaving, and the traps let go of an avatar taken out of the sub garden.

#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/traps_manager/traps_manager.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataSubGardenInst_s;

// The cursors of the scene's ui game block (the pinata workspace +2280): slot 0 the scene's cursor (+20), slot 1 its
// couch cursor (+24).
constexpr uint32_t kCursorMain = 0;
constexpr uint32_t kCursorCouch = 1;

// The create kind and part of a couch cursor spawned for a joining player.
constexpr uint32_t kCreateKind = 8;
constexpr uint32_t kCreatePart = 60;

// A cursor of a scene's ui game block, null without a scene. (The original guards the block's address, never 0; a
// scene without its pinata workspace reads as no cursor here.)
cursor::cursorInst_s* SceneCursor(const app::appScene_s* scene, uint32_t slot) {
  if (scene == nullptr) {
    return nullptr;
  }
  const scene::sceneMainPinataWorkspace_s* pinata = app::appSceneGetPinata(scene);
  if (pinata == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetUiGameCursor(pinata, slot);
}

// The active scene's cursor of that slot (the scene of the app's unit with id 1), null when there is none.
cursor::cursorInst_s* ActiveSceneCursor(uint32_t slot) {
  return SceneCursor(app::appSceneGetSceneById(1), slot);
}

// A cursor's turbo mode set to `turbo` and its marker's two wedges spun by its turbo scale (1 without turbo; the
// wedge's ring spin multiplier, +4212, written inline as the cursor's own messages write it).
void SetCursorTurbo(cursor::cursorInst_s* cursor, uint32_t turbo) {
  *cursor::cursorInstTurbo(cursor) = turbo;
  const float second = turbo != 0 ? cursor::cursorInstGetTurboScale(cursor) : 1.0f;
  const float first = turbo != 0 ? cursor::cursorInstGetTurboScale(cursor) : 1.0f;
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  avatar::avatarInst_s* const secondWedge = cursor::cursorMarkerGetWedge(marker, 1);
  entity::CursorAvatarOf(cursor::cursorMarkerGetWedge(marker, 0))->rot.multiplier = first;
  entity::CursorAvatarOf(secondWedge)->rot.multiplier = second;
}

// A cursor taking the turbo mode and camera of `from`.
void CopyCursorState(cursor::cursorInst_s* cursor, cursor::cursorInst_s* from) {
  SetCursorTurbo(cursor, *cursor::cursorInstTurbo(from));
  *cursor::cursorInstCamera(cursor) = *cursor::cursorInstCamera(from);
}

// meGetSize(sizeInfo): an instance and its parameters (216 and 208 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_8240D210, meGetSize);

// meInstConstruct(inst): the sub garden's seven words cleared. Always 1.
int32_t meInstConstruct(Inst* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->aStarNode = 0;
  inst->aStarList = nullptr;
  inst->aStarRegistered = 0;
  inst->setUpCursor = 0;
  inst->mainCursorTaken = 0;
  inst->cursorReady = 0;
  inst->cursorSetUp = 0;
  return 1;
}
DETIP_NATIVE(sub_8240D2C8, meInstConstruct);

// meInstDestruct(inst): the footprint list destructed and freed.
void meInstDestruct(Inst* inst) {
  astar::aStarNodeList_s* const list = inst->aStarList;
  if (list == nullptr) {
    return;
  }
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
  inst->aStarList = nullptr;
  inst->aStarRegistered = 0;
}
DETIP_NATIVE(sub_8240D2F8, meInstDestruct);

// entitySceneControlPinataSubGarden_meInstTick(inst): until the cursors are set up their sub garden state and the
// footprint are set; the controller's clock steps on.
void meInstTick(Inst* inst) {
  if (inst->cursorSetUp == 0) {
    entitySceneControlPinataSubGarden_meSetSubGardenCursorInitialState(inst);
    entitySceneControlPinataSubGarden_meAlterCursorAStarAffect(inst);
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_8240DD00, meInstTick);

}  // namespace

// entitySceneControlPinataSubGardenClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own. Its message handler (sub_8240D358) was not decompiled in stage 1.
obj::objFunc_s* entitySceneControlPinataSubGardenClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataSubGarden_meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = NullDraw;
    funcs.unknown_B4 = NullTick;
  });
}
DETIP_NATIVE(sub_8240D228, entitySceneControlPinataSubGardenClassFuncGet);

// entitySceneControlPinataSubGarden_meAlterCursorAStarAffect(inst): the scene cursor's footprint in the A* data (the
// nodes nearest its position and the eight points 16 around it) registered as occupied, again whenever the cursor
// moves to another node, its A* data changes or it picks something up (then it is only unregistered).
void entitySceneControlPinataSubGarden_meAlterCursorAStarAffect(Inst* inst) {
  // The footprint: nine offsets (0x82132D90), scaled by 16 (0x8200843C).
  static constexpr ml::mlVec kFootprint[9] = {{0.0f, 0.0f, 0.0f}, {-0.5f, 0.0f, -0.5f}, {0.5f, 0.0f, -0.5f}, {-0.5f, 0.0f, 0.5f}, {0.5f, 0.0f, 0.5f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
  constexpr float kFootprintScale = 16.0f;
  constexpr int32_t kAStarLayer = 1;
  app::appScene_s* const scene = inst->base.scene;
  cursor::cursorInst_s* const cursor = SceneCursor(scene, kCursorMain);
  const ml::mlVec* const pos = cursor::cursorInstGetPos(cursor);
  avatar::avatarInst_s* pickingUp = nullptr;
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  if (marker != nullptr) {
    auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(cursor::cursorMarkerGetActiveToken(marker)->_teamData.get());
    if (juice != nullptr) {
      pickingUp = pinatajuice::pinatajuiceGetPickingUp(juice);
    }
  }
  astar::aStarData_s* const aStar = app::appSceneGetAStarData(scene);
  int32_t node = 0;
  astar::aStarDataPPGetClosestNodeToPosition(aStar, pos, &node);
  if (inst->aStarNode == node && inst->aStarRegistered != 0 && pickingUp == nullptr) {
    const cursor::cursorAStarData_s* const data = cursor::cursorInstGetAStarData(cursor);
    if (data != nullptr && cursor::cursorAStarDataGetChanged(data) == 0) {
      return;
    }
  }
  if (inst->aStarRegistered != 0) {
    scene::sceneAStarListUnregister(inst->aStarList, kAStarLayer);
    astar::aStarNodeList_s* const list = inst->aStarList;
    list->nodeList.listSize = 0;
    list->nodeList.top = list->nodeList.base.get();
    inst->aStarRegistered = 0;
  }
  if (pickingUp != nullptr) {
    return;
  }
  if (inst->aStarList == nullptr) {
    auto* const list = static_cast<astar::aStarNodeList_s*>(gl::glMemAlloc(sizeof(astar::aStarNodeList_s)));
    ds::dsList2ConstructX(&list->nodeList, 2, 9, 0);
    list->data = aStar;
    inst->aStarList = list;
  }
  int32_t nodes[9];
  ml::mlVec points[9];
  for (uint32_t i = 0; i < 9; ++i) {
    ml::mlVec& point = points[i];
    const ml::mlVec& offset = kFootprint[i];
    point = offset * kFootprintScale + *pos;
    astar::aStarDataPPGetClosestNodeToPosition(aStar, &point, &nodes[i]);
    ds::dsList2_s* const list = &inst->aStarList->nodeList;
    const int32_t pointNode = nodes[i];
    if (list->top.get() == list->max.get()) {
      ds::meRealloc(list, list->allocSize);
    }
    uint8_t* const block = list->top;
    list->listSize = static_cast<uint16_t>(list->listSize + 1);
    list->top = block + list->blockSize;
    *reinterpret_cast<uint16_t*>(block) = static_cast<uint16_t>((static_cast<uint32_t>(pointNode) << 1) & 0xFFFEu);
  }
  scene::sceneAStarListRegister(inst->aStarList, kAStarLayer);
  inst->aStarNode = node;
  inst->aStarRegistered = 1;
}
DETIP_NATIVE(sub_8240DD80, entitySceneControlPinataSubGarden_meAlterCursorAStarAffect);

// entitySceneControlPinataSubGarden_meSetSubGardenCursorInitialState(inst): the sub garden's cursor set up once:
// marked (counting its marks), moved out of the sub garden's entrance and given the main garden cursor's turbo mode
// and camera. The main garden's couch cursor is spawned here once (or marked missing), and once there is one with a
// marker it is moved out of the sub garden too and given the main garden's turbo mode.
void entitySceneControlPinataSubGarden_meSetSubGardenCursorInitialState(Inst* inst) {
  if (inst->setUpCursor != 0) {
    cursor::cursorInst_s* const cursor = SceneCursor(inst->base.scene, kCursorMain);
    if (cursor != nullptr) {
      if (*cursor::cursorInstSubGardenMarked(cursor) == 0) {
        const uint32_t count = *cursor::cursorInstSubGardenMarkCount(cursor);
        *cursor::cursorInstSubGardenMarked(cursor) = 1;
        *cursor::cursorInstSubGardenMarkCount(cursor) = count + 1;
      }
      if (cursor::cursorInstGetMarker(cursor) != nullptr) {
        support::supportPinataCursorMoveCursorOutOfSubGarden(cursor);
        CopyCursorState(cursor, ActiveSceneCursor(kCursorMain));
        inst->setUpCursor = 0;
      }
    }
  } else if (inst->mainCursorTaken == 0) {
    cursor::cursorInst_s* const couch = ActiveSceneCursor(kCursorCouch);
    if (couch == nullptr) {
      inst->cursorReady = 1;
    } else {
      cursor::cursorInstCreateForJoiningPlayer(inst->base.scene, static_cast<uint8_t>(cursor::cursorInstGetUser(couch)), cursor::cursorInstGetBox(couch), *cursor::cursorInstKey(couch), kCreateKind, kCreatePart, 0, 1, 1, 0);
    }
    inst->mainCursorTaken = 1;
  }
  if (inst->cursorReady != 0) {
    return;
  }
  cursor::cursorInst_s* const couch = SceneCursor(inst->base.scene, kCursorCouch);
  if (couch == nullptr || cursor::cursorInstGetMarker(couch) == nullptr || cursor::cursorInstGetPlayer(couch) == nullptr) {
    return;
  }
  cursor::cursorInst_s* const mainCouch = ActiveSceneCursor(kCursorCouch);
  support::supportPinataCursorMoveCursorOutOfSubGarden(couch);
  SetCursorTurbo(couch, *cursor::cursorInstTurbo(mainCouch));
  inst->cursorReady = 1;
}
DETIP_NATIVE(sub_8240DF90, entitySceneControlPinataSubGarden_meSetSubGardenCursorInitialState);

// entitySceneControlPinataSubGarden_meSetMainGardenCursorReturnState(inst): the main garden's cursor given the sub
// garden cursor's turbo mode and camera and turned toward its position; the sub garden's couch cursor kept to restore
// later, or nothing kept without one.
void entitySceneControlPinataSubGarden_meSetMainGardenCursorReturnState(Inst* inst) {
  cursor::cursorInst_s* const mainCursor = ActiveSceneCursor(kCursorMain);
  cursor::cursorInst_s* const subCursor = SceneCursor(inst->base.scene, kCursorMain);
  CopyCursorState(mainCursor, subCursor);
  support::meSetCursorCameraTowards(mainCursor, cursor::cursorInstGetPos(mainCursor));
  cursor::cursorInst_s* const couch = SceneCursor(inst->base.scene, kCursorCouch);
  if (couch == nullptr) {
    inst->kept = 0;
    return;
  }
  inst->keptUser = static_cast<int32_t>(cursor::cursorInstGetUser(couch));
  inst->keptBox = cursor::cursorInstGetBox(couch);
  inst->keptTurbo = *cursor::cursorInstTurbo(couch);
  inst->keptKind = kCreateKind;
  inst->keptPart = kCreatePart;
  inst->keptKey = *cursor::cursorInstKey(couch);
  inst->kept = 1;
}
DETIP_NATIVE(sub_8240E238, entitySceneControlPinataSubGarden_meSetMainGardenCursorReturnState);

// entitySceneControlPinataSubGarden_meYoinkAvatar(avatar): an avatar taken out of the sub garden let go of the traps:
// a plain animal (tag class 0) is no longer a trap's catch; a trap (43, not a decoy, its juice not owned) is taken out
// of the traps list with its bait and its diggable ground marked; bait is taken out of its trap, and a client tells
// the host.
void entitySceneControlPinataSubGarden_meYoinkAvatar(avatar::avatarInst_s* avatar) {
  constexpr int32_t kModeTrap = 43;
  ds::dsList2_s* const traps = traps::trapsManagerGetTraps();
  const int32_t mode = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (mode == 0) {
    uint8_t* const top = traps->top;
    for (uint8_t* entry = traps->base; entry < top; entry += traps->blockSize) {
      auto* const trap = reinterpret_cast<traps::trapData_s*>(entry);
      if (trap->animal == avatar) {
        trap->animal = nullptr;
        return;
      }
    }
    return;
  }
  if (mode == kModeTrap) {
    if (support::supportPinataObjIsDecoy(avatar) != 0) {
      return;
    }
    const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
    if (juice == nullptr || juice->owner != 0) {
      return;
    }
    traps::trapData_s* found = nullptr;
    uint8_t* const top = traps->top;
    for (uint8_t* entry = traps->base; entry < top; entry += traps->blockSize) {
      auto* const trap = reinterpret_cast<traps::trapData_s*>(entry);
      if (trap->avatar == avatar) {
        found = trap;
        break;
      }
    }
    // The original goes on with a null trap when the avatar has none in the list; a trap avatar always has one.
    if (found == nullptr) {
      return;
    }
    traps::trapsManagerBaitRemovedFromScene(found);
    if (found->avatar != nullptr) {
      traps::meMarkDiggableUnderTrap(found);
    }
    ds::dsList2RemoveBlock(traps, found);
    return;
  }
  if (support::supportPinataTagIsBait(avatar->_pinata.tag) == 0) {
    return;
  }
  uint8_t* const top = traps->top;
  for (uint8_t* entry = traps->base; entry < top; entry += traps->blockSize) {
    auto* const trap = reinterpret_cast<traps::trapData_s*>(entry);
    if (trap->bait == avatar) {
      if (IsClient()) {
        traps::trapsManagerNetSendBaitRemoved(trap->avatar, nullptr);
      }
      traps::trapsManagerBaitRemovedFromScene(trap);
      return;
    }
  }
}
DETIP_NATIVE(sub_8240E3B8, entitySceneControlPinataSubGarden_meYoinkAvatar);

// entitySceneControlPinataSubGarden_meRestoreMainGardenCursor(inst): the main garden's couch cursor kept on entering
// restored: spawned again from what was kept when it is gone, else given its key back (its wedge colours redone when
// the key changed) and moved to the sub garden's exit; then its turbo mode. The sub garden's cookie cutter cursor is
// removed either way.
void entitySceneControlPinataSubGarden_meRestoreMainGardenCursor(Inst* inst) {
  if (inst->kept != 0) {
    app::appScene_s* const scene = app::appSceneGetSceneById(1);
    cursor::cursorInst_s* cursor = SceneCursor(scene, kCursorCouch);
    if (cursor == nullptr) {
      cursor = cursor::cursorInstCreateForJoiningPlayer(scene, static_cast<uint8_t>(static_cast<uint32_t>(inst->keptUser) & 0xFFu), inst->keptBox, inst->keptKey, inst->keptKind, inst->keptPart, 0, 1, 0, 1);
    } else {
      const uint32_t key = inst->keptKey;
      const uint32_t oldKey = *cursor::cursorInstKey(cursor);
      *cursor::cursorInstKey(cursor) = key;
      if (oldKey != key) {
        constexpr int32_t kMarkerCarrying = 4;
        cursor::cursorCookieCutterAppearance_s appearance[2];
        cursor::cursorCookieCutterFillAppearance(cursor, appearance);
        cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
        entity::entityAvatarPinataCursorSetWedgeColours(cursor::cursorMarkerGetWedge(marker, 0), &appearance[0], marker->mode == kMarkerCarrying ? 1u : 0u);
        entity::entityAvatarPinataCursorSetWedgeColours(cursor::cursorMarkerGetWedge(marker, 1), &appearance[1], marker->mode == kMarkerCarrying ? 1u : 0u);
      }
      ml::mlVec pos;
      support::meGetSubGardenExitPos(cursor, &pos, 0, 1);
      cursor::cursorInstSetPosAndRot(cursor, &pos, nullptr, 0);
    }
    SetCursorTurbo(cursor, inst->keptTurbo);
  }
  cursor::cursorCookieCutterRemoveSceneCursor(inst->base.scene);
}
DETIP_NATIVE(sub_8240E530, entitySceneControlPinataSubGarden_meRestoreMainGardenCursor);

// The class's getter handed to the class table (native only, unmarked).
void entitySceneControlPinataSubGardenInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataSubGarden, entitySceneControlPinataSubGardenClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
