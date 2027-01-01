// entity_avatar_pinata_cursor, native: the player's cursor as a pinata avatar: its class, its construction, what it
// targets and picks up, its effect, its projected texture, its tick, messages and save. (Its ring, wedges, draw and
// render thread state are in entity_avatar_pinata_cursor_ring.cpp.)

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor_access.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_support.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/rendermanager/rendermanager_cursor_light.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using namespace cursor_avatar;

namespace {

constexpr int32_t kDefIdCursor = 27;  // objDefId_e of the class

constexpr uint32_t kDirtyWaist = 0x10000;  // the dirty flag a new ring size sets
constexpr float kFadeNow = -1.0f;          // 0x820F5ABC
constexpr float kFxScale = std::bit_cast<float>(0x3E19999Au);  // 0x82161138: 0.15
constexpr float kFxLargestScale = 2.5f;    // 0x820E75D4 +8: the largest scale the effect is given
constexpr float kLightRadius = 40.0f;      // 0x820E6E9C
constexpr uint32_t kFxFlagKeepAlive = 8;   // fxNextGenEmitter_s.flags: the emitter is left to die out
constexpr uint32_t kChannelCursor = 4;
constexpr uint32_t kCalloutPlaced = 84;
constexpr int32_t kPointLightType = 3;
constexpr int32_t kMarkerModeInteract = 3;
constexpr uint32_t kFoodSourceMoved = 0x200000;
constexpr int32_t kModeLit = 1;
constexpr uint32_t kWedgeStartColour = 0;  // 0x820E900C: a packed colour of zero

// The abilities the cursor takes from its player.
constexpr uint32_t kPlayerAbilities[] = {207u, 208u, 209u, 211u};

constexpr uint32_t kMsgDetach = 160;
constexpr uint32_t kMsgInserted = 163;
constexpr uint32_t kMsgGetMode = 310;
constexpr uint32_t kMsgSetMode = 311;

constexpr uint32_t kNodeVec = 1014;
constexpr uint32_t kNodeColour = 1016;
constexpr uint32_t kNodeGroup = 19;
constexpr uint32_t kNodeWedge = 0xFFFFB3BCu;  // -19524 as the original passes it

// Message 160 (an avatar gone, at +4), and 310 and 311 (answered at +4 and +8).
struct AvatarMsg {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

struct ModeMsg {
  obj::objMsg_s head;
  uint32_t mode;
  uint32_t handled;
};

// A group of fields saved as a structure of its own whose end is not checked: only a failed begin fails it.
template <typename Group, typename Body>
void SerialiseGroup(serialise::serialiseStream_s* stream, Group* group, const char* name, uint32_t nodeType, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, group, name, nodeType, 0u) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, group, static_cast<uint32_t>(sizeof(Group)));
}

// One of a wedge's two looks: colour, alpha, height. Its end is not checked.
void SerialiseWedgeLook(serialise::serialiseStream_s* stream, entityAvatarPinataCursorWedgeLook_s* look, const char* name) {
  using namespace serialise;
  SerialiseGroup(stream, look, name, kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataCursorWedgeLook_s)));
    RWStructure(stream, &look->colour, "colour", kNodeColour, 1u, ml::mlColour_Serialise);
    RWFloat(stream, &look->alpha, "alpha");
    RWFloat(stream, &look->height, "height");
  });
}

void Tick(avatarInst_s* inst) {
  entityAvatarPinataCursor_meInstTick(inst);
}

}  // namespace

// entityAvatarPinataCursor_meGetSize(sizeInfo): a cursor's instance and parameter sizes (4272 and 616 bytes on the
// guest).
void entityAvatarPinataCursor_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataCursorInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_8232FA50, entityAvatarPinataCursor_meGetSize);

// entityAvatarPinataCursorClassFuncGet(): the cursor's function table, the pinata avatar's with its own slots (and its
// thread state functions) over it.
obj::objFunc_s* entityAvatarPinataCursorClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataCursorInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataCursor_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataCursor_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataCursor_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataCursor_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = entityAvatarPinataCursor_meInstDraw;
    funcs->avatar.threadStateCapture = entityAvatarPinataCursor_meCursorThreadStateCapture;
    funcs->avatar.threadStateSize = entityAvatarPinataCursor_meCursorThreadStateSize;
  });
}
DETIP_NATIVE(sub_8232FA68, entityAvatarPinataCursorClassFuncGet);

