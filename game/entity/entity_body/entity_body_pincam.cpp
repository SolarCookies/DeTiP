// entity_body_pincam, native: the pincam body, the camera pinata's body: its construction, messages, save and the
// line of sight fading of what stands in its way.

#include "game/entity/entity_body/entity_body_pincam.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/ds/ds_tree.h"
#include "game/entity/entity_body/entity_body_pincam/entity_body_pincam_postanim.h"
#include "game/entity/entity_body/entity_body_pincam/entity_body_pincam_resolvehits.h"
#include "game/entity/entity_body/entity_body_pincam_pending.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/hit/hit_types.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_isect.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using ml::mlVec;

// The pincam body's table (0x83EDFD40) and whether it is filled (the byte at 0x83EDFE08).
pincam::ClassFuncTable<actor::actorBodyFunc_s>& PincamBodyFuncs() {
  static pincam::ClassFuncTable<actor::actorBodyFunc_s> table{New<actor::actorBodyFunc_s>(), false};
  return table;
}

// The pincam body's functions in the obj and table slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityBodyPincam_meInstConstruct(reinterpret_cast<entityBodyPincamInst_s*>(inst), reinterpret_cast<const entityBodyPincamParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityBodyPincam_meInstDestruct(reinterpret_cast<entityBodyPincamInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityBodyPincam_meInstMessage(reinterpret_cast<entityBodyPincamInst_s*>(inst), msg);
}

// The camera's name (0x8212F5B8).
constexpr const char* kNameWonderCam = "Barry the WonderCam";

// The body flag byte the constructor clears bit 4 of (flag 28).
constexpr uint32_t kFlagByteSkipped = 3;
constexpr uint8_t kFlagSkippedBit = 0x10;

// The line of sight entries' list grows by 2.
constexpr int32_t kEntriesGrowBy = 2;

// The passes an entry seen this pass waits before it fades back in.
constexpr int32_t kEntryWait = 8;

// The constructor's settings.
constexpr float kSettleTolerance = std::bit_cast<float>(0x3C23D70Au);  // 0.01 (820E62A4)
constexpr float kWantedDistance = 100.0f;                            // 8215C72C
constexpr float kTendScale = 10.0f;                                  // 8210A9F4
constexpr float kMaxDistance = 500.0f;                               // 82161768
constexpr float kMinPitch = -90.0f;                                  // 8216186C
constexpr float kMaxPitch = 90.0f;                                   // 82133594
constexpr float kMaxYaw = 360.0f;                                    // 82161460
constexpr float kTendRate = 10.0f;                                   // 8210A9F4

// The messages the pincam body answers (objMsg_e).
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgReplaceLineOfSight = 159;  // the avatar at +4, the one taking its entry at +8 (null removes it)
constexpr uint32_t kMsgRemoveLineOfSight = 160;   // the avatar at +4
constexpr uint32_t kMsgCameraDisconnect = 167;
constexpr uint32_t kMsgCameraDisconnect2 = 181;
constexpr uint32_t kMsgCameraConnect = 182;

// The hit tests' surfaces.
constexpr uint32_t kLineOfSightMask = 6;

// The tag class the line of sight leaves out, and the object type it fades.
constexpr uint32_t kTagClassSkipped = 46;
constexpr int32_t kObjTypeFaded = 3;

// The tag classes the bounding sphere test fades.
constexpr uint32_t kTagClassSphereA = 6;
constexpr uint32_t kTagClassSphereB = 18;
constexpr uint32_t kTagClassSphereC = 19;
constexpr uint32_t kTagClassSphereD = 27;

// The points meGetTargetLineOfSightPoint picks, and how many there are.
constexpr int32_t kPointTop = 0;
constexpr int32_t kPointLeft = 2;
constexpr int32_t kPointRight = 3;
constexpr int32_t kPointCount = 4;

