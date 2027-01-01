// actor_body_hit, native: a body's hits: whether it is under water, the surfaces its hits ignore, how it pushes others
// off, its hit resolver's disables, and the save of its hit state.

#include "game/actor/actor_body/actor_body_support.h"
#include "game/hit/hit.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The structure type id of a hit result (HitResult_s).
constexpr uint32_t kNodeHitResult = 9035;

// The water test's hit result (the last of the body's three).
constexpr uint32_t kWaterHit = 2;

constexpr float kUnderWaterMargin = 0.1f;  // 0x8215C720: while under water
constexpr float kOverWaterMargin = 0.3f;   // 0x8210AA10: while over it

// The message the body sends itself once its hit resolver has no disables left.
constexpr uint32_t kMsgHitResolverEnabled = 89;

// SurfaceMask_e: the hittable surfaces, and the ones never ignored (rlwinm r3,r3,0,17,13 clears bits 15 to 17).
constexpr uint32_t kSurfaceMaskHittable = 0x000FC000u;
constexpr uint32_t kSurfaceMaskNeverIgnored = 0x00038000u;

// The avatar's deflect flags by mode.
constexpr uint32_t kDeflectDefault = 4;
constexpr uint32_t kDeflectFull = 0x20002;
constexpr uint32_t kDeflectPriorityFull = 100;

}  // namespace

// actorBodyHitWaterTick(body): when ticked, whether the body is under water: below the surface (the water it hit, or
// the scene's) less its depth, by a margin that keeps the state from flickering.
void actorBodyHitWaterTick(actorBodyInst_s* body) {
  actorBodyHit_s* hit = &body->_hit;
  if (hit->water.enableWaterTests == 0) {
    return;
  }
  ml::mlVec position;
  avatar::avatarPosGet(body->actor, &position);
  const uint8_t inWater = hit->hitResults[kWaterHit].result.isValid;
  float surface;
  if (inWater != 0) {
    surface = hit->hitResults[kWaterHit].result.point.y;
  } else {
    const app::appScene_s* scene = avatar::avatarInstGetScene(body->actor);
    surface = app::appSceneGetHasWater(scene) != 0 ? app::appSceneGetWaterHeight(scene) : 0.0f;
  }
  uint32_t result = 0;
  if (position.y < surface) {
    const float level = surface - hit->water.testDist;
    const uint32_t underWater = hit->water.isUnderWater;
    const float threshold = underWater != 0 ? level + kUnderWaterMargin : level - kOverWaterMargin;
    result = position.y < threshold ? 1 : 0;
  }
  hit->water.isUnderWater = result;
}
DETIP_NATIVE(sub_821A1878, actorBodyHitWaterTick);

// actorBodyHitGetIgnoreSurfaceMask(body): the hittable surfaces the actor's hits ignore, by the actor's type.
uint32_t actorBodyHitGetIgnoreSurfaceMask(actorBodyInst_s* body) {
  uint32_t kept = 0;
  switch (static_cast<int32_t>(ActorOf(body->actor)->type)) {
    case 2:
      kept = 0x4000;
      break;
    case 1:
    case 4:
      kept = 0x40000;
      break;
    case 3:
      kept = 0x80000;
      break;
    default:
      break;
  }
  return ~kept & kSurfaceMaskHittable & ~kSurfaceMaskNeverIgnored;
}
DETIP_NATIVE(sub_821A1950, actorBodyHitGetIgnoreSurfaceMask);