// entityAvatarPinataCursor_meStopFx(cursor): the cursor's effect faded out at once (in a scene) and its sound released.
void entityAvatarPinataCursor_meStopFx(avatarInst_s* cursor) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(cursor);
  app::appScene_s* scene = cursor->scene;
  if (part->fx.handle != -1) {
    if (scene == nullptr) {
      return;
    }
    fx::fxNextGenEmitter_s* unit = part->fx.emitter;
    unit->spawnPeriod = kFadeNow;
    unit->flags |= kFxFlagKeepAlive;
    part->fx.handle = -1;
    part->fx.emitter = nullptr;
  }
  if (scene == nullptr) {
    return;
  }
  scene::sceneSfxUnit_s* sfx = &cursor->_sfx.channelData[kChannelCursor].sfxUnit;
  if (scene::sceneSfxUnitIsActiveOrPending(&cursor->scene->sfx, sfx) != 0) {
    scene::sceneSfxUnitRelease(&cursor->scene->sfx, sfx);
  }
}
DETIP_NATIVE(sub_8232FCF0, entityAvatarPinataCursor_meStopFx);

// entityAvatarPinataCursor_meSetXZOfPickingUp(inst): what the cursor is picking up is moved under it.
void entityAvatarPinataCursor_meSetXZOfPickingUp(avatarInst_s* inst) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
  if (juice->pickup.pickingUp.id.id == 0) {
    return;
  }
  avatarInst_s* carried = pinatajuice::pinatajuiceGetPickingUp(juice);
  if (carried == nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  support::supportPinataMsg_Send_SetXZ(carried, &pos, nullptr);
  avatar::avatarMtxBuild(carried);
}
DETIP_NATIVE(sub_823301A0, entityAvatarPinataCursor_meSetXZOfPickingUp);

// entityAvatarPinataCursor_meGetTargetWaistSize(inst, set): the size the cursor's ring wants: the interact radius of its
// target (or of what it picks up) when both are in a scene, else its default; with set it takes it at once.
void entityAvatarPinataCursor_meGetTargetWaistSize(avatarInst_s* inst, uint32_t set) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  avatarInst_s* target = nullptr;
  if (part->size.smartSize != 0) {
    target = part->target.inst;
    if (target == nullptr) {
      avatarInst_s* carried = pinatajuice::pinatajuiceGetPickingUp(pinatajuice::JuiceOf(inst));
      if (carried != nullptr && carried->scene != nullptr) {
        target = carried;
      }
    } else if (target->scene == nullptr) {
      target = nullptr;
    }
  }
  float size;
  if (target != nullptr) {
    avatar::avatarMtxBuild(target);
    const int32_t mode = cursor::cursorMarkerGetMode(cursor::cursorInstGetMarker(part->player));
    ml::mlVec pos;
    float radius = 0.0f;
    support::supportPinataAvatarGetInteractPosAndRadius(target, &pos, &radius, mode == kMarkerModeInteract ? 1u : 0u);
    size = radius;
  } else {
    size = part->size.defaultSize;
  }
  part->size.target = size;
  if (set != 0) {
    part->size.current = size;
    inst->objectInstance._netsync.actualDirtyFlags |= kDirtyWaist;
  }
}
DETIP_NATIVE(sub_82330218, entityAvatarPinataCursor_meGetTargetWaistSize);

// entityAvatarPinataCursorSetTarget(inst, target, kind, set): a new target (its ring size taken, with set at once), the
// effect restarted on it. Returns 0 when it was the target already, else 1.
uint32_t entityAvatarPinataCursorSetTarget(avatarInst_s* token, avatarInst_s* target, uint32_t a, uint32_t b) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(token);
  if (target == part->target.inst.get()) {
    return 0;
  }
  part->target.inst = target;
  part->target.owner = a;
  entityAvatarPinataCursor_meGetTargetWaistSize(token, b);
  entityAvatarPinataCursor_meStopFx(token);
  if (part->target.inst != nullptr) {
    entityAvatarPinataCursor_meStartFx(token);
  }
  return 1;
}
DETIP_NATIVE(sub_823302D8, entityAvatarPinataCursorSetTarget);