constexpr float kUnit = std::bit_cast<float>(0x3F800000u);            // 1.0 (8215C734)
constexpr float kNought = std::bit_cast<float>(0x00000000u);          // 0.0 (8215C724)
constexpr float kEntryFullAlpha = std::bit_cast<float>(0x437F0000u);  // 255.0 (82161110)
constexpr float kMaxFadeAlpha = std::bit_cast<float>(0x437E0000u);    // 254.0 (82161900)
constexpr float kFullTurn = std::bit_cast<float>(0x40C90FDBu);        // 2 pi (82161148)
constexpr float kByteToUnit = std::bit_cast<float>(0x3B808081u);      // 1 / 255 (82161114)

// The zero vector the line of sight aims from without a cursor (0x820EB760).
constexpr mlVec kOrigin{0.0f, 0.0f, 0.0f};
constexpr mlVec kUp{0.0f, 1.0f, 0.0f};

// The line of sight's tuning (0x82BD4894), with the retail values.
entityPincamLineOfSightTuning_s g_lineOfSightTuning{150.0f, 80.0f, 10.0f};

// The pincam body's line of sight entries.
lineOfSightEntry_s* EntriesBegin(const entityBodyPincamInst_s* body) {
  return reinterpret_cast<lineOfSightEntry_s*>(body->lineOfSight.list.base.get());
}

lineOfSightEntry_s* EntriesEnd(const entityBodyPincamInst_s* body) {
  return reinterpret_cast<lineOfSightEntry_s*>(body->lineOfSight.list.top.get());
}

// The entry of an avatar, or a new one fully shown (255, untouched, waiting) when it has none.
lineOfSightEntry_s* EntryOf(entityBodyPincamInst_s* pincam, avatar::avatarInst_s* avatar, bool& added) {
  lineOfSightEntry_s* const top = EntriesEnd(pincam);
  lineOfSightEntry_s* entry = EntriesBegin(pincam);
  for (; entry < top; ++entry) {
    if (avatar == entry->avatar) {
      break;
    }
  }
  added = !(entry < top);
  if (added) {
    entry = static_cast<lineOfSightEntry_s*>(ds::dsList2Insert(&pincam->lineOfSight.list));
    entry->avatar = avatar;
    entry->touched = 0;
    entry->wait = kEntryWait;
    entry->alpha = kEntryFullAlpha;
  }
  return entry;
}

// The hit workspace's avatar ignore list emptied (sceneObjHitClearAvatarIgnoreList, inlined), then the camera, the
// target and the pincam's own ignored avatar put in it.
void IgnoreCameraAndTarget(entityBodyPincamInst_s* pincam, scene::sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* camera, avatar::avatarInst_s* target) {
  ds::dsList_s* list = hitWorkspace->ignoreList;
  list->listSize = 0;
  list->top = list->base.get();
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hitWorkspace->ignoreList)) = camera;
  if (target != nullptr) {
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hitWorkspace->ignoreList)) = target;
  }
  avatar::avatarInst_s* ignored = pincam->lineOfSight.target;
  if (ignored != nullptr) {
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hitWorkspace->ignoreList)) = ignored;
  }
}

// The first hit result an object a test hit gave (its result list's first block).
const hit::HitResult_s* FirstResult(const scene::sceneObjHitContact_s& contact) {
  return reinterpret_cast<const hit::HitResult_s*>(contact.hitResultList->base.get());
}

// The most an entry's alpha moves in this frame's pass: the tuning's step for each console frame of it.
float AlphaStep() {
  return entityPincamGetLineOfSightTuning()->maxAlphaDelta * frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
}

}  // namespace

// The line of sight's tuning table.
entityPincamLineOfSightTuning_s* entityPincamGetLineOfSightTuning() {
  return &g_lineOfSightTuning;
}

// entityBodyPincam_meGetSize(sizeInfo): the sizes of a pincam body and of its parameters (1752 and 648 bytes on the
// guest).
void entityBodyPincam_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityBodyPincamInst_s);
  sizeInfo->parameters = sizeof(entityBodyPincamParams_s);
}
DETIP_NATIVE(sub_8238DCF8, entityBodyPincam_meGetSize);

