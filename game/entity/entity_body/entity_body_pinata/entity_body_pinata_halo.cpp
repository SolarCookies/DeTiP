// entity_body_pinata_halo, native: the halo over a dizzy or special pinata: an effect on each of the model's halo
// locators (an fx emitter and a dizzy stars effect), its sound, its time, and their save.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_halo.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

constexpr uint32_t kLocatorHalo = 26;         // the model's halo locators
constexpr uint32_t kSfxChannelHalo = 4;
constexpr uint32_t kDizzyStarsList = 10;      // the scene effect list the stars go in
constexpr uint32_t kMsgKill = 188;
constexpr uint32_t kNodeHaloEffect = 4294935775u;  // -31521
constexpr float kStarsRadiusScale = 0.7f;     // 0x3F333333 (8204E438)
constexpr float kStarsRadiusBase = 5.0f;
constexpr float kStopped = -1.0f;             // the spawn period of an ended emitter
constexpr float kHaloForever = -1.0f;         // the time of a halo that stays
constexpr const char* kNameHaloNone = "aid_misc_pinata_fx_halo_none";  // 0x820E7530

// Whether an asset id's text is set: it starts with "aid_" (the original compares its first word with 0x6169645F).
bool IsAid(const std::string& aid) {
  return aid.starts_with("aid_");
}

// The scene a halo's effects belong to: the scene passed, else its actor's.
app::appScene_s* HaloScene(const entityBodyPinataHalo_s* halo, app::appScene_s* scene) {
  return scene != nullptr ? scene : halo->actor->scene.get();
}

// The scene's fx emitter of a handle fxNextGenSceneExecAsset returned: the emitter list in its second byte, the slot in
// its low one.
fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, uint32_t handle) {
  const fx::fxNextGenEmitterGroup_s* group = scene->fxNextGen.lists[(handle >> 8) & 0xFFu];
  return group->slots[handle & 0xFFu];
}

// The pose of the avatar's drawn model, null without a model.
anim::animPose_s* ModelPose(avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

}  // namespace

// meInitHaloEffect(halo, effect, asset, locator, scene): an effect on a halo locator: the asset's fx started there at
// the actor's scale (when the asset has one) and a dizzy stars effect with the asset's texture (when it has one).
static void meInitHaloEffect(entityBodyPinataHalo_s* halo, entityBodyPinataHaloEffect_s* effect, const entityBodyPinataHaloAsset_s* asset, const db::dbLocatorUnit_s* locator, app::appScene_s* scene) {
  ml::mlVec position;
  ml::mlRot_s rotation;
  app::appScene_s* owner = HaloScene(halo, scene);
  effect->locator = locator;
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  avatar::avatarInst_s* actor = halo->actor;
  db::dbLocatorGetPosition(effect->locator, &actor->_mtx.basis, ModelPose(actor), &position);
  avatar::avatarModelLocatorGetRotation(halo->actor, effect->locator, &rotation);
  const float scale = stats::statsCommonGetHaloScale(&ActorStats(halo->actor)->common);
  uint32_t flags = runTime->flags | avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  runTime->flags = flags;
  runTime->wp = position;
  runTime->pyr = rotation;
  flags |= avatar::kRunTimeHasScale;
  avatar::avatarInst_s* scaled = halo->actor;
  const float modelScale = scaled->_model.scale.x;
  const float avatarScale = scaled->scale.x;
  runTime->flags = flags;
  runTime->scale = (modelScale * avatarScale) * scale;
  if (IsAid(asset->fxAid)) {
    uint8_t aid[obj::kAidSize];
    asset::statsCommonGetStatsAidFromTag(asset->fxAid.c_str(), aid);
    effect->handle = static_cast<uint32_t>(fx::fxNextGenSceneExecAsset(&owner->fxNextGen, aid, runTime));
  } else {
    effect->handle = 0xFFFFFFFFu;
  }
  if (!IsAid(asset->starsAid)) {
    effect->object = nullptr;
    return;
  }
  void* const memory = Allocate(sizeof(fx::effectDizzyStars));
  if (memory == nullptr) {
    effect->object = nullptr;
    return;
  }
  auto* stars = static_cast<fx::effectDizzyStars*>(memory);
  avatar::avatarInst_s* starsActor = halo->actor;
  fx::effectBase__effectBase(&stars->base, owner, kDizzyStarsList);
  stars->base.vtable = fx::effectDizzyStarsGetFuncs();
  db::dbTexture_s* texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(asset->starsAid.c_str()));
  stars->ending = 0;
  stars->texture = texture;
  stars->avatar = starsActor;
  stars->angle = 0.0f;
  stars->alpha = 0.0f;
  const float radius = starsActor->_model.scale.z * starsActor->_extent.animatedCylinder.boundingSphereRadius;
  stars->size = radius * starsActor->scale.z * kStarsRadiusScale + kStarsRadiusBase;
  effect->object = stars;
}
DETIP_NATIVE(sub_82386290, meInitHaloEffect);