// entityAvatarPinataCursor_meInstDestruct(inst): the effect stopped, the projected texture's data closed and the texture
// freed, the model killed.
void entityAvatarPinataCursor_meInstDestruct(avatarInst_s* inst) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  entityAvatarPinataCursor_meStopFx(inst);
  asset::assetManCloseData(part->texture->data);
  gl::glMemFree(part->texture);
  part->texture = nullptr;
  gl::glModelKill(part->model);
  part->model = nullptr;
}
DETIP_NATIVE(sub_823307F0, entityAvatarPinataCursor_meInstDestruct);

// entityAvatarPinataCursorProjectedTextureInit(inst, player): the cursor belongs to player: its abilities follow the
// player's, its projected texture is made from its stats' aid, and it takes the player's session key.
void entityAvatarPinataCursorProjectedTextureInit(avatarInst_s* inst, cursor::cursorInst_s* player) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  part->player = player;
  const uint32_t on = static_cast<uint32_t>(cursor::cursorInstGetRemote(player));
  for (const uint32_t ability : kPlayerAbilities) {
    support::supportPinataMsg_Send_AbilityModify(inst, ability, on);
  }
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, CursorStats(inst)->texture.aid, sizeof(aid));
  cursor::cursorProjectedTextureInit(player, &part->texture, aid);
  part->user = cursor::cursorInstGetSessionKey(player);
}
DETIP_NATIVE(sub_82330858, entityAvatarPinataCursorProjectedTextureInit);

// entityAvatarPinataCursor_meSetXZ(inst, pos, pyr): the cursor moved: its surface monitor told, what it holds and picks
// up moved with it, its yaw set from pyr (else kept), and its projected texture placed at pos with that yaw.
void entityAvatarPinataCursor_meSetXZ(avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* pyr) {
  if (inst == nullptr) {
    return;
  }
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  if (part->active != 0 && part->surfaceMonitor != nullptr) {
    cursor::cursorSurfaceMonitorNotifyPosChange(part->surfaceMonitor, pos, 0u);
  }
  entityAvatarPinataCursor_meSetXZFromPickedUp(inst, pos);
  entityAvatarPinataCursor_meSetXZOfPickingUp(inst);
  ml::mlRot_s rot;
  float yaw = 0.0f;
  if (pyr != nullptr) {
    yaw = pyr->y;
    rot = {0.0f, yaw, 0.0f};
    avatar::avatarRotSetPYR(inst, &rot);
  } else {
    avatar::avatarRotGetPYR(inst, &rot);
  }
  cursor::cursorProjectedTexture_s* texture = part->texture;
  if (pos != nullptr) {
    texture->pos = *pos;
  }
  texture->yaw = pyr != nullptr ? yaw : rot.y;
}
DETIP_NATIVE(sub_823317A8, entityAvatarPinataCursor_meSetXZ);

// entityAvatarPinataCursor_meStartFx(cursor): with its projected texture shown and in a scene, the cursor's effect (its
// juice stats' aid) is started where it stands, scaled to its wanted ring size (at most 2.5), when it has none; with a
// target kind and an effect its sound plays, unless it plays already. The original reads the stats from guest address 0
// on when there are none.
void entityAvatarPinataCursor_meStartFx(avatarInst_s* cursor) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(cursor);
  if (part->texture->shown == 0 || cursor->scene == nullptr) {
    return;
  }
  const stats::statsAvatarCursor_s* stats = nullptr;
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(cursor);
  if (juice != nullptr && juice->statsUnit != nullptr) {
    stats = stats::StatsAs<stats::statsAvatarCursor_s>(juice->statsUnit->common.get());
  }
  if (part->fx.handle == -1) {
    uint8_t aid[avatar::kAidSize];
    std::memcpy(aid, stats->emitterAid, sizeof(aid));
    static constexpr uint8_t kNoAid[avatar::kAidSize] = {};
    if (std::memcmp(aid, kNoAid, sizeof(aid)) != 0) {
      ml::mlVec pos;
      avatar::avatarPosGet(cursor, &pos);
      avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
      runTime->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
      runTime->pyr = {};
      runTime->wp = pos;
      const float scale = part->size.target * kFxScale;
      runTime->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
      runTime->scale = std::min(kFxLargestScale, scale);
      fx::fxNextGenSceneWorkspace_s* fxScene = &cursor->scene->fxNextGen;
      const int32_t fx = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
      part->fx.handle = fx;
      if (fx != -1) {
        part->fx.emitter = FxEmitter(cursor, fx);
      }
    }
  }
  if (part->target.owner == 0 || part->fx.emitter == nullptr) {
    return;
  }
  if (scene::sceneSfxUnitIsActiveOrPending(&cursor->scene->sfx, &cursor->_sfx.channelData[kChannelCursor].sfxUnit) != 0) {
    return;
  }
  const char* sound = stats != nullptr ? stats->sfxId : nullptr;
  // The original tests the cue's address (its stats plus 880), which is never 0 on the guest.
  if (sound != nullptr) {
    avatar::avatarSfxRequestExecDefault(cursor, kChannelCursor, sound, 0u, 0u, 0u, 1.0f);
  }
}
DETIP_NATIVE(sub_8232FB18, entityAvatarPinataCursor_meStartFx);