// entityBodyPincamClassFuncGet(): the pincam body's function table, filled on the first call: actorBodyClassFuncInit's,
// with its own slots. The guest's first call returns what the base init leaves in r3; the table is returned here.
obj::objFunc_s* entityBodyPincamClassFuncGet() {
  pincam::ClassFuncTable<actor::actorBodyFunc_s>& table = PincamBodyFuncs();
  return pincam::ClassFuncGet(table, [&table] {
    actor::actorBodyFunc_s* funcs = table.funcs;
    actor::actorBodyClassFuncInit(funcs);
    funcs->obj.getSize = entityBodyPincam_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnimUpdate = actor::_actorBodyPreAnimUpdate;
    funcs->postAnimUpdate = pinataactor::_pinataactorBodyPostAnimUpdate;
    funcs->postAnimBuild = _entityBodyPincamPostAnimBuild;
    funcs->resolveHits = _entityBodyPincamResolveHits;
  });
}
DETIP_NATIVE(sub_8238DD10, entityBodyPincamClassFuncGet);

// entityBodyPincam_meInstConstruct(body, params, fromStream): a pincam body (built or read back alike) clears body
// flag 28 (bit 4 of flag byte 3), makes its line of sight entry list (growing by 2) and sets up its camera's limits and
// wanted values (the couch table's highest pitch as the wanted and lowest pitch). Always succeeds.
int32_t entityBodyPincam_meInstConstruct(entityBodyPincamInst_s* body, [[maybe_unused]] const entityBodyPincamParams_s* params, [[maybe_unused]] int32_t fromStream) {
  uint8_t& flags = pincam::BodyFlags(&body->pinataBody.actorBody)[kFlagByteSkipped];
  flags = static_cast<uint8_t>(flags & ~kFlagSkippedBit);
  ds::dsList2ConstructX(&body->lineOfSight.list, static_cast<int32_t>(sizeof(lineOfSightEntry_s)), kEntriesGrowBy, 0);
  const float pitch = entityPincamGetCouchTuning()->highestPitch;
  body->lineOfSight.target = nullptr;
  body->lineOfSight.unknown_678 = 1;
  body->hitSomething = 0;
  body->settleTolerance = kSettleTolerance;
  body->snapToWanted = 0;
  body->heightRange = 0.0f;
  body->blending = 0;
  body->wantedDistance = kWantedDistance;
  body->pointCounters[0] = 0;
  body->wantedPitch = pitch;
  body->pointCounters[1] = 0;
  body->wantedYaw = 0.0f;
  body->keepPitch = 1;
  body->tendScale = kTendScale;
  body->lowestPitch = pitch;
  body->minDistance = 0.0f;
  body->maxDistance = kMaxDistance;
  body->minPitch = kMinPitch;
  body->maxPitch = kMaxPitch;
  body->minYaw = 0.0f;
  body->maxYaw = kMaxYaw;
  body->tendRate = kTendRate;
  return 1;
}
DETIP_NATIVE(sub_8238DDC0, entityBodyPincam_meInstConstruct);

// entityBodyPincam_meInstDestruct(body): the line of sight entries are let go.
void entityBodyPincam_meInstDestruct(entityBodyPincamInst_s* body) {
  ds::dsList2Destruct(&body->lineOfSight.list);
}
DETIP_NATIVE(sub_8238DEC8, entityBodyPincam_meInstDestruct);

// entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(camPos, planeNormal, planeDot, point, hitPoint): where the
// segment from point to the camera crosses the near plane (mlVecBlend at the hit fraction, inlined), or point itself
// when it does not. hitPoint may be point.
void entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(const mlVec* camPos, const mlVec* planeNormal, float planeDot, const mlVec* point, mlVec* hitPoint) {
  const mlVec direction = *camPos - *point;
  float fraction = 0.0f;
  if (!ml::mlRayHitPlane(planeNormal, planeDot, point, &direction, &fraction)) {
    *hitPoint = *point;
    return;
  }
  *hitPoint = *point * (1.0f - fraction) + *camPos * fraction;
}
DETIP_NATIVE(sub_8238E370, entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane);