// actorBodyHitSetDeflectMode(body, mode): the actor's deflect flags and priority for the mode (0 none, 1 the body's
// default priority, 2 and 3 full, 4 priority 100); the mode stored. Returns the previous mode.
uint32_t actorBodyHitSetDeflectMode(actorBodyInst_s* body, uint32_t mode) {
  avatar::avatarInst_s* avatar = body->actor;
  switch (mode & 0xFF) {
    case 0:
      *avatar::avatarInstGetDeflectMask(avatar) = 0;
      break;
    case 1:
      *avatar::avatarInstGetDeflectMask(avatar) = kDeflectDefault;
      *avatar::avatarInstGetDeflectPriority(avatar) = body->_hit.deflection.defaultDeflectPriority;
      break;
    case 2:
    case 3:
      *avatar::avatarInstGetDeflectMask(avatar) = kDeflectFull;
      *avatar::avatarInstGetDeflectPriority(avatar) = kDeflectPriorityFull;
      break;
    case 4:
      *avatar::avatarInstGetDeflectMask(avatar) = kDeflectDefault;
      *avatar::avatarInstGetDeflectPriority(avatar) = kDeflectPriorityFull;
      break;
    default:
      break;
  }
  const uint32_t previous = body->_hit.deflection.mode;
  body->_hit.deflection.mode = static_cast<uint8_t>(mode);
  return previous;
}
DETIP_NATIVE(sub_821A19C8, actorBodyHitSetDeflectMode);

// actorBodyHitEnableHitResolver(body): one disable of the hit resolver undone; the body tells itself (message 89) when
// none is left.
void actorBodyHitEnableHitResolver(actorBodyInst_s* body) {
  --body->_hit.hitResolverDisabled;
  if (body->_hit.hitResolverDisabled != 0) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgHitResolverEnabled);
  SendMsg(AsObj(body), &msg);
}
DETIP_NATIVE(sub_821A1A78, actorBodyHitEnableHitResolver);

// actorBodyHit_Serialise(stream, hit): a body's hit state (356 bytes on the guest): mode, hitResults, water,
// hitDirection, deflection, hitResolverDisabled (the deflection's two modes do not keep their result as the stream's
// success).
int32_t actorBodyHit_Serialise(serialise::serialiseStream_s* stream, actorBodyHit_s* hit) {
  using namespace serialise;
  SetSize<actorBodyHit_s>(stream);
  RWInt(stream, &hit->mode, "mode");
  for (uint32_t i = 0; i < kBodyHitResults; ++i) {
    actorBodyHitResult_s* element = &hit->hitResults[i];
    SerialiseSubStructure(stream, element, static_cast<uint32_t>(sizeof(actorBodyHitResult_s)), "hitResults", [&] {
      SetSize<actorBodyHitResult_s>(stream);
      SerialiseMember(stream, &element->result, "result", kNodeHitResult, 1, hit::HitResult_Serialise);
      RWPointer(stream, &element->avatar, "avatar");
    });
  }
  actorBodyHitWater_s* water = &hit->water;
  SerialiseSubStructure(stream, water, static_cast<uint32_t>(sizeof(actorBodyHitWater_s)), "water", [&] {
    SetSize<actorBodyHitWater_s>(stream);
    RWBool(stream, &water->enableWaterTests, "enableWaterTests");
    RWBool(stream, &water->isUnderWater, "isUnderWater");
    RWFloat(stream, &water->testDist, "testDist");
    RWFloat(stream, &water->hitDist, "hitDist");
  });
  SerialiseMember(stream, &hit->hitDirection, "hitDirection", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  actorBodyHitDeflection_s* deflection = &hit->deflection;
  SerialiseSubStructure(stream, deflection, static_cast<uint32_t>(sizeof(actorBodyHitDeflection_s)), "deflection", [&] {
    SetSize<actorBodyHitDeflection_s>(stream);
    RWByteLeaveSuccess(stream, &deflection->mode, "mode");
    RWByteLeaveSuccess(stream, &deflection->backupMode, "backupMode");
    RWByte(stream, &deflection->defaultDeflectPriority, "defaultDeflectPriority");
    SerialiseMember(stream, &deflection->delta, "delta", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  });
  RWInt(stream, &hit->hitResolverDisabled, "hitResolverDisabled");
  return 1;
}
DETIP_NATIVE(sub_821A1AD8, actorBodyHit_Serialise);

}  // namespace detip::native::actor