// entityAvatarPinataCursor_meSetXZFromPickedUp(inst, pos): the cursor placed under what it has picked up (or at pos when
// it holds nothing; with neither only its matrix is rebuilt), moved by the interact offset while it carries. A carrying
// cursor then stops its drink sources; else each drink source it carries is moved to its model's locator and marks its
// partition entry, once, as moved.
void entityAvatarPinataCursor_meSetXZFromPickedUp(avatarInst_s* inst, const ml::mlVec* pos) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
  avatarInst_s* picked = juice->pickup.pickedUpBy.id.id != 0 ? pinatajuice::pinatajuiceGetPickedUp(juice) : nullptr;
  ml::mlVec at;
  if (picked != nullptr) {
    // The original then copies the position onto itself through float registers, which changes nothing.
    avatar::avatarPosGet(picked, &at);
  } else {
    if (pos == nullptr) {
      avatar::avatarMtxBuild(inst);
      return;
    }
    at = *pos;
  }
  if (pinatajuice::JuiceOf(inst)->pickup.pickedUpBy.id.id != 0) {
    support::supportPinataAvatarApplyInteractOffsetToPos(inst, &at);
  }
  avatar::avatarPosSet(inst, &at);
  if (pinatajuice::JuiceOf(inst)->pickup.pickedUpBy.id.id != 0) {
    support::supportPinataAvatarDrinkDisableDrinkSources(inst);
    avatar::avatarMtxBuild(inst);
    return;
  }
  ds::dsList_s* sources = pinatajuice::JuiceOf(inst)->drinkSourceList;
  if (sources != nullptr) {
    auto* end = reinterpret_cast<Ptr<scene::scenePinataFoodSource_s>*>(sources->top.get());
    for (auto* entry = reinterpret_cast<Ptr<scene::scenePinataFoodSource_s>*>(sources->base.get()); entry < end; ++entry) {
      if (*entry == nullptr) {
        continue;
      }
      model::modelInst_s* model = inst->_model.draw;
      const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
      // The original passes no locator (guest address 0 on).
      db::dbLocatorGetPosition(nullptr, &inst->_mtx.basis, pose, &at);
      scene::scenePinataFoodSource_s* source = *entry;
      scene::scenePinataFoodSourceUpdate(source, &at, source->manager->scene);
      scene::scenePinataFoodSource_s* node = *entry;
      const uint32_t flags = node->flags;
      if ((flags & kFoodSourceMoved) == 0) {
        node->flags = flags | kFoodSourceMoved;
        scene::_scenePartitionCubeUpdateOccupancy(&node->manager->scene->partition, &node->partition);
      }
    }
  }
  avatar::avatarMtxBuild(inst);
}
DETIP_NATIVE(sub_8232FF38, entityAvatarPinataCursor_meSetXZFromPickedUp);