// entityBodyPincam_meSetEntryAlpha(entry, alpha): the entry's alpha moves toward alpha by at most the tuning's step,
// stays within the tuning's minimum and 255 (mlFloatClipRange, inlined), and the entry is marked touched.
// Frame rate fix: the original's step is per pass, so above 30 fps things faded faster; see AlphaStep.
void entityBodyPincam_meSetEntryAlpha(lineOfSightEntry_s* entry, float alpha) {
  const float step = AlphaStep();
  const float current = entry->alpha;
  if (alpha < current) {
    const float gap = current - alpha;
    entry->alpha = !(step < gap) ? alpha : current - step;
  } else if (alpha > current) {
    const float gap = alpha - current;
    entry->alpha = !(step < gap) ? alpha : current + step;
  }
  const float minimum = entityPincamGetLineOfSightTuning()->minAlpha;
  const float value = entry->alpha;
  entry->touched = 1;
  entry->alpha = std::min(std::max(minimum, value), kEntryFullAlpha);
}
DETIP_NATIVE(sub_8238E448, entityBodyPincam_meSetEntryAlpha);

// entityBodyPincam_meDoLineOfSightPass(pincam, hitWorkspace, camera, target, start, end, cross, position, planeNormal,
// planeDot): one line of sight pass: the avatars a point moving from start to end passes through (the camera, the
// target and the pincam's ignored avatar left out), those of object type 3 (and not tag class 46) tested for fading.
void entityBodyPincam_meDoLineOfSightPass(entityBodyPincamInst_s* pincam, scene::sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* camera, avatar::avatarInst_s* target, const mlVec* start, const mlVec* end, const mlVec* cross, const mlVec* position, const mlVec* planeNormal, float planeDot) {
  mlVec moved = *end;
  IgnoreCameraAndTarget(pincam, hitWorkspace, camera, target);
  const int32_t hits = scene::sceneObjHitTestMovingPointVolGrab(hitWorkspace, start, &moved, kLineOfSightMask);
  if (hits == -1 || hits <= 0) {
    return;
  }
  for (int32_t i = 0; i < hits; ++i) {
    const scene::sceneObjHitContact_s& contact = hitWorkspace->contacts[i];
    avatar::avatarInst_s* avatar = contact.avatar;
    const uint32_t kind = avatar->_pinata.tagClass;
    if (kind == kTagClassSkipped || support::supportPinataTagClassObjType(kind) != kObjTypeFaded) {
      continue;
    }
    entityBodyPincam_meDoLineOfSightTestsOnObject(pincam, avatar, FirstResult(contact), position, cross, planeNormal, planeDot);
  }
}
DETIP_NATIVE(sub_8238E710, entityBodyPincam_meDoLineOfSightPass);

// entityBodyPincamInstDoBoundingSphereTestOnObject(pincam, avatar, sphere, position, scale): the avatar's entry (a new
// one fully shown, 255, when it has none) fades by how far position is inside the hit's bounding sphere: the alpha the
// distance past the sphere's surface over scale maps to, between the tuning's blocked minimum and the entry's alpha,
// kept between the two; the entry is marked touched.
// Frame rate fix: that alpha starts from the entry's own, so each pass keeps only the distance's share of what is left
// above the minimum; the share is kept per console frame here.
void entityBodyPincamInstDoBoundingSphereTestOnObject(entityBodyPincamInst_s* pincam, avatar::avatarInst_s* avatar, const hit::HitResult_s* sphere, const mlVec* position, float scale) {
  bool added = false;
  lineOfSightEntry_s* entry = EntryOf(pincam, avatar, added);
  const prim::PrimSphere_s& shape = sphere->primitive.sphere;
  const mlVec delta = *position - shape.centre;
  const float sphereRadius = shape.radius;
  const float alpha = entry->alpha;
  const float minimum = entityPincamGetLineOfSightTuning()->minBlockedAlpha;
  const float range = alpha - minimum;
  const float distance = Length(delta);
  const float outside = (distance - sphereRadius) / scale;
  const float share = outside > kNought && outside < kUnit ? frame_rate::KeepOver(outside, frame_rate::FrameSeconds()) : outside;
  const float wanted = minimum + share * range;
  float result = wanted;
  if (alpha > minimum) {
    if (wanted > alpha) {
      result = alpha;
    } else if (wanted < minimum) {
      result = minimum;
    }
  } else {
    if (wanted < alpha) {
      result = alpha;
    } else if (wanted > minimum) {
      result = minimum;
    }
  }
  entry->alpha = result;
  entry->touched = 1;
}
DETIP_NATIVE(sub_8238E838, entityBodyPincamInstDoBoundingSphereTestOnObject);

