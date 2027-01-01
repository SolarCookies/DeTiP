// actor_body_anim_event_surface, native: the anim events a body's surface answers: footsteps (their sound and the
// splash in water), dirt kicked up, and impact sounds.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/asset/asset.h"
#include "game/fx/fx.h"
#include "game/surface/surface_type.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::actor {

namespace {

// The water surface type, and the sound channels of a footstep and an impact.
constexpr uint32_t kSurfaceWater = 16;
constexpr uint32_t kSfxFootstep = 3;
constexpr uint32_t kSfxImpact = 5;

// The left foot's joint reference; the right's is the next.
constexpr uint32_t kJointLeftFoot = 18;

// The runtime flags: a position, a rotation, a scale.
constexpr uint32_t kRunTimeHasWp = 0x1;
constexpr uint32_t kRunTimeHasPyr = 0x4;
constexpr uint32_t kRunTimeHasScale = 0x40;

// The flags a splash emitter is inserted with, and no locator.
constexpr uint32_t kSplashFlags = 8;
constexpr int32_t kNoLocator = -1;

constexpr float kFootstepMinVolume = 0.8f;                                     // 0x8204CCD0
constexpr float kFootstepVolumeRange = std::bit_cast<float>(0x3E4CCCCCu);      // 0x82161904: 0.2, rounded down
constexpr float kKickedUpEmitterTime = -2.0f;                                  // 0x82161104

// The bytes of the names and cues the events print.
constexpr uint32_t kNameBufferSize = 128;
constexpr uint32_t kCueBufferSize = 160;

constexpr char kEmptySuffix[] = "";                                                // 0x820A0E08
constexpr char kFormatImpact[] = "XACT_CUE_G%sIMPACT%s_%s";                        // 0x8210AB50
constexpr char kFormatImpactDefault[] = "XACT_CUE_G%sIMPACT%s_DEFAULT";            // 0x8210AB68
constexpr char kFormatKickedUp[] = "aid_fxemitter_%s_kickedup%s_%s_%s%s";          // 0x821241FC
constexpr char kFormatKickedUpDefault[] = "aid_fxemitter_%s_kickedup%s_%s_default";  // 0x82124220
constexpr char kFormatSplash[] = "aid_fxemitter_%s_stepsplash_%s_%s";              // 0x82124248
constexpr char kFormatSplashDefault[] = "aid_fxemitter_%s_stepsplash_%s_default";  // 0x8212426C

// The surface the body stands on: the override while it holds.
uint32_t SurfaceType(const actorBodyInst_s* body) {
  return body->_surface.override.counter != 0 ? body->_surface.override.type : body->_surface.type;
}

// The size of an effect: the avatar's scale's z, or for a scaled effect its model scale's x by its scale's x.
float EffectSize(avatar::avatarInst_s* avatar, bool scaled) {
  if (scaled) {
    return avatar::avatarInstGetModelScaleVec(avatar)->x * avatar::avatarInstGetScale(avatar)->x;
  }
  return avatar::avatarInstGetScale(avatar)->z;
}

// The aid of an emitter printed from a format and looked up, then the default's when it does not exist; whether one
// exists.
bool FindEmitterAid(char* buffer, uint8_t* aid, const char* format, const char* defaultFormat, const char* surfaceName, const char* tagName) {
  asset::assetIdPrintf(buffer, format, app::appMainGetAssetPrefix(), surfaceName, tagName);
  asset::statsCommonGetStatsAidFromTag(buffer, aid);
  if (asset::assetDbExists(aid) != 0) {
    return true;
  }
  asset::assetIdPrintf(buffer, defaultFormat, app::appMainGetAssetPrefix(), surfaceName);
  asset::statsCommonGetStatsAidFromTag(buffer, aid);
  return asset::assetDbExists(aid) != 0;
}

}  // namespace