// entityAvatarPinataCursor_meInstConstruct(inst, params, loading): the cursor set up from its stats: its mode, ring
// size, ring speed, scale, spin and alphas, its eight wedges cleared to the start colour, no effect or light, its juice's
// set XZ callback and its model made from the stats' aid. The original reads the stats from guest address 0 on when
// there are none. Returns 1.
uint32_t entityAvatarPinataCursor_meInstConstruct(avatarInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t loading) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  const stats::statsAvatarCursor_s* stats = CursorStats(inst);
  part->player = nullptr;
  part->mode = stats->type;
  part->active = 0;
  part->spin = 1;
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceSetRePos(juice, entityAvatarPinataCursor_meSetXZ);
  }
  part->lightOn = 1;
  part->sizeToDefault = 0;
  const float waist = stats->texture.defaultSize;
  part->size.defaultSize = waist;
  part->size.current = waist;
  part->size.target = waist;
  part->size.smartSize = 1;
  part->size.rate = stats->scaleRate;
  const float scaleX = inst->_model.scale.x * inst->scale.x;
  part->scale.defaultModel = {scaleX, inst->_model.scale.y * inst->scale.y, inst->_model.scale.z * inst->scale.z};
  part->scale.current = {scaleX, part->scale.defaultModel.y, part->scale.defaultModel.z};
  part->height.rate = stats->height.rate;
  part->fx.handle = -1;
  part->height.defaultHeight = stats->height.defaultHeight;
  part->fx.yaw = 0.0f;
  part->rot.yaw = 0.0f;
  part->rot.delta = 0.0f;
  part->rot.rate = stats->rotRate * ml::kTwoPi;
  part->rot.multiplier = 1.0f;
  part->alpha.delta = 1.0f;
  part->alpha.min = stats->alpha.min;
  part->alpha.max = stats->alpha.max;
  part->alpha.blendRate = stats->alpha.blendRate;
  ml::mlColour_s colour;
  std::memcpy(&colour, &kWedgeStartColour, sizeof(colour));
  for (entityAvatarPinataCursorWedge_s& wedge : part->wedges) {
    wedge.pos = {};
    wedge.target.colour = colour;
    wedge.target.alpha = part->alpha.min;
    wedge.target.height = part->height.defaultHeight;
    wedge.current.colour = wedge.target.colour;
    wedge.current.alpha = 0.0f;
    wedge.current.height = wedge.target.height;
  }
  part->lightId = -1;
  part->lightScale = 1.0f;
  part->modelSource = inst->_model.draw;
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, stats->appearanceAid, sizeof(aid));
  part->model = gl::glModelMake(aid, 1u);
  return 1;
}
DETIP_NATIVE(sub_82330358, entityAvatarPinataCursor_meInstConstruct);

// entityAvatarPinataCursor_meInstTick(inst): while time runs, a cursor of another box moves what it picks up, the ring
// spins, and its size, effect and wedges tick; then the pinata avatar's tick, the projected texture follows the cursor
// (and, with a garden turn, an x axis is turned by its yaw, which is thrown away), and so does its light.
void entityAvatarPinataCursor_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  const float step = inst->_timer.secs;
  if (step > 0.0f) {
    if (!IsLocal(AsObj(inst))) {
      entityAvatarPinataCursor_meSetXZOfPickingUp(inst);
    }
    if (part->spin != 0) {
      const float spin = part->rot.multiplier * part->rot.rate * step;
      part->rot.delta = spin;
      part->rot.yaw = WrapTurns((part->rot.yaw - spin) * ml::kInverseTwoPi);
    }
    // The original passes the step in f1 as well, which the size tick does not read.
    entityAvatarPinataCursor_meTickSize(inst);
    entityAvatarPinataCursor_meTickFx(inst, step);
    entityAvatarPinataCursor_meTickWedges(inst, step);
  }
  pinataavatar::pinataavatarInstTick(inst);
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  cursor::cursorProjectedTexture_s* texture = part->texture;
  if (texture->cursor != nullptr && texture->shown != 0) {
    texture->pos = pos;
    const float yaw = texture->yaw;
    const avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(cursor::cursorInstGetScene(texture->cursor));
    if (background != nullptr && avatar::avatarInstGetDiggableSurface(background) != nullptr) {
      ml::mlVec axis{1.0f, 0.0f, 0.0f};
      if (!(yaw == 0.0f)) {
        ml::mlVecRotateYaw(&axis, &axis, yaw);
      }
    }
  }
  const int32_t light = part->lightId;
  if (light >= 0) {
    scene::sceneLightSetPointLightPosition(&inst->scene->light, light, &pos);
  }
}
DETIP_NATIVE(sub_82330EB0, entityAvatarPinataCursor_meInstTick);