// entityBodyPincam_meDoBoundingSphereTest(pincam, hitWorkspace, camera, target, position): the avatars whose bounding
// volumes a sphere of the pincam's hit radius at position touches (the camera, the target and the pincam's ignored
// avatar left out), those of tag classes 6, 18, 19 and 27 faded by how far inside they are.
void entityBodyPincam_meDoBoundingSphereTest(entityBodyPincamInst_s* pincam, scene::sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* camera, avatar::avatarInst_s* target, const mlVec* position) {
  IgnoreCameraAndTarget(pincam, hitWorkspace, camera, target);
  const float radius = pincam->pinataBody.hit.sphere.radius;
  const int32_t hits = scene::sceneObjHitTestStaticSphereVol(hitWorkspace, position, radius, kLineOfSightMask);
  if (hits <= 0) {
    return;
  }
  for (int32_t i = 0; i < hits; ++i) {
    const scene::sceneObjHitContact_s& contact = hitWorkspace->contacts[i];
    avatar::avatarInst_s* avatar = contact.avatar;
    switch (avatar->_pinata.tagClass) {
      case kTagClassSphereA:
      case kTagClassSphereB:
      case kTagClassSphereC:
      case kTagClassSphereD:
        entityBodyPincamInstDoBoundingSphereTestOnObject(pincam, avatar, FirstResult(contact), position, radius);
        break;
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_8238E958, entityBodyPincam_meDoBoundingSphereTest);

// lineOfSightEntry_Serialise(stream, entry): a line of sight entry: avatar, alpha, touched.
int32_t lineOfSightEntry_Serialise(serialise::serialiseStream_s* stream, lineOfSightEntry_s* entry) {
  using namespace serialise;
  pincam::SetSize<lineOfSightEntry_s>(stream);
  RWPointer(stream, &entry->avatar, "avatar");
  RWFloat(stream, &entry->alpha, "alpha");
  RWBool(stream, &entry->touched, "touched");
  return 1;
}
DETIP_NATIVE(sub_8238F4F8, lineOfSightEntry_Serialise);

// entityBodyPincamInst_Serialise(stream, body): the pincam body: its parent and whether it is connected, its virtual
// camera, roll, hit and blend state, its wobble (the old and target vectors and the last dot) and its line of sight
// (the entries of what it fades and its target). Returns 1.
int32_t entityBodyPincamInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPincamInst_s* body) {
  using namespace serialise;
  pincam::SetSize<entityBodyPincamInst_s>(stream);
  RWPointer(stream, &body->parent, "parent");
  RWBool(stream, &body->connected, "connected");
  pincam::SerialiseMember(stream, &body->virtualCamera, "virtualCamera", cam::kCamVirtNodeType, 1, cam::camVirt_Serialise);
  RWFloat(stream, &body->roll, "roll");
  RWBool(stream, &body->hitSomething, "hitSomething");
  RWBool(stream, &body->blending, "blending");
  entityBodyPincamWobble_s* wobble = &body->wobble;
  pincam::SerialiseSubStructure(stream, wobble, "Wobble", [&] {
    pincam::SetSize<entityBodyPincamWobble_s>(stream);
    pincam::SerialiseMember(stream, &wobble->old, "old", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
    pincam::SerialiseMember(stream, &wobble->target, "target", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
    RWFloat(stream, &wobble->lastDot, "lastDot");
  });
  entityBodyPincamLineOfSight_s* lineOfSight = &body->lineOfSight;
  pincam::SerialiseSubStructure(stream, lineOfSight, "lineOfSight", [&] {
    pincam::SetSize<entityBodyPincamLineOfSight_s>(stream);
    ds::dsList2_s* list = &lineOfSight->list;
    for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(lineOfSightEntry_s)), "list"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, list, entry)) {
      lineOfSightEntry_Serialise(stream, reinterpret_cast<lineOfSightEntry_s*>(entry));
    }
    RWPointer(stream, &lineOfSight->target, "target");
  });
  return 1;
}
DETIP_NATIVE(sub_8238F048, entityBodyPincamInst_Serialise);