// actorBodyAnimEventSurface_FootDown(body, event, info): a footstep: its sound on the surface, as loud as the body's
// speed against its top speed (0.8 to 1, scaled by the effect size); in water above the body's position, a splash
// emitter at the foot (the left or right foot joint by the info, the actor's position without one) at the water
// surface.
void actorBodyAnimEventSurface_FootDown(actorBodyInst_s* body, [[maybe_unused]] const actorAnimEventMsg_s* event, const actorAnimEventFootDown_s* info) {
  avatar::avatarInst_s* avatar = body->actor;
  const actorBodyInst_s* actorBody = BodyOf(avatar);
  const avatar::avatarInst_s* actor = actorBody->actor;
  const float topSpeed = actorBody->_move.maxSpeedScalar * actorBody->_move.maxSpeed;
  const ml::mlVec* velocity = avatar::avatarInstGetVelocity(actor);
  const float speed = LengthXZ(*velocity);
  const float fraction = speed / topSpeed;
  const float capped = std::min(fraction, 1.0f);
  const float loudness = capped * kFootstepVolumeRange + kFootstepMinVolume;
  float volume = kFootstepMinVolume;
  if (loudness > 1.0f) {
    volume = 1.0f;
  } else if (!(loudness < kFootstepMinVolume)) {
    volume = loudness;
  }
  const float footstepVolume = EffectSize(avatar, info->extra.adjustForModelScale != 0) * volume;
  const uint32_t surface = SurfaceType(body) & 0xFF;
  char cue[kCueBufferSize];
  cue[0] = 0;
  if (surface != 0) {
    const char* tagName = obj::objTagGetShortestName(body->_surface.tag);
    support::supportFootStepGetBestMatch(cue, tagName, kEmptySuffix, surface);
    avatar::avatarSfxRequestExecDefault(avatar, kSfxFootstep, cue, 0, 0, 0, footstepVolume);
  }
  const hit::HitResult_s& water = body->_hit.hitResults[kBodyHitResults - 1].result;
  if (water.isValid == 0) {
    return;
  }
  const float waterHeight = water.point.y;
  ml::mlVec position;
  avatar::avatarPosGet(body->actor, &position);
  if (!(position.y < waterHeight)) {
    return;
  }
  const char* surfaceName = surface::SurfaceType_EnumToString(kSurfaceWater);
  const char* tagName = obj::objTagGetShortestName(AsObj(avatar)->tag);
  char buffer[kNameBufferSize];
  uint8_t aid[kBodyAidSize];
  if (!FindEmitterAid(buffer, aid, kFormatSplash, kFormatSplashDefault, surfaceName, tagName)) {
    return;
  }
  const uint32_t joint = kJointLeftFoot + (info->extra.leftRight != 0 ? 1u : 0u);
  if (avatar::avatarAnimJointGetPositionFromRef(avatar, joint, &position, 0) == 0) {
    avatar::avatarPosGet(avatar, &position);
  }
  const float y = water.isValid != 0 ? water.point.y : position.y;
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = kRunTimeHasWp;
  runTime->wp = ml::mlVec{position.x, y, position.z};
  avatar::avatarEmitterInsertFromAidLocator(avatar, aid, kNoLocator, kSplashFlags, runTime, 1.0f);
}
DETIP_NATIVE(sub_821A0450, actorBodyAnimEventSurface_FootDown);

// actorBodyAnimEventSurface_KickedUp(body, event, info): by the event's chance, dirt kicked up from its locator (the
// locator's position and rotation, the effect size): dust, bits, or both by the event's kind.
void actorBodyAnimEventSurface_KickedUp(actorBodyInst_s* body, [[maybe_unused]] const actorAnimEventMsg_s* event, const actorAnimEventKickedUp_s* info) {
  const float random = RandomUnit();
  if (random > info->chance) {
    return;
  }
  avatar::avatarInst_s* avatar = body->actor;
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(avatar, info->locatorType);
  if (locator == nullptr) {
    return;
  }
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  ml::mlVec position;
  ml::mlRot_s rotation;
  avatar::avatarModelLocatorGetPosition(avatar, locator, &position);
  avatar::avatarModelLocatorGetRotation(avatar, locator, &rotation);
  const float size = EffectSize(avatar, info->scaled != 0);
  runTime->wp = position;
  runTime->flags = runTime->flags | kRunTimeHasWp | kRunTimeHasPyr | kRunTimeHasScale;
  runTime->pyr = rotation;
  runTime->scale = size;
  const uint32_t kind = info->kind;
  if (kind == 0) {
    meDo_KickedUp(body, info, &position, runTime, "dust");
  } else if (kind == 1) {
    meDo_KickedUp(body, info, &position, runTime, "bits");
  } else if (kind == 2) {
    meDo_KickedUp(body, info, &position, runTime, "dust");
    meDo_KickedUp(body, info, &position, runTime, "bits");
  }
}
DETIP_NATIVE(sub_821A06B8, actorBodyAnimEventSurface_KickedUp);