// entityAvatarPinataCursor_meInstMessage(inst, msg): a detach (160) of its target drops the target, of itself stops the
// effect and removes its light; put in a scene (163) while lit it gets a point light (type 3, radius 40) where it stands
// and runs callout 84 on its user's garden cursor (of another box, or this box's when it turns with the avatar and is
// not busy); messages 310 and 311 are answered. Then the pinata avatar's handler, whose answer it returns.
uint32_t entityAvatarPinataCursor_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  switch (msg->id) {
    case kMsgDetach: {
      avatarInst_s* gone = reinterpret_cast<const AvatarMsg*>(msg)->avatar;
      if (gone == part->target.inst.get()) {
        entityAvatarPinataCursorSetTarget(inst, nullptr, 0u, 1u);
      }
      if (gone == inst) {
        entityAvatarPinataCursor_meStopFx(inst);
        const int32_t light = part->lightId;
        if (light >= 0) {
          scene::sceneLightRemovePointLight(&inst->scene->light, light);
          rendermanager::rendermanagerCursorLightForget(&inst->scene->light, light);
        }
      }
      break;
    }
    case kMsgInserted: {
      if (part->mode != kModeLit) {
        break;
      }
      scene::sceneLightWorkspace_s* lights = &inst->scene->light;
      part->lightId = scene::sceneLightInsertPointLight(lights);
      rendermanager::rendermanagerCursorLightNote(lights, part->lightId);  // native: for the renderer's Cursor Light option
      ml::mlVec pos;
      avatar::avatarPosGet(inst, &pos);
      light::lightMainPointLight_s* light = FindPointLight(lights, part->lightId);
      if (light != nullptr) {
        light->type = kPointLightType;
      }
      scene::sceneLightSetPointLightPosition(lights, part->lightId, &pos);
      light = FindPointLight(lights, part->lightId);
      if (light != nullptr) {
        light->radius = kLightRadius;
      }
      cursor::cursorInst_s* cursor = UserCursor(inst);
      if (cursor == nullptr) {
        break;
      }
      if (IsLocal(reinterpret_cast<const obj::objInst_s*>(cursor)) && (cursor::cursorInstGetRemote(cursor) == 0 || cursor::cursorInstGetBusy(cursor) != 0)) {
        break;
      }
      cursor::cursorInstRunCallout(cursor, inst, kCalloutPlaced, nullptr);
      break;
    }
    case kMsgGetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->mode = 0;
      mode->handled = 1;
      break;
    }
    case kMsgSetMode:
      reinterpret_cast<ModeMsg*>(msg)->handled = 1;
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_82331058, entityAvatarPinataCursor_meInstMessage);

// entityAvatarPinataCursorWedge_Serialise(stream, wedge): pos, current, target.
int32_t entityAvatarPinataCursorWedge_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataCursorWedge_s* wedge) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataCursorWedge_s)));
  RWStructure(stream, &wedge->pos, "pos", kNodeVec, 1u, ml::mlVec_Serialise);
  SerialiseWedgeLook(stream, &wedge->current, "current");
  SerialiseWedgeLook(stream, &wedge->target, "target");
  return 1;
}
DETIP_NATIVE(sub_82332A28, entityAvatarPinataCursorWedge_Serialise);