// entityBodyPincam_meGetTargetLineOfSightPoint(out, from, target, point): a point of the target the camera at `from`
// tests its line of sight to: its cylinder's centre, raised by its scaled height for the top (0); for the sides, the
// centre raised by half that height and moved by the scaled radius across the direction from it to `from` (to the left
// for 2, to the right for 3). Other points leave the centre.
void entityBodyPincam_meGetTargetLineOfSightPoint(mlVec* out, const mlVec* from, const avatar::avatarInst_s* target, int32_t point) {
  const avatar::avatarExtentCylinder_s& cylinder = target->_extent.animatedCylinder;
  const float height = std::fabs((cylinder.above - cylinder.below) * target->scale.y);
  const float radius = std::fabs(cylinder.radius * target->scale.z);
  *out = cylinder.base;
  if (point == kPointTop) {
    out->y += height;
    return;
  }
  if (point != kPointLeft && point != kPointRight) {
    return;
  }
  out->y += height * 0.5f;
  mlVec toward = *from - *out;
  ml::mlVecSetLength(&toward, &toward, kUnit);
  mlVec side = point == kPointRight ? Cross(toward, kUp) : Cross(kUp, toward);
  ml::mlVecSetLength(&side, &side, radius);
  *out += side;
}
DETIP_NATIVE(sub_8238EE28, entityBodyPincam_meGetTargetLineOfSightPoint);

// entityBodyPincam_meDoLineOfSightTestsOnObject(pincam, avatar, sphere, position, cross, planeNormal, planeDot): the
// avatar standing in the line of sight gets an entry (a new one fully shown, 255) waiting 8 passes, and fades by where
// the hit's bounding sphere crosses the near plane: the sphere's point, its centre and the centre moved by its radius
// along `cross` are each taken to the plane, and the alpha is the tuning's minimum plus the share of 254 the centre's
// distance to the sphere's point is of its distance to the moved centre (254 when that is 0), kept between the minimum
// and 254. The entry takes it when it is untouched or more faded than before.
void entityBodyPincam_meDoLineOfSightTestsOnObject(entityBodyPincamInst_s* pincam, avatar::avatarInst_s* avatar, const hit::HitResult_s* sphere, const mlVec* position, const mlVec* cross, const mlVec* planeNormal, float planeDot) {
  bool added = false;
  lineOfSightEntry_s* entry = EntryOf(pincam, avatar, added);
  if (!added) {
    entry->wait = kEntryWait;
  }
  const prim::PrimSphere_s& shape = sphere->primitive.sphere;
  mlVec moved = *cross;
  const mlVec centre = shape.centre;
  ml::mlVecMeSetLength(&moved, shape.radius);
  moved += centre;
  mlVec sphereHit;
  mlVec centreHit;
  mlVec movedHit;
  entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(position, planeNormal, planeDot, &sphere->point, &sphereHit);
  entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(position, planeNormal, planeDot, &centre, &centreHit);
  entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(position, planeNormal, planeDot, &moved, &movedHit);
  const float across = Distance(centreHit, movedHit);
  float alpha = kMaxFadeAlpha;
  if (!(across == kNought)) {
    const float minimum = entityPincamGetLineOfSightTuning()->minAlpha;
    const float wanted = minimum + Distance(centreHit, sphereHit) / across * (kMaxFadeAlpha - minimum);
    if (minimum < kMaxFadeAlpha) {
      alpha = !(wanted <= kMaxFadeAlpha) ? kMaxFadeAlpha : std::max(wanted, minimum);
    } else {
      alpha = wanted < kMaxFadeAlpha ? kMaxFadeAlpha : !(wanted <= minimum) ? minimum : wanted;
    }
  }
  if (entry->touched == 0 || alpha < entry->alpha) {
    entityBodyPincam_meSetEntryAlpha(entry, alpha);
  }
}
DETIP_NATIVE(sub_8238E4D0, entityBodyPincam_meDoLineOfSightTestsOnObject);