// meGetBodyImpactCue(body, kind): the impact sound of the body's tag on the floor or a body ("floor", "body"), or the
// kind's default, played when the cue exists.
void meGetBodyImpactCue(actorBodyInst_s* body, const char* kind) {
  char cue[kCueBufferSize];
  cue[0] = 0;
  avatar::avatarInst_s* avatar = body->actor;
  const char* surfaceName = surface::SurfaceType_EnumToString(1);
  const char* tagName = obj::objTagGetShortestName(body->_surface.tag);
  audio::audioCueIdPrintf(cue, kFormatImpact, kind, surfaceName, tagName);
  if (static_cast<uint8_t>(audio::audioCueExists(audio::audioCueIdGetToken(cue))) == 0) {
    audio::audioCueIdPrintf(cue, kFormatImpactDefault, kind, surfaceName);
    if (static_cast<uint8_t>(audio::audioCueExists(audio::audioCueIdGetToken(cue))) == 0) {
      return;
    }
  }
  avatar::avatarSfxRequestExecDefault(avatar, kSfxImpact, cue, 0, 0, 0, 1.0f);
}
DETIP_NATIVE(sub_821A0850, meGetBodyImpactCue);

// meGetKickedUpOpcodeAid(body, position, effect, aid, kind): the aid of the kicked up emitter of kind ("dust", "bits")
// on the surface under the body (its override, or the scene's surface at position) for its tag, or the surface's
// default; nonzero when one exists. The aid is cleared first, and again when none exists; no surface gives 0. (The
// original passes effect and its other arguments on to the surface lookup, which takes only the position.)
uint32_t meGetKickedUpOpcodeAid(actorBodyInst_s* body, const ml::mlVec* position, [[maybe_unused]] uint32_t effect, uint8_t* aid, const char* kind) {
  uint32_t surface;
  if (body->_surface.override.counter != 0) {
    surface = body->_surface.override.type;
  } else {
    avatar::avatarInst_s* avatar = body->actor;
    surface = scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStar(avatar::avatarInstGetScene(avatar)), position);
  }
  surface &= 0xFF;
  const uint32_t tag = body->_surface.tag;
  std::memset(aid, 0, kBodyAidSize);
  if (surface == 0) {
    return 0;
  }
  const char* surfaceName = surface::SurfaceType_EnumToString(surface);
  const char* tagName = obj::objTagGetShortestName(tag);
  char buffer[kNameBufferSize];
  asset::assetIdPrintf(buffer, kFormatKickedUp, app::appMainGetAssetPrefix(), kind, surfaceName, tagName, kEmptySuffix);
  asset::statsCommonGetStatsAidFromTag(buffer, aid);
  if (asset::assetDbExists(aid) != 0) {
    return 1;
  }
  asset::assetIdPrintf(buffer, kFormatKickedUpDefault, app::appMainGetAssetPrefix(), kind, surfaceName);
  asset::statsCommonGetStatsAidFromTag(buffer, aid);
  if (asset::assetDbExists(aid) != 0) {
    return 1;
  }
  std::memset(aid, 0, kBodyAidSize);
  return 0;
}
DETIP_NATIVE(sub_821A0918, meGetKickedUpOpcodeAid);

// meDo_KickedUp(body, info, position, runTime, kind): the kicked up emitter of kind started in the scene's effects,
// made quick when it was made.
void meDo_KickedUp(actorBodyInst_s* body, const actorAnimEventKickedUp_s* info, const ml::mlVec* position, const avatar::dbOpCodeRunTime_s* runTime, const char* kind) {
  uint8_t aid[kBodyAidSize];
  if (meGetKickedUpOpcodeAid(body, position, info->effect, aid, kind) == 0) {
    return;
  }
  avatar::avatarInst_s* avatar = body->actor;
  if (fx::fxNextGenSceneExecAsset(app::appSceneGetFxNextGen(avatar::avatarInstGetScene(avatar)), aid, runTime) == -1) {
    return;
  }
  support::supportFxNextGenIfMadeThenSetEmitterQuick(avatar::avatarInstGetScene(avatar), kKickedUpEmitterTime);
}
DETIP_NATIVE(sub_821A0A30, meDo_KickedUp);

}  // namespace detip::native::actor
