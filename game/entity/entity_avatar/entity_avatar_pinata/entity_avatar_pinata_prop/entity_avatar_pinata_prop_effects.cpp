// entity_avatar_pinata_prop_effects, native: what a garden prop does to the garden: its impacts and the ground it
// clears, the fire it spreads, its ward, its turn on and off button, the weather controllers it switches off, the
// garden's global effects it holds and its owner.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace prop;

namespace {

constexpr int32_t kWantedModeDisappearing = 3;
constexpr int32_t kTagNoClearFirst = 803;    // the props whose impacts leave the ground alone
constexpr int32_t kTagNoClearLast = 804;
constexpr int32_t kTagClassNone = 46;
constexpr int32_t kTagClassWeatherController = 27;
constexpr uint32_t kVolumeFire = 2048;       // the volumes fire spreads from
constexpr uint32_t kSurfaceMaskStatics = 4;
constexpr uint32_t kFrameMask = 0x3F;        // a prop tests its fire on one frame of 64
constexpr float kBurnRadius = 0.001f;        // 0x8204A4A0: the least burn radius
constexpr float kClearExtra = 4.5f;          // 0x821615D8
constexpr uint32_t kGrassLayer = 3;
constexpr uint32_t kGrassKindTwo = 2;
constexpr uint32_t kGrassKindOne = 1;
constexpr uint32_t kActionGroupUse = 3;
constexpr uint32_t kActionTurnOff = 171;     // the turn on and off button's action while the prop is on, 172 while off
constexpr uint32_t kGlobalEffects = 10;
constexpr uint32_t kMsgGetOwner = 259;       // +4 receives the owner
constexpr const char* kGramophoneCue = "XACT_CUE_GRAMMOPHONE_SCRATCH";  // 0x8212E208
constexpr uint32_t kCueNameSize = 128;
constexpr scene::scenePinataSearchFlags_s kSearchWeatherControllers = {2048, 4, 0};  // 0x820DA098
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};                                    // mlVecConstOrigin, 0x820EB760

// Messages 259 (the owner asked) and 260 (the owner set, a word at +4).
struct OwnerMsg {
  obj::objMsg_s head;
  int32_t owner;
};

// One grass paint of the diggable surface and its net sync send, then the surface's tag counts made stale.
void PaintLayer(diggablesurface::diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t layer, uint32_t kind, uint32_t sendFlag) {
  diggablesurface::meApplyGrassBrush(surface, x, z, radius, layer, kind, 1u, 0u);
  diggablesurface::meApplyGrassRemoteBrush(x, z, radius, layer, kind, sendFlag);
  surface->tagCountCacheInvalid = 1;
}

}  // namespace

// entityAvatarPinataPropSetActionDisappearing(prop): the prop remembers where it stood and disappears (mode 4, wanted
// mode 3). (The original hands the mode change the avatar avatarPosGet returns, which is the prop.)
void entityAvatarPinataPropSetActionDisappearing(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  part->perimeterStone.initialWp = pos;
  entityAvatarPinataPropSetMode(prop, kPropModeDisappearing);
  part->wantedMode = kWantedModeDisappearing;
}
DETIP_NATIVE(sub_82356D10, entityAvatarPinataPropSetActionDisappearing);

// entityAvatarPinataProp_meOnImpact(prop, other, pos, dir, b, force, limit): a hit at least `limit` hard (the words
// compared unsigned) clears the ground around the prop first; then the pinata impact handler. Typed as the juice's
// onImpact. The original returns the handler's answer, which the juice's slot has no room for.
void entityAvatarPinataProp_meOnImpact(avatarInst_s* prop, avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t limit) {
  if (!(force < limit)) {
    entityAvatarPinataProp_meClearGround(prop);
  }
  support::supportPinataImpactHandleImpact(prop, other, pos, dir, b, force, limit);
}
DETIP_NATIVE(sub_823597E8, entityAvatarPinataProp_meOnImpact);

// entityAvatarPinataProp_meClearGround(prop): the ground under a prop (not tags 803 and 804) dug flat by its interact
// radius, then layers 2 and 1 painted over a little more than it and sent to the session.
void entityAvatarPinataProp_meClearGround(avatarInst_s* prop) {
  const int32_t tag = prop->_pinata.tag;
  if (tag >= kTagNoClearFirst && tag <= kTagNoClearLast) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(Game(prop)->garden);
  if (surface == nullptr) {
    return;
  }
  float radius;
  ml::mlVec pos;
  support::supportPinataAvatarGetInteractPosAndRadius(prop, &pos, &radius, 1u);
  const float reach = radius;
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &pos, reach, 1.0f, 1.0f, 3u, 1u, 0u, 0u, 1u, 1u);
  const float x = pos.x;
  const float z = pos.z;
  const float wider = reach + kClearExtra;
  PaintLayer(surface, x, z, wider, kGrassLayer, kGrassKindTwo, 1u);
  PaintLayer(surface, x, z, wider, kGrassLayer, kGrassKindOne, 0u);
}
DETIP_NATIVE(sub_82357C20, entityAvatarPinataProp_meClearGround);