// meTickHaloEffect(halo, effect): a running effect's fx emitter moved to its locator's place and turn.
static void meTickHaloEffect(entityBodyPinataHalo_s* halo, entityBodyPinataHaloEffect_s* effect) {
  ml::mlVec position;
  ml::mlRot_s rotation;
  avatar::avatarInst_s* actor = halo->actor;
  app::appScene_s* scene = actor->scene;
  if (static_cast<int32_t>(effect->handle) == -1) {
    return;
  }
  db::dbLocatorGetPosition(effect->locator, &actor->_mtx.basis, ModelPose(actor), &position);
  avatar::avatarModelLocatorGetRotation(halo->actor, effect->locator, &rotation);
  fx::fxNextGenEmitter_s* emitter = FxEmitter(scene, effect->handle);
  emitter->basePos = position;
  emitter->rot = rotation;
}
DETIP_NATIVE(sub_823864A0, meTickHaloEffect);

// meReset(halo, scene): every effect of the halo ended: its fx emitter told to end, its dizzy stars killed (message
// 188); then the first effect and the next one's locator cleared (16 bytes from the effects, as the original clears)
// and the count with them.
static void meReset(entityBodyPinataHalo_s* halo, app::appScene_s* scene) {
  obj::objMsg_s msg;
  for (uint32_t i = 0; i < static_cast<uint32_t>(halo->effectCount); ++i) {
    entityBodyPinataHaloEffect_s* effect = &halo->effects[i];
    app::appScene_s* fxScene = HaloScene(halo, scene);
    const uint32_t handle = effect->handle;
    if (static_cast<int32_t>(handle) != -1) {
      fx::fxNextGenEmitter_s* emitter = FxEmitter(fxScene, handle);
      const uint32_t flags = emitter->flags;
      emitter->spawnPeriod = kStopped;
      emitter->flags = flags | fx::kEmitterDeleteWhenDone;
      effect->handle = 0xFFFFFFFFu;
    }
    fx::effectDizzyStars* object = effect->object;
    if (object != nullptr) {
      msg.id = kMsgKill;
      object->base.vtable->sendMsg(&object->base, &msg);
      effect->object = nullptr;
    }
  }
  halo->effects[0] = {};
  halo->effects[1].locator = nullptr;
  halo->effectCount = 0;
}
DETIP_NATIVE(sub_82386578, meReset);

// entityBodyPinataHaloShow(halo, asset, time, scene): the halo taken down and, unless the asset is the empty halo, put
// up for time: an effect on each of the model's halo locators, and its sound when the cue exists.
void entityBodyPinataHaloShow(entityBodyPinataHalo_s* halo, const char* asset, float time, app::appScene_s* scene) {
  entityBodyPinataHaloDestruct(halo, scene);
  if (asset::assetIdIsEqual(asset, kNameHaloNone) != 0) {
    return;
  }
  halo->timer = time;
  const auto* data = static_cast<const entityBodyPinataHaloAsset_s*>(asset::assetManOpen(asset));
  if (IsAid(data->fxAid) || IsAid(data->starsAid)) {
    avatar::avatarInst_s* actor = halo->actor;
    const uint32_t count = avatar::avatarModelLocatorGetNumUnitsWithId(actor, kLocatorHalo);
    halo->effectCount = static_cast<int32_t>(count);
    if (count != 0) {
      const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(actor, kLocatorHalo);
      Ptr<const db::dbLocatorUnit_s> next = locator;
      entityBodyPinataHaloEffect_s* effect = &halo->effects[0];
      while (locator != nullptr) {
        meInitHaloEffect(halo, effect, data, locator, scene);
        const db::dbLocator_s* locators = halo->actor->_model.locators;
        int32_t more = 0;
        if (locators != nullptr) {
          more = db::dbLocatorGetNextUnitWithId(locators, &next, kLocatorHalo);
          locator = next;
        }
        ++effect;
        if (more == 0) {
          break;
        }
      }
    }
  }
  const char* cue = data->cue.c_str();
  if ((audio::audioCueExists(audio::audioCueIdGetToken(cue)) & 0xFFu) != 0) {
    halo->sfxRunning = static_cast<uint32_t>(avatar::avatarSfxRequestExecDefault(halo->actor, kSfxChannelHalo, cue, 0u, 0u, 0u, 1.0f));
  }
  asset::assetManCloseData(data);
}
DETIP_NATIVE(sub_82386678, entityBodyPinataHaloShow);