// entityBodyPincam_meInstMessage(body, msg): the pincam body's messages, then the pinata body's handler (whose answer it
// returns): on scene entry the camera is set up, placed, connected and viewed and the actor leaves the tick tree; the
// camera connects and disconnects on request; a line of sight entry is removed, or handed to another avatar.
uint32_t entityBodyPincam_meInstMessage(entityBodyPincamInst_s* body, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = body->pinataBody.actorBody.actor;
  ds::dsList2_s* entries = &body->lineOfSight.list;
  switch (msg->id) {
    case kMsgSceneInsert: {
      cam::camVirt_s* camera = &body->virtualCamera;
      cam::camVirtInit(camera, kNameWonderCam, 1);
      entityBodyPincamInstUpdateCamPosRot(body);
      cam::camManConnect(0, camera);
      cam::camManSetCameraViewX(0, kNameWonderCam);
      body->connected = 1;
      ds::dsTreeNodeRemove(&actor->tickTreeNode);
      break;
    }
    case kMsgCameraConnect:
      if (body->connected == 0) {
        cam::camManConnect(0, &body->virtualCamera);
        cam::camManSetCameraViewX(0, kNameWonderCam);
        body->connected = 1;
      }
      break;
    case kMsgCameraDisconnect:
    case kMsgCameraDisconnect2:
      if (body->connected != 0) {
        cam::camManDisconnect(&body->virtualCamera);
        body->connected = 0;
      }
      break;
    case kMsgRemoveLineOfSight: {
      lineOfSightEntry_s* const top = EntriesEnd(body);
      avatar::avatarInst_s* avatar = reinterpret_cast<actor::actorMsgAvatars_s*>(msg)->avatar;
      for (lineOfSightEntry_s* entry = EntriesBegin(body); entry < top; ++entry) {
        if (avatar == entry->avatar) {
          ds::dsList2RemoveBlockQuick(entries, entry);
          break;
        }
      }
      break;
    }
    case kMsgReplaceLineOfSight: {
      lineOfSightEntry_s* const top = EntriesEnd(body);
      const actor::actorMsgAvatars_s* exchange = reinterpret_cast<actor::actorMsgAvatars_s*>(msg);
      avatar::avatarInst_s* replacement = exchange->other;
      avatar::avatarInst_s* avatar = exchange->avatar;
      for (lineOfSightEntry_s* entry = EntriesBegin(body); entry < top; ++entry) {
        if (avatar != entry->avatar) {
          continue;
        }
        if (replacement == nullptr) {
          ds::dsList2RemoveBlockQuick(entries, entry);
        } else {
          entry->avatar = replacement;
          entry->touched = 1;
        }
        break;
      }
      break;
    }
    default:
      break;
  }
  return pinataactor::_pinataactorBodyMessageHandler(&body->pinataBody, msg);
}
DETIP_NATIVE(sub_8238DED0, entityBodyPincam_meInstMessage);