// entityAvatarPinataCursorInst_Serialise(stream, inst): type, texture, surfaceMonitor, active, spin, the eight wedges,
// target (inst, owner), size (current, target, defaultSize, rate, smartSize), scale (defaultModel, current), height
// (defaultHeight, rate), rot (yaw, rate, delta, multiplier), fx (its handle reset to -1 on a read, emitter, yaw, delta),
// alpha (forceMax, delta, min, max, blendRate), lightId and lightScale.
int32_t entityAvatarPinataCursorInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* inst) {
  using namespace serialise;
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataCursorInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "type");
  RWPointer(stream, &part->texture, "texture");
  RWPointer(stream, &part->surfaceMonitor, "surfaceMonitor");
  RWBool(stream, &part->active, "active");
  RWBool(stream, &part->spin, "spin");
  SerialiseGroup(stream, &part->wedges, "wedge", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->wedges)));
    stream->isSerialisingLoop = 1;
    for (entityAvatarPinataCursorWedge_s& wedge : part->wedges) {
      RWStructure(stream, &wedge, "array", kNodeWedge, 1u, entityAvatarPinataCursorWedge_Serialise);
    }
    stream->isSerialisingLoop = 0;
  });
  SerialiseGroup(stream, &part->target, "target", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->target)));
    RWPointer(stream, &part->target.inst, "inst");
    RWBool(stream, &part->target.owner, "owner");
  });
  SerialiseGroup(stream, &part->size, "size", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->size)));
    RWFloat(stream, &part->size.current, "current");
    RWFloat(stream, &part->size.target, "target");
    RWFloat(stream, &part->size.defaultSize, "defaultSize");
    RWFloat(stream, &part->size.rate, "rate");
    RWBool(stream, &part->size.smartSize, "smartSize");
  });
  SerialiseGroup(stream, &part->scale, "scale", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->scale)));
    RWStructure(stream, &part->scale.defaultModel, "defaultModel", kNodeVec, 1u, ml::mlVec_Serialise);
    RWStructure(stream, &part->scale.current, "current", kNodeVec, 1u, ml::mlVec_Serialise);
  });
  SerialiseGroup(stream, &part->height, "height", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->height)));
    RWFloat(stream, &part->height.defaultHeight, "defaultHeight");
    RWFloat(stream, &part->height.rate, "rate");
  });
  SerialiseGroup(stream, &part->rot, "rot", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->rot)));
    RWFloat(stream, &part->rot.yaw, "yaw");
    RWFloat(stream, &part->rot.rate, "rate");
    RWFloat(stream, &part->rot.delta, "delta");
    RWFloat(stream, &part->rot.multiplier, "multiplier");
  });
  SerialiseGroup(stream, &part->fx, "fx", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->fx)));
    // The effect's handle does not survive a load: a read stream leaves -1 for none.
    part->fx.handle = stream->streamType == kStreamRead ? -1 : part->fx.handle;
    RWPointer(stream, &part->fx.emitter, "emitter");
    RWFloat(stream, &part->fx.yaw, "yaw");
    RWFloat(stream, &part->fx.delta, "delta");
  });
  SerialiseGroup(stream, &part->alpha, "alpha", kNodeGroup, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->alpha)));
    RWBool(stream, &part->alpha.forceMax, "forceMax");
    RWFloat(stream, &part->alpha.delta, "delta");
    RWFloat(stream, &part->alpha.min, "min");
    RWFloat(stream, &part->alpha.max, "max");
    RWFloat(stream, &part->alpha.blendRate, "blendRate");
  });
  RWInt(stream, &part->lightId, "lightId");
  RWFloat(stream, &part->lightScale, "lightScale");
  return 1;
}
DETIP_NATIVE(sub_82331CA0, entityAvatarPinataCursorInst_Serialise);

// The cursor's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first cursor avatar is made.
void entityAvatarPinataCursorInstall() {
  obj::objDefSetClassFuncGet(kDefIdCursor, entityAvatarPinataCursorClassFuncGet);
}

// The fields the frontend reads and writes inline (native only): whether a token's projected texture shows (+3784, its
// +8), whether its light is on (+3804), and the target its sound plays for (+4140, null for none).
void entityAvatarPinataCursorSetTokenShown(avatar::avatarInst_s* cursor, uint32_t shown) {
  CursorAvatarOf(cursor)->texture->shown = static_cast<int32_t>(shown);
}

void entityAvatarPinataCursorSetShown(avatar::avatarInst_s* cursor, uint32_t shown) {
  CursorAvatarOf(cursor)->lightOn = shown;
}

const void* entityAvatarPinataCursorGetEffect(const avatar::avatarInst_s* cursor) {
  return CursorAvatarOf(cursor)->target.inst;
}

// entityAvatarPinataGetHolderCursor(avatar): the player's cursor a cursor avatar (tag class 11) belongs to (its
// +0xEC4), which the cutscene support reads inline for an avatar held. Native only.
cursor::cursorInst_s* entityAvatarPinataGetHolderCursor(const avatar::avatarInst_s* avatar) {
  return CursorAvatarOf(avatar)->player;
}

}  // namespace detip::native::entity

namespace detip::native::cursor {

// The size of a token's ring (+4148), which the couch camera reads through the marker's tokens as the cursors' reach.
float cursorInstGetReach(const cursorInst_s* token) {
  return entity::CursorAvatarOf(reinterpret_cast<const avatar::avatarInst_s*>(token))->size.current;
}

}  // namespace detip::native::cursor