// entityBodyPinataHaloDestruct(halo, scene): the halo's effects ended, its sound released and its time cleared.
void entityBodyPinataHaloDestruct(entityBodyPinataHalo_s* halo, app::appScene_s* scene) {
  meReset(halo, scene);
  if (halo->sfxRunning != 0) {
    avatar::avatarInst_s* actor = halo->actor;
    scene::sceneSfxUnitRelease(&actor->scene->sfx, &actor->_sfx.channelData[kSfxChannelHalo].sfxUnit);
    halo->sfxRunning = 0;
  }
  halo->timer = 0.0f;
}
DETIP_NATIVE(sub_823867C8, entityBodyPinataHaloDestruct);

// entityBodyPinataHaloTick(halo): a lasting halo (time -1) and a running one tick their effects; a running halo's time
// runs down and the halo goes when it reaches 0.
void entityBodyPinataHaloTick(entityBodyPinataHalo_s* halo) {
  const float timer = halo->timer;
  auto tickEffects = [halo] {
    for (uint32_t i = 0; i < static_cast<uint32_t>(halo->effectCount); ++i) {
      meTickHaloEffect(halo, &halo->effects[i]);
    }
  };
  if (timer == kHaloForever) {
    tickEffects();
    return;
  }
  if (!(timer > 0.0f)) {
    return;
  }
  if (halo->timer != 0.0f) {
    if (RunDown(halo->timer, halo->actor) == 0.0f) {
      entityBodyPinataHaloDestruct(halo, nullptr);
      return;
    }
  }
  tickEffects();
}
DETIP_NATIVE(sub_82386828, entityBodyPinataHaloTick);

// entityBodyPinataHaloEffect_Serialise(stream, effect): a halo effect (12 bytes): its locator pointer; a read stream
// gives it no fx emitter (-1) and no dizzy stars, which are made again. Returns 1.
int32_t entityBodyPinataHaloEffect_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataHaloEffect_s* effect) {
  using namespace serialise;
  SetSize<entityBodyPinataHaloEffect_s>(stream);
  RWPointer(stream, &effect->locator, "locator");
  const bool read = stream->streamType == kStreamRead;
  effect->handle = read ? 0xFFFFFFFFu : effect->handle;
  effect->object = read ? nullptr : effect->object.get();
  return 1;
}
DETIP_NATIVE(sub_82386920, entityBodyPinataHaloEffect_Serialise);

// entityBodyPinataHalo_Serialise(stream, halo): the halo (64 bytes): timer, sfxRunning, effectInstances (a loop),
// effectCount. Returns 1.
int32_t entityBodyPinataHalo_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataHalo_s* halo) {
  using namespace serialise;
  SetSize<entityBodyPinataHalo_s>(stream);
  RWFloat(stream, &halo->timer, "timer");
  RWBool(stream, &halo->sfxRunning, "sfxRunning");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kHaloEffects; ++i) {
    SerialiseMember(stream, &halo->effects[i], "effectInstances", kNodeHaloEffect, 1, entityBodyPinataHaloEffect_Serialise);
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &halo->effectCount, "effectCount");
  return 1;
}
DETIP_NATIVE(sub_823869C8, entityBodyPinataHalo_Serialise);

}  // namespace detip::native::entity