// entityBodyPincam_meCalculateLineOfSightStuff(body, position, rotation): what stands between the camera and what it
// looks at fades. The near plane faces back along the camera's view; the point looked at is one of four points of the
// target avatar (cycling each call) or a cursor's position pushed out along the camera's yaw by its reach; the avatars
// on the line of sight and in the camera's bounding sphere get entries. Then every entry not touched this time waits
// out its count and fades back in by the tuning's step, and is dropped once fully back; each entry's avatar's juice
// takes the entry's alpha as its fade (when lower) and is tinted while the alpha is under full.
void entityBodyPincam_meCalculateLineOfSightStuff(entityBodyPincamInst_s* body, const mlVec* position, const ml::mlRot_s* rotation) {
  avatar::avatarInst_s* actor = body->pinataBody.actorBody.actor;
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&actor->scene->objhit);
  avatar::avatarInst_s* target = nullptr;
  const mlVec* anchor = &kOrigin;
  mlVec normal{0.0f, 0.0f, 0.0f};
  ml::mlVecFromPitchYawRad(&normal, rotation->p + kFullTurn, rotation->y + kFullTurn, 1.0f);
  float reach = 1.0f;
  normal = -normal;
  mlVec cross = Cross(normal, kUp);
  const float planeDot = Dot(*position + normal, normal);
  ml::mlVecMeNormalize(&cross);
  int32_t ownsCursor = 0;
  if (body->lineOfSight.target == nullptr) {
    // Every other tick the second player's cursor, when it is live; else the pincam's own cursor.
    cursor::cursorInst_s* player = nullptr;
    bool second = false;
    app::appScene_s* scene = actor->scene;
    if ((app::appGetTickCount() & 1u) == 0 && scene != nullptr && scene->game != nullptr) {
      player = scene->game->cursorTargets.cursorOther;
      second = player != nullptr && cursor::cursorInstGetActive(player) != 0;
    }
    if (!second) {
      player = cursor::cursorCameraGetCursor(body->parent);
    }
    const cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(player);
    anchor = cursor::cursorInstGetPosition(player);
    const float first = cursor::cursorInstGetReach(cursor::cursorMarkerGetFirstCursor(marker));
    reach = cursor::cursorInstGetReach(cursor::cursorMarkerGetSecondCursor(marker));
    reach = std::max(reach, first);
    target = cursor::cursorTargetInfoGetAvatar(cursor::cursorInstGetTargetInfo(player));
    ownsCursor = cursor::cursorInstGetRemote(player);
  }
  int32_t& counter = body->pointCounters[ownsCursor != 0 ? 1 : 0];
  const int32_t next = counter + 1;
  counter = next;
  if (next >= kPointCount) {
    counter = 0;
  }
  mlVec point;
  avatar::avatarInst_s* lookTarget = body->lineOfSight.target;
  if (lookTarget != nullptr) {
    entityBodyPincam_meGetTargetLineOfSightPoint(&point, position, lookTarget, counter);
  } else {
    point = *anchor;
    ml::mlVecMeAddYawDist(&point, rotation->y, reach);
  }
  mlVec nearHit;
  entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(position, &normal, planeDot, &point, &nearHit);
  entityBodyPincam_meDoLineOfSightPass(body, hit, actor, target, &nearHit, &point, &cross, position, &normal, planeDot);
  entityBodyPincam_meDoBoundingSphereTest(body, hit, actor, target, position);
  scene::sceneObjHitUnlock(hit);
  // The entries fade back in.
  ds::dsList2_s* list = &body->lineOfSight.list;
  if (list->top.get() == list->base.get()) {
    return;
  }
  lineOfSightEntry_s* end = EntriesEnd(body);
  for (lineOfSightEntry_s* entry = EntriesBegin(body); entry < end; ++entry) {
    bool keep = true;
    if (entry->touched == 0) {
      // Frame rate fix: the original counts the wait and fades by the whole step every pass, whatever its length.
      if (frame_rate::ConsoleFrameDue()) {
        --entry->wait;
      }
      if (!(entry->wait > 0)) {
        const float alpha = entry->alpha + AlphaStep();
        entry->alpha = alpha;
        if (alpha > kEntryFullAlpha) {
          entry->alpha = kEntryFullAlpha;
          keep = false;
        }
      }
    }
    const float fade = entry->alpha * kByteToUnit;
    auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(entry->avatar->_teamData.get());
    if (juice != nullptr && fade < juice->colour.alpha) {
      juice->colour.alpha = fade;
    }
    auto* fadingJuice = static_cast<pinatajuice::pinatajuiceInst_s*>(entry->avatar->_teamData.get());
    if (fadingJuice != nullptr) {
      fadingJuice->colour.useOpaqueDithering = entry->alpha < kEntryFullAlpha ? 1u : 0u;
    }
    entry->touched = 0;
    if (!keep) {
      // Retail quirk: the entry moved into this slot by the removal is stepped over.
      ds::dsList2RemoveBlockQuick(list, entry);
      end = EntriesEnd(body);
    }
  }
}
DETIP_NATIVE(sub_8238EAA8, entityBodyPincam_meCalculateLineOfSightStuff);

}  // namespace detip::native::entity