// entityAvatarPinataProp_meTestPropBurning(prop, burner): on the prop's frame of 64 (the scene's tick count against its
// order), every avatar of a burning class inside any of the burner's fire volumes is set burning from the burner's
// position: each volume's sphere (a radius of at least 0.001) is tested against the scene's statics.
void entityAvatarPinataProp_meTestPropBurning(avatarInst_s* prop, avatarInst_s* burner) {
  ml::mlVec burnerPos;
  avatar::avatarPosGet(burner, &burnerPos);
  app::appScene_s* scene = burner->scene;
  const uint32_t frameCount = scene->game->flagsScene->timer.elapsedTicks;
  if (((frameCount ^ PropOf(prop)->order) & kFrameMask) != 0) {
    return;
  }
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(&scene->objhit);
  model::modelInst_s* model = burner->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec sphere;
  // The original passes a sixth argument (1) to the volume search, which the native avatarVolumeFindUnit does not take.
  for (const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(burner, kVolumeFire, 0u, 0xFFFFFFFFu, 1u); volume != nullptr; volume = reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::avatarVolumeFindUnit(burner, volume, kVolumeFire, 0u, 0xFFFFFFFFu))) {
    const float size = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &burner->_mtx.basis, pose, &sphere);
    *static_cast<Ptr<avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList)) = burner;
    const float radius = std::max(kBurnRadius, size);
    const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, &sphere, radius, kSurfaceMaskStatics);
    for (int32_t i = 0; i < count; ++i) {
      avatarInst_s* avatar = hits->contacts[i].avatar;
      const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
      if (kind != kTagClassNone && scene::scenePinataClassType(kind) == 1) {
        support::supportPinataMsg_Send_SetBurning(avatar, &burnerPos);
      }
    }
  }
  scene::sceneObjHitUnlock(hits);
}
DETIP_NATIVE(sub_82359650, entityAvatarPinataProp_meTestPropBurning);

// entityAvatarPinataProp_meWardSetActive(prop, tag, active): the ward switched on or off (its strength, and its
// juice's), and the garden's ward of the tag stopped while it is usable.
void entityAvatarPinataProp_meWardSetActive(avatarInst_s* prop, int32_t tag, uint32_t active) {
  const float value = active != 0 ? 1.0f : 0.0f;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
  PropOf(prop)->health = value;
  juice->health = value;
  if (support::supportPinataTagClassify(tag) != 0) {
    return;
  }
  StopWard(prop, tag);
}
DETIP_NATIVE(sub_82359BC0, entityAvatarPinataProp_meWardSetActive);

// entityAvatarPinataProp_meSetTurnOnOffButton(prop, on): for a prop that turns on and off, its button's action set to
// 171 (on) or 172 (off) when it differs. The original reads the stats from guest address 0 on when there are none.
void entityAvatarPinataProp_meSetTurnOnOffButton(avatarInst_s* prop, uint32_t on) {
  const StatsProp* stats = PropStats(prop);
  if (stats->canSwitchOnOff == 0) {
    return;
  }
  const uint32_t wanted = (on == 0 ? 1u : 0u) + kActionTurnOff;
  uint32_t action[4] = {};  // the action, two words and its changed flag (the original's frame slots)
  support::supportPinataMsg_Send_ActionQuery(prop, kActionGroupUse, 0u, action);
  if (action[0] == wanted) {
    return;
  }
  action[0] = wanted;
  action[3] = 1;
  support::supportPinataMsg_Send_ActionModify(prop, kActionGroupUse, 0u, action);
}
DETIP_NATIVE(sub_8235A0D0, entityAvatarPinataProp_meSetTurnOnOffButton);

// meIsWeatherControllerProp(context, prop): whether the prop's stats make it a weather controller. A prop without
// stats reads guest address 0 in the original; natively it is not one.
int32_t meIsWeatherControllerProp([[maybe_unused]] void* context, avatarInst_s* prop) {
  const StatsProp* stats = PropStats(prop);
  if (stats == nullptr) {
    return 0;
  }
  return stats->isWeatherController;
}
DETIP_NATIVE(sub_8235A308, meIsWeatherControllerProp);

// meSwitchOffAllOtherWeatherControllers(scene, prop): every other weather controller of class 27 in the scene told to
// switch off (message 271); the found list let go of unless it is the spare one. The original builds its match from
// {27, 1} at run time; a class other than "none" picks the class match, which is the branch kept here.
void meSwitchOffAllOtherWeatherControllers(app::appScene_s* scene, avatarInst_s* prop) {
  const int32_t tagClass = kTagClassWeatherController;
  ds::dsList2_s found{};
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 0, 0);
  const uint32_t sameKind = scene::scenePinataClassType(tagClass) == 1 ? 1u : 0u;
  scene::meFindClose(scene, prop, &kOrigin, sameKind, scene::meMatchPinataClass, &tagClass, &kSearchWeatherControllers, 0u, 0.0f, nullptr, 1u, meIsWeatherControllerProp, nullptr, &found);
  auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(found.top.get());
  for (auto* entry = reinterpret_cast<Ptr<avatarInst_s>*>(found.base.get()); entry < end; ++entry) {
    support::supportPinataMsg_Send_TurnOff(*entry);
  }
  // The original also skips a base of -1, which a native list never has.
  if (found.base != nullptr && ds::meKeepSpareList(&found) == 0) {
    gl::glMemFree(found.base);
  }
}
DETIP_NATIVE(sub_8235A170, meSwitchOffAllOtherWeatherControllers);

// entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, on): on the host, the garden global effects the prop's stats
// name (bits 0 to 9) switched on or off once: each effect counts the props holding it in the garden, starting when
// the first one switches it on and ending when the last one lets go.
void entityAvatarPinataProp_meAlterGlobalEffects(avatarInst_s* prop, const StatsProp* stats, int32_t on) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const uint32_t effects = stats->globalEffects.effectsMask;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  if (effects == 0 || !IsHosting()) {
    return;
  }
  const uint32_t isOn = part->areGlobalEffectsActive;
  if (on != 0 ? isOn != 0 : isOn == 0) {
    return;
  }
  for (uint32_t effect = 0; effect < kGlobalEffects; ++effect) {
    if ((effects & (1u << effect)) == 0) {
      continue;
    }
    uint32_t* count = garden::gardenMainGetGlobalEffectCount(garden, effect);
    if (on != 0) {
      garden::gardenGlobalEffectFunc start = garden::gardenGlobalEffectGetStart(effect);
      if (*count == 0 && start != nullptr) {
        start(garden, effect);
      }
      ++*count;
    } else {
      const uint32_t left = *count - 1u;
      *count = left;
      garden::gardenGlobalEffectFunc end = garden::gardenGlobalEffectGetEnd(effect);
      if (left == 0 && end != nullptr) {
        end(garden, effect);
      }
    }
  }
  part->areGlobalEffectsActive = part->areGlobalEffectsActive == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82359E80, entityAvatarPinataProp_meAlterGlobalEffects);

// entityAvatarPinataProp_meHandleSetOwnerMsg(prop, stats, msg): in a scene, a prop without an owner (message 259) lets
// its global effects go (a scarer lowers the ruffians' count); when the message sets no owner (+4 clear), it takes its
// wanted mode, holds its global effects, takes an order from the scene's counter when its stats want one and it has
// none, and a scarer raises the ruffians' count.
void entityAvatarPinataProp_meHandleSetOwnerMsg(avatarInst_s* prop, const StatsProp* stats, obj::objMsg_s* msg) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  OwnerMsg query{};
  obj::objMsgInit(&query.head, kMsgGetOwner);
  SendMsg(prop, &query.head);
  if (prop->scene == nullptr) {
    return;
  }
  if (query.owner == 0) {
    entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, 0);
    if (prop->_pinata.tag == kPropTagScarer) {
      scenecontrol::entitySceneControlPinataRuffiansDecrementScarerPropCount();
    }
  }
  if (reinterpret_cast<const OwnerMsg*>(msg)->owner != 0) {
    return;
  }
  if (part->wantedMode != part->mode) {
    entityAvatarPinataPropSetMode(prop, static_cast<uint32_t>(part->wantedMode));
  }
  entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, 1);
  const StatsProp* own = PropStats(prop);
  if (own->canBurn != 0) {
    TakeOrder(prop);
  }
  if (prop->_pinata.tag == kPropTagScarer) {
    scenecontrol::entitySceneControlPinataRuffiansIncrementScarerPropCount();
  }
}
DETIP_NATIVE(sub_82359FB0, entityAvatarPinataProp_meHandleSetOwnerMsg);

// entityAvatarPinataPropTurnOn(prop): a prop not turning or turned on already starts turning on (mode and wanted mode
// 10); a gramophone plays its scratch where it stands first.
void entityAvatarPinataPropTurnOn(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const int32_t mode = part->mode;
  if (mode == kPropModeTurningOn || mode == kPropModeOn) {
    return;
  }
  if (prop->_pinata.tag == kPropTagGramophone) {
    char name[kCueNameSize] = {};
    std::memcpy(name, kGramophoneCue, std::strlen(kGramophoneCue) + 1);
    ml::mlVec pos;
    avatar::avatarPosGet(prop, &pos);
    app::appScene_s* scene = prop->scene;
    const uint32_t token = audio::audioCueIdGetToken(name);
    scene::sceneSfxOneShotHash(scene, &token, &pos, nullptr, 1.0f);
  }
  part->wantedMode = kPropModeTurningOn;
  entityAvatarPinataPropSetMode(prop, kPropModeTurningOn);
}
DETIP_NATIVE(sub_82359590, entityAvatarPinataPropTurnOn);

}  // namespace detip::native::entity
